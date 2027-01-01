// scene_main_construct, native: the scene's screen saver (its pad watch, its time out and its blend's state change),
// the scene's construction (sceneCreate) and the scene workspace's serialiser.

#include <cstring>

#include "game/app/app.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pad/pad.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton_types.h"
#include "game/weather/weather.h"
#include "lib/libcmt/libcmt.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

using serialise::serialiseStream_s;

// The screen saver's activity flags (sceneScreenSaver_s.activity): a button, a trigger, the left stick, the right
// stick.
constexpr int kActivityButton = 0;
constexpr int kActivityTrigger = 1;
constexpr int kActivityLeftStick = 2;
constexpr int kActivityRightStick = 3;

// A stick counts as moved outside this dead zone on either axis.
constexpr float kStickDeadZone = 0.1f;      // 0x8215C720
constexpr float kStickDeadZoneNeg = -0.1f;  // 0x821614C8

// The scene whose screen saver quits to the launcher instead of waiting again (the string at 0x82122B98).
constexpr char kLauncherScene[] = "aid_script_pinata_game_newfrontend_garden";

// The node types of the scene's members.
constexpr uint32_t kNodeSceneName = 1001;
constexpr uint32_t kNodeHandleWorkspace = 11001;
constexpr uint32_t kNodeAction = 11003;
constexpr uint32_t kNodeAStar = 11004;
constexpr uint32_t kNodeControl = 11005;
constexpr uint32_t kNodeEffect = 11006;
constexpr uint32_t kNodeFlags = 11007;
constexpr uint32_t kNodeLookAt = 11012;
constexpr uint32_t kNodeObj = 11013;
constexpr uint32_t kNodeObjDeflect = 11014;
constexpr uint32_t kNodePathObject = 11016;
constexpr uint32_t kNodeRegion = 11023;
constexpr uint32_t kNodeSkyDome = 11025;
constexpr uint32_t kNodeTimer = 11026;
constexpr uint32_t kNodeWeather = 11028;
constexpr uint32_t kNodeGame = 0xFFFF985Au;  // li -26534

// sceneCreate's numbers. The page lists' blocks: the look at points (512 in the first unit), the path objects (none
// at first, 256 at a time), the skeletons (50) and the handles (512).
constexpr uint32_t kLookAtFirstBlocks = 512;
constexpr uint32_t kPathObjectAllocBlocks = 256;
constexpr uint32_t kSkeletonFirstBlocks = 50;
constexpr uint32_t kHandleFirstBlocks = 512;
constexpr int32_t kObjHitIgnoreBlocks = 2;            // each hit workspace's ignore list, room for two avatars
constexpr int32_t kRegionListAllocBlocks = 6;         // the region list grows six regions at a time
constexpr int32_t kRegionListBlockSize = static_cast<int32_t>(sizeof(sceneRegion_s));  // a region list entry (0x40 on the guest)
constexpr uint32_t kSfxStaticLimit = 0x100;           // the placed sounds list's limit
constexpr uint32_t kSfxDynamicLimit = 6;              // the second list's limit
constexpr int32_t kNoEntry = -1;                      // no emitter made yet, no cutscene on the stack, the free locks
constexpr uint32_t kSceneDebugHookMade = 43;          // the debug hook told of each new scene (0x83D28CF0 +0xAC)
constexpr char kScenePadFormat[] = "Scene pad - %s";  // the scene's fixed pad on the pad manager (0x82122C18)
constexpr char kAidLabel[] = {'a', 'i', 'd', '_'};    // a label that names its asset (the word 0x6169645F)
constexpr size_t kScenePadNameSize = 2048;            // the shared name buffer the original formats in (0x83E9ECB0)

// The six emitter groups' slot counts (g_sceneEmitterSlotCounts, 0x820EBF00).
constexpr int32_t kEmitterSlotCounts[fx::kEmitterLists] = {10, 5, 5, 50, 20, 15};

// The scene's post process settings when made (floats at 0x821612CC, 0x8204E438, 0x8215C720, 0x8212E10C).
constexpr float kPostA0 = 0.386f;
constexpr float kPostA2 = 0.7f;
constexpr float kPostA3 = 0.1f;
constexpr float kPostD1 = 1.1f;
constexpr float kPostF = 0.5f;  // 0x3F000000, each of the ten
constexpr uint32_t kPostModeOff = 0;
constexpr uint32_t kPostOn = 1;
constexpr uint32_t kPostC = 3;

// A page list made empty: its first unit sized for firstBlocks blocks, no free blocks.
void ConstructPageList(ds::dsPageList_s* list, uint32_t blockSize, uint32_t firstBlocks) {
  ds::dsMemoryContainerConstruct(&list->memoryContainer, blockSize * firstBlocks);
  list->freeListSentinel.first = nullptr;
  list->freeListSentinel.last = nullptr;
  list->blockSize = blockSize;
  list->numFreeBlocks = 0;
}

// Whether a stick at (x, y) is outside the dead zone.
bool StickMoved(float x, float y) {
  return !(x < kStickDeadZone) || !(x > kStickDeadZoneNeg) || !(y < kStickDeadZone) || !(y > kStickDeadZoneNeg);
}

// Whether the kiosk demo has been played.
bool IsDemoPlayed(const app::demoLaunchData_s* demo) {
  return demo != nullptr && demo->state == app::kDemoStatePlayed;
}

// A member whose serialiser the original inlined away: it only gives the structure its size.
template <typename T>
int32_t SerialiseSizeOnly(serialiseStream_s* stream, [[maybe_unused]] T* member) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
  return 1;
}

// The scene's name, a structure of its own holding the asset id's text; a failed one is cleared on a read.
void SerialiseSceneName(serialiseStream_s* stream, app::appScene_s* scene) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, scene->sceneName, "sceneName", kNodeSceneName, 1) != 0) {
    audio::assetIdText_Serialise(stream, scene->sceneName);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, scene->sceneName, kSceneNameSize);
}

}  // namespace

// sceneMainScreenSaverReadPads(): the screen saver's four flags say whether any connected pad's latest state has a
// button or a trigger down, or a stick outside the dead zone.
void sceneMainScreenSaverReadPads() {
  sceneScreenSaver_s* screenSaver = sceneMainGetScreenSaver();
  screenSaver->activity[kActivityButton] = 0;
  screenSaver->activity[kActivityTrigger] = 0;
  screenSaver->activity[kActivityLeftStick] = 0;
  screenSaver->activity[kActivityRightStick] = 0;
  for (uint32_t pad = 0; pad < pad::kPadManagerScreenSaverPads; ++pad) {
    const pad::padInputState_s* latest = pad::padManagerGetLatestState(pad);
    if (latest == nullptr) {
      continue;
    }
    if (latest->buttons != 0) {
      screenSaver->activity[kActivityButton] = 1;
    }
    if (latest->triggers != 0) {
      screenSaver->activity[kActivityTrigger] = 1;
    }
    if (StickMoved(latest->leftStickX, latest->leftStickY)) {
      screenSaver->activity[kActivityLeftStick] = 1;
    }
    if (StickMoved(latest->rightStickX, latest->rightStickY)) {
      screenSaver->activity[kActivityRightStick] = 1;
    }
  }
}
DETIP_NATIVE(sub_82260728, sceneMainScreenSaverReadPads);

// sceneMainScreenSaverTimedOut(): the screen saver ran out. The front end's scene quits to the launcher; any other
// starts the screen saver's wait again (its flags cleared, its state waiting), and the loading border opens.
void sceneMainScreenSaverTimedOut() {
  const app::appScene_s* scene = app::appSceneGetActiveScene();
  const char* name = scene != nullptr ? scene->sceneName : nullptr;
  if (asset::assetIdIsEqual(name, kLauncherScene) != 0) {
    app::mainQuitToLauncher();
    return;
  }
  const int32_t playing = app::appMainGetDemoMode();
  sceneScreenSaver_s* screenSaver = sceneMainGetScreenSaver();
  const float now = screenSaver->clock;
  const float end = now + screenSaver->wait;
  screenSaver->activity[kActivityButton] = 0;
  screenSaver->length = 0.0f;
  screenSaver->activity[kActivityTrigger] = 0;
  screenSaver->start = now;
  screenSaver->end = end;
  screenSaver->activity[kActivityLeftStick] = 0;
  screenSaver->activity[kActivityRightStick] = 0;
  if (playing != 0) {
    const int32_t state = screenSaver->state;
    if (state == kSceneScreenSaverIdle) {
      screenSaver->start = now;
      screenSaver->end = end;
    } else if (state == kSceneScreenSaverRunning) {
      if (IsDemoPlayed(app::appMainGetDemoLaunchData())) {
        screenSaver->end = now;
      }
    }
    screenSaver->state = kSceneScreenSaverWaiting;
  }
  *ui::uiGameGetBadProfile() = 0;
  ui::uiGameOpenLoadingBorder();
}
DETIP_NATIVE(sub_82260890, sceneMainScreenSaverTimedOut);

// sceneCutsceneSetBlendState(state) (name proposed): in the kiosk demo, the blend moved to the state: from the idle
// state its start and end are taken from its clock, from the running state of a played demo its end; entering the
// running state of a played demo keeps how long the blend has left.
void sceneCutsceneSetBlendState(int32_t state) {
  if (app::appMainGetDemoMode() == 0) {
    return;
  }
  const app::demoLaunchData_s* demo = app::appMainGetDemoLaunchData();
  sceneScreenSaver_s* screenSaver = sceneMainGetScreenSaver();
  const int32_t current = screenSaver->state;
  const float now = screenSaver->clock;
  float end;
  if (current == kSceneScreenSaverIdle) {
    end = now + screenSaver->wait;
    screenSaver->start = now;
    screenSaver->end = end;
  } else if (current == kSceneScreenSaverRunning && IsDemoPlayed(demo)) {
    end = now + screenSaver->length;
    screenSaver->end = end;
  } else {
    end = screenSaver->end;
  }
  screenSaver->state = state;
  if (state != kSceneScreenSaverRunning || !IsDemoPlayed(demo)) {
    return;
  }
  screenSaver->length = end - now;
}
DETIP_NATIVE(sub_822609A0, sceneCutsceneSetBlendState);

// sceneCreate(sceneName, id, startMode, unused) (sceneMainConstruct in the beta, 0x82260A40, never decompiled by stage
// 1): a new cleared scene named sceneName that starts in startMode, each of its workspaces given the scene and set up
// as the original does it, in its order (the fixed pad pushed on the pad manager, the effect lists, the light, the
// page lists, the hit workspaces' ignore lists, the emitter groups, the weather, the placed sounds under their lock, the
// streams, the render manager's targets, the post process settings), the spare lists gaining a user, then the game's
// workspace made by its construct callback and the debug hook told. The original passes id to the construct callback
// too; the pinata game's ignores it.
app::appScene_s* sceneCreate(const char* sceneName, [[maybe_unused]] int32_t id, int32_t startMode, [[maybe_unused]] uint32_t unused) {
  app::appScene_s* const scene = static_cast<app::appScene_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(app::appScene_s))));
  libcmt::strncpy_s(scene->sceneName, kSceneNameSize, sceneName, kSceneNameSize - 1);

  // The fixed pad, pushed on the pad manager under the scene's name.
  char padName[kScenePadNameSize];
  padName[0] = 0;
  libcmt::sprintf_s(padName, static_cast<uint32_t>(sizeof(padName)), kScenePadFormat, sceneName);
  pad::padInfoInit(&scene->fixedPad, 1, 0);
  pad::padManagerPush(scene->fixedPad, padName);

  // The modes.
  scene->lastTickMode = 0;
  scene->mode = 0;
  for (int32_t& wanted : scene->wantedMode) {
    wanted = 0;
  }
  scene->nextSceneMode = startMode;
  scene->numModeChanges = 0;
  scene->toggleIndex = 0;
  scene->poseIndex = 0;

  // The effect lists, the extent, the kill workspace and the light.
  scene->effect.scene = scene;
  scene->effect.lists = static_cast<fx::effectNode_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(fx::effectNode_s) * kSceneEffectLists)));
  scene->extent.scene = scene;
  std::memset(scene->extent.walls, 0, sizeof(scene->extent.walls));
  scene->kill.scene = scene;
  sceneLightInit(&scene->light);

  // The look at points and the depth of field.
  scene->lookat.scene = scene;
  for (float& param : scene->dof.params) {
    param = 0.0f;
  }
  ConstructPageList(&scene->lookat.lookAtList, static_cast<uint32_t>(sizeof(sceneLookAt_s)), kLookAtFirstBlocks);

  // The background load, the controllers, the markers and the multiplayer pads.
  scene->loadbackground.scene = scene;
  scene->loadscenecontrol = nullptr;
  scene->marker.scene = scene;
  scene->multiplayer.unknown_00 = 1;
  scene->multiplayer.numPads = 0;
  scene->multiplayer.pushed = 0;
  pad::padInfoInit(&scene->multiplayer.pads, 1, 0);
  scene->multiplayer.name[0] = 0;

  // The deflections and the three hit workspaces, each numbered with an ignore list of its own.
  scene->objdeflect.scene = scene;
  scene->objhit.scene = scene;
  for (int32_t i = 0; i < kSceneObjHitWorkspaces; ++i) {
    sceneObjHitWorkspace_s& hits = scene->objhit.workspaces[i];
    hits.scene = scene;
    hits.index = i;
    hits.ignoreList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), kObjHitIgnoreBlocks);
  }

  // The partition, the path objects, the regions and the sky dome.
  scene->partition._common.scene = scene;
  for (int32_t& locked : scene->partition._common.isLocked) {
    locked = 0;
  }
  scene->pathobject.scene = scene;
  ConstructPageList(&scene->pathobject.pathObjectList, static_cast<uint32_t>(sizeof(scenePathObject_s)), 0);
  scene->pathobject.pathObjectList.memoryContainer.allocSize = static_cast<uint32_t>(sizeof(scenePathObject_s)) * kPathObjectAllocBlocks;
  scene->region.scene = scene;
  ds::dsList2ConstructX(&scene->region.regionList, kRegionListBlockSize, kRegionListAllocBlocks, 0);
  scene->skydome.scene = scene;

  // The timer.
  sceneTimerWorkspace_s& timer = scene->timer;
  timer.scene = scene;
  timer.scale = 1.0f;
  timer.elapsedSecs = 0.0f;
  timer.gameStats.timer = 0.0f;
  timer.gameStats.tickedOn = 0;
  timer.elapsedTicks = 0;
  timer.pauseTimer = 0.0f;
  timer.timeStep.count = 0;
  timer.timeStep.remainder = 0.0f;

  // The emitter groups, each with its slots and their sort entries.
  fx::fxNextGenSceneWorkspace_s& emitters = scene->fxNextGen;
  emitters.scene = scene;
  for (uint32_t i = 0; i < fx::kEmitterLists; ++i) {
    const int32_t count = kEmitterSlotCounts[i];
    fx::fxNextGenEmitterGroup_s* const group = static_cast<fx::fxNextGenEmitterGroup_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(fx::fxNextGenEmitterGroup_s))));
    group->slots = static_cast<Ptr<fx::fxNextGenEmitter_s>*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(Ptr<fx::fxNextGenEmitter_s>)) * static_cast<uint32_t>(count)));
    group->sorted = static_cast<fx::fxNextGenSortEntry_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(fx::fxNextGenSortEntry_s)) * static_cast<uint32_t>(count)));
    group->count = count;
    emitters.lists[i] = group;
  }
  emitters.lastHandle = kNoEntry;

  // The cutscenes and the weather.
  scene->cutscene.scene = scene;
  scene->cutscene.activeScene = kNoEntry;
  weather::weatherConstructor(&scene->weather, scene);

  // The skeletons and the one shot sounds.
  ConstructPageList(&scene->skeletonPool, static_cast<uint32_t>(sizeof(skeleton::skeletonInst_s)), kSkeletonFirstBlocks);
  scene->sfxOneShot.lock.lockedThread = kNoEntry;
  scene->sfxOneShot.sceneSfxOneShotListSentinel.prevPtr = nullptr;
  scene->sfxOneShot.sceneSfxOneShotListSentinel.nextPtr = nullptr;

  // The placed sounds: the scene's aid when its label names one, no sound playing at any source, and the two lists'
  // limits set under the lock.
  sceneSfxWorkspace_s& sfx = scene->sfx;
  if (std::memcmp(scene->sceneName, kAidLabel, sizeof(kAidLabel)) == 0) {
    asset::statsCommonGetStatsAidFromTag(scene->sceneName, sfx.sceneAid);
  } else {
    std::memset(sfx.sceneAid, 0, sizeof(sfx.sceneAid));
  }
  sfx.lock.lockedThread = kNoEntry;
  sfx.lock.lockCount = 0;
  for (sceneSfxSoundSource_s& source : sfx.soundSourceList) {
    source.sfxRef = 0;
  }
  thread::threadSpinLockNestedLock(sceneSfxGetLock(&sfx));
  sfx.lists[0].sfxLimit = kSfxStaticLimit;
  sfx.lists[1].sfxLimit = kSfxDynamicLimit;
  thread::threadSpinLockNestedUnlock(sceneSfxGetLock(&sfx));

  // The streams and the handles.
  sceneStreamReset(&scene->stream);
  ConstructPageList(&scene->handleWorkspace.handleMemory, static_cast<uint32_t>(sizeof(ds::dsHandleUnit_s)), kHandleFirstBlocks);
  scene->unknown_42B4 = 1;

  // The render manager: no render targets, no done callback, its lists empty.
  for (sceneRenderManagerTargetRow_s& row : scene->renderManager.targetRows) {
    for (render::TextureId& target : row.targets) {
      target = render::TextureId{};
    }
  }
  scene->doneCallback = nullptr;
  rendermanager::rendermanagerClearLists(&scene->renderManager);
  scene->unknown_42D4 = nullptr;

  // The post process settings: off, with their default values.
  draw::postParamsCopy_s* const post = reinterpret_cast<draw::postParamsCopy_s*>(scene->postParams);
  post->a[1] = 1.0f;
  post->a[4] = 1.0f;
  post->d[0] = 1.0f;
  post->mode = kPostModeOff;
  post->b = kPostOn;
  post->c = kPostC;
  post->a[0] = kPostA0;
  post->e = kPostOn;
  post->a[2] = kPostA2;
  post->a[3] = kPostA3;
  post->d[1] = kPostD1;
  for (float& value : post->f) {
    value = kPostF;
  }

  // The spare lists gain a user (emptied first when this is the first). The original also resets the renderer's
  // adapted luminance (1) and its readback index (0) here; render keeps its own adaptation.
  ds::dsList2SpareLists_s& spare = ds::dsList2SpareLists();
  if (spare.enabled == 0) {
    for (ds::dsList2SpareList_s* slots : {spare.fourByte, spare.twoByte}) {
      for (int i = 0; i < 16; ++i) {
        slots[i] = ds::dsList2SpareList_s{};
      }
    }
  }
  {
    std::lock_guard<std::mutex> guard(spare.lock);
    ++spare.enabled;
  }

  // The game's own workspace, then the debug hook.
  const sceneMainGameCallbacks_s* const callbacks = sceneMainGetGameCallbacks();
  if (callbacks->construct) {
    scene->game = callbacks->construct(scene);
  }
  debug::debugHookCall(kSceneDebugHookMade, scene);
  return scene;
}
DETIP_NATIVE(sub_82260A40, sceneCreate);

// sceneMainWorkspace_Serialise(stream, scene): the scene's name, its modes and load state, each of its modules'
// workspaces, and the game's own workspace behind its pointer (cleared when a read fails it). Always 1.
int32_t sceneMainWorkspace_Serialise(serialiseStream_s* stream, app::appScene_s* scene) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(app::appScene_s)));
  SerialiseSceneName(stream, scene);
  RWIntLeaveSuccess(stream, &scene->mode, "mode");
  RWIntLeaveSuccess(stream, &scene->lastTickMode, "lastTickMode");
  RWBool(stream, &scene->loading, "loading");
  RWBool(stream, &scene->loadingTransitionTicked, "loadingTransitionTicked");
  RWBool(stream, &scene->sceneDataLoaded, "sceneDataLoaded");
  RWInt(stream, &scene->ticksBeforeFadeUp, "ticksBeforeFadeUp");
  RWInt(stream, &scene->toggleIndex, "toggleIndex");
  RWInt(stream, &scene->poseIndex, "poseIndex");
  RWStructure(stream, &scene->action, "action", kNodeAction, 1, sceneActionWorkspace_Serialise);
  RWStructure(stream, &scene->aStar, "aStar", kNodeAStar, 1, sceneAStarWorkspace_Serialise);
  RWStructure(stream, &scene->control, "control", kNodeControl, 1, SerialiseSizeOnly<sceneControlWorkspace_s>);
  RWStructure(stream, &scene->effect, "effect", kNodeEffect, 1, SerialiseSizeOnly<sceneEffectsWorkspace_s>);
  RWStructure(stream, &scene->flags, "flags", kNodeFlags, 1, sceneFlagsWorkspace_Serialise);
  RWStructure(stream, &scene->lookat, "lookat", kNodeLookAt, 1, SerialiseSizeOnly<sceneLookAtWorkspace_s>);
  RWStructure(stream, &scene->obj, "obj", kNodeObj, 1, sceneObjWorkspace_Serialise);
  RWStructure(stream, &scene->objdeflect, "objdeflect", kNodeObjDeflect, 1, sceneObjDeflectWorkspace_Serialise);
  RWStructure(stream, &scene->pathobject, "pathobject", kNodePathObject, 1, SerialiseSizeOnly<scenePathObjectWorkspace_s>);
  RWStructure(stream, &scene->region, "region", kNodeRegion, 1, sceneRegionWorkspace_Serialise);
  RWStructure(stream, &scene->skydome, "skydome", kNodeSkyDome, 1, sceneSkyDomeWorkspace_Serialise);
  RWStructure(stream, &scene->timer, "timer", kNodeTimer, 1, sceneTimerWorkspace_Serialise);
  RWStructure(stream, &scene->weather, "weather", kNodeWeather, 1, weather::weatherObject_Serialise);
  RWStructure(stream, &scene->handleWorkspace, "handleWorkspace", kNodeHandleWorkspace, 1, SerialiseSizeOnly<ds::dsHandleWorkspace_s>);

  // The game's workspace: a failed begin only forgets it on a read, and its end is not checked.
  if (serialiseStreamRW_BeginStructureX(stream, scene->game.get(), "game", kNodeGame, 1) != 0) {
    sceneMainPinataWorkspace_Serialise(stream, scene->game);
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (stream->streamType == kStreamRead) {
    scene->game = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_82260F80, sceneMainWorkspace_Serialise);

}  // namespace detip::native::scene
