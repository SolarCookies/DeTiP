// entity_body_pinata_sweetnsourmeter, native: the pinata body's sweet n sour meter: its mode, its events and the juice
// effect it drives, and its save. Its tick is in entity_body_pinata_surfacemonitor.cpp, as in the original.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_sweetnsourmeter.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/support/support_pinata_sweet.h"
#include "game/pinatajuice/pinatajuice.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

constexpr uint32_t kZones = 3;
constexpr int32_t kZoneNone = 3;             // no zone holds the value
constexpr uint32_t kModeSweet = 1;
constexpr uint32_t kModeSour = 2;
constexpr uint32_t kJuiceSweetNSour = 0x400000;  // the juice's sweet n sour property
constexpr int32_t kValueHighest = 10;
constexpr uint32_t kNodeTrail = 9057;        // the trail structure

entityBodyPinataMeterEvent_s* EventAt(uint8_t* block) {
  return reinterpret_cast<entityBodyPinataMeterEvent_s*>(block);
}

}  // namespace

// entityBodyPinataSweetNSourMeterGetMode(body): the meter's mode: on the box that owns the pinata, the last of its
// three zones whose range holds the meter's value (3 when none does, 0 before the meter is set up); elsewhere the mode
// the owner sent.
int32_t entityBodyPinataSweetNSourMeterGetMode(entityBodyPinataInst_s* body) {
  const entityBodyPinataSweetNSourMeter_s& meter = body->_sweetNSourMeter;
  const int32_t value = meter.value;
  if (!IsLocal(ActorOf(body))) {
    return meter.mode;
  }
  if (meter.initialised == 0) {
    return 0;
  }
  const entityBodyPinataMeterMode_s* zones = meter.zoneTable->modes.data();
  int32_t mode = kZoneNone;
  for (uint32_t zone = 0; zone < kZones; ++zone) {
    if (value >= zones[zone].min && value <= zones[zone].max) {
      mode = static_cast<int32_t>(zone);
    }
  }
  return mode;
}
DETIP_NATIVE(sub_8238A5A0, entityBodyPinataSweetNSourMeterGetMode);

// The juice's sweet n sour property follows the meter's mode: clear in mode 0 or 3 and up, set in mode 2, and in mode 1
// (sweet) set unless the property's float icons are fully shown (alpha 1) or fading in while the property is off. A
// change is sent on when this box hosts the session.
void entityBodyPinataSweetNSourMeter_meUpdateEffects(entityBodyPinataInst_s* body, entityBodyPinataSweetNSourMeter_s* meter) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const uint32_t mode = static_cast<uint32_t>(meter->currentMode);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  bool set = false;
  if (mode == kModeSweet) {
    int32_t icon = 0;
    set = true;
    if (pinatajuice::pinatajuiceGetFloatIconsAlpha(juice, kJuiceSweetNSour, &icon) != 0) {
      const float alpha = juice->floaticons.unitsAlpha[icon];
      if (!(alpha == 0.0f)) {
        if (alpha == 1.0f || !(alpha < 1.0f) || (juice->props & kJuiceSweetNSour) == 0) {
          set = false;
        }
      }
    }
  } else if (mode == kModeSour) {
    set = true;
  }
  const uint32_t properties = juice->props;
  if (set) {
    const uint32_t changed = properties | kJuiceSweetNSour;
    if (changed == properties) {
      return;
    }
    juice->props = changed;
    if (live::liveSessionInstIsHosting(0u) == 0) {
      return;
    }
    avatar::avatarInst_s* owner = juice->avatar;
    if (owner->scene == nullptr) {
      return;
    }
    pinatajuice::pinatajuiceNetSyncSendProperty(owner, changed);
    return;
  }
  const uint32_t changed = properties & ~kJuiceSweetNSour;
  if (changed == properties) {
    return;
  }
  juice->props = changed;
  if (live::liveSessionInstIsHosting(0u) == 0) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, changed);
}
DETIP_NATIVE(sub_8238A688, entityBodyPinataSweetNSourMeter_meUpdateEffects);

// The meter's value, the sum of its events' values; a change marks the instance (the actor its callers pass) dirty for
// net sync. The loop reads the list's end and its block size again each time round, as the original does.
void entityBodyPinata_meRecalcSweetNSourMeterValue(avatar::avatarInst_s* inst, entityBodyPinataSweetNSourMeter_s* meter) {
  uint8_t* event = meter->events.base;
  const int32_t previous = meter->value;
  meter->value = 0;
  for (; event < meter->events.top.get(); event += meter->events.blockSize) {
    meter->value += EventAt(event)->value;
  }
  if (previous != meter->value) {
    AsObj(inst)->_netsync.actualDirtyFlags |= 1u;
  }
}
DETIP_NATIVE(sub_8238A7A0, entityBodyPinata_meRecalcSweetNSourMeterValue);

// A new meter event (its value from the pinata's tag, unless overrideValue is not 32000) first cancels the newest events
// of the other sign, then what is left of it, kept within what takes the meter to 0 and 10, goes on the list with the
// event's timer.
void entityBodyPinata_meFixupEventList(avatar::avatarInst_s* actor, entityBodyPinataSweetNSourMeter_s* meter, uint32_t eventId, int32_t overrideValue) {
  int32_t value = support::supportPinataSweetNSourMeterGetEventValue(TagOf(actor), eventId);
  const int32_t timer = support::supportPinataSweetNSourMeterGet()->header.eventTimes[eventId];  // supportPinataSweetNSourMeterGetEventTimer
  if (overrideValue != kOwnValue) {
    value = overrideValue;
  }
  const int32_t meterValue = meter->value;
  const int32_t meterSign = meterValue < 0 ? -1 : 1;
  const int32_t valueSign = value < 0 ? -1 : 1;
  if (meterSign != valueSign && meterValue != 0) {
    while (value != 0 && meter->events.top != meter->events.base) {
      entityBodyPinataMeterEvent_s* last = EventAt(meter->events.top.get() - meter->events.blockSize);
      const int32_t eventValue = last->value;
      const int32_t eventSize = eventValue < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(eventValue)) : eventValue;
      const int32_t valueSize = value < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(value)) : value;
      if (eventSize < valueSize) {
        value = static_cast<int32_t>(static_cast<uint32_t>(eventValue) + static_cast<uint32_t>(value));
        last->value = 0;
      } else {
        last->value = static_cast<int32_t>(static_cast<uint32_t>(eventValue) + static_cast<uint32_t>(value));
        value = 0;
      }
      if (last->value == 0) {
        ds::dsList2RemoveBlock(&meter->events, last);
      }
    }
  }
  entityBodyPinata_meRecalcSweetNSourMeterValue(actor, meter);
  const int32_t current = meter->value;
  const int32_t lowest = static_cast<int32_t>(0u - static_cast<uint32_t>(current));
  const int32_t highest = static_cast<int32_t>(static_cast<uint32_t>(kValueHighest) - static_cast<uint32_t>(current));
  if (value < lowest) {
    value = lowest;
  } else if (value > highest) {
    value = highest;
  }
  if (value == 0) {
    return;
  }
  auto* event = static_cast<entityBodyPinataMeterEvent_s*>(ds::dsList2Insert(&meter->events));
  event->timer = static_cast<float>(timer);
  event->eventId = static_cast<int32_t>(eventId);
  event->value = value;
  entityBodyPinata_meRecalcSweetNSourMeterValue(actor, meter);
}
DETIP_NATIVE(sub_8238A800, entityBodyPinata_meFixupEventList);

// entityBodyPinataSweetNSourMeter_Serialise(stream, meter): the sweet n sour meter (80 bytes): its events (an id, a
// value and a timer each), initialised, its value, its trail (whose effect a read clears), its mode and whether it is
// disabled. Returns 1.
int32_t entityBodyPinataSweetNSourMeter_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataSweetNSourMeter_s* meter) {
  using namespace serialise;
  SetSize<entityBodyPinataSweetNSourMeter_s>(stream);
  ds::dsList2_s* events = &meter->events;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, events, sizeof(entityBodyPinataMeterEvent_s), "sweetNSourMeterEvents"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, events, block)) {
    entityBodyPinataMeterEvent_s* event = EventAt(block);
    RWIntLeaveSuccess(stream, &event->eventId, "eventId");
    RWInt(stream, &event->value, "value");
    RWFloat(stream, &event->timer, "timer");
  }
  RWBool(stream, &meter->initialised, "initialised");
  RWInt(stream, &meter->value, "value");
  support::supportAvatarTrail_s* trail = &meter->trail;
  SerialiseMember(stream, trail, "trail", kNodeTrail, 1, [&] {
    SetSize<support::supportAvatarTrail_s>(stream);
    if (stream->streamType == kStreamRead) {
      trail->effect = nullptr;
    }
  });
  RWIntLeaveSuccess(stream, &meter->currentMode, "currentMode");
  RWBool(stream, &meter->disabled, "disabled");
  RWIntLeaveSuccess(stream, &meter->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_8238A980, entityBodyPinataSweetNSourMeter_Serialise);

}  // namespace detip::native::entity
