// cutscene_inst, native: one playing cutscene (stage 1 game/cutscene/cutscene_inst.cpp): allocating and freeing it,
// ticking its time, camera, events and avatars, pausing it, and finding and removing its objects. (The scene's cursor
// workspace stage 1 keeps here is in cutscene_cursormain.cpp.)

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/app/app.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_cursormain.h"
#include "game/cutscene/cutscene_pending.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/debug/debug.h"
#include "game/garden/garden_access.h"
#include "game/garden/garden_main_ida.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/obj/obj.h"
#include "game/pad/pad.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"
#include "lib/anim/anim.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "math/math_quat.h"
#include "ml/ml_quat.h"
#include "ml/ml_quat_b2.h"
#include "ml/ml_rotate.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::cutscene {

namespace {

constexpr float kNoTween = -1.0f;                                 // 0x820F5ABC
constexpr float kWideAspect = std::bit_cast<float>(0x3FF33333u);  // 1.9, 0x82161794
constexpr float kMediumAspect = 1.5f;                             // 0x820F5AA8
constexpr float kModelScaleLimit = 1000.0f;                       // 0x82161168

constexpr uint32_t kLoopSfxChannels = 3;
constexpr uint32_t kMixerStreamCount = 4;
constexpr uint32_t kInterpLinear = 1;              // ANIM_INTERPMETHOD_LINEAR
constexpr uint32_t kMsgAvatarCutsceneBegin = 14;   // objMsg_Avatar_CutScene_Begin_s, the message id alone
constexpr uint32_t kMoveDataTranslation = 0x70;    // the move data's mask bits for a translation
constexpr uint32_t kCutsceneFlagsMultiplayer = 0x80;
constexpr int32_t kSessionModePlaying = 2;

// The debug hook asked before a paused cutscene resumes (debugHook +0xB0, slot 44): nonzero holds the pause.
constexpr uint32_t kDebugHookHoldPause = 44;
using debugHookQuery = int32_t (*)(void* data);

// The camera event list's name: "aid_cutsceneevents<name>_camera" (0x8211640C), from the cutscene's name past its
// first '_' at or after the fourth character.
constexpr const char* kCutsceneEventsFormat = "aid_cutsceneevents%s_camera";
constexpr uint32_t kNameSize = 128;

// The film size of each camVirt_Aspect_e (g_camVirtAspectLenses +4, 12 bytes apart; as cam_main.cpp's table).
constexpr float kAspectFilm[3] = {std::bit_cast<float>(0x4178B780u), std::bit_cast<float>(0x41C00625u), std::bit_cast<float>(0x41C00625u)};

// The stream parameters an object's cutscene animation starts with (inlined animMixerStreamParamsInit, then a clamped
// play).
constexpr float kStreamDefaultInfluence = -10.0f;                     // 0x82BF7BFC
constexpr float kStreamFadeTime = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC
constexpr float kStreamTweenTime = 0.5f;                              // 0x820CC70C
constexpr uint32_t kStreamBlendMode = 32;
constexpr uint32_t kStreamTerminateMode = 64;
constexpr uint32_t kStreamPlayModeClamp = 1;

// The class type of each pinata tag class (0x820D36F0, as cursor_support.h keeps it): 1 for an actor with a body. 45
// entries, then the word after the table the original reads for class 45; 46 is no class.
constexpr int32_t kTagClassTypes[] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12041406,
};
constexpr uint32_t kNoTagClass = 46;
constexpr int32_t kTagClassTypeActor = 1;

// The cutscene object names that make the scene's background the object.
constexpr const char* kBackgroundName = "background";  // 0x821163F8
constexpr const char* kPropsName = "props";            // 0x82116404

// The draw passes an object of the cutscene draws itself in (the draw parameters' second word).
struct cutsceneDrawParams_s {
  uint32_t unknown_00;
  uint32_t pass;
  uint32_t unknown_08;
  Ptr<gpu::D3DDevice> device;
  uint32_t unknown_10;
  uint32_t unknown_14;
};

const ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin (0x820EB760)

// The bookkeeping the cutscenes keep for the app (0x83D28CE4, 0x83D28CE8).
uint32_t g_allocatedCutscenes = 0;
uint32_t g_cutsceneFlags = 0;

// The override avatar's model aid as text (g_avatarModelAidNameBuffer, 0x83EA06C0).
char g_modelAidName[kNameSize];

const db::dbCutsceneAnimation_s* CutsceneObject(const db::dbCutscene_s* cutscene, int32_t index) {
  return &cutscene->animations[static_cast<int8_t>(index)];
}

const anim::animBase* CutsceneObjectAnim(const db::dbCutscene_s* cutscene, int32_t index) {
  return static_cast<const anim::animBase*>(CutsceneObject(cutscene, index)->asset.get());
}

// The cutscene's background follows its scale and the cycle (meTickBackground, inlined).
void TickBackground(cutsceneStackNode_s* cutInst, float cycle) {
  avatar::avatarInst_s* const background = cutInst->backgroundObject;
  if (background == nullptr) {
    return;
  }
  avatar::avatarScaleSetVec(background, &cutInst->scale);
  anim::animMixer_s* const mixer = background->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycle(mixer, 0, cycle);
  }
  avatar::avatarMtxBuild(background);
}

// The active pad's rumble controller (the ui's signed in user).
pad::meController_s* PadRumbleController() {
  return &pad::padHardwareRumbleGetWorkspace()->controllers[ui::uiSystemInstGetUserIndex()];
}

// The animation controller of the avatar's mixer's first stream, null without a mixer or a stream.
anim::animCtrl_s* FirstStreamControl(const avatar::avatarInst_s* avatar) {
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    return nullptr;
  }
  return mixer->streamUnits[0].anCtrl;
}

// The stream parameters an object's cutscene animation starts with.
void InitStreamParams(anim::animMixerStreamParams_s* params) {
  std::memset(params->eventTableAid, 0, sizeof(params->eventTableAid));
  params->duration = 0.0f;
  params->influence = kStreamDefaultInfluence;
  params->blendMode = kStreamBlendMode;
  params->fadeTime = kStreamFadeTime;
  params->startCycle = 0.0f;
  params->playMode = kStreamPlayModeClamp;
  params->terminateMode = kStreamTerminateMode;
  params->tweenTime = kStreamTweenTime;
  params->anim = nullptr;
  params->events = nullptr;
  params->dataPtr = nullptr;
}

// A dsLinkedListNode_s unlinked: its neighbours joined and its links cleared.
void UnlinkNode(ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* const previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* const next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->nextPtr = nullptr;
  node->prevPtr = nullptr;
}

// Whether an avatar is an actor with a body (pinataobjGetTagClassType inlined).
bool IsActor(const avatar::avatarInst_s* avatar) {
  const uint32_t tagClass = avatar->_pinata.tagClass;
  return tagClass != kNoTagClass && kTagClassTypes[tagClass] == kTagClassTypeActor;
}

// The actor's body wants to stay where it was put.
void PlaceBody(avatar::avatarInst_s* avatar, const ml::mlVec& placed) {
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  body->position.wanted = placed;
}

// strncpy_s(dst, 128, src, 127): at most 127 characters of src, then a terminator.
void CopyName(char (&dst)[kNameSize], const char* src) {
  uint32_t i = 0;
  for (; i < kNameSize - 1 && src[i] != '\0'; ++i) {
    dst[i] = src[i];
  }
  dst[i] = '\0';
}

// The avatar's class functions.
const avatar::avatarFunc_s* AvatarFuncs(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get());
}

}  // namespace

uint32_t* cutsceneGetAllocatedCount() {
  return &g_allocatedCutscenes;
}

uint32_t* cutsceneGetFlags() {
  return &g_cutsceneFlags;
}

// meAllocInst(ws, numObjects, cutscene, duration, scale, flags): a new cutscene instance at the origin with room for
// numObjects objects, no tween and its last camera active.
//
// Allocated cleared, natively only: the original (glMemAlloc at 0x821F6860) never sets useLastTime (+0xB8), the event
// node's stream words (+0x60, +0x64) or +0xBC, and the remote camera cutscenes set useLastTime to 1. A block a remote
// camera cutscene freed could come back to the next cutscene with it still 1, so that cutscene's camera followed the
// previous frame's time and cut a frame late, depending on which block the heap handed out: the romance cutscene's
// camera cut moved a frame under another heap layout, an emitter's off screen answer with it, and a particle drew one
// more random number (docs/native_replay.md). Cleared, a new cutscene starts as the game expects, following its time.
cutsceneStackNode_s* meAllocInst(cutsceneMainWorkspace_s* ws, int32_t numObjects, db::dbCutscene_s* cutscene, float duration, float scale, uint32_t flags) {
  auto* inst = static_cast<cutsceneStackNode_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(cutsceneStackNode_s))));
  if (numObjects > 0) {
    inst->objects = static_cast<cutsceneObj_s*>(gl::glMemAlloc(static_cast<uint32_t>(numObjects) * static_cast<uint32_t>(sizeof(cutsceneObj_s))));
  } else {
    inst->objects = nullptr;
  }
  inst->wp = {};
  inst->pyr = {};
  inst->scale = {scale, scale, scale};
  inst->ws = ws;
  inst->cameraEventList = nullptr;
  inst->localTimer = 0.0f;
  inst->cutscene = cutscene;
  inst->localTimerPrevious = 0.0f;
  inst->activeCamera = static_cast<int32_t>(cutscene->numCameras) - 1;
  inst->duration = duration;
  inst->numObjects = numObjects;
  inst->tweenTime = kNoTween;
  inst->backgroundObject = nullptr;
  inst->tweenDuration = kNoTween;
  inst->eventCallback = nullptr;
  inst->eventCallbackData = nullptr;
  inst->texOverride = nullptr;
  inst->paused = 0;
  inst->pauseHold = 0;
  inst->pauseCallback = nullptr;
  inst->pauseCallbackData = nullptr;
  inst->flags = flags;
  inst->tweenFromPos = {};
  ml::mlQuatIdentity(&inst->tweenFromQuat);
  inst->eventsNode.loopSfx[0] = 0;
  inst->eventsNode.loopSfx[1] = 0;
  inst->eventsNode.loopSfx[2] = 0;
  return inst;
}
DETIP_NATIVE(sub_821F6860, meAllocInst);

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera): the cutscene of aid started: its instance and
// objects, its camera events (aid_cutsceneevents<name>_camera), the camera placed when it has cameras and virt is
// given. A cutscene of the game's own (no avatar) also counts, disables pausing and the pad's rumble; in a multiplayer
// game each cursor of the garden scene opens its tool again. The beta's cutsceneInstAlloc.
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera) {
  auto* const cutscene = static_cast<db::dbCutscene_s*>(asset::assetManOpen_821D1CD0(aid));
  if (avatar == nullptr) {
    ++g_allocatedCutscenes;
  }
  cutsceneStackNode_s* inst = meAllocInst(ws, cutscene->numAnimations, cutscene, cutscene->duration, scale, flags);
  inst->isFakeCutscene = avatar != nullptr ? 1u : 0u;
  if (inst->cutsceneAid != aid) {
    std::memcpy(inst->cutsceneAid, aid, sizeof(inst->cutsceneAid));
  }
  g_cutsceneFlags = flags;
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
  if (session != nullptr && (live::liveSessionInstGetMode(session) == kSessionModePlaying || live::liveSessionInstGetIsMultiplayerGame(session) != 0)) {
    g_cutsceneFlags = flags | kCutsceneFlagsMultiplayer;
  }
  meSetupObjectsForCutscene(inst, cutscene, static_cast<int32_t>(flags & 2), scale, flags & 4, avatar, useCamera);

  // The camera events are named after the cutscene, from its name's first '_' at or past the fourth character.
  char name[kNameSize];
  asset::assetDbFindByHash(name, aid);
  uint32_t start = 4;
  while (name[start] != '_') {
    ++start;
  }
  char eventsName[kNameSize];
  asset::assetIdPrintf(eventsName, kCutsceneEventsFormat, name + start);
  uint8_t eventsAid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(eventsName, eventsAid);
  meOpenNamedEventForCutscene(inst, eventsAid, flags & 1);
  if (cutscene->numCameras != 0 && virt != nullptr && useCamera != 0) {
    cutsceneInstAdjustVirtualCam(inst, virt);
  }
  if (inst->cutsceneAid != aid) {
    std::memcpy(inst->cutsceneAid, aid, sizeof(inst->cutsceneAid));
  }

  if (inst->isFakeCutscene == 0) {
    pad::padHardwareRumbleReset();
    if (pad::padHardwareRumbleGetCutsceneExempt() == 0) {
      pad::meController_s* const controller = PadRumbleController();
      ++controller->active;
    }
    int32_t* const pauseDisable = app::appMainGetPauseDisable();
    ++*pauseDisable;
    app::appMainNoControllerInst_s* const noController = app::appMainNoControllerGetInst();
    ++noController->haltDisabled;
  }
  if (live::liveSessionInstIsMultiplayerGame(0) == 0) {
    return inst;
  }
  const app::appSceneUnit_s* garden = nullptr;
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == 1) {
      garden = &unit;
      break;
    }
  }
  if (garden == nullptr || garden->scene == nullptr) {
    return inst;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
    cursor::cursorInst_s* const cursor = i == 0 ? cursors->main.get() : cursors->couch.get();
    if (cursor == nullptr) {
      continue;
    }
    const cursor::cursorTool_s* const tool = cursor->tool;
    if (tool == nullptr || tool->type != 1) {
      continue;
    }
    cursor::cursorInstOpenToolEx(cursor, 0, 1, 1, nullptr, 0);
  }
  return inst;
}
DETIP_NATIVE(sub_821F6988, cutsceneInstCreate);

// cutsceneInstFree(cutInst, cutsceneWS): the cutscene's event lists flushed, its objects removed, its background's
// mixer, texture override, assets, looping sounds and memory freed; a cutscene of the game's own gives back the pause,
// rumble and controller counts it took.
//
// Retail quirk: the original gives the label texture override's model its own texture back after the objects were
// deleted, a write into the freed model of the cutscene's first created avatar; natively the override is let go just
// before the objects are removed, which leaves the same state without touching freed memory.
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* cutsceneWS) {
  cutsceneEvent_Common_Structure_s* const eventList = cutInst->cameraEventList;
  const uint32_t isFake = cutInst->isFakeCutscene;
  if (eventList != nullptr) {
    cutsceneEventsFlush(cutInst, &cutInst->eventsNode, eventList, nullptr, cutInst->localTimer, cutInst->localTimerPrevious);
  }
  for (int32_t i = 0; i < cutInst->numObjects; ++i) {
    const cutsceneObj_s& obj = cutInst->objects[i];
    if (obj.eventUnit != nullptr) {
      cutsceneEventsFlush(cutInst, &cutInst->eventsNode, obj.eventUnit, obj.avInst, cutInst->localTimer, cutInst->localTimerPrevious);
    }
  }
  gl::glModelTexOverride_s* const texOverride = cutInst->texOverride;
  if (texOverride != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
    gl::glMemFree(texOverride);
    cutInst->texOverride = nullptr;
  }
  for (uint32_t i = 0; i < static_cast<uint32_t>(cutInst->numObjects); ++i) {
    cutsceneInstRemoveObject(cutInst, static_cast<int32_t>(i & 0xFF));
  }
  avatar::avatarInst_s* const background = cutInst->backgroundObject;
  if (background != nullptr) {
    anim::animMixer_s* const mixer = background->_anim.mixer;
    if (mixer != nullptr) {
      anim::animMixerFree(mixer);
      background->_anim.mixer = nullptr;
    }
  }
  cutInst->numObjects = 0;
  cutInst->localTimerPrevious = 0.0f;
  cutInst->localTimer = 0.0f;
  g_cutsceneFlags = 0;
  if (cutInst->cutscene != nullptr) {
    asset::assetManCloseData(cutInst->cutscene);
    cutInst->cutscene = nullptr;
  }
  if (cutInst->cameraEventList != nullptr) {
    asset::assetManCloseData(cutInst->cameraEventList);
  }
  cutInst->cameraEventList = nullptr;
  for (uint32_t i = 0; i < kLoopSfxChannels; ++i) {
    if (audio::audioCueGetPlayingStatus(cutInst->eventsNode.loopSfx[i]) != 0) {
      audio::audioCueStop(cutInst->eventsNode.loopSfx[i], 0);
    }
  }
  if (cutInst->objects != nullptr) {
    gl::glMemFree(cutInst->objects);
    cutInst->objects = nullptr;
  }
  gl::glMemFree(cutInst);
  if (isFake != 0) {
    return;
  }
  --g_allocatedCutscenes;
  if (pad::padHardwareRumbleGetCutsceneExempt() == 0) {
    pad::meController_s* const controller = PadRumbleController();
    --controller->active;
    if (controller->active == 0) {
      controller->powerBass = 0.0f;
      controller->powerTreble = 0.0f;
    }
  }
  int32_t* const pauseDisable = app::appMainGetPauseDisable();
  --*pauseDisable;
  app::appMainNoControllerInst_s* const noController = app::appMainNoControllerGetInst();
  --noController->haltDisabled;
}
DETIP_NATIVE(sub_821F6CC8, cutsceneInstFree);

// cutsceneInstAdjustVirtualCam(cutInst, virt): virt placed on the cutscene's active camera at the cutscene's time
// (blended from where it was while the tween runs), with the camera's lens, and its aspect from the camera's aspect
// ratio: kept as the lens's ratio to virt's own aspect when the cutscene keeps the aspect (flags bit 3), else set.
// The dual shadow buffer is told the camera's position.
void cutsceneInstAdjustVirtualCam(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt) {
  float lensA = 0.0f;
  float lensB = 0.0f;
  ml::mlVec pos;
  ml::mlQuat quat;
  const float time = cutInst->useLastTime != 0 ? cutInst->localTimerPrevious : cutInst->localTimer;
  meGetCameraPosRotAtTime(cutInst, &pos, &quat, time);
  float x;
  float y;
  float z;
  const float tweenTime = cutInst->tweenTime;
  if (tweenTime > 0.0f) {
    const float t = ml::mlMap(tweenTime, cutInst->tweenDuration, 0.0f, 0.0f, 1.0f);
    x = cutInst->tweenFromPos.x + (pos.x - cutInst->tweenFromPos.x) * t;
    y = cutInst->tweenFromPos.y + (pos.y - cutInst->tweenFromPos.y) * t;
    z = cutInst->tweenFromPos.z + (pos.z - cutInst->tweenFromPos.z) * t;
    math::mathQuatSlerp(&cutInst->tweenFromQuat, &quat, &quat, t);
  } else {
    z = pos.z;
    y = pos.y;
    x = pos.x;
  }
  virt->pos = {x, y, z};
  cam::camVirtSetQuat(virt, &quat);
  const db::dbCutscene_s* const cutscene = cutInst->cutscene;
  float t = db::dbFloatStreamGetLinearlyInterpolatedPositionAtTime(&cutscene->cameras[cutInst->activeCamera].camera.lens, time, &lensB, &lensA);
  float lens = (1.0f - t) * lensB + lensA * t;
  uint32_t aspect = 0;
  const db::dbFloatStream_s* const aspectStream = &cutscene->cameras[cutInst->activeCamera].camera.aspect;
  if (aspectStream->numKeys != 0) {
    t = db::dbFloatStreamGetLinearlyInterpolatedPositionAtTime(aspectStream, time, &lensA, &lensB);
    const float ratio = (1.0f - t) * lensA + lensB * t;
    if (ratio > kWideAspect) {
      aspect = 2;
    } else if (ratio > kMediumAspect) {
      aspect = 1;
    }
  }
  if ((cutInst->flags & 0x8) == 0) {
    virt->aspectType = aspect;
  } else {
    lens = (kAspectFilm[virt->aspectType] * lens) / kAspectFilm[aspect];
  }
  virt->focalLength = lens;
  light::lightShadowShadowBufferDual_s* const shadow = light::lightShadowGetShadowBufferDual();
  shadow->outerAheadOfCamera = 1;
  shadow->focusPoint.x = x;
  shadow->focusPoint.y = y;
  shadow->focusPoint.z = z;
}
DETIP_NATIVE(sub_821F6F10, cutsceneInstAdjustVirtualCam);

// cutsceneInstTick(cutInst, virt, delta): the cutscene's time moved on by delta (clamped to its length) unless paused,
// a paused cutscene resumed unless the debug hook holds it, the tween counted down, the camera placed, its camera
// events run, its avatars and background ticked. Nonzero once the cutscene is at its end.
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta) {
  if (cutInst->paused != 0 && cutInst->pauseHold != 0) {
    // The hook answers whether it holds the pause; the native hook table types it as a plain hook.
    const debug::debugHookFunc hook = debug::debugHookGetHooks()[kDebugHookHoldPause];
    if (hook == nullptr || reinterpret_cast<debugHookQuery>(reinterpret_cast<void (*)()>(hook))(nullptr) == 0) {
      cutsceneInstPause(cutInst, 0);
    }
  }
  if (cutInst->paused == 0) {
    const float previous = cutInst->localTimer;
    const float duration = cutInst->duration;
    cutInst->updateTime = delta;
    cutInst->localTimerPrevious = previous;
    const float timer = previous + delta;
    cutInst->localTimer = timer;
    if (timer > duration) {
      cutInst->localTimer = duration;
    }
    cutInst->localTimer = std::max(cutInst->localTimer, 0.0f);
  }
  float tween;
  const float tweenTime = cutInst->tweenTime;
  if (tweenTime > 0.0f) {
    const float left = tweenTime - delta;
    cutInst->tweenTime = left;
    tween = ml::mlMap(left, cutInst->tweenDuration, 0.0f, 0.0f, 1.0f);
  } else {
    tween = kNoTween;
  }
  if (cutInst->cutscene->numCameras != 0 && virt != nullptr) {
    cutsceneInstAdjustVirtualCam(cutInst, virt);
  }
  cutsceneEvent_Common_Structure_s* const eventList = cutInst->cameraEventList;
  if (eventList != nullptr && cutInst->paused == 0 && !(delta == 0.0f)) {
    meEventsExec(cutInst, &cutInst->eventsNode, eventList, nullptr, cutInst->localTimer, cutInst->localTimerPrevious, 0, 0);
  }
  meTickAvatars(cutInst, tween, cutInst->localTimer / cutInst->duration, 1);
  TickBackground(cutInst, cutInst->localTimer / cutInst->duration);
  return !(cutInst->localTimer < cutInst->duration) ? 1 : 0;
}
DETIP_NATIVE(sub_821F7130, cutsceneInstTick);

// cutsceneInstDraw(cutInst, cam): every object that is drawn and not part of the scene draws itself twice, with the
// draw parameters of the two passes.
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam) {
  cutsceneDrawParams_s first = {};
  cutsceneDrawParams_s second = {};
  gpu::D3DDevice* const device = render::renderGetDevice();
  second.unknown_00 = 0;
  second.pass = 2;
  second.unknown_08 = 0;
  second.unknown_10 = 0;
  second.unknown_14 = 0;
  first.unknown_00 = 0;
  second.device = device;
  first.pass = 1;
  first.unknown_08 = 0;
  first.device = device;
  first.unknown_10 = 0;
  first.unknown_14 = 0;
  for (int32_t i = 0; i < cutInst->numObjects; ++i) {
    const cutsceneObj_s& obj = cutInst->objects[i];
    if (obj.isInScene != 0 || obj.draw == 0) {
      continue;
    }
    avatar::avatarInst_s* const avatar = obj.avInst;
    if (avatar == nullptr) {
      continue;
    }
    AvatarFuncs(avatar)->draw(avatar, reinterpret_cast<const scene::sceneObjDrawParams_s*>(&first));
    AvatarFuncs(avatar)->draw(avatar, reinterpret_cast<const scene::sceneObjDrawParams_s*>(&second));
  }
}
DETIP_NATIVE(sub_821F7330, cutsceneInstDraw);

// meInitObjectFromData(cutInst, cutscene, avatar, index, scale, privateAvatars, keepPos, attachTo, jointOffset): the
// object's animation started on the avatar (clamped, linear) and the avatar placed at its start. A cutscene played on
// an avatar (attachTo) is placed in the avatar's space: a created object at the animation's start offset turned and
// scaled by the cutscene, the avatar itself (an override) where it stands less the joint offset. The object's initial
// position is kept unless keepPos, and the avatar is told the cutscene began.
void meInitObjectFromData(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, avatar::avatarInst_s* avatar, int32_t index, float scale, uint32_t privateAvatars, int32_t keepPos, avatar::avatarInst_s* attachTo, const ml::mlVec* jointOffset) {
  skeleton::skeletonMoveData* moveData = nullptr;
  obj::objMsg_s msg;
  ml::mlVec avatarPos;
  anim::animMixerStreamParams_s params;

  obj::objMsgInit(&msg, kMsgAvatarCutsceneBegin);
  InitStreamParams(&params);
  const anim::animBase* const animData = CutsceneObjectAnim(cutscene, index);
  anim::animMixer_s* const mixer = avatar::avatarAnimAllocMixer(avatar, kMixerStreamCount);
  avatar->_skeleton.build.resetAnimation = 1;
  anim::animMixerStartStream(mixer, 0, &params, nullptr, animData);

  // The original takes the state at address 8 when there is no stream.
  anim::animCtrl_s* const control = FirstStreamControl(avatar);
  anim::animState* const state = control != nullptr ? &control->state.header : nullptr;
  anim::animSetInterpMethod(state, kInterpLinear);
  ml::mlVec offset{};
  anim::animGetMoveDataRelativeBuffer(state, &moveData);
  if ((moveData->mask & kMoveDataTranslation) != 0) {
    anim::animGetMoveDataTranslationBase(state, &offset.x, &offset.y, &offset.z);
  }
  const float scaleZ = avatar->scale.z;
  offset *= scaleZ;

  cutsceneObj_s* obj = &cutInst->objects[index];
  if (attachTo == nullptr) {
    avatar::avatarPosSet(avatar, &offset);
  } else if (obj->avatarOverride == 0) {
    // A created object: its start offset turned by the cutscene's yaw and scaled, then moved to the cutscene.
    avatar::avatarRotGetPYR(avatar, &cutInst->objects[index].initPyr);
    ml::mlVec& initScale = cutInst->objects[index].initScale;
    initScale = avatar->scale;
    ml::mlVecRotateYaw(&offset, &offset, cutInst->pyr.y);
    offset = {cutInst->scale.x * offset.x, cutInst->scale.y * offset.y, cutInst->scale.z * offset.z};
    ml::mlVec& initWp = cutInst->objects[index].initWp;
    initWp = cutInst->wp + offset;
    ml::mlVec& scaled = cutInst->objects[index].initScale;
    scaled = {scaled.x * cutInst->scale.x, scaled.y * cutInst->scale.y, scaled.z * cutInst->scale.z};
    ml::mlRot_s& pyr = cutInst->objects[index].initPyr;
    pyr = {pyr.p + cutInst->pyr.p, pyr.y + cutInst->pyr.y, pyr.r + cutInst->pyr.r};
    avatar::avatarPosSet(avatar, &cutInst->objects[index].initWp);
    avatar::avatarRotSetPYR(avatar, &cutInst->objects[index].initPyr);
    avatar::avatarScaleSetVec(avatar, &cutInst->objects[index].initScale);
    avatar::avatarMtxBuild(avatar);
  } else {
    // The avatar the cutscene plays on: kept where it stands relative to the joint offset, its offset remembered.
    if (jointOffset != nullptr) {
      offset = *jointOffset - cutInst->wp;
    }
    ml::mlVec& initWp = obj->initWp;
    initWp = cutInst->wp + offset;
    ml::mlRot_s& pyr = cutInst->objects[index].initPyr;
    pyr = cutInst->pyr;
    ml::mlVec& initScale = cutInst->objects[index].initScale;
    initScale = cutInst->scale;
    avatar::avatarPosGet(avatar, &avatarPos);
    cutsceneObj_s& current = cutInst->objects[index];
    current.initOffset = current.initWp - avatarPos;
    avatar::avatarPosSet(avatar, &cutInst->objects[index].initWp);
    if (IsActor(avatar)) {
      PlaceBody(avatar, cutInst->objects[index].initWp);
    }
  }

  avatar::avatarPosGet(avatar, &offset);
  if (keepPos == 0) {
    ml::mlVec& pos = cutInst->objects[index].pos;
    pos = offset;
  }
  if (avatar->_anim.mixer != nullptr) {
    anim::animCtrl_s* const first = FirstStreamControl(avatar);
    if (first != nullptr) {
      anim::animUpdateMoveData(&first->state.header);
    }
  }
  avatar::meUpdateAnim(avatar, 0.0f);
  avatar::avatarAnimBuildAnimation(avatar);
  avatar::avatarMtxBuild(avatar);
  avatar::avatarExtentUpdateProximitySphereScale(avatar);
  anim::animMixer_s* const avatarMixer = avatar->_anim.mixer;
  if (avatarMixer != nullptr) {
    anim::animCtrl_s* const first = avatarMixer->streamUnits[0].anCtrl;
    if (first != nullptr) {
      first->paused = static_cast<uint8_t>(first->paused + 1);
    }
    avatarMixer->dirty = 1;
    avatarMixer->blendThresholdIsDirty = 1;
  }
  obj::objInstSendMsg(&avatar->objectInstance, &msg);
}
DETIP_NATIVE(sub_821F7410, meInitObjectFromData);

// meSetupObjectsForCutscene(cutInst, cutscene, disableShadows, scale, privateAvatars, avatar, insertAvatars): every
// object of the cutscene given its avatar. A cutscene played on an avatar takes the avatar's place, rotation and scale
// (and its root joint's offset). An object named "background" (not "props") is the scene's background when its model
// matches; the object whose name is the avatar's model is the avatar itself; every other object is created. Private
// avatars leave the scene's avatar list. The scene's avatars are inserted when asked and told the cutscene began.
void meSetupObjectsForCutscene(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, int32_t disableShadows, float scale, uint32_t privateAvatars, avatar::avatarInst_s* avatar, int32_t insertAvatars) {
  ml::mlVec jointOffset = {0.0f, 0.0f, 0.0f};
  char name[kNameSize];
  if (avatar != nullptr) {
    if (FirstStreamControl(avatar) != nullptr) {
      avatar::avatarAnimJointGetPositionOffset(avatar, 0, &kOrigin, &jointOffset, 0);
    }
    avatar::avatarPosGet(avatar, &cutInst->wp);
    avatar::avatarRotGetPYR(avatar, &cutInst->pyr);
    cutInst->scale = avatar->scale;
  }

  for (int32_t i = 0; i < cutInst->numObjects; ++i) {
    CopyName(name, CutsceneObject(cutscene, i)->name);
    if (std::strstr(name, kBackgroundName) != nullptr && std::strstr(name, kPropsName) == nullptr) {
      app::appScene_s* const activeScene = app::appSceneGetActiveScene();
      avatar::avatarInst_s* const background = support::supportBackgroundGetFirstBackgroundInst(activeScene);
      cutInst->backgroundObject = background;
      if (background != nullptr) {
        const char* const modelAid = avatar::avatarModelGetDbModelAid(background);
        if (asset::assetIdIsEqual(modelAid, name) != 0) {
          // avatarModelScaleSet, inlined: all three axes the object's scale.
          const float objectScale = CutsceneObject(cutscene, i)->modelScale;
          if (objectScale != background->_model.scale.x || objectScale != background->_model.scale.y || objectScale != background->_model.scale.z) {
            background->_model.scale = {objectScale, objectScale, objectScale};
            const uint32_t flags = background->objectInstance._netsync.actualDirtyFlags;
            background->_mtx.isValid = 0;
            background->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyModelScale;
          }
          avatar::avatarScaleSetVec(background, &cutInst->scale);
          cutInst->backgroundIndex = i;
          meInitObjectFromData(cutInst, cutscene, background, i, scale, privateAvatars, 0, avatar, nullptr);
        }
      }
      cutInst->objects[i].avInst = nullptr;
    } else {
      avatar::avatarInst_s* objAvatar = nullptr;
      bool isOverride = false;
      if (avatar != nullptr) {
        model::modelInst_s* const model = avatar->_model.draw;
        const char* avatarAid = "";
        if (model != nullptr) {
          asset::assetDbFindByHash(g_modelAidName, model->modelAid);
          avatarAid = g_modelAidName;
        }
        if (asset::assetIdIsEqual(avatarAid, name) != 0) {
          cutInst->objects[i].avatarOverride = 1;
          objAvatar = avatar;
          isOverride = true;
        }
      }
      if (!isOverride) {
        cutInst->objects[i].avatarOverride = 0;
        objAvatar = meCreateCutsceneObject(cutInst, cutscene, i, disableShadows, scale);
      }
      if (objAvatar != nullptr) {
        if (privateAvatars != 0) {
          UnlinkNode(&objAvatar->avatarListNode);
          cutInst->objects[i].isInScene = 0;
        } else {
          cutInst->objects[i].isInScene = 1;
        }
        cutsceneObj_s& obj = cutInst->objects[i];
        obj.draw = obj.avatarOverride != 0 ? 0u : 1u;
        meInitObjectFromData(cutInst, cutscene, objAvatar, i, scale, privateAvatars, 1, avatar, &jointOffset);
      }
      cutInst->objects[i].avInst = objAvatar;
    }
    cutInst->objects[i].eventUnit = nullptr;
    cutInst->objects[i].isActive = 0;
    cutInst->objects[i].animOverride = 0;
  }

  app::appScene_s* const scene = cutInst->ws->scene;
  if (insertAvatars != 0) {
    scene::sceneObjInsertAvatars(&scene->obj, scene);
  }
  scene::sceneObjSendBeginMessageToDynamicAvatars(&scene->obj);
}
DETIP_NATIVE(sub_821F79F0, meSetupObjectsForCutscene);

// meCreateCutsceneObject(cutInst, cutscene, charIndex, disableShadows, scale): the avatar of the cutscene's object
// charIndex, from the stats of its name, with its own scale (1 outside 0..the limit), its shadow unless disabled.
// The cutscene's first created avatar in a garden makes its pinata label texture override.
avatar::avatarInst_s* meCreateCutsceneObject(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, int32_t charIndex, int32_t disableShadows, float scale) {
  char name[kNameSize];
  uint8_t aid[asset::kAidSize];
  const db::dbCutsceneAnimation_s* const object = CutsceneObject(cutscene, charIndex);
  CopyName(name, object->name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  float modelScale = object->modelScale;
  if (modelScale < 0.0f || !(modelScale <= kModelScaleLimit)) {
    modelScale = 1.0f;
  }
  int32_t shadowEnabled = object->flags & 1;
  const char* const baseParams = cutsceneGetBaseParamAid();
  if (disableShadows != 0) {
    shadowEnabled = 0;
  }
  avatar::avatarInst_s* const avatar = meCreateObjectFromParams(cutInst, baseParams, &kOrigin, modelScale, scale, aid, shadowEnabled);
  if (cutInst->texOverride == nullptr && garden::gardenMainGetGarden() != nullptr) {
    garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
    cutInst->texOverride = support::supportPinataLabelCreateTextureOverride(avatar, garden::gardenMainGetLabels(garden)->plainTexture);
  }
  return avatar;
}
DETIP_NATIVE(sub_821F7D78, meCreateCutsceneObject);

// meCreateObjectFromParams(cutInst, baseParamAid, pos, modelScale, scale, modelAid, shadowEnabled): a new avatar from
// the parameters of baseParamAid (fresh default parameters without one), at the origin in the cutscene's scene, with
// the model aid when set and a forced shadow when enabled. Null when the parameters cannot be opened.
avatar::avatarInst_s* meCreateObjectFromParams(cutsceneStackNode_s* cutInst, const char* baseParamAid, const ml::mlVec* pos, float modelScale, float scale, const uint8_t* modelAid, int32_t shadowEnabled) {
  avatar::avatarParams_s* duplicate = nullptr;
  avatar::avatarParams_s local;
  avatar::avatarParams_s* params;
  if (baseParamAid != nullptr) {
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(baseParamAid, aid);
    duplicate = reinterpret_cast<avatar::avatarParams_s*>(obj::objParamsAssetOpenDuplicate(aid));
    if (duplicate == nullptr) {
      return nullptr;
    }
    params = duplicate;
  } else {
    avatar::avatarParamsInit(&local);
    params = &local;
  }
  app::appScene_s* const scene = cutInst->ws->scene;
  params->position = {};
  params->scale = scale;
  params->modelScale = modelScale;
  params->objParams.scene = scene;
  uint64_t aidWord = 0;
  std::memcpy(&aidWord, modelAid, sizeof(aidWord));
  if (aidWord != 0) {
    avatar::avatarParamsSetModelAid(params, modelAid);
  }
  if (shadowEnabled != 0) {
    params->shadowType = 2;
  }
  auto* const avatar = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params->objParams));
  if (duplicate != nullptr) {
    gl::glMemFree(duplicate);
  }
  return avatar;
}
DETIP_NATIVE(sub_821F7E98, meCreateObjectFromParams);

// meOpenNamedEventForCutscene(cutInst, aid, flag): the cutscene's camera event list opened from aid when the asset
// exists, each event given its open handler from the event table (only event 27 has one, an empty one).
void meOpenNamedEventForCutscene(cutsceneStackNode_s* cutInst, const uint8_t* aid, uint32_t flag) {
  cutInst->eventsNode.streamLooping = 0;
  cutInst->eventsNode.streamOneShot = 0;
  if (asset::assetDbExists(aid) == 0) {
    cutInst->cameraEventList = nullptr;
    return;
  }
  auto* const list = static_cast<cutsceneEvent_Common_Structure_s*>(asset::assetManOpen_821D1CD0(aid));
  if (list != nullptr && list->eventId != 0) {
    cutsceneEvent_Common_Structure_s* event = list;
    do {
      event = cutsceneEventsNext(event);
    } while (event->eventId != 0);
  }
  cutInst->cameraEventList = list;
}
DETIP_NATIVE(sub_821F7F98, meOpenNamedEventForCutscene);

// meGetCameraPosRotAtTime(cutInst, pos, quat, time): the active camera's position at time in the cutscene's space
// (scaled, turned by its rotation, moved to its position) and its rotation turned by the cutscene's. Either output may
// be null.
void meGetCameraPosRotAtTime(cutsceneStackNode_s* cutInst, ml::mlVec* pos, ml::mlQuat* quat, float time) {
  const db::dbCamera_s* const camera = &cutInst->cutscene->cameras[cutInst->activeCamera].camera;
  if (pos != nullptr) {
    db::dbCameraGetPositionAtTime(camera, time, pos, static_cast<int32_t>((cutInst->flags >> 5) & 1));
    *pos = {cutInst->scale.x * pos->x, cutInst->scale.y * pos->y, cutInst->scale.z * pos->z};
    ml::mlVecRotateByRotMtx(pos, &cutInst->pyr, pos);
    *pos += cutInst->wp;
  }
  if (quat != nullptr) {
    db::dbCameraGetRotationAtTime(camera, time, quat, static_cast<int32_t>((cutInst->flags >> 5) & 1));
    ml::mlQuat rotation;
    ml::mlQuatFromRotPYR(&rotation, &cutInst->pyr);
    math::mathQuatMul(&rotation, quat, quat);
  }
}
DETIP_NATIVE(sub_821F8060, meGetCameraPosRotAtTime);

// meTickAvatars(cutInst, tweenDelta, cycle, addMoveData): each object's avatar follows the cutscene's scale and its
// animation the cycle (or the cutscene's previous time, for an avatar override) unless it overrides the animation,
// runs its own events, and when not part of the scene ticks at the scene's time scale and builds its matrices.
void meTickAvatars(cutsceneStackNode_s* cutInst, float tweenDelta, float cycle, int32_t addMoveData) {
  for (int32_t i = 0; i < cutInst->numObjects; ++i) {
    avatar::avatarInst_s* const avatar = cutInst->objects[i].avInst;
    if (avatar == nullptr) {
      continue;
    }
    cutsceneEvent_Common_Structure_s* const events = cutInst->objects[i].eventUnit;
    if (cutInst->objects[i].animOverride == 0) {
      avatar::avatarScaleSetVec(avatar, &cutInst->scale);
      anim::animMixer_s* const mixer = avatar->_anim.mixer;
      if (cutInst->objects[i].avatarOverride != 0) {
        if (mixer != nullptr) {
          avatar::animMixerSetStreamCycle(mixer, 0, cutInst->localTimerPrevious / cutInst->duration);
        }
      } else if (mixer != nullptr) {
        avatar::animMixerSetStreamCycle(mixer, 0, cycle);
      }
    }
    if (events != nullptr) {
      meEventsExec(cutInst, &cutInst->eventsNode, events, avatar, cutInst->localTimer, cutInst->localTimerPrevious, 0, 0);
    }
    if (cutInst->objects[i].isInScene != 0) {
      continue;
    }
    const app::appScene_s* const scene = avatar->scene;
    float timeScale;
    if (scene->timer.pauseTimer > 0.0f) {
      timeScale = 0.0f;
    } else {
      timeScale = scene->timer.scale * app::appGetDeltaTick();
    }
    avatar->_timer.secs = avatar->_timer.scalar * timeScale;
    AvatarFuncs(avatar)->tickX(avatar);
    avatar::avatarMtxBuild(avatar);
  }
}
DETIP_NATIVE(sub_821F8170, meTickAvatars);

// cutsceneInstSetWp(cutInst, wp): the cutscene moved to wp, its avatars and background ticked there.
void cutsceneInstSetWp(cutsceneStackNode_s* cutInst, const ml::mlVec* wp) {
  cutInst->wp = *wp;
  meTickAvatars(cutInst, kNoTween, cutInst->localTimer / cutInst->duration, 0);
  TickBackground(cutInst, cutInst->localTimer / cutInst->duration);
}
DETIP_NATIVE(sub_821F82D8, cutsceneInstSetWp);

// cutsceneInstSetPYR(cutInst, pyr): the cutscene turned to pyr, its avatars and background ticked so.
void cutsceneInstSetPYR(cutsceneStackNode_s* cutInst, const ml::mlRot_s* pyr) {
  cutInst->pyr = *pyr;
  meTickAvatars(cutInst, kNoTween, cutInst->localTimer / cutInst->duration, 0);
  TickBackground(cutInst, cutInst->localTimer / cutInst->duration);
}
DETIP_NATIVE(sub_821F8380, cutsceneInstSetPYR);

// cutsceneInstSetCycle(cutInst, cycle, tweenTime, catchUp): the cutscene rewound to its start with no tween, every
// avatar's animation at cycle 0. The retail build only ever rewinds: cycle, tweenTime and catchUp are not read.
void cutsceneInstSetCycle(cutsceneStackNode_s* cutInst, float cycle, float tweenTime, int32_t catchUp) {
  cutInst->tweenDuration = 0.0f;
  cutInst->tweenTime = 0.0f;
  for (uint32_t i = 0; i < static_cast<uint32_t>(cutInst->numObjects); ++i) {
    avatar::avatarInst_s* const avatar = cutInst->objects[i].avInst;
    if (avatar == nullptr) {
      continue;
    }
    anim::animMixer_s* const mixer = avatar->_anim.mixer;
    if (mixer != nullptr) {
      avatar::animMixerSetStreamCycle(mixer, 0, 0.0f);
    }
  }
  cutInst->localTimerPrevious = cutInst->localTimer;
  cutInst->localTimer = cutInst->duration * 0.0f;
  cutInst->updateTime = 0.0f;
}
DETIP_NATIVE(sub_821F8428, cutsceneInstSetCycle);

namespace {

// A mixer's first or override stream told to restart: its pause count taken back by one, its build and blend
// redone.
void ResumeStream(anim::animMixer_s* mixer, uint32_t stream) {
  anim::animCtrl_s* const control = mixer->streamUnits[stream].anCtrl;
  if (control != nullptr) {
    control->paused = static_cast<uint8_t>(control->paused + 255);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

}  // namespace

// cutsceneInstPause(cutInst, pause): one pause taken back (the retail build only resumes: pause is not read): each
// avatar's animation streams are told to restart, its overridden stream's too, the looping sounds resume unless the
// cutscene keeps them (flags bit 4), and the callback runs once nothing holds the pause.
void cutsceneInstPause(cutsceneStackNode_s* cutInst, int32_t pause) {
  constexpr uint32_t kOverrideStream = 1;  // the mixer's stream an overridden animation plays on (+40 of the units)
  --cutInst->paused;
  for (int32_t i = 0; i < cutInst->numObjects; i = static_cast<int8_t>(i + 1)) {
    const cutsceneObj_s& obj = cutInst->objects[i];
    avatar::avatarInst_s* const avatar = obj.avInst;
    if (avatar == nullptr) {
      continue;
    }
    if (obj.animOverride != 0) {
      anim::animMixer_s* const mixer = avatar->_anim.mixer;
      if (mixer != nullptr) {
        ResumeStream(mixer, kOverrideStream);
      }
    }
    anim::animMixer_s* const mixer = avatar->_anim.mixer;
    if (mixer != nullptr) {
      ResumeStream(mixer, 0);
    }
  }
  if ((cutInst->flags & 0x10) == 0) {
    for (uint32_t i = 0; i < kLoopSfxChannels; ++i) {
      audio::audioCuePause(cutInst->eventsNode.loopSfx[i], 1);
    }
  }
  const cutscenePauseCallback callback = cutInst->pauseCallback;
  if (callback != nullptr && cutInst->paused == 0) {
    callback(cutInst, cutInst->pauseCallbackData, 0);
  }
}
DETIP_NATIVE(sub_821F84C0, cutsceneInstPause);

// cutsceneInstGetIndex(cutInst, tag): the index of the cutscene's object with tag, -1 for none. The index counts as a
// signed byte, as the original's does.
int8_t cutsceneInstGetIndex(const cutsceneStackNode_s* cutInst, uint32_t tag) {
  const int32_t count = cutInst->numObjects;
  if (count <= 0) {
    return -1;
  }
  int32_t i = 0;
  do {
    if (CutsceneObject(cutInst->cutscene, i)->tag == (tag & 0xFF)) {
      return static_cast<int8_t>(i);
    }
    i = static_cast<int8_t>(i + 1);
  } while (i < count);
  return -1;
}
DETIP_NATIVE(sub_821F85F0, cutsceneInstGetIndex);

// cutsceneInstGetAvatarFromTag(cutInst, tag): the avatar of the cutscene's object with tag, null for none.
avatar::avatarInst_s* cutsceneInstGetAvatarFromTag(cutsceneStackNode_s* cutInst, uint32_t tag) {
  const int8_t index = cutsceneInstGetIndex(cutInst, tag);
  if (index == -1) {
    return nullptr;
  }
  return cutInst->objects[index].avInst;
}
DETIP_NATIVE(sub_821F8650, cutsceneInstGetAvatarFromTag);

// cutsceneInstRemoveObject(cutInst, index): the object's avatar gone: an avatar override is put back where it was
// (less the object's initial offset) and told it moved; the scene's own avatars leave the scene, the cutscene's own
// are unlinked from the scene's list when in it and deleted. Its event list is closed either way.
void cutsceneInstRemoveObject(cutsceneStackNode_s* cutInst, int32_t index) {
  const int32_t slot = static_cast<int8_t>(index);
  cutsceneObj_s* obj = &cutInst->objects[slot];
  avatar::avatarInst_s* const avatar = obj->avInst;
  if (avatar != nullptr) {
    if (obj->avatarOverride == 0) {
      if (avatar->tickTreeNode.parentPtr == nullptr && avatar->notAddedToTickTree == 0) {
        if (obj->isInScene != 0) {
          UnlinkNode(&avatar->avatarListNode);
        }
        obj::objFactoryDeleteInst(&avatar->objectInstance);
      } else {
        scene::sceneAvatarRemoveInstX(avatar);
      }
    } else {
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      obj = &cutInst->objects[slot];
      pos -= obj->initOffset;
      avatar::avatarPosSet(avatar, &pos);
      avatar->_anim.forceNoTween = 1;
    }
    cutInst->objects[slot].avInst = nullptr;
  }
  obj = &cutInst->objects[slot];
  if (obj->eventUnit != nullptr) {
    asset::assetManCloseData(obj->eventUnit);
    cutInst->objects[slot].eventUnit = nullptr;
  }
}
DETIP_NATIVE(sub_821F86B0, cutsceneInstRemoveObject);

// cutsceneInstPostSerialise(cutInst): after a load, each object with saved animation data put back where it was and
// its cutscene animation restarted with the saved pause count, cycle, tween and update time.
void cutsceneInstPostSerialise(cutsceneStackNode_s* cutInst) {
  anim::animMixerStreamParams_s params;
  for (int32_t i = 0; i < cutInst->numObjects; ++i) {
    cutsceneObj_s& obj = cutInst->objects[i];
    if (obj.hasAnimData == 0) {
      continue;
    }
    avatar::avatarPosSet(obj.avInst, &obj.initWp);
    avatar::avatarRotSetPYR(obj.avInst, &obj.initPyr);
    avatar::avatarScaleSetVec(obj.avInst, &obj.initScale);
    avatar::avatarInst_s* const objAvatar = obj.avInst;
    if (IsActor(objAvatar)) {
      PlaceBody(objAvatar, obj.initWp);
    }

    // The original reads the mixer before avatarAnimAllocMixer's inlined allocation, so for an avatar without one it
    // looks the restarted stream up at address 312.
    anim::animMixer_s* const oldMixer = obj.avInst->_anim.mixer;
    InitStreamParams(&params);
    const anim::animBase* const animData = CutsceneObjectAnim(cutInst->cutscene, i);
    avatar::avatarInst_s* const avatar = obj.avInst;
    if (avatar->_anim.mixer == nullptr) {
      avatar::avatarAnimAllocMixer(avatar, kMixerStreamCount);
    }
    avatar->_skeleton.build.resetAnimation = 1;
    anim::animMixerStartStream(avatar->_anim.mixer, 0, &params, nullptr, animData);
    // The saved cycle and tween go into the parameters after the stream has started with them, as the original does.
    params.startCycle = obj.cyclePos;
    params.tweenTime = obj.tweenDuration;
    anim::animCtrl_s* const control = oldMixer != nullptr ? oldMixer->streamUnits[0].anCtrl.get() : nullptr;
    if (control != nullptr) {
      control->paused = static_cast<uint8_t>(obj.pauseCount);
      control->lastCycle = obj.lastCycle;
      control->tweenTime = obj.tweenTime;
      control->updateSecs = obj.updateSecs;
      control->updateCount = obj.updateCount;
    }
    obj.hasAnimData = 0;
  }
}
DETIP_NATIVE(sub_821F8820, cutsceneInstPostSerialise);

}  // namespace detip::native::cutscene

namespace detip::native::app {

// The cutscenes of the game's own that are allocated (0x83D28CE4), and the flags of the last one made (0x83D28CE8), as
// the other modules read them.
uint32_t appGetAllocatedCutscenes() {
  return *cutscene::cutsceneGetAllocatedCount();
}

uint32_t appGetCutsceneFlags() {
  return *cutscene::cutsceneGetFlags();
}

}  // namespace detip::native::app
