// support_pinata_timectrl, native: the time controllers. A controller follows a cycle (a day, as a fraction from 0 to
// 1) through an event list asset, and when the cycle passes an event's start or end it tells its owner (message 11)
// and keeps the event's flag value. Also here: the tag a tag's stats link to, which the source map puts in this file.
//
// The controllers are laid out by supportPinataTimeCtrlLayout_s (support_pinata_msg_types.h); the events are the anim
// events asset's records (game/anim/anim_event_types.h: animEvent_Common_Structure_s and, for the set flag kinds,
// supportPinataTimeCtrlSetFlagEvent_s), the next one the next record.

#include <cstdint>

#include "core/native.h"
#include "game/anim/anim_event_types.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

// The message an owner gets: the cycle, the event, and 0 for its start or 1 for its end.
constexpr uint32_t kMsgTimeEvent = 11;

constexpr const char* kNameLastCycle = "lastCycle";      // 0x82111F74
constexpr const char* kNameEventList = "eventList";      // 0x82149B68
constexpr const char* kNameCycleOffset = "cycleOffset";  // 0x82149B74
constexpr const char* kNameChosen = "chosen";            // 0x82149B80
constexpr const char* kNameOwnerObj = "ownerObj";        // 0x82149B88
constexpr const char* kNameFlags = "flags";              // 0x82114024
constexpr uint32_t kCycleOffsetNodeType = 19;

// The tinker's three upgrade tags and the tags of the upgrades its controller hands out in turn.
constexpr int32_t kTinkerUpgradeFirst = 720;
constexpr int32_t kTinkerUpgradeLast = 722;
constexpr int32_t kUpgradeA = 723;
constexpr int32_t kUpgradeB = 724;
constexpr int32_t kUpgradeC = 725;

using Event = anim::animEvent_Common_Structure_s;

// The event after `event`: the next record. The console stepped by its type's size in the event type table.
const Event* NextEvent(const Event* event) {
  return anim::animEventNext(event);
}

// An event of kind 34 or 35 as the set flag event it is.
const anim::animEventExtra_PinataTime_SetFlagDuration_s* AsSetFlag(const Event* event) {
  return &anim::animEventAs<supportPinataTimeCtrlSetFlagEvent_s>(event)->extra;
}

bool SetsFlag(uint32_t kind) {
  return kind == kTimeCtrlSetFlag || kind == kTimeCtrlSetFlagStartEnd;
}

// The cycle moved from `last` to `now` across `time`: forward past it, or round the end of the cycle past it. Only the
// comparisons the original makes, so a NaN falls as it does there.
bool Crossed(float last, float now, float time) {
  if (now == last) {
    return false;
  }
  if (now > last) {
    return !(time < last) && time < now;
  }
  return !(time < last) || time < now;
}

// The owner told of an event's start (0) or end (1).
void TellOwner(supportPinataTimeCtrlLayout_s* ctrl, const Event* event, float now, uint32_t end) {
  obj::objInst_s* const owner = ctrl->owner;
  if (owner == nullptr) {
    return;
  }
  supportPinataMsgAnimationEvent_s msg{};
  obj::objMsgInit(&msg.head, kMsgTimeEvent);
  msg.cycle = now;
  msg.unknown_08 = 0;
  msg.event = event;
  msg.end = end;
  obj::objInstSendMsg(owner, &msg.head);
}

// A cycle wrapped into 0 to 1.
float WrapCycle(float cycle) {
  if (cycle < 0.0f) {
    cycle += 1.0f;
  }
  if (!(cycle < 1.0f)) {
    cycle -= 1.0f;
  }
  return cycle;
}

// The garden's clock runs (its enableTime).
uint32_t GardenClockRunning(const garden::gardenMain_s* garden) {
  return garden::gardenMainGetClock(garden)->enableTime;
}

}  // namespace

// supportPinataTimeCtrl_meCheckEvent(ctrl, unused, event, now): the event's start and end tested against the cycle's
// move from the last update to now. Each one passed sets the event's flag (a set flag event at its start, a start and
// end event at both) and tells the owner. Nonzero when either was passed. Retail quirk: a flag past the five writes
// past the controller.
uint32_t supportPinataTimeCtrl_meCheckEvent(supportPinataTimeCtrl_s* ctrl, uint32_t /*unused*/, const anim::animEvent_Common_Structure_s* event, float now) {
  supportPinataTimeCtrlLayout_s* const layout = AsTimeCtrlLayout(ctrl);
  bool started = false;
  if (Crossed(layout->lastCycle, now, event->cycle)) {
    started = true;
    if (SetsFlag(event->eventId)) {
      layout->flags[static_cast<uint32_t>(AsSetFlag(event)->flagId)] = AsSetFlag(event)->set;
    }
    TellOwner(layout, event, now, 0u);
  }
  bool ended = false;
  const float end = event->cycleEnd;
  if (!(end == 0.0f) && Crossed(layout->lastCycle, now, end)) {
    ended = true;
    if (event->eventId == kTimeCtrlSetFlagStartEnd) {
      layout->flags[static_cast<uint32_t>(AsSetFlag(event)->flagId)] = AsSetFlag(event)->setOut;
    }
    TellOwner(layout, event, now, 1u);
  }
  return started || ended ? 1u : 0u;
}
DETIP_NATIVE(sub_825A4ED8, supportPinataTimeCtrl_meCheckEvent);

// supportPinataTimeCtrlCatchUp(ctrl, unused, mode, now): every event checked against a move to now, while the garden's
// clock runs. Mode 0 checks every event, mode 1 only those whose type or own flags have bit 0 (caught up on a load), any
// other mode none.
void supportPinataTimeCtrlCatchUp(supportPinataTimeCtrl_s* ctrl, uint32_t /*unused*/, uint32_t mode, float now) {
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  const Event* event = AsTimeCtrlLayout(ctrl)->events;
  const uint32_t running = GardenClockRunning(garden);
  uint32_t kind = event->eventId;
  while (kind != 0) {
    if (running != 0) {
      bool check = mode < 1;
      if (mode == 1) {
        const uint32_t kindFlags = kind < anim::kAnimEventTypes ? anim::kAnimEventTypeTable[kind].flags : 0u;
        check = ((static_cast<uint32_t>(event->flags) | kindFlags) & 1u) != 0;
      }
      if (check) {
        supportPinataTimeCtrl_meCheckEvent(ctrl, 0u, event, now);
      }
    }
    event = NextEvent(event);
    kind = event->eventId;
  }
}
DETIP_NATIVE(sub_825A5098, supportPinataTimeCtrlCatchUp);

// supportPinataTimeCtrlInit(ctrl, aid, owner): a controller on the event list asset, told to owner, at cycle 0 and
// caught up on the events flagged for it.
void supportPinataTimeCtrlInit(supportPinataTimeCtrl_s* ctrl, const char* aid, void* owner) {
  supportPinataTimeCtrlLayout_s* const layout = AsTimeCtrlLayout(ctrl);
  layout->events = static_cast<const Event*>(asset::assetManOpen(aid));
  layout->owner = static_cast<obj::objInst_s*>(owner);
  layout->offset = 0.0f;
  layout->lastCycle = 0.0f;
  supportPinataTimeCtrlAlloc(ctrl, 0.0f);
}
DETIP_NATIVE(sub_825A5178, supportPinataTimeCtrlInit);

// supportPinataTimeCtrlTick(ctrl, step): the cycle moved by step from the offset, every event checked against the move
// while the garden's clock runs, and the cycle kept.
void supportPinataTimeCtrlTick(supportPinataTimeCtrl_s* ctrl, float step) {
  supportPinataTimeCtrlLayout_s* const layout = AsTimeCtrlLayout(ctrl);
  const Event* event = layout->events;
  if (event == nullptr) {
    return;
  }
  const float now = WrapCycle(layout->offset + step);
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden != nullptr) {
    const uint32_t running = GardenClockRunning(garden);
    while (event->eventId != 0) {
      if (running != 0) {
        supportPinataTimeCtrl_meCheckEvent(ctrl, 0u, event, now);
      }
      event = NextEvent(event);
    }
  }
  layout->lastCycle = now;
}
DETIP_NATIVE(sub_825A51D8, supportPinataTimeCtrlTick);

// supportPinataTimeCtrlAlloc(ctrl, offset): the cycle moved by offset from the controller's offset, caught up on the
// events flagged for it (mode 1), and kept. (The name is the IDA database's; the code only moves the cycle.)
void supportPinataTimeCtrlAlloc(supportPinataTimeCtrl_s* ctrl, float time) {
  supportPinataTimeCtrlLayout_s* const layout = AsTimeCtrlLayout(ctrl);
  const float now = WrapCycle(layout->offset + time);
  supportPinataTimeCtrlCatchUp(ctrl, 0u, 1u, now);
  layout->lastCycle = now;
}
DETIP_NATIVE(sub_825A52B0, supportPinataTimeCtrlAlloc);

// The start of the set flag event (kind 34 or 35) of flag 0 whose start value is `value`, written to out (name guessed;
// the helpers' work day asks). Zero when the list has none.
uint32_t supportPinataTimeCtrl_meGetEventTime(supportPinataTimeCtrl_s* ctrl, uint32_t /*unused*/, int32_t value, float* out) {
  const Event* event = AsTimeCtrlLayout(ctrl)->events;
  uint32_t kind = event->eventId;
  while (kind != 0) {
    if (SetsFlag(kind) && AsSetFlag(event)->flagId == 0 && AsSetFlag(event)->set == value) {
      *out = event->cycle;
      return 1;
    }
    event = NextEvent(event);
    kind = event->eventId;
  }
  return 0;
}
DETIP_NATIVE(sub_825A5328, supportPinataTimeCtrl_meGetEventTime);

// supportPinataTimeCtrl_Serialise(stream, ctrl): the cycle, the event list asset, the offset (as a structure), the
// owner and the five flags.
int32_t supportPinataTimeCtrl_Serialise(serialise::serialiseStream_s* stream, supportPinataTimeCtrl_s* ctrl) {
  supportPinataTimeCtrlLayout_s* const layout = AsTimeCtrlLayout(ctrl);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataTimeCtrlLayout_s)));
  serialise::RWFloat(stream, &layout->lastCycle, kNameLastCycle);
  void* events = const_cast<Event*>(layout->events.get());
  serialise::serialiseStreamRW_AssetPointerX(stream, &events, kNameEventList);
  layout->events = static_cast<const Event*>(events);
  float* const offset = &layout->offset;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, offset, kNameCycleOffset, kCycleOffsetNodeType, 0u) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*offset)));
    serialise::RWFloat(stream, offset, kNameChosen);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else {
    if (stream->streamType == serialise::kStreamRead) {
      *offset = 0.0f;
    }
    stream->success = 0;
  }
  serialise::RWPointer(stream, &layout->owner, kNameOwnerObj);
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1u);
  for (int32_t& flag : layout->flags) {
    serialise::RWBool(stream, &flag, kNameFlags);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0u);
  return 1;
}
DETIP_NATIVE(sub_825A53A8, supportPinataTimeCtrl_Serialise);

// supportPinataTag_meGetLinkedTag(tag, stats): the tag a tag's stats link to, for the classes that have one (5, 16, 17,
// 25 and 36), or the null tag. The tinker's three upgrade tags (720 to 722) become the tinker controller's next upgrade,
// and a linked tag whose assets are missing counts as none (name guessed).
int32_t supportPinataTag_meGetLinkedTag(int32_t tag, const stats::statsCommon_s* stats) {
  // The tag each kind's stats name as what tinkering turns it into.
  int32_t linked = 0;
  switch (supportPinataTagClassify(tag)) {
    case 5:
      linked = stats::StatsAs<stats::statsAvatarBifPlant_s>(stats)->tinkeredInTo;
      break;
    case 16:
      linked = stats::StatsAs<stats::statsAvatarFlowerHead_s>(stats)->tinkeredInTo;
      break;
    case 17:
      linked = stats::StatsAs<stats::statsAvatarFruit_s>(stats)->tinkeredInTo;
      break;
    case 25:
      linked = stats::StatsAs<stats::statsAvatarProduce_s>(stats)->tinkeredInTo;
      break;
    case 36:
      linked = stats::StatsAs<stats::statsAvatarVegetable_s>(stats)->tinkeredInTo;
      break;
    default:
      return kTagNull;
  }
  if (linked >= kTinkerUpgradeFirst && linked <= kTinkerUpgradeLast) {
    scene::sceneControlObjInst_s* const controller = supportPinataSceneGetTinkerController();
    if (controller != nullptr) {
      const int32_t upgrade = entity::entitySceneControlPinataTinkerGetLastDinoBoneTinkered(controller);
      linked = upgrade == kUpgradeA ? kUpgradeB : (upgrade == kUpgradeB ? kUpgradeC : kUpgradeA);
    }
  }
  if (linked != kTagNull && supportPinataTagIsUsable(linked) == 0) {
    return kTagNull;
  }
  return linked;
}
DETIP_NATIVE(sub_825A55B0, supportPinataTag_meGetLinkedTag);

// supportPinataTag_meGetLinkedTagOfTag(tag): supportPinataTag_meGetLinkedTag with the tag's own stats; the null tag when
// it has none (name guessed). Retail quirk: a unit without stats is not closed.
int32_t supportPinataTag_meGetLinkedTagOfTag(int32_t tag) {
  stats::statsManagerUnit_s* const unit = StatsOpen(tag);
  if (unit == nullptr || unit->common == nullptr) {
    return kTagNull;
  }
  const int32_t linked = supportPinataTag_meGetLinkedTag(tag, unit->common);
  StatsClose(unit);
  return linked;
}
DETIP_NATIVE(sub_825A5718, supportPinataTag_meGetLinkedTagOfTag);

}  // namespace detip::native::support
