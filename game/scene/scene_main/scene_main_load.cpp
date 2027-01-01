// scene_main_load, native: loading a scene: its markers from the scene's markers aid, and the creation of its objects
// once its data is in: the background, the partition, the avatars, the graph, the controllers and the sounds, with the
// loading screen kept alive between the steps.

#include <cstddef>
#include <cstring>

#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/modding/worlds/level_load.h"
#include "game/obj/obj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// What the fade's colours and its +88 word are reset to (the words at 0x820E8FFC and 0x820E8FF8).
constexpr uint32_t kDefaultFadeColour = 0x000000FFu;
constexpr uint32_t kDefaultFadeWord = 0xFFFFFFFFu;

// The asset type a scene's markers aid takes (3, at bit 59 of the aid, its top seven bits cleared first).
constexpr uint64_t kAidTypeMask = 0x01FFFFFFFFFFFFFFull;
constexpr uint64_t kAidTypeMarkers = 3ull << 59;

// The debug hooks the load calls with the scene (the original inlines the calls: the hooks at 0x83D28CF0, +0 to
// +12): before the background, after it, after the graph and after the begin messages.
constexpr uint32_t kHookLoadFirst = 0;
constexpr uint32_t kHookLoadBackground = 1;
constexpr uint32_t kHookLoadGraph = 2;
constexpr uint32_t kHookLoadBegun = 3;

// The serialise manager's stage from which a save is being loaded: the listed controllers are made networked.
constexpr int32_t kLoadStageFromSave = 2;

// objMsgId_Scene_Prepare, sent to every dynamic avatar already in the scene.
constexpr uint32_t kMsgScenePrepare = 176;

// Where the scene's stats aid is looked up into (the guest's 8 bytes at 0x83EB07D8).
uint8_t g_statsAid[kSceneAidSize];

// Between the load's steps: the loading screen drawn, the garden kept ticking.
void KeepLoading(app::appScene_s* scene) {
  video::videoMainUpdateUILoadingScreen();
  app::appSceneKeepGardenTicking(scene);
}

// The screen fade and its ramp reset for a new scene.
void ResetFade() {
  draw::drawFade_s* fade = draw::drawGetFade();
  fade->colour = {};
  fade->duration = 0.0f;
  fade->colourTo = kDefaultFadeColour;
  fade->time = 0.0f;
  fade->colourFrom = kDefaultFadeColour;
  fade->rampFromA = 0.0f;
  fade->colourMid = kDefaultFadeColour;
  fade->rampToA = 0.0f;
  fade->active = 0;
  fade->rampValueA = 0.0f;
  fade->drawn = 0;
  fade->rampFromB = 0.0f;
  fade->rampActive = 0;
  fade->rampToB = 0.0f;
  fade->rampUpdated = 0;
  fade->rampValueB = 0.0f;
  fade->rampHold = 0;
  fade->rampDuration = 0.0f;
  fade->unknown_58 = kDefaultFadeWord;
  fade->rampTime = 0.0f;
  fade->unknown_60 = 0;
  fade->unknown_5C = 1.0f;
}

// The scene's markers from its stats aid, when it has none yet.
void LoadMarkersFromStats(app::appScene_s* scene) {
  if (scene->marker.list != nullptr) {
    return;
  }
  asset::statsCommonGetStatsAidFromTag(scene->sceneName, g_statsAid);
  const uint64_t aid = asset::LoadAid(g_statsAid);
  if (aid == 0) {
    return;
  }
  uint8_t markersAid[kSceneAidSize];
  asset::StoreAid(markersAid, (aid & kAidTypeMask) | kAidTypeMarkers);
  sceneMainLoadMarkersFromSceneAid(&scene->marker, markersAid);
}

// The controllers the scene's data listed, inserted (networked for a game loaded from a save), then the list freed.
void InsertListedControllers(app::appScene_s* scene) {
  sceneMainLoadSceneControlWorkspace_s* list = scene->loadscenecontrol;
  if (list == nullptr) {
    return;
  }
  for (int32_t i = 0; i < static_cast<int32_t>(list->numControllers); ++i) {
    KeepLoading(scene);
    const int32_t net = serialise::serialiseManagerGetStage() < kLoadStageFromSave ? 0 : 1;
    sceneControlInsertController(list->controllerAids[i], scene, nullptr, net);
  }
  list->numControllers = 0;
  sceneMainLoadSceneControlWorkspace_s* buffer = scene->loadscenecontrol;
  if (buffer != nullptr) {
    gl::glMemFree(buffer);
    scene->loadscenecontrol = nullptr;
  }
}

// The scene's ambient sounds prepared at their positions and played at full volume, under the sound module's lock.
void PlayAmbientCues(app::appScene_s* scene) {
  sceneSfxWorkspace_s* sfx = &scene->sfx;
  thread::threadSpinLockNested_s* lock = sceneSfxGetLock(sfx);
  thread::threadSpinLockNestedLock(lock);
  for (int32_t i = 0; i < sceneSfxGetNumSoundSources(sfx); ++i) {
    sceneSfxSoundSource_s* source = sceneSfxGetSoundSource(sfx, i);
    uint32_t cue = audio::audioPrepare3d(sceneSfxSoundSourceGetCue(source), sceneSfxSoundSourceGetPosition(source), 0);
    if (cue != 0) {
      audio::audioCueSetVolume(cue, 1.0f);
      cue = audio::audioCuePlayPrepared(cue);
    }
    sceneSfxSoundSourceSetSfxRef(source, cue);
  }
  thread::threadSpinLockNestedUnlock(lock);
}

// The avatar of a link in the scene's dynamic avatar list.
avatar::avatarInst_s* DynamicAvatar(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(avatar::avatarInst_s, dynamicListNode));
}

// The prepare message to every dynamic avatar the scene holds, each reading its next link after its handler.
void SendPrepareToDynamicAvatars(app::appScene_s* scene) {
  sceneObjWorkspace_s* obj = &scene->obj;
  if (obj->dynamicListSentinel.nextPtr == nullptr) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgScenePrepare);
  for (ds::dsLinkedListNode_s* link = obj->dynamicListSentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    obj::objInst_s* inst = &DynamicAvatar(link)->objectInstance;
    inst->func->message(inst, &msg);
  }
}

// The dynamic avatar list emptied: each first node unlinked from its neighbours until none is left.
void UnlinkDynamicAvatars(app::appScene_s* scene) {
  sceneObjWorkspace_s* obj = &scene->obj;
  for (ds::dsLinkedListNode_s* node = obj->dynamicListSentinel.nextPtr; node != nullptr; node = obj->dynamicListSentinel.nextPtr) {
    ds::dsLinkedListNode_s* previous = node->prevPtr;
    if (previous != nullptr) {
      previous->nextPtr = node->nextPtr;
    }
    ds::dsLinkedListNode_s* next = node->nextPtr;
    if (next != nullptr) {
      next->prevPtr = node->prevPtr;
    }
    node->prevPtr = nullptr;
    node->nextPtr = nullptr;
  }
}

}  // namespace

// sceneMainLoadMarkersFromSceneAid(markerWorkspace, aid): the marker list of a markers aid, the old one freed. Natively
// the mods' edits of the level are made on it here, before anything reads it.
void sceneMainLoadMarkersFromSceneAid(sceneMarkerWorkspace_s* markerWorkspace, const uint8_t* aid) {
  marker::markerList_s* old = markerWorkspace->list;
  if (old != nullptr) {
    gl::glMemFree(old);
    markerWorkspace->list = nullptr;
  }
  markerWorkspace->list = marker::markerListAlloc(aid);
  modding::worlds::EditLevel(aid, markerWorkspace->list);
}
DETIP_NATIVE(sub_822638B8, sceneMainLoadMarkersFromSceneAid);

// sceneMainLoadCreateObjects(load, scene): the scene's objects made once its data is loaded, each step followed by a
// loading screen update; loadActive is cleared at the end.
void sceneMainLoadCreateObjects(sceneMainLoadWorkspace_s* load, app::appScene_s* scene) {
  ResetFade();
  KeepLoading(scene);
  LoadMarkersFromStats(scene);
  KeepLoading(scene);
  sceneSfxInitDefaults(&scene->sfx);
  KeepLoading(scene);
  draw::drawPostProcessDepthOfFieldInit();
  KeepLoading(scene);
  render::DisableUserClipPlanes();
  KeepLoading(scene);
  debug::debugHookCall(kHookLoadFirst, scene);
  KeepLoading(scene);

  // The background, when its params are known; its params and model aids are cleared after.
  sceneMainLoadBackgroundWorkspace_s* background = &scene->loadbackground;
  if (asset::AidIsSet(background->paramsAid)) {
    sceneMainLoadBackgroundCreateBackground(background, background->paramsAid, background->modelAid, background->animAid, background->animEventsAid);
  }
  std::memset(background->modelAid, 0, sizeof(background->modelAid));
  std::memset(background->paramsAid, 0, sizeof(background->paramsAid));
  KeepLoading(scene);
  debug::debugHookCall(kHookLoadBackground, scene);
  KeepLoading(scene);
  if (scene->partition._common.isReady == 0) {
    scenePartitionSceneInit(&scene->partition, scene);
    scene->partition._common.isReady = 1;
  }
  KeepLoading(scene);
  sceneObjInsertAvatars(&scene->obj, scene);
  KeepLoading(scene);
  sceneAStarLoad(&scene->aStar, scene, 0);
  KeepLoading(scene);
  debug::debugHookCall(kHookLoadGraph, scene);
  KeepLoading(scene);
  ui::uiSystemInst_s* ui = ui::uiSystemGetInst();
  const ui::uiSystemContextFunc loadHook = ui->callbacks.onSceneLoad;
  if (loadHook != nullptr) {
    loadHook(ui->hookContext);
  }
  KeepLoading(scene);
  InsertListedControllers(scene);
  KeepLoading(scene);
  support::supportMarkerListExecute(scene);
  KeepLoading(scene);
  sceneControlInsertControllers(&scene->control, scene);
  KeepLoading(scene);
  sceneObjInsertAvatars(&scene->obj, scene);
  KeepLoading(scene);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgSceneBegin);
  ui::uiSystemMessageHandler(&msg);
  KeepLoading(scene);
  SendPrepareToDynamicAvatars(scene);
  KeepLoading(scene);
  sceneControlSendBeginMessageToDynamicControllers(&scene->control, scene);
  KeepLoading(scene);
  sceneObjSendBeginMessageToDynamicAvatars(&scene->obj);
  KeepLoading(scene);
  sceneControlClearDynamicControllers(&scene->control);
  KeepLoading(scene);
  UnlinkDynamicAvatars(scene);
  KeepLoading(scene);
  debug::debugHookCall(kHookLoadBegun, scene);
  KeepLoading(scene);
  PlayAmbientCues(scene);
  KeepLoading(scene);
  KeepLoading(scene);
  load->loadActive = 0;
}
DETIP_NATIVE(sub_82262710, sceneMainLoadCreateObjects);

}  // namespace detip::native::scene
