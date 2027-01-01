// requirements_memory, native: what an object remembers of the events it saw (by event, tag, value, level and size),
// counted over all time and this visit, for the requirements that ask about it; the target test that counts on it,
// and the logical and section tests the linker placed here; and a remembered event sent to the session's boxes and a
// received one handled.

#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/obj/obj_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_pending.h"
#include "game/requirements/requirements_support.h"
#include "game/serialise/serialise.h"
#include "game/live/live.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements_net.h"
#include "game/requirements/requirements_net_pending.h"
#include "game/tags/sweet_tags.h"
#include "game/tags/tags_save.h"
#include <cstring>
#include "core/native.h"

namespace detip::native::requirements {

namespace {

// Per event (requirementsEvents_e, 0 to 23), whether it is always remembered: the first word of each 8 byte entry of
// the guest table at 0x820DA804.
constexpr bool kEventAlwaysRemembered[] = {true, true, true, true, true, false, true, true, false, false, false, true, true, true, true, true, true, true, true, true, true, true, true, true};

constexpr int32_t kTagGarden = 131;
constexpr uint32_t kGardenRequirements = 9;
constexpr uint32_t kOwnRequirementIndex = 2;  // the requirement a unit's own mate tags keep
constexpr int32_t kTagOwnMateA = 32;
constexpr int32_t kTagOwnMateB = 29;
constexpr uint32_t kEventRemember18 = 18;
constexpr int32_t kEventEaten = 9;          // requirementsEvents_e: has eaten
constexpr int32_t kTagCheckMemory = 1615;   // the tag requirementsMemoryCheckMemory looks for
constexpr int32_t kKindAlways = 2;

// The entries after a logical test evaluated as one nested requirement by `evaluator` (requirementsMetEntry or
// _requirementsMet), with the test's own target, mode and stack arguments; its percent into nestedPercent.
using Evaluator = int32_t (*)(garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, uint32_t* testedOut, int32_t* repeat);

int32_t NestedRequirementsMet(Evaluator evaluator, garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* nestedPercent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  return evaluator(self, cursor, nestedPercent, depth + 1, section, target, mode, stack.actor, stack.tested, stack.repeat);
}

// The cursor stepped past a logical test's entry; the entry after it.
const reqAnimal_Structure_s* StepLogical(const reqAnimal_Structure_s** cursor) {
  StepCursor(cursor);
  return *cursor;
}

}  // namespace

// requirementsMemoryRememberEvent18(actor, [unused], obj) (name proposed): event 18 remembered for obj by actor.
void requirementsMemoryRememberEvent18(avatar::avatarInst_s* actor, [[maybe_unused]] uint32_t unused, avatar::avatarInst_s* obj) {
  requirementsMemoryRememberEvent(kEventRemember18, obj, actor, 1u);
}
DETIP_NATIVE(sub_82536478, requirementsMemoryRememberEvent18);

// requirementsMemoryAdd(unit, event, tag, value, level, size, state, extra, thisVisit, count): count more of the memory
// (and thisVisit more this visit); a memory not there yet is added.
void requirementsMemoryAdd(requirementsMemoryUnit_s* unit, int32_t eventId, int32_t tag, int32_t value, int32_t level, int32_t size, int32_t state, int32_t extra, uint32_t thisVisit, uint32_t count) {
  requirementsMemorySearch_s search;
  search.size = size;
  search.level = level;
  search.eventId = eventId;
  search.tag = tag;
  search.value = value;
  search.state = state;
  search.extra = extra;
  const ds::dsList_s* list = unit->memory;
  const uint8_t* top = list->top;
  for (uint8_t* memory = list->base; memory < top; memory += list->blockSize) {
    auto* found = reinterpret_cast<requirementsMemory_s*>(memory);
    if (meFindSameMemory(found, &search) != 0) {
      found->count = static_cast<int32_t>(static_cast<uint32_t>(found->count) + count);
      found->thisVisit = static_cast<int32_t>(static_cast<uint32_t>(found->thisVisit) + thisVisit);
      return;
    }
  }
  auto* added = static_cast<requirementsMemory_s*>(ds::dsListInsert(&unit->memory));
  added->eventId = eventId;
  added->tag = tag;
  added->level = level;
  added->size = size;
  added->value = value;
  added->count = static_cast<int32_t>(count);
  added->thisVisit = static_cast<int32_t>(thisVisit);
  added->state = state;
  added->extra = extra;
}
DETIP_NATIVE(sub_82536490, requirementsMemoryAdd);

// requirementsMemoryCopyMemories(src, dst, requirement): every memory of src (only those of events the requirement
// asks about, when there is one) added to dst one count at a time, not as this visit's.
void requirementsMemoryCopyMemories(const requirementsMemoryUnit_s* src, requirementsMemoryUnit_s* dst, const reqAnimal_Structure_s* requirement) {
  const ds::dsList_s* list = src->memory;
  for (const uint8_t* memory = list->base; memory < list->top; memory += list->blockSize) {
    const auto* from = reinterpret_cast<const requirementsMemory_s*>(memory);
    if (requirement != nullptr && requirementsGetIsEventRequirement(requirement, from->eventId, from->tag) == 0) {
      continue;
    }
    for (int32_t copy = 0; copy < from->count; ++copy) {
      requirementsMemoryAdd(dst, from->eventId, from->tag, from->value, from->level, from->size, from->state, from->extra, 0u, 1u);
    }
  }
}
DETIP_NATIVE(sub_82536580, requirementsMemoryCopyMemories);

// requirementsMemoryGetMemoryCount(unit, event, group, tag, class, minValue, minValue2, minSize, state, extra,
// useThisVisit): the count of the memories of event that meCheckOneMemory passes.
int32_t requirementsMemoryGetMemoryCount(const requirementsMemoryUnit_s* unit, int32_t eventId, const support::supportPinataTagGroup_Unit_s* group, int32_t tag, int32_t tagClass, int32_t minValue, int32_t minValue2, int32_t minSize, int32_t state, int32_t extra, uint32_t useThisVisit) {
  const ds::dsList_s* list = unit->memory;
  int32_t total = 0;
  for (const uint8_t* memory = list->base; memory < list->top; memory += list->blockSize) {
    const auto* remembered = reinterpret_cast<const requirementsMemory_s*>(memory);
    if (remembered->eventId != eventId) {
      continue;
    }
    if (meCheckOneMemory(remembered, group, tag, tagClass, minValue, minValue2, minSize, state, extra, useThisVisit) != 0) {
      total = static_cast<int32_t>(static_cast<uint32_t>(remembered->count) + static_cast<uint32_t>(total));
    }
  }
  return total;
}
DETIP_NATIVE(sub_82536638, requirementsMemoryGetMemoryCount);

// requirementsMemoryShouldRememberEvent(event, obj, tag): whether the event is worth remembering for obj: always for
// some events, else when one of the object's 26 requirements (or for the garden, one of its 9) asks about it.
int32_t requirementsMemoryShouldRememberEvent(uint32_t event, avatar::avatarInst_s* obj, int32_t tag) {
  if (kEventAlwaysRemembered[event]) {
    return 1;
  }
  for (uint32_t index = 0; index < kRequirementIndices; ++index) {
    const requirementsManagerUnit_s* unit = avatar::avatarInstGetRequirementsUnit(obj);
    const bool useDefault = avatar::avatarInstGetJuiceOwnerIsMature(obj) == 0 && index == kOwnRequirementIndex && (unit == nullptr || (unit->tag != kTagOwnMateA && unit->tag != kTagOwnMateB));
    const reqAnimal_Structure_s* requirement = useDefault ? static_cast<const reqAnimal_Structure_s*>(requirementsGetWorkspace()->defaultRequirement) : requirementsManagerLookUp(unit, index);
    if (requirementsGetIsEventRequirement(requirement, static_cast<int32_t>(event), tag) != 0) {
      return 1;
    }
  }
  if (avatar::avatarInstGetTag(obj) == kTagGarden) {
    const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    for (uint32_t index = 0; index < kGardenRequirements; ++index) {
      if (requirementsGetIsEventRequirement(garden::gardenMainGetRequirement(garden, index), static_cast<int32_t>(event), tag) != 0) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825366F0, requirementsMemoryShouldRememberEvent);

// requirementsMemoryRememberEvent(event, obj, actor, a) (the IDA name is requirementsMemoryShouldRememberEvent): when
// worth remembering, the event joins the object's pinata juice memories and, for an object of this box, goes to the
// requirements manager too.
void requirementsMemoryRememberEvent(uint32_t event, avatar::avatarInst_s* obj, avatar::avatarInst_s* actor, uint32_t a) {
  if (requirementsMemoryShouldRememberEvent(event, obj, avatar::avatarInstGetTag(actor)) == 0) {
    return;
  }
  pinatajuice::pinatajuiceAddMemory(avatar::avatarInstGetJuice(obj), event, actor, a);
  const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(obj)->_id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  if (local == -1) {
    requirementsManagerSendEvent(event, obj, actor, a);
  }
}
DETIP_NATIVE(sub_825367F8, requirementsMemoryRememberEvent);

// meGetEventCount(memory, count): the memory's count added to count[1] when it is of event count[0].
void meGetEventCount(const requirementsMemory_s* memory, int32_t* count) {
  if (count[0] != memory->eventId) {
    return;
  }
  count[1] = static_cast<int32_t>(static_cast<uint32_t>(memory->count) + static_cast<uint32_t>(count[1]));
}
DETIP_NATIVE(sub_82536870, meGetEventCount);

// meFindSameMemory(memory, search): whether memory is what search describes (a 0 state or extra matches any).
int32_t meFindSameMemory(const requirementsMemory_s* memory, const requirementsMemorySearch_s* search) {
  if (memory->eventId != search->eventId || memory->level != search->level || memory->size != search->size || memory->tag != search->tag || memory->value != search->value) {
    return 0;
  }
  if (search->state != 0 && memory->state != search->state) {
    return 0;
  }
  if (search->extra != 0 && memory->extra != search->extra) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82536898, meFindSameMemory);

// meCheckOneMemory(memory, group, tag, class, minValue, minValue2, minSize, state, extra, useThisVisit): whether the
// memory passes: its tag in the group (or, with no group, the tag itself or of the class), at least minValue (this
// visit's count with useThisVisit), at least minValue2 and minSize, of the state and the extra when given. With a group
// the original also asks whether tag 1 is in it.
int32_t meCheckOneMemory(const requirementsMemory_s* memory, const support::supportPinataTagGroup_Unit_s* group, int32_t tag, int32_t tagClass, int32_t minValue, int32_t minValue2, int32_t minSize, int32_t state, int32_t extra, uint32_t useThisVisit) {
  const int32_t memoryTag = memory->tag;
  if (group != nullptr) {
    if (!GroupHasTag(group, memoryTag) && !GroupHasTag(group, 1)) {
      return 0;
    }
  } else if (memoryTag != tag && support::supportPinataTagClassify(memoryTag) != tagClass) {
    return 0;
  }
  if (minValue != 0) {
    if (useThisVisit == 0) {
      if (minValue > memory->value) {
        return 0;
      }
    } else if (minValue > memory->thisVisit) {
      return 0;
    }
  }
  if (minValue2 != 0 && minValue2 > memory->value) {
    return 0;
  }
  if (minSize != 0 && minSize > memory->size) {
    return 0;
  }
  if (state != 0 && state != memory->state) {
    return 0;
  }
  if (extra != 0 && extra != memory->extra) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82536930, meCheckOneMemory);

// requirementsMemoryUnit_Serialise(stream, unit): the unit's list of memories, each field by field; the results of the
// event, tag, state and variant are not kept, those of the others become the stream's success. Always 1.
int32_t requirementsMemoryUnit_Serialise(serialise::serialiseStream_s* stream, requirementsMemoryUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(requirementsMemoryUnit_s));
  uint8_t* block = ds::dsListSerialiseInitX(stream, &unit->memory, static_cast<int32_t>(sizeof(requirementsMemory_s)), "memory", 0);
  while (block != nullptr) {
    requirementsMemory_s* const memory = reinterpret_cast<requirementsMemory_s*>(block);
    RWIntLeaveSuccess(stream, &memory->eventId, "eventId");
    RWTagLeaveSuccess(stream, &memory->tag, "tag");
    RWInt(stream, &memory->value, "value");
    RWInt(stream, &memory->level, "level");
    RWInt(stream, &memory->size, "size");
    RWInt(stream, &memory->count, "count");
    RWInt(stream, &memory->thisVisit, "thisVisit");
    RWIntLeaveSuccess(stream, &memory->state, "state");
    RWIntLeaveSuccess(stream, &memory->extra, "variant");
    block = ds::dsListSerialiseLoopX(stream, unit->memory, block);
  }
  return 1;
}
DETIP_NATIVE(sub_82536A50, requirementsMemoryUnit_Serialise);

// requirementsMetTargetIsOfType(self, result, cursor, percent, depth, section, target, kind, stack): the test entry met
// when the target is of its tag and fits its other fields, each 0 for any: kind 2 always fits; else its state (the size
// class), its residency (or residency 3), its maturity mask (bit 0 for any), its when (the kind), the actor's residency
// (myResidency, needing an actor) and the target's variant. With an actor, maxEatenToday caps how often the actor may
// remember the type (event 9, class 46, the size class handed over as the state): at the cap or above it fails. 0
// without a target, else the result or 1.
//
// Native only: a mod's sweet is of its base's tag too (sweet_tags.h), for the diets name some sweets one by one.
int32_t requirementsMetTargetIsOfType([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  avatar::avatarInst_s* other = stack.actor;
  const reqAnimal_TargetIsOfType_s& entry = StepCursor(cursor).targetIsOfType;
  if (target == nullptr) {
    return 0;
  }
  const int32_t kind = static_cast<int32_t>(mode);
  const int32_t type = avatar::avatarInstGetTag(target);
  const auto fits = [&] {
    if (type != entry.tag && tags::SweetLike(type) != entry.tag) {
      return false;
    }
    if (kind == kKindAlways) {
      return true;
    }
    const uint32_t size = static_cast<uint32_t>(entry.state);
    if (size != 0 && SizeClass(target) != size) {
      return false;
    }
    const int32_t residency = support::supportPinataObjGetResidency(target);
    const int32_t wantedResidency = entry.residency;
    if (wantedResidency != 0 && residency != wantedResidency && residency != kResidencyAny) {
      return false;
    }
    const uint32_t maturity = entry.maturityMask;
    if ((maturity & 1) == 0 && (support::supportPinataObjGetMaturity(target) & maturity) == 0) {
      return false;
    }
    const int32_t wantedKind = entry.when;
    if (wantedKind != 0 && wantedKind != kind) {
      return false;
    }
    const int32_t otherResidency = entry.myResidency;
    if (otherResidency != 0 && (other == nullptr || support::supportPinataObjGetResidency(other) != otherResidency)) {
      return false;
    }
    const int32_t variant = entry.variant;
    return variant == 0 || static_cast<int32_t>(support::supportPinataAnimalGetVariantType(target)) == variant;
  };
  if (fits()) {
    result = 1;
  }
  const int32_t cap = entry.maxEatenToday;
  if (other == nullptr || result == 0 || cap <= 0) {
    return result;
  }
  const int32_t count = requirementsMemoryGetMemoryCount(MemoryOf(other), kEventEaten, nullptr, type, kClassAny, cap, 0, 0, entry.state, 0, 0u);
  return count < cap ? result : 0;
}
DETIP_NATIVE(sub_82536FB0, requirementsMetTargetIsOfType);

// requirementsMetLogicalAnd(self, result, cursor, percent, depth, section, target, mode, stack): the nested requirement
// and the result both met; their percents add up (0 when either fails). The nested entry is a section when the entry
// after this one is of type 7 (stage 1 calls 7 the section begin; the test table has LogicalNot there, and section
// begins are type 3).
int32_t requirementsMetLogicalAnd(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  int32_t nested = 0;
  const uint32_t nestedSection = StepLogical(cursor)->type == kEntryLogicalNot ? 1u : 0u;
  const int32_t met = NestedRequirementsMet(requirementsMetEntry, self, cursor, &nested, depth, nestedSection, target, mode, stack);
  if (met != 0 && result != 0) {
    *percent += nested;
  } else {
    *percent = 0;
  }
  if (result == 0) {
    return 0;
  }
  return met != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82536D50, requirementsMetLogicalAnd);

// requirementsMetLogicalOr(self, result, cursor, percent, depth, section, target, mode, stack): the nested requirement
// or the result met; the higher percent kept.
int32_t requirementsMetLogicalOr(garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  int32_t nested = 0;
  const uint32_t nestedSection = StepLogical(cursor)->type == kEntryLogicalNot ? 1u : 0u;
  const int32_t met = NestedRequirementsMet(requirementsMetEntry, self, cursor, &nested, depth, nestedSection, target, mode, stack);
  if (met != 0 && nested > *percent) {
    *percent = nested;
  }
  if (result != 0) {
    return 1;
  }
  return met != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82536E00, requirementsMetLogicalOr);

// requirementsMetLogicalNot(self, result, cursor, percent, depth, section, target, mode, stack): the nested requirement
// not met; the percent then is 100 less the nested one.
int32_t requirementsMetLogicalNot(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  int32_t nested = 0;
  StepLogical(cursor);
  const int32_t notMet = NestedRequirementsMet(requirementsMetEntry, self, cursor, &nested, depth, 0, target, mode, stack) == 0 ? 1 : 0;
  if (notMet != 0) {
    *percent = 100 - nested;
  }
  return notMet;
}
DETIP_NATIVE(sub_82536EA0, requirementsMetLogicalNot);

// requirementsMetSectionBegin(self, result, cursor, percent, depth, section, target, mode, stack): the section up to its
// end entry evaluated by _requirementsMet; its percent added when it is met.
int32_t requirementsMetSectionBegin(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  int32_t nested = 0;
  StepLogical(cursor);
  const int32_t met = NestedRequirementsMet(_requirementsMet, self, cursor, &nested, depth, 1, target, mode, stack);
  if (met != 0) {
    *percent += nested;
  }
  return met;
}
DETIP_NATIVE(sub_82536F20, requirementsMetSectionBegin);

// requirementsMetSectionEnd(self, result, cursor, ...): the end of a section: the result so far, unchanged.
int32_t requirementsMetSectionEnd([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  StepLogical(cursor);
  return result;
}
DETIP_NATIVE(sub_82536F98, requirementsMetSectionEnd);

// requirementsMemoryCheckMemory(obj): whether the object remembers event 9 of tag 1615 in group 46 in state 1 at least
// once; 0 for an object that is no animal (its class at +136 set).
int32_t requirementsMemoryCheckMemory(avatar::avatarInst_s* obj) {
  if (avatar::avatarInstGetClass(obj) != 0) {
    return 0;
  }
  const int32_t count = requirementsMemoryGetMemoryCount(MemoryOf(obj), kEventEaten, nullptr, kTagCheckMemory, kClassAny, 0, 0, 0, 1, 0, 0u);
  return count >= 1 ? 1 : 0;
}
DETIP_NATIVE(sub_82546010, requirementsMemoryCheckMemory);

namespace {

constexpr uint32_t kNetGameIdBits = 21;         // a message starts with a game id of 21 bits
constexpr uint32_t kNetPackEvent = 0x2B0;       // the pinata packs (0x83DBE370 + offset): the event
constexpr uint32_t kNetPackCount = 0x1B0;       // and its count
constexpr uint32_t kNetPackMemoryEvent = 0x1D0;
constexpr uint32_t kMsgMemoryEvent = 151;
constexpr int32_t kNetEventWholeMemory = 9;     // the event that carries a whole memory

// The patchup callback: once the remembering object's other avatar exists, the event remembered (as
// requirementsMemoryRememberEvent18 takes it: the found avatar, then the object waiting).
void RememberOnceFound(avatar::avatarInst_s* avatar, [[maybe_unused]] const obj::gameIdComplete_s* id, void* userData) {
  requirementsMemoryRememberEvent18(avatar, 0, static_cast<avatar::avatarInst_s*>(userData));
}

}  // namespace

// requirementsMemorySendEvent(obj, event): a memory event of the object sent to every member of the session (message
// 151): its id and the event.
void requirementsMemorySendEvent(avatar::avatarInst_s* obj, uint32_t event) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &obj->objectInstance._id.complete, 0, 1);
  uint32_t packed = event;
  const net::netPackInst_s* pack = net::netPackPinataGetPack(kNetPackMemoryEvent);
  net::netPackInstCompressTo(pack, buffer, &packed, 0, kNetGameIdBits);
  requirementsSendToSessionMembers(kMsgMemoryEvent, buffer, pack->sizeInBits + kNetGameIdBits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82536300, requirementsMemorySendEvent);

// requirementsMemoryHandleEventMsg(actor, msg, offset): a received event: its event and count, then the other avatar's
// id (remembered now when it exists, else once it does) or, for event 9, a whole memory added to the actor's when it
// remembers such events. Answers 0 (the original leaves its callees' r3).
uint32_t requirementsMemoryHandleEventMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  net::netPackPinataMemory_s memory;
  std::memset(&memory, 0, sizeof(memory));
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), nullptr, buffer, nullptr, offset);
  uint32_t event = 0;
  uint32_t count = 0;
  const net::netPackInst_s* eventPack = net::netPackPinataGetPack(kNetPackEvent);
  const net::netPackInst_s* countPack = net::netPackPinataGetPack(kNetPackCount);
  net::netPackInstCompressFrom(eventPack, buffer, &event, 0, kNetGameIdBits);
  const uint32_t countBit = eventPack->sizeInBits + kNetGameIdBits;
  net::netPackInstCompressFrom(countPack, buffer, &count, 0, countBit);
  const uint32_t restBit = countPack->sizeInBits + countBit;
  obj::gameIdComplete_s id{};
  avatar::avatarInst_s* owner = nullptr;
  if (static_cast<int32_t>(event) != kNetEventWholeMemory) {
    net::netPackCommonAvatarFrom(buffer, &id, restBit, 1);
    owner = game::gameIdFindOwner(&id, 1, 1);
  } else {
    net::netPackPinataCompressMemoryFrom(buffer, &memory, restBit);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  if (owner != nullptr) {
    requirementsMemoryRememberEvent(event, actor, owner, count);
    return 0;
  }
  if (static_cast<int32_t>(event) != kNetEventWholeMemory) {
    game::gameIdPatchupAddTask(&id, nullptr, RememberOnceFound, actor);
    return 0;
  }
  if (requirementsMemoryShouldRememberEvent(static_cast<uint32_t>(kNetEventWholeMemory), actor, static_cast<int32_t>(memory.tag)) == 0) {
    return 0;
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(actor->_teamData));
  requirementsMemoryAdd(juice->memoryRequirements, kNetEventWholeMemory, static_cast<int32_t>(memory.tag), static_cast<int32_t>(memory.field08), static_cast<int32_t>(memory.field0C), static_cast<int32_t>(memory.field10), static_cast<int32_t>(memory.field1C), static_cast<int32_t>(memory.field20), 1, count);
  return 0;
}
DETIP_NATIVE(sub_82536130, requirementsMemoryHandleEventMsg);

}  // namespace detip::native::requirements
