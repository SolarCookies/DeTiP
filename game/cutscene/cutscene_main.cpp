// cutscene_main, native: a scene's cutscene player (stage 1 game/cutscene/cutscene_main.cpp): pushing a cutscene onto
// its stack, freeing the top one, killing them all, and the serialisers of a playing cutscene and its objects.

#include <cstddef>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/app/app.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_system.h"

namespace detip::native::render {

// The draw flags held internally (the word at 0x83D28DBC). (As in app_pending.h.)
uint32_t* drawGetFlagsInternalSet();

}  // namespace detip::native::render

namespace detip::native::cutscene {

namespace {

constexpr uint32_t kMsgCutsceneStarted = 165;  // its data the new cutscene
constexpr uint32_t kMsgCutsceneEnded = 166;    // its data the cutscene being freed

constexpr uint32_t kFlagFirst = 0x1;    // the cutscene starts the stack
constexpr uint32_t kFlagOption = 0x20;  // sceneCutscenePush's option

// What the cutscene messages carry: the cutscene.
struct cutsceneMsg_s {
  obj::objMsg_s header;
  Ptr<cutsceneStackNode_s> cutscene;
};

// msg sent to every object in the scene, every scene controller and the ui.
void Broadcast(app::appScene_s* scene, obj::objMsg_s* msg) {
  scene::sceneObjMsgSendToAllInScene(scene, msg);
  for (ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr; node != nullptr;) {
    auto* const controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, msg);
  }
  ui::uiSystemMessageHandler(msg);
}

// The top cutscene freed and popped (the body of meCutsceneMainReset, inlined in cutsceneMainKill).
void FreeTop(cutsceneMainWorkspace_s* ws) {
  meFreeCutscene(ws->stack[ws->activeScene], ws);
  ws->stack[ws->activeScene] = nullptr;
  --ws->activeScene;
}

}  // namespace

// meCutsceneMainReset(ws): the top cutscene freed and popped, when there is one.
void meCutsceneMainReset(cutsceneMainWorkspace_s* ws) {
  if (ws->activeScene <= -1) {
    return;
  }
  FreeTop(ws);
}
DETIP_NATIVE(sub_821F8A18, meCutsceneMainReset);

// sceneCutscenePush(ws, tag, option): the cutscene named by tag pushed and started on the cutscene camera at scale 1,
// and everyone told it started.
void sceneCutscenePush(cutsceneMainWorkspace_s* ws, const char* tag, int32_t option) {
  cutsceneMsg_s msg;
  uint8_t aid[asset::kAidSize];
  uint32_t flags = 0;
  ++ws->activeScene;
  if (ws->activeScene == 0) {
    flags = kFlagFirst;
  }
  if (option != 0) {
    flags |= kFlagOption;
  }
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  cutsceneStackNode_s* const inst = cutsceneInstCreate(ws, aid, flags, 1.0f, &ws->camera, nullptr, 1);
  ws->stack[ws->activeScene] = inst;
  obj::objMsgInit(&msg.header, kMsgCutsceneStarted);
  msg.cutscene = ws->stack[ws->activeScene];
  Broadcast(ws->scene, &msg.header);
}
DETIP_NATIVE(sub_821F8A80, sceneCutscenePush);

// cutsceneMainKill(ws): every cutscene freed, the cutscene camera disconnected, the camera overlay closed, the pause
// lock given back and the internal draw flag cleared. Nothing happens without a cutscene.
void cutsceneMainKill(cutsceneMainWorkspace_s* ws) {
  if (ws->activeScene <= -1) {
    return;
  }
  if (ws->cameraConnected != 0) {
    cam::camManDisconnect(&ws->camera);
    ws->cameraConnected = 0;
  }
  while (cutsceneMainIsActive(ws) != 0) {
    if (ws->activeScene > -1) {
      FreeTop(ws);
    }
  }
  if (ws->cameraOverlay != nullptr) {
    asset::assetManCloseData(ws->cameraOverlay);
    ws->cameraOverlay = nullptr;
  }
  if (ws->lockedPause != 0) {
    int32_t* const pauseDisable = app::appMainGetPauseDisable();
    ws->lockedPause = 0;
    --*pauseDisable;
  }
  uint32_t* const drawFlags = render::drawGetFlagsInternalSet();
  *drawFlags &= ~1u;
}
DETIP_NATIVE(sub_821F8D30, cutsceneMainKill);

// cutsceneMainIsActive(ws): whether a cutscene is playing.
int32_t cutsceneMainIsActive(const cutsceneMainWorkspace_s* ws) {
  return ws->activeScene > -1 ? 1 : 0;
}
DETIP_NATIVE(sub_821F8E30, cutsceneMainIsActive);

// meFreeCutscene(cutInst, ws): everyone told the cutscene ended, then the cutscene freed.
void meFreeCutscene(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws) {
  cutsceneMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgCutsceneEnded);
  msg.cutscene = cutInst;
  Broadcast(ws->scene, &msg.header);
  cutsceneInstFree(cutInst, ws);
}
DETIP_NATIVE(sub_821F8E48, meFreeCutscene);

namespace {

using serialise::serialiseStream_s;

// The serialise tree's node types of the cutscene structures, of the maths types and of a plain block.
constexpr uint32_t kNodeAssetId = 1002;
constexpr uint32_t kNodeQuat = 1015;
constexpr uint32_t kNodeCutsceneEventsNode = 9028;
constexpr uint32_t kNodeCutsceneObj = 9029;
constexpr uint32_t kNodeBlock = 19;

// A member of a structure between a begin and an end (its end checked or not), its own steps in between; a failure
// clears `size` bytes of a read and fails the stream.
template <typename Body>
void SerialiseMember(serialiseStream_s* stream, void* member, const char* name, uint32_t nodeType, uint32_t registerPointer, uint32_t size, bool checkEnd, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0 || !checkEnd) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, size);
}

int32_t AidSerialise(serialiseStream_s* stream, uint8_t (*aid)[8]) {
  return audio::assetId_Serialise(stream, *aid);
}

// cutsceneObj_s.animData: the object's animation as it was when saved. A write stream (and the stream that only sizes
// one) fills it from the avatar's first stream: its cycle, then the controller's tween duration, pause count, last
// cycle, tween time, update count and update seconds.
void FillAnimData(cutsceneObj_s* obj) {
  avatar::avatarInst_s* const avatar = obj->avInst;
  anim::animMixer_s* const mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    obj->hasAnimData = 0;
    return;
  }
  const anim::animCtrl_s* const control = mixer->streamUnits[0].anCtrl;
  if (control == nullptr) {
    obj->hasAnimData = 0;
    return;
  }
  // The original passes a stream (0) the native avatarAnimGetStreamCycle does not take.
  const float cycle = avatar::avatarAnimGetStreamCycle(avatar);
  obj->cyclePos = cycle;
  obj->tweenDuration = control->tweenDuration;
  obj->lastCycle = control->lastCycle;
  obj->pauseCount = control->paused;
  obj->tweenTime = control->tweenTime;
  obj->updateCount = control->updateCount;
  obj->hasAnimData = 1;
  obj->updateSecs = control->updateSecs;
}

}  // namespace

// cutsceneObj_Serialise(stream, obj): one object of a playing cutscene: its avatar and event unit, its flags, its
// position and starting placement, and its animation block (filled from the avatar before a write).
int32_t cutsceneObj_Serialise(serialiseStream_s* stream, cutsceneObj_s* obj) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(cutsceneObj_s)));
  serialise::RWPointer(stream, &obj->avInst, "avInst");
  serialise::RWPointer(stream, &obj->eventUnit, "eventUnit");
  serialise::RWBool(stream, &obj->isActive, "isActive");
  serialise::RWBool(stream, &obj->animOverride, "animOverride");
  serialise::RWBool(stream, &obj->isInScene, "isInScene");
  serialise::RWBool(stream, &obj->draw, "draw");
  serialise::RWStructure(stream, &obj->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &obj->avatarOverride, "avatarOverride");
  serialise::RWStructure(stream, &obj->initWp, "init_wp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &obj->initScale, "init_scale", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &obj->initPyr, "init_pyr", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  serialise::RWStructure(stream, &obj->initOffset, "init_offset", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamWrite || type == serialise::kStreamWriteStub) {
    FillAnimData(obj);
  }
  constexpr uint32_t kAnimDataSize = static_cast<uint32_t>(sizeof(cutsceneObj_s) - offsetof(cutsceneObj_s, hasAnimData));
  SerialiseMember(stream, &obj->hasAnimData, "animData", kNodeBlock, 0, kAnimDataSize, false, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, kAnimDataSize);
    serialise::RWBool(stream, &obj->hasAnimData, "hasAnimData");
    serialise::RWFloat(stream, &obj->cyclePos, "cyclePos");
    serialise::RWFloat(stream, &obj->tweenDuration, "tweenDuration");
    serialise::RWInt(stream, &obj->pauseCount, "pauseCount");
    serialise::RWFloat(stream, &obj->lastCycle, "lastCycle");
    serialise::RWFloat(stream, &obj->tweenTime, "tweenTime");
    serialise::RWFloat(stream, &obj->updateSecs, "updateSecs");
    serialise::RWInt(stream, &obj->updateCount, "updateCount");
  });
  return 1;
}
DETIP_NATIVE(sub_821F8EC8, cutsceneObj_Serialise);

// cutsceneStackNode_Serialise(stream, node): a playing cutscene: its placement, timers, asset (opened again on a read),
// its objects (allocated on a read, then each through cutsceneObj_Serialise), its background, its events node,
// callback and pause blocks, flags, the camera's saved tween and the texture override.
int32_t cutsceneStackNode_Serialise(serialiseStream_s* stream, cutsceneStackNode_s* node) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(cutsceneStackNode_s)));
  serialise::RWPointer(stream, &node->ws, "ws");
  serialise::RWStructure(stream, &node->wp, "wp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &node->scale, "scale", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &node->pyr, "pyr", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  serialise::RWPointer(stream, &node->cameraEventList, "cameraEventList");
  serialise::RWInt(stream, &node->activeCamera, "activeCamera");
  serialise::RWFloat(stream, &node->localTimer, "localTimer");
  serialise::RWFloat(stream, &node->localTimerPrevious, "localTimerPrevious");
  serialise::RWFloat(stream, &node->duration, "duration");
  serialise::RWFloat(stream, &node->updateTime, "updateTime");
  serialise::RWStructure(stream, &node->cutsceneAid, "cutsceneAid", kNodeAssetId, 1, AidSerialise);
  if (stream->streamType == serialise::kStreamRead) {
    node->cutscene = static_cast<db::dbCutscene_s*>(asset::assetManOpen_821D1CD0(node->cutsceneAid));
  }
  serialise::RWInt(stream, &node->numObjects, "numObjects");
  if (stream->streamType == serialise::kStreamRead && node->numObjects > 0) {
    node->objects = static_cast<cutsceneObj_s*>(gl::glMemAlloc(static_cast<uint32_t>(node->numObjects) * static_cast<uint32_t>(sizeof(cutsceneObj_s))));
  }
  if (node->objects != nullptr) {
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    // The objects' address is read again for every step, as the original does.
    for (int32_t index = 0; index < node->numObjects; ++index) {
      cutsceneObj_s* const obj = &node->objects[index];
      if (serialise::serialiseStreamRW_BeginStructureX(stream, obj, "objects", kNodeCutsceneObj, 1) != 0) {
        cutsceneObj_Serialise(stream, obj);
        if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
          continue;
        }
      }
      serialise::serialiseStreamRW_Failed(stream, &node->objects[index], static_cast<uint32_t>(sizeof(cutsceneObj_s)));
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  serialise::RWPointer(stream, &node->backgroundObject, "backgroundObject");
  serialise::RWInt(stream, &node->backgroundIndex, "backgroundIndex");
  SerialiseMember(stream, &node->eventsNode, "eventsNode", kNodeCutsceneEventsNode, 1, static_cast<uint32_t>(sizeof(cutsceneEventsNode_s)), true, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(cutsceneEventsNode_s)));
  });
  constexpr uint32_t kCallbackSize = 8;  // the callback event's callback and data, as the guest's block: nothing in it is kept
  SerialiseMember(stream, &node->eventCallback, "callback", kNodeBlock, 0, kCallbackSize, false, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, kCallbackSize);
  });
  constexpr uint32_t kPauseSize = static_cast<uint32_t>(offsetof(cutsceneStackNode_s, flags) - offsetof(cutsceneStackNode_s, paused));
  SerialiseMember(stream, &node->paused, "pause", kNodeBlock, 0, kPauseSize, false, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, kPauseSize);
    serialise::RWInt(stream, &node->paused, "isPaused");
    serialise::RWBool(stream, &node->pauseHold, "pauseWaitOnDialog");
  });
  serialise::RWInt(stream, &node->flags, "flags");
  constexpr uint32_t kSavedSize = static_cast<uint32_t>(offsetof(cutsceneStackNode_s, texOverride) - offsetof(cutsceneStackNode_s, tweenTime));
  SerialiseMember(stream, &node->tweenTime, "saved", kNodeBlock, 0, kSavedSize, false, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, kSavedSize);
    serialise::RWFloat(stream, &node->tweenTime, "tweenTime");
    serialise::RWFloat(stream, &node->tweenDuration, "startTweenTime");
    serialise::RWStructure(stream, &node->tweenFromPos, "camPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    serialise::RWStructure(stream, &node->tweenFromQuat, "camRot", kNodeQuat, 1, ml::mlQuat_Serialise);
  });
  serialise::RWPointer(stream, &node->texOverride, "texOverride");
  serialise::RWBool(stream, &node->isFakeCutscene, "isFakeCutscene");
  return 1;
}
DETIP_NATIVE(sub_821F9678, cutsceneStackNode_Serialise);

}  // namespace detip::native::cutscene
