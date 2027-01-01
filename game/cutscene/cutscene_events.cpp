// cutscene_events, native: running a cutscene's event lists (stage 1 game/cutscene/cutscene_events.cpp): which events
// are due in a time step, their handlers from the event table, and the op code run time the effect events hand to the
// fx system.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_pending.h"

namespace detip::native::cutscene {

namespace {

// The events that still run when a list is flushed (0x82BF4FAC) and the ones that run while catching up (0x82BF5428),
// one each in retail.
constexpr uint32_t kFlushEvents[] = {15};
constexpr uint32_t kCatchupEvents[] = {14};

// The event ids the event table has handlers for (on the console the size table at 0x82BF7510 gave each id's step to
// the next event of a list; natively the next event is the next record).
constexpr uint32_t kEventIds = 44;

// A handler of the table over the event structure it reads.
template <typename T, void (*F)(cutsceneStackNode_s*, cutsceneEventsNode_s*, T*, avatar::avatarInst_s*, int32_t)>
void Handler(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  F(cutInst, node, reinterpret_cast<T*>(events), avatar, startEndFlag);
}

// The table's empty handler (nullsub_1).
void NullHandler(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
}

// The callback event (20; its handler at 0x821F5148 is not a function in the IDB): the cutscene's event callback, when
// one is set, with its data and the event's value (the word after the common header). Nothing sets the callback and
// no retail event list holds the id.
void CallbackHandler(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  const cutsceneEventCallback callback = cutInst->eventCallback;
  if (callback == nullptr) {
    return;
  }
  uint32_t value = 0;
  std::memcpy(&value, reinterpret_cast<const uint8_t*>(events) + sizeof(cutsceneEvent_Common_Structure_s), sizeof(value));
  callback(cutInst, cutInst->eventCallbackData, value);
}

// EventTable (0x82BF5458): each event id's handler, null for none.
constexpr cutsceneEventFunc kEventTable[kEventIds] = {
    nullptr,                                                                                                   // 0
    Handler<cutsceneEvent_PlaySfx_Structure_s, cutsceneEventsPlaySfx>,                                         // 1
    Handler<cutsceneEvent_PlaySfx3D_Structure_s, cutsceneEventsPlaySfx3D>,                                     // 2
    nullptr,                                                                                                   // 3
    Handler<cutsceneEvent_SceneEmitter_Structure_s, cutsceneEventsFxNextGen_CreateSceneEmitter>,              // 4
    Handler<cutsceneEvent_LightColour_Structure_s, cutsceneEventsFx_LightModelAmbient>,                        // 5
    Handler<cutsceneEvent_LightDirectional_Structure_s, cutsceneEventsFx_LightDirectional>,                    // 6
    Handler<cutsceneEvent_LightColour_Structure_s, cutsceneEventsFx_LightAmbient>,                             // 7
    nullptr,                                                                                                   // 8
    NullHandler,                                                                                               // 9
    Handler<cutsceneEvent_StreamOneShot_Structure_s, cutsceneEventsStreamOneShotSet>,                          // 10
    Handler<cutsceneEvent_StreamOneShot_Structure_s, cutsceneEventsStreamOneShotClear>,                        // 11
    Handler<cutsceneEvent_LoopSfx_Structure_s, cutsceneEventsLoopSfxExec>,                                     // 12
    Handler<cutsceneEvent_ActivateObject_Structure_s, cutsceneEventsCutscene_ActivateObject>,                  // 13
    NullHandler,                                                                                               // 14
    nullptr,                                                                                                   // 15
    NullHandler,                                                                                               // 16
    nullptr,                                                                                                   // 17
    nullptr,                                                                                                   // 18
    nullptr,                                                                                                   // 19
    CallbackHandler,                                                                                           // 20
    nullptr,                                                                                                   // 21
    Handler<cutsceneEvent_OverlayCamera_Structure_s, cutsceneEventsCutscene_OverlayCamera>,                    // 22
    Handler<cutsceneEvent_CreateEmitter_Structure_s, cutsceneEventsFxNextGen_CreateEmitterLocatorId>,          // 23
    Handler<cutsceneEvent_CreateEmitter_Structure_s, cutsceneEventsFxNextGen_CreateEmitterVolumeMask>,         // 24
    Handler<cutsceneEvent_CreateEmitter_Structure_s, cutsceneEventsFxNextGen_CreateEmitterJointId>,            // 25
    Handler<cutsceneEvent_InsertRumble_Structure_s, cutsceneEventsFx_InsertRumble>,                            // 26
    NullHandler,                                                                                               // 27
    NullHandler,                                                                                               // 28
    Handler<cutsceneEvent_PlaySfxFootDown_Structure_s, cutsceneEventsPlaySfxFootDown>,                         // 29
    Handler<cutsceneEvent_PlaySfx_Structure_s, cutsceneEventsPlaySfx>,                                         // 30
    Handler<cutsceneEvent_PlaySfxMultiChannel_Structure_s, cutsceneEventsPlaySfxMultiChannel>,                 // 31
    NullHandler,                                                                                               // 32
    Handler<cutsceneEvent_InsertCameraShake_Structure_s, cutsceneEventsFx_InsertCameraShake>,                  // 33
    Handler<cutsceneEvent_InsertMotionBlur_Structure_s, cutsceneEventsFx_InsertMotionBlur>,                    // 34
    Handler<cutsceneEvent_SetGrayscaleRemapping_Structure_s, cutsceneEventsCutscene_SetGrayscaleRemapping>,    // 35
    Handler<cutsceneEvent_SetColourDisplacement_Structure_s, cutsceneEvents_SetColourDisplacement>,            // 36
    Handler<cutsceneEvent_InsertCameraShakeEnvelope_Structure_s, cutsceneEventsFx_InsertCameraShakeEnvelope>,  // 37
    Handler<cutsceneEvent_SetDepthOfField_Structure_s, cutsceneEventsCutscene_SetDepthOfField>,                // 38
    Handler<cutsceneEvent_SetSwitch_Structure_s, cutsceneEventsCutscene_SetSwitch>,                            // 39
    Handler<cutsceneEvent_SetDesaturation_Structure_s, cutsceneEventsCutscene_SetDesaturation>,                // 40
    Handler<cutsceneEvent_Explode_Structure_s, cutsceneEventsCutscene_Explode>,                                // 41
    Handler<cutsceneEvent_SetBackgroundSwitch_Structure_s, cutsceneEventsCutscene_SetBackgroundSwitch>,        // 42
    NullHandler,                                                                                               // 43
};

template <std::size_t N>
bool EventListHolds(const uint32_t (&list)[N], uint32_t eventId) {
  for (const uint32_t id : list) {
    if (id == eventId) {
      return true;
    }
  }
  return false;
}

// The op code run time the effect events share (runTime, 0x83EA04C0).
avatar::dbOpCodeRunTime_s* RunTime() {
  static avatar::dbOpCodeRunTime_s runTime = {};
  return &runTime;
}

}  // namespace

cutsceneEventFunc cutsceneEventsGetHandler(uint32_t eventId) {
  return eventId < kEventIds ? kEventTable[eventId] : nullptr;
}

cutsceneEvent_Common_Structure_s* cutsceneEventsNext(cutsceneEvent_Common_Structure_s* event) {
  return &(reinterpret_cast<cutsceneEvent_s*>(event) + 1)->common;
}

// meTrue(event, currentTime, lastTime, startEndFlag, flush, catchup): whether event is due in the step from lastTime
// to currentTime, and how (*startEndFlag): an instant event starts when its time is in [lastTime, currentTime), an
// event with a length starts, ends or runs (kEventStart, kEventEnd, kEventDuring) when its start, its end or the step
// falls in it. A flush makes every event not yet over due as kEventStartAndEnd, but only the flush events; catching up
// runs only the catch up events.
int32_t meTrue(const cutsceneEvent_Common_Structure_s* event, float currentTime, float lastTime, int32_t* startEndFlag, int32_t flush, int32_t catchup) {
  const uint32_t eventId = event->eventId;
  if (flush != 0 && !EventListHolds(kFlushEvents, eventId)) {
    return 0;
  }
  if (catchup != 0 && !EventListHolds(kCatchupEvents, eventId)) {
    return 0;
  }
  const float end = event->endSeconds;
  const float start = event->startSeconds;
  if (end == 0.0f) {
    if (start < lastTime) {
      return 0;
    }
    if (!(start < currentTime) && flush == 0) {
      return 0;
    }
    *startEndFlag = flush != 0 ? kEventStartAndEnd : kEventStart;
    return 1;
  }
  if (!(start < lastTime) && (start < currentTime || flush != 0)) {
    *startEndFlag = flush != 0 ? kEventStartAndEnd : kEventStart;
    return 1;
  }
  if (!(end < lastTime) && (end < currentTime || flush != 0)) {
    *startEndFlag = flush != 0 ? kEventStartAndEnd : kEventEnd;
    return 1;
  }
  if (!(start < currentTime)) {
    return 0;
  }
  if (!(currentTime < end) && flush == 0) {
    return 0;
  }
  *startEndFlag = flush != 0 ? kEventStartAndEnd : kEventDuring;
  return 1;
}
DETIP_NATIVE(sub_821F64C0, meTrue);

// cutsceneEventsGetOpCodeRuntime(avatar, runTimeUserData): the shared op code run time set to the avatar's position,
// rotation and scale with runTimeUserData as its user data.
avatar::dbOpCodeRunTime_s* cutsceneEventsGetOpCodeRuntime(avatar::avatarInst_s* avatar, cutsceneEmitterPlace_s* runTimeUserData) {
  avatar::dbOpCodeRunTime_s* runTime = RunTime();
  runTime->flags = 0;
  ml::mlVec pos;
  ml::mlRot_s pyr;
  avatar::avatarPosGet(avatar, &pos);
  avatar::avatarRotGetPYR(avatar, &pyr);
  uint32_t mask = runTime->flags;
  runTime->userData = runTimeUserData;
  mask |= avatar::kRunTimeHasUserData | avatar::kRunTimeHasWp;
  runTime->wp = pos;
  mask |= avatar::kRunTimeHasPYR;
  runTime->flags = mask;
  mask |= avatar::kRunTimeHasScale;
  runTime->pyr = pyr;
  runTime->flags = mask;
  runTime->scale = avatar->scale.z;
  return runTime;
}
DETIP_NATIVE(sub_821F6600, cutsceneEventsGetOpCodeRuntime);

// meEventsExec(cutInst, node, eventList, avatar, currentTime, lastTime, flush, catchup): every event of the list that is
// due in the step runs its handler from the event table (meExecEvent, inlined).
void meEventsExec(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* eventList, avatar::avatarInst_s* avatar, float currentTime, float lastTime, int32_t flush, int32_t catchup) {
  int32_t startEndFlag = 0;
  cutsceneEvent_Common_Structure_s* event = eventList;
  uint32_t eventId = event->eventId;
  while (eventId != 0) {
    if (meTrue(event, currentTime, lastTime, &startEndFlag, flush, catchup) != 0) {
      const cutsceneEventFunc exec = cutsceneEventsGetHandler(eventId);
      if (exec != nullptr) {
        exec(cutInst, node, event, avatar, startEndFlag);
      }
    }
    event = cutsceneEventsNext(event);
    eventId = event->eventId;
  }
}
DETIP_NATIVE(sub_821F6698, meEventsExec);

// cutsceneEventsFlush(cutInst, node, eventList, avatar, currentTime, lastTime): the list's flush events run as if
// finished, and node's streams are forgotten.
void cutsceneEventsFlush(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* eventList, avatar::avatarInst_s* avatar, float currentTime, float lastTime) {
  meEventsExec(cutInst, node, eventList, avatar, currentTime, lastTime, 1, 0);
  if (node != nullptr && node->streamLooping != 0) {
    node->streamLooping = 0;
  }
  if (node != nullptr && node->streamOneShot != 0) {
    node->streamOneShot = 0;
  }
}
DETIP_NATIVE(sub_821F6768, cutsceneEventsFlush);

}  // namespace detip::native::cutscene
