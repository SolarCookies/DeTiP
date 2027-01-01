// anim_event, native: the events an animation's event table places on its cycle, and the calls a controller makes for
// those its update passes.

#include <cstdint>

#include "game/anim/anim.h"
#include "game/anim/anim_event_types.h"

#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

constexpr float kNoAnimationEvent = -1.0f;  // 0x820F5ABC

// The callback's reason (its last argument).
constexpr uint32_t kCallbackStart = 0;  // the event's cycle was passed
constexpr uint32_t kCallbackEnd = 1;    // its end was passed
constexpr uint32_t kCallbackRange = 2;  // the position is inside it

// What meCheckEvent is told the check is for (it does not read it).
constexpr uint32_t kCheckCatchUp = 1;
constexpr uint32_t kCheckFlush = 2;

// The event after event: the next record of the anim events asset (anim_event_types.h). The console stepped by its
// type's size in the event type table.
const animEvent_Common_Structure_s* NextEvent(const animEvent_Common_Structure_s* event) {
  return animEventNext(event);
}

// The flags of an event: its own and its type's. The size lookup is not bounded like this one.
uint32_t EventFlags(const animEvent_Common_Structure_s* event) {
  const uint16_t id = event->eventId;
  const uint32_t typeFlags = id < kAnimEventTypes ? kAnimEventTypeTable[id].flags : 0;
  return event->flags | typeFlags;
}

}  // namespace

// animEventFlushEvents(ctrl, owner, events, eventCallback, flushCallback, userData): every event checked as if the
// whole cycle had just played (from the end it plays towards), then flushCallback told of each at the real position.
// The position and lastCycle are put back afterwards.
void animEventFlushEvents(animCtrl_s* ctrl, uint32_t owner, const animEvent_Common_Structure_s* events, animEventCallback eventCallback, animFlushCallback flushCallback, void* userData) {
  if (eventCallback == nullptr) {
    return;
  }
  animState* state = &ctrl->state.header;
  const float position = animGetPosition(state);
  const float lastCycle = ctrl->lastCycle;
  const bool forwards = animGetPlayDirection(state) == 0;
  animSetPosition(state, forwards ? 1.0f : 0.0f);
  ctrl->lastCycle = position;
  for (const animEvent_Common_Structure_s* event = events; event->eventId != 0; event = NextEvent(event)) {
    if ((EventFlags(event) & kAnimEventFlagCycle) != 0) {
      meCheckEvent(ctrl, owner, kCheckFlush, event, eventCallback, userData);
    }
    if (flushCallback != nullptr) {
      flushCallback(event, owner, animGetPosition(state), userData);
    }
  }
  animSetPosition(state, position);
  ctrl->lastCycle = lastCycle;
}
DETIP_NATIVE(sub_821C0898, animEventFlushEvents);

// animEventCatchUpEvents(ctrl, owner, events, eventCallback, userData): every event checked as if the animation had
// played from its start (the end it plays from) to the position. lastCycle is put back afterwards.
void animEventCatchUpEvents(animCtrl_s* ctrl, uint32_t owner, const animEvent_Common_Structure_s* events, animEventCallback eventCallback, void* userData) {
  if (eventCallback == nullptr) {
    return;
  }
  const float lastCycle = ctrl->lastCycle;
  const bool forwards = animGetPlayDirection(&ctrl->state.header) == 0;
  ctrl->lastCycle = forwards ? 0.0f : 1.0f;
  for (const animEvent_Common_Structure_s* event = events; event->eventId != 0; event = NextEvent(event)) {
    if ((EventFlags(event) & kAnimEventFlagCycle) != 0) {
      meCheckEvent(ctrl, owner, kCheckCatchUp, event, eventCallback, userData);
    }
  }
  ctrl->lastCycle = lastCycle;
}
DETIP_NATIVE(sub_821C09F8, animEventCatchUpEvents);

// animEventIsLastEventTypeOfAnim(events, event): 1 when event is the table's last animation event (id 61), or, in a
// table without one, the table itself.
uint32_t animEventIsLastEventTypeOfAnim(const animEvent_Common_Structure_s* events, const animEvent_Common_Structure_s* event) {
  const animEvent_Common_Structure_s* last = events;
  for (const animEvent_Common_Structure_s* current = events; current->eventId != 0; current = NextEvent(current)) {
    if (current->eventId == kAnimEventAnimation) {
      last = current;
    }
  }
  return last == event ? 1 : 0;
}
DETIP_NATIVE(sub_821C0B00, animEventIsLastEventTypeOfAnim);

// animEventIsAnimationEventPresent(events): the cycle of the table's first animation event (id 61), or -1.
float animEventIsAnimationEventPresent(const animEvent_Common_Structure_s* events) {
  for (const animEvent_Common_Structure_s* event = events; event->eventId != 0; event = NextEvent(event)) {
    if (event->eventId == kAnimEventAnimation) {
      return event->cycle;
    }
  }
  return kNoAnimationEvent;
}
DETIP_NATIVE(sub_821C0BD8, animEventIsAnimationEventPresent);

// meCheckEvent(ctrl, owner, mode, event, callback, userData): calls back for event as the last update passed it: its
// cycle (start), the position inside cycle..cycleEnd for a range event, its cycleEnd (end, unless that is 0). Returns
// 1 when the update passed its cycle or its end. mode is not read.
uint32_t meCheckEvent(animCtrl_s* ctrl, uint32_t owner, [[maybe_unused]] uint32_t mode, const animEvent_Common_Structure_s* event, animEventCallback callback, void* userData) {
  const animState* state = &ctrl->state.header;
  const uint32_t passedStart = animCtrlIsJustPassedCycle(ctrl, event->cycle);
  if (passedStart != 0 && callback != nullptr) {
    callback(event, owner, animGetPosition(state), userData, kCallbackStart);
  }
  if ((EventFlags(event) & kAnimEventFlagRange) != 0) {
    const float position = animGetPosition(state);
    if (!(position < event->cycle) && position < event->cycleEnd && callback != nullptr) {
      callback(event, owner, animGetPosition(state), userData, kCallbackRange);
    }
  }
  const float cycleEnd = event->cycleEnd;
  bool passedEnd = false;
  if (cycleEnd != 0.0f && animCtrlIsJustPassedCycle(ctrl, cycleEnd) != 0) {
    passedEnd = true;
    if (callback != nullptr) {
      callback(event, owner, animGetPosition(state), userData, kCallbackEnd);
    }
  }
  return passedStart != 0 || passedEnd ? 1 : 0;
}
DETIP_NATIVE(sub_821C0C38, meCheckEvent);

}  // namespace detip::native::anim
