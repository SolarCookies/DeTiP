// entity_body_pinata_happymeter, native: the pinata body's happy meter: its events and their time, its value and mode,
// the body flags and blend shapes it drives, the tears of a sad pinata, and its save.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/support/support_pinata_sweet.h"
#include "game/pinataactor/pinataactor_accessory.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

constexpr int32_t kValueLimit = 13;  // the meter's value runs from -13 to 13
constexpr int32_t kModeNone = 7;     // no mode range holds the value

// The body flags the meter's mode sets (+1142 to +1148): the first three at modes up to 0, 1 and 2, the fourth at mode
// 3, the last three from modes 4, 5 and 6.
constexpr uint32_t kFlagModeFirst = 102;
constexpr uint32_t kFlagSimpleMood = 2;     // +0x412: the body only shows happy or sad
constexpr uint32_t kFlagMeterCleared = 11;  // +0x41B: the meter's value is held at 0
constexpr uint32_t kFlagTakesEvents = 13;   // +0x41D
constexpr uint32_t kFlagEventsLocked = 77;  // +0x45D

constexpr uint32_t kPlayerStatHappyMax = 9217;  // an adult is always happiest
constexpr uint32_t kPlayerStatEventsA = 9032;   // both set: no events are taken
constexpr uint32_t kPlayerStatEventsB = 9129;
constexpr uint32_t kBonusHappiness = 3;         // statsAvatarAccessory_Bonus_e
constexpr uint32_t kMaturityAdult = 2;

constexpr int32_t kCalloutSad = 97;
constexpr int32_t kCalloutHappy = 98;
constexpr int32_t kCalloutTears = 142;
constexpr int32_t kModeHappiest = 6;
constexpr int32_t kHelperIconHappiest = 13;  // the juice's float icon priority a happiest helper shows
constexpr uint32_t kPropertyHappiest = 0x08000000;
constexpr uint32_t kMsgHappyMeterMode = 540;

constexpr float kSadHealth = 0.25f;     // the health a pinata at the lowest mode is made ill with
constexpr uint32_t kSickReason = 12;
constexpr float kTwelfth = std::bit_cast<float>(0x3DAAAAABu);  // 1 / 12 (8216171C)

constexpr uint32_t kNodeTrail = 9057;   // the trail structure

// Special tags whose simple mood events turn round.
bool IsTurnedTag(int32_t tag) {
  return tag == 39 || tag == 40 || tag == 32;
}

// The magnitude of a value (the original's branch on its sign, the most negative value kept).
int32_t Magnitude(int32_t value) {
  return value < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(value)) : value;
}

// An event of the meter's list by its address.
entityBodyPinataMeterEvent_s* EventAt(uint8_t* block) {
  return reinterpret_cast<entityBodyPinataMeterEvent_s*>(block);
}

// The newest event of a list, the list's top less a block.
entityBodyPinataMeterEvent_s* LastEvent(ds::dsList2_s* events) {
  return EventAt(events->top.get() - events->blockSize);
}

// A float's bits are not all zero (the original tests the word, so -0.0 counts as set).
bool IsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

}  // namespace

// The happy meter's value summed again from its events; a change marks the instance dirty for net sync (bit 0).
void entityBodyPinata_meRecalcHappyMeterValue(avatar::avatarInst_s* inst, entityBodyPinataHappyMeter_s* meter) {
  const int32_t previous = meter->value;
  meter->value = 0;
  for (uint8_t* block = meter->events.base; block < meter->events.top.get(); block += meter->events.blockSize) {
    meter->value += EventAt(block)->value;
  }
  if (previous == meter->value) {
    return;
  }
  AsObj(inst)->_netsync.actualDirtyFlags |= 1u;
}
DETIP_NATIVE(sub_82387310, entityBodyPinata_meRecalcHappyMeterValue);

// An event added to the meter (32000 asks for the event's own value): a value against the meter's sign first eats the
// latest events of the other sign, a sad value with the wildcard parameters runs shorter; what is left, kept within the
// meter's range, joins the list with its time.
static void meFixupEventList(avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value) {
  const int32_t own = support::supportPinataHappyMeterGetEventValue(TagOf(actor), event);
  int32_t time = support::supportPinataHappyMeterGetWorkspace()->db.eventTimes[event];
  if (value == kOwnValue) {
    value = own;
  }
  const entityBodyPinataWildcardParams_s* wildcard = meter->wildcardParams;
  if (value < 0 && wildcard != nullptr) {
    const float timeFloat = static_cast<float>(time);
    time = fpu::ConvertToInt32TowardZero(timeFloat / wildcard->sadEventTimeDivisor);
  }
  const int32_t base = meter->value;
  const int32_t baseSign = base < 0 ? -1 : 1;
  const int32_t valueSign = value < 0 ? -1 : 1;
  if (baseSign != valueSign && base != 0) {
    while (value != 0 && meter->events.top != meter->events.base) {
      entityBodyPinataMeterEvent_s* last = LastEvent(&meter->events);
      const int32_t latest = last->value;
      if (Magnitude(latest) < Magnitude(value)) {
        value += latest;
        last->value = 0;
      } else {
        last->value = latest + value;
        value = 0;
      }
      if (last->value == 0) {
        ds::dsList2RemoveBlock(&meter->events, last);
      }
    }
  }
  entityBodyPinata_meRecalcHappyMeterValue(actor, meter);
  const int32_t now = meter->value;
  const int32_t high = kValueLimit - now;
  const int32_t low = -kValueLimit - now;
  if (value < low) {
    value = low;
  } else if (value > high) {
    value = high;
  }
  if (value == 0) {
    return;
  }
  auto* block = static_cast<entityBodyPinataMeterEvent_s*>(ds::dsList2Insert(&meter->events));
  block->timer = static_cast<float>(time);
  block->eventId = static_cast<int32_t>(event);
  block->value = value;
  entityBodyPinata_meRecalcHappyMeterValue(actor, meter);
}
DETIP_NATIVE(sub_82387720, meFixupEventList);

// The body's mode flags from the happy meter's mode: the first three set up to modes 0, 1 and 2, the fourth at mode 3,
// the last three from modes 4, 5 and 6.
static void meSetModeFlags(avatar::avatarInst_s* actor) {
  entityBodyPinataInst_s* body = BodyOfActor(actor);
  const int32_t mode = entityBodyPinataHappyMeterGetMode(body);
  Flag(body, kFlagModeFirst + 0) = mode <= 0 ? 1 : 0;
  Flag(body, kFlagModeFirst + 1) = mode <= 1 ? 1 : 0;
  Flag(body, kFlagModeFirst + 2) = mode <= 2 ? 1 : 0;
  Flag(body, kFlagModeFirst + 3) = mode == 3 ? 1 : 0;
  Flag(body, kFlagModeFirst + 4) = mode >= 4 ? 1 : 0;
  Flag(body, kFlagModeFirst + 5) = mode >= 5 ? 1 : 0;
  Flag(body, kFlagModeFirst + 6) = mode >= 6 ? 1 : 0;
}
DETIP_NATIVE(sub_823874D0, meSetModeFlags);

// The meter's blend shapes weighted by its value: a happy value weights the happy shapes by a twelfth of it and clears
// the sad ones, a sad value the other way round.
static void meWretchedTick(avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter) {
  // native only: the cheat Always Happy (game/cheats) shows the face of a full meter.
  const int32_t base = cheats::cheatsStaysHappy(BodyOfActor(actor)) ? kValueLimit : meter->value;
  if (base == 0) {
    return;
  }
  ds::dsList2_s* weighted = base > 0 ? &meter->happyBlendShapes : &meter->sadBlendShapes;
  ds::dsList2_s* cleared = base > 0 ? &meter->sadBlendShapes : &meter->happyBlendShapes;
  auto weigh = [actor](ds::dsList2_s* list, float weight) {
    for (uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
      model::modelInst_s* model = actor->_model.draw;
      if (model != nullptr) {
        model::modelInstGetBlendShapeWeights(model)[*reinterpret_cast<const int32_t*>(block)] = weight;
      }
    }
  };
  const float weight = std::fabs(static_cast<float>(base) * kTwelfth);
  weigh(weighted, weight);
  if (!(cleared->base < cleared->top)) {
    return;
  }
  weigh(cleared, 0.0f);
}
DETIP_NATIVE(sub_823875A0, meWretchedTick);

// entityBodyPinataHappyMeterTick(body, meter): on this box, the latest event's time runs down (unless the mode holds it)
// and each time it runs out the event's value moves one towards 0, the event going at 0; then the mode flags, the blend
// shapes, the tears trail, a fall to the lowest mode making the pinata ill, the mode change message, the hired helper's
// icon and the juice's top happiness property.
void entityBodyPinataHappyMeterTick(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const int32_t previousMode = meter->currentMode;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (IsLocal(actor)) {
    if (meter->events.top != meter->events.base && ui::uiTutorialGetFrozen() == 0) {
      entityBodyPinataMeterEvent_s* last = LastEvent(&meter->events);
      const entityBodyPinataMeterMode_s& modeEntry = meter->modeTable->modes[previousMode];
      if (modeEntry.holdsEvents == 0 && IsSet(last->timer)) {
        if (RunDown(last->timer, actor) == 0.0f) {
          const int32_t value = last->value;
          if (value > 0) {
            last->value = value - 1;
          } else if (value < 0) {
            last->value = value + 1;
          }
          const int32_t now = last->value;
          if (now == 0) {
            ds::dsList2RemoveBlock(&meter->events, last);
          } else {
            const float full = static_cast<float>(support::supportPinataHappyMeterGetWorkspace()->db.eventTimes[last->eventId]);
            last->timer = full;
            const entityBodyPinataWildcardParams_s* wildcard = meter->wildcardParams;
            if (now < 0 && wildcard != nullptr) {
              last->timer = full / wildcard->sadEventTimeDivisor;
            }
          }
        }
      }
      entityBodyPinata_meRecalcHappyMeterValue(actor, meter);
    }
  }
  if (Flag(body, kFlagMeterCleared) != 0) {
    meter->value = 0;
  }
  meSetModeFlags(actor);
  meWretchedTick(actor, meter);
  const bool sad = entityBodyPinataHappyMeterGetMode(BodyOfActor(actor)) <= 1;
  if (meter->isCrying == 0) {
    if (sad) {
      avatar::avatarCalloutExec(&actor->_callout, kCalloutTears, support::meCreateEmittersCalloutCallback, nullptr, actor, reinterpret_cast<avatar::avatarInst_s*>(&meter->trail));
      meter->isCrying = 1;
    }
  } else if (!sad) {
    meter->isCrying = 0;
    support::supportAvatarTrailRelease(actor, &meter->trail);
  }
  float sick = 0.0f;
  if (entityBodyPinataHappyMeterGetMode(BodyOfActor(actor)) == 0 && actor->_pinata.isMature == 0 && support::supportPinataMsg_Send_GetSick(actor, &sick) == 0) {
    support::supportPinataMsg_Send_SetHealth(actor, kSadHealth, kSickReason, 0u);
  }
  const int32_t mode = entityBodyPinataHappyMeterGetMode(body);
  if (mode != previousMode) {
    entityMsgHappyMeterMode_s msg{};
    msg.msg.id = kMsgHappyMeterMode;
    msg.oldMode = previousMode;
    msg.newMode = mode;
    SendMsg(actor, &msg.msg);
    meter->currentMode = mode;
  }
  if (support::supportPinataTagIsHiredHelp(TagOf(actor)) != 0 && mode == kModeHappiest && juice->floaticons.highestPriority < kHelperIconHappiest) {
    juice->floaticons.highestPriority = kHelperIconHappiest;
  }
  const int32_t value = entityBodyPinataHappyMeterGetValue(body);
  const uint32_t properties = juice->props;
  if (value == kValueLimit) {
    const uint32_t changed = properties | kPropertyHappiest;
    if (changed == properties) {
      return;
    }
    juice->props = changed;
    if (live::liveSessionInstIsHosting(0u) != 0 && juice->avatar->scene != nullptr) {
      pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, changed);
    }
    return;
  }
  const uint32_t changed = properties & ~kPropertyHappiest;
  if (changed == properties) {
    return;
  }
  juice->props = changed;
  if (live::liveSessionInstIsHosting(0u) != 0) {
    pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, changed);
  }
}
DETIP_NATIVE(sub_82386B90, entityBodyPinataHappyMeterTick);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, value): an event for the happy meter (32000 for its own value)
// of a wild animal or a hired helper that takes them, unless the player's stats or the meter hold events back; a body
// that only knows happy or sad has the special tags' events turned round. The happy or sad callout follows.
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value) {
  if (Flag(body, kFlagTakesEvents) == 0 || Flag(body, kFlagEventsLocked) != 0) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kPlayerStatEventsA, player::playerInstGetCurrentPlayer()) != 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kPlayerStatEventsB, player::playerInstGetCurrentPlayer()) != 0) {
    return;
  }
  if (ui::uiTutorialGetReleased() != 0 || meter->locked != 0) {
    return;
  }
  avatar::avatarInst_s* actor = ActorOf(body);
  if (meter->initialised == 0) {
    return;
  }
  const int32_t mode = ModeOf(actor);
  if (mode == static_cast<int32_t>(kActorModeWild)) {
    if (support::supportPinataTagIsPest(TagOf(actor)) != 0 || meter->disabled != 0) {
      return;
    }
  } else if (mode != static_cast<int32_t>(kActorModeResident) || support::supportPinataTagIsHiredHelp(TagOf(actor)) == 0) {
    return;
  }
  const int32_t own = support::supportPinataHappyMeterGetEventValue(TagOf(actor), event);
  if (value == kOwnValue) {
    value = own;
  }
  if (Flag(body, kFlagSimpleMood) != 0 && (event == 0 || event == 1)) {
    const bool turned = IsTurnedTag(TagOf(actor));
    if (event == 1) {
      value = turned ? -1 : 1;
    } else {
      value = turned ? -1 : 0;
    }
  }
  meFixupEventList(actor, meter, event, value);
  if (value > 0) {
    if (IsLocal(actor)) {
      avatar::avatarCalloutExec(&actor->_callout, kCalloutHappy, nullptr, nullptr, actor, actor);
      support::supportPinataAvatarNetSyncCalloutExec(actor, kCalloutHappy);
    }
    return;
  }
  if (value < 0 && IsLocal(actor)) {
    avatar::avatarCalloutExec(&actor->_callout, kCalloutSad, nullptr, nullptr, actor, actor);
    support::supportPinataAvatarNetSyncCalloutExec(actor, kCalloutSad);
  }
}
DETIP_NATIVE(sub_82386EC0, entityBodyPinataAddHappyMeterEvent);

// entityBodyPinataHappyMeterGetMode(body): the happy meter's mode for its value: the last of the seven mode ranges it
// falls in, 7 for none; 0 while the meter is not set up.
int32_t entityBodyPinataHappyMeterGetMode(entityBodyPinataInst_s* body) {
  const int32_t value = entityBodyPinataHappyMeterGetValue(body);
  const entityBodyPinataHappyMeter_s& meter = body->_happyMeter;
  if (meter.initialised == 0) {
    return 0;
  }
  const entityBodyPinataMeterMode_s* modes = meter.modeTable->modes.data();
  int32_t mode = kModeNone;
  for (uint32_t i = 0; i < kMeterModes; ++i) {
    if (!(value < modes[i].min) && !(value > modes[i].max)) {
      mode = static_cast<int32_t>(i);
    }
  }
  return mode;
}
DETIP_NATIVE(sub_82387130, entityBodyPinataHappyMeterGetMode);

// entityBodyPinataHappyMeterGetValue(body): the meter's value: 13 for an adult once the player has the stat for it,
// otherwise its value with the accessories' happiness bonus, kept within -13 and 13.
int32_t entityBodyPinataHappyMeterGetValue(entityBodyPinataInst_s* body) {
  if (cheats::cheatsStaysHappy(body)) {  // native only: the cheat Always Happy (game/cheats)
    return kValueLimit;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kPlayerStatHappyMax, player::playerInstGetCurrentPlayer()) != 0) {
    if (support::supportPinataObjGetMaturity(ActorOf(body)) == kMaturityAdult) {
      return kValueLimit;
    }
  }
  int32_t bonus = pinataactor::pinataactorAccessoryGetBonus(ActorOf(body), kBonusHappiness);
  const int32_t base = body->_happyMeter.value;
  const int32_t low = -kValueLimit - base;
  const int32_t high = kValueLimit - base;
  if (bonus < low) {
    bonus = low;
  } else if (bonus > high) {
    bonus = high;
  }
  return base + bonus;
}
DETIP_NATIVE(sub_82387248, entityBodyPinataHappyMeterGetValue);

// The model's blend shapes sorted into the meter's sad list (names with "SAD") and happy list (names with "HAPPY"), by
// index, until the model has no more.
void entityBodyPinataHappyMeter_meSetupBlendShapeLists(avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter) {
  constexpr int32_t kIndexSize = static_cast<int32_t>(sizeof(int32_t));
  ds::dsList2_s* happy = &meter->happyBlendShapes;
  ds::dsList2ConstructX(happy, kIndexSize, 1, 0);
  ds::dsList2_s* sad = &meter->sadBlendShapes;
  ds::dsList2ConstructX(sad, kIndexSize, 1, 0);
  for (uint32_t index = 0;; ++index) {
    if (actor->_model.draw == nullptr || gl::glModelBlendShapeGetWeightNameFromAbsoluteIndex(actor->_model.draw, index) == nullptr) {
      return;
    }
    model::modelInst_s* model = actor->_model.draw;
    const char* name = model != nullptr ? gl::glModelBlendShapeGetWeightNameFromAbsoluteIndex(model, index) : nullptr;
    const int32_t value = static_cast<int32_t>(index);
    if (std::strstr(name, "SAD") != nullptr) {
      ds::dsList2InsertAndSetBlock(sad, &value);
    } else if (std::strstr(name, "HAPPY") != nullptr) {
      ds::dsList2InsertAndSetBlock(happy, &value);
    }
  }
}
DETIP_NATIVE(sub_82387370, entityBodyPinataHappyMeter_meSetupBlendShapeLists);

// entityBodyPinataHappyMeter_Serialise(stream, meter): the happy meter (132 bytes): its events (an id, a value and a
// timer each), the happy and sad blend shape indices, initialised, its value, whether the pinata cries, its trail (whose
// effect a read clears), its mode and whether it is disabled or locked. The mode fields keep the stream's success as it
// was, as the original's inlined writes do. Returns 1.
int32_t entityBodyPinataHappyMeter_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataHappyMeter_s* meter) {
  using namespace serialise;
  SetSize<entityBodyPinataHappyMeter_s>(stream);
  ds::dsList2_s* events = &meter->events;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, events, sizeof(entityBodyPinataMeterEvent_s), "happyMeterEvents"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, events, block)) {
    entityBodyPinataMeterEvent_s* event = EventAt(block);
    RWIntLeaveSuccess(stream, &event->eventId, "eventId");
    RWInt(stream, &event->value, "value");
    RWFloat(stream, &event->timer, "timer");
  }
  for (ds::dsList2_s* list : {&meter->happyBlendShapes, &meter->sadBlendShapes}) {
    const char* name = list == &meter->happyBlendShapes ? "happyBlendShapeIndexList" : "sadBlendShapeIndexList";
    for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, sizeof(int32_t), name); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
      RWInt(stream, reinterpret_cast<int32_t*>(block), "pShapeIndex");
    }
  }
  RWBool(stream, &meter->initialised, "initialised");
  RWInt(stream, &meter->value, "value");
  RWBool(stream, &meter->isCrying, "isCrying");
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
  RWBool(stream, &meter->locked, "locked");
  return 1;
}
DETIP_NATIVE(sub_823878E0, entityBodyPinataHappyMeter_Serialise);

}  // namespace detip::native::entity
