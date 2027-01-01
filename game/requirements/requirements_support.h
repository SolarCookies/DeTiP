#pragma once

// requirements, native: what the native requirements files share (stage 1's rest/rest_requirements.h and the helpers at
// the top of requirements_met.cpp): stepping a test's cursor through a requirement's entries, the repeat counter and
// the tested flag, the active player, the tag groups the entries name, and the target filters.

#include <cstdint>

#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_pending.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::requirements {

inline constexpr int32_t kClassAny = 46;           // the tag class that stands for any
inline constexpr int32_t kResidencyAny = 3;        // a target residency every entry's residency accepts
inline constexpr uint32_t kSizeClassSmall = 2;     // the size class of an object under half size

// The entry at the cursor, the cursor stepped to the next entry of the requirement (the original stepped it past the
// entry's bytes, its type's size).
inline const reqAnimal_Structure_s& StepCursor(const reqAnimal_Structure_s** cursor) {
  const reqAnimal_Structure_s* entry = *cursor;
  *cursor = entry + 1;
  return *entry;
}

// The entry after entry.
inline const reqAnimal_Structure_s* NextEntry(const reqAnimal_Structure_s* entry) {
  return entry + 1;
}

// The evaluator's repeat counter counted down when there is one above zero: the test passes.
inline bool CountDownRepeat(const requirementsTestStack_s& stack) {
  int32_t* repeat = stack.repeat;
  if (repeat == nullptr) {
    return false;
  }
  const int32_t count = *repeat;
  if (count <= 0) {
    return false;
  }
  *repeat = count - 1;
  return true;
}

// The evaluator's tested value set to 1, when it passed one.
inline void SetTestedFlag(const requirementsTestStack_s& stack) {
  if (stack.tested != nullptr) {
    *stack.tested = 1;
  }
}

using player::playerInstGetCurrentPlayer;

// The tag group of an aid opened with one more reference, and that reference given back (no null test, as the
// original).
inline support::supportPinataTagGroup_Unit_s* OpenTagGroup(const uint8_t* aid) {
  return support::supportPinataTagGroupOpenAssetEx(aid, 1u);
}

inline void CloseTagGroup(support::supportPinataTagGroup_Unit_s* group) {
  group->referenceCount -= 1;
}

inline bool GroupHasTag(const support::supportPinataTagGroup_Unit_s* group, int32_t tag) {
  return support::supportPinataTagGroupIsTagInGroup(tag, &group->tagGroup, 0xFFFFFFFFu) != 0;
}

inline bool GroupClassHasTag(const support::supportPinataTagGroup_Unit_s* group, int32_t tag) {
  return support::supportPinataTagGroupIsTagInTagClassGroup(tag, &group->tagClassGroup) != 0;
}

inline uint32_t GroupTagCount(const support::supportPinataTagGroup_Unit_s* group) {
  return group->tagGroup.listSize;
}

// The tag of a tag list's block at index (the tag at +4 of each block).
inline int32_t ListTag(const ds::dsList2_s* tags, uint32_t index) {
  const uint8_t* block = tags->base + tags->blockSize * index;
  return *reinterpret_cast<const int32_t*>(block + 4);
}

inline int32_t GroupTag(const support::supportPinataTagGroup_Unit_s* group, uint32_t index) {
  return ListTag(&group->tagGroup, index);
}

// Whether an aid names anything (its 8 bytes not all 0).
inline bool HoldsAid(const uint8_t* aid) {
  uint64_t value = 0;
  for (uint32_t i = 0; i < 8; ++i) {
    value |= aid[i];
  }
  return value != 0;
}

// The size class of an object: small (2) under half its full size, else 1 (a NaN size counts as full). The size is
// the juice's float at +44, which the juice module names health.
inline uint32_t SizeClass(const avatar::avatarInst_s* obj) {
  return avatar::avatarInstGetJuice(obj)->health < 0.5f ? kSizeClassSmall : 1u;
}

// An object's memories.
inline requirementsMemoryUnit_s* MemoryOf(const avatar::avatarInst_s* obj) {
  return avatar::avatarInstGetJuice(obj)->memoryRequirements;
}

}  // namespace detip::native::requirements
