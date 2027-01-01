// scene_pinata_search_group, native: the group searches: every avatar in range of a class into a list (meFindClose,
// the original's inline copy of the all in range search), and their range tests: fight ability and logical size.

#include <algorithm>
#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/stats/stats_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kNoRadius = 0.0f;                         // 0x8215C724: an unbounded search
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};         // mlVecConstOrigin, 0x820EB760
constexpr scenePinataSearchFlags_s kSearchFlags = {0, 0, 0};  // the search flags every group search tests with, 0x820DA08C
constexpr int32_t kClassAnimals = 0;
constexpr int32_t kClassGroundAnimals = 43;               // the class scenePinataSearchGroupFindAllGroundAnimals lists

constexpr int32_t kLogicalSizeMin = 1;
constexpr int32_t kLogicalSizeMax = 10;

constexpr int32_t kAvatarListBlockSize = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));

// The match a search by class (in the word at classValue) or else by tag (at tagValue) gives meFindClose, as the
// original inlines it: by class unless it is 46, else by tag unless it is 1, else none.
struct Match {
  uint32_t typeOne = 0;
  scenePinataSearchMatchFunc match = nullptr;
  const void* value = nullptr;
};

Match ClassOrTagMatch(const int32_t* classValue, const int32_t* tagValue) {
  Match result;
  const int32_t cls = *classValue;
  if (cls != kScenePinataClassAny) {
    result.typeOne = scenePinataClassType(cls) == 1 ? 1u : 0u;
    result.match = meMatchPinataClass;
    result.value = classValue;
    return result;
  }
  const int32_t tag = *tagValue;
  if (tag == kScenePinataTagAny) {
    return result;
  }
  result.typeOne = scenePinataClassType(support::supportPinataTagClassify(tag)) == 1 ? 1u : 0u;
  result.match = meMatchPinataTag;
  result.value = tagValue;
  return result;
}

// meFindClose with the search flags every group search uses, keeping the closest, into the list. (The original leaves
// 0x820E0000 in the unused register.)
void FindAll(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t typeOne, scenePinataSearchMatchFunc match, const void* matchValue, float radius, float* distance, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list) {
  meFindClose(scene, avatar, pos, typeOne, match, matchValue, &kSearchFlags, 0, radius, distance, 1, extra, extraValue, list);
}

int32_t ClampLogicalSize(int32_t size) {
  if (size < kLogicalSizeMin) {
    return kLogicalSizeMin;
  }
  return std::min(size, kLogicalSizeMax);
}

bool NotEmpty(const ds::dsList2_s* list) {
  return list->base != list->top;
}

// Every avatar of cls anywhere in the scene into the list.
int32_t FindAllOfClass(app::appScene_s* scene, int32_t cls, ds::dsList2_s* list) {
  const int32_t classValue = cls;
  const int32_t tagValue = kScenePinataTagAny;
  ds::dsList2ConstructX(list, kAvatarListBlockSize, 0, 0);
  const Match match = ClassOrTagMatch(&classValue, &tagValue);
  FindAll(scene, nullptr, &kOrigin, match.typeOne, match.match, match.value, kNoRadius, nullptr, nullptr, nullptr, list);
  return NotEmpty(list) ? 1 : 0;
}

}  // namespace

// meIsFightAbilityWithinRange(range, avatar): whether the avatar's fight ability (a byte) lies in the range (a
// scenePinataSearchRange_s).
int32_t meIsFightAbilityWithinRange(void* context, avatar::avatarInst_s* avatar) {
  const auto* const range = static_cast<const scenePinataSearchRange_s*>(context);
  uint8_t ability = 0;
  pinataactor::pinataactorStatsGetFightAbility(avatar, &ability);
  const int32_t value = ability;
  if (value < range->min) {
    return 0;
  }
  return value <= range->max ? 1 : 0;
}
DETIP_NATIVE(sub_82546588, meIsFightAbilityWithinRange);

// meIsInsideLogicalSizeRange(range, avatar): for an avatar with a juice whose stats are open, whether its logical size
// lies outside the range (the test is that way round in the original); 0 otherwise.
int32_t meIsInsideLogicalSizeRange(void* context, avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  if (juice == nullptr) {
    return 0;
  }
  const stats::statsManagerUnit_s* const statsUnit = juice->statsUnit;
  if (statsUnit == nullptr || statsUnit->common == nullptr) {
    return 0;
  }
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(avatar));
  const auto* const range = static_cast<const scenePinataSearchRange_s*>(context);
  if (size < range->min) {
    return 1;
  }
  return size > range->max ? 1 : 0;
}
DETIP_NATIVE(sub_825465D8, meIsInsideLogicalSizeRange);

// scenePinataSearchGroupFindActorsInRangeWithRelativeLogicalSize(scene, avatar, unused x4, smaller, larger, radius,
// unused, list): every avatar within the radius of the avatar whose logical size meIsInsideLogicalSizeRange accepts
// against [size - smaller + 1, size + larger - 1] (each clamped to 1..10) into the list. Retail quirk: that test accepts
// sizes outside the range, so the search lists the avatars whose size is not close to the avatar's. Returns whether
// the list is not empty.
int32_t scenePinataSearchGroupFindActorsInRangeWithRelativeLogicalSize(app::appScene_s* scene, avatar::avatarInst_s* avatar, [[maybe_unused]] uint32_t unused2, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, [[maybe_unused]] uint32_t unused5, int32_t smaller, int32_t larger, float radius, [[maybe_unused]] uint32_t unused8, ds::dsList2_s* list) {
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(avatar));
  scenePinataSearchRange_s range;
  range.min = ClampLogicalSize(size - smaller + 1);
  range.max = ClampLogicalSize(size + larger - 1);
  ds::dsList2ConstructX(list, kAvatarListBlockSize, 0, 0);
  const uint32_t anyType = 0;
  FindAll(scene, avatar, nullptr, 1, meMatchPinataClassType, &anyType, radius, nullptr, meIsInsideLogicalSizeRange, &range, list);
  return NotEmpty(list) ? 1 : 0;
}
DETIP_NATIVE(sub_825460A8, scenePinataSearchGroupFindActorsInRangeWithRelativeLogicalSize);

// scenePinataSearchGroupFindActorsInRangeWithFightAbilityBetween(scene, unused, pos, unused, distance, unused, unused,
// most, radius, list): every avatar of class 0 within the radius of pos whose fight ability lies in [0, most] into the
// list. Returns whether the list is not empty.
int32_t scenePinataSearchGroupFindActorsInRangeWithFightAbilityBetween(app::appScene_s* scene, [[maybe_unused]] uint32_t unused1, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused3, float* distance, [[maybe_unused]] uint32_t unused5, [[maybe_unused]] uint32_t unused6, int32_t most, float radius, ds::dsList2_s* list) {
  scenePinataSearchRange_s range;
  range.max = most;
  range.min = 0;
  const int32_t classValue = kClassAnimals;
  const int32_t tagValue = kScenePinataTagAny;
  ds::dsList2ConstructX(list, kAvatarListBlockSize, 0, 0);
  const Match match = ClassOrTagMatch(&classValue, &tagValue);
  FindAll(scene, nullptr, pos, match.typeOne, match.match, match.value, radius, distance, meIsFightAbilityWithinRange, &range, list);
  return NotEmpty(list) ? 1 : 0;
}
DETIP_NATIVE(sub_825461D8, scenePinataSearchGroupFindActorsInRangeWithFightAbilityBetween);

// scenePinataSearchGroupFindAnimalsInRange(scene, unused x5, list): every avatar of class 0 in the scene into the list
// (no radius, despite the name). Returns whether the list is not empty.
int32_t scenePinataSearchGroupFindAnimalsInRange(app::appScene_s* scene, [[maybe_unused]] uint32_t unused1, [[maybe_unused]] uint32_t unused2, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, [[maybe_unused]] uint32_t unused5, ds::dsList2_s* list) {
  return FindAllOfClass(scene, kClassAnimals, list);
}
DETIP_NATIVE(sub_82546318, scenePinataSearchGroupFindAnimalsInRange);

// scenePinataSearchGroupFindAllGroundAnimals(list): every avatar of class 43 in the drawn scene into the list. Returns
// whether the list is not empty. Name proposed. Retail quirk: without a drawn scene the original searches a null
// scene; natively that is the caller's to avoid.
int32_t scenePinataSearchGroupFindAllGroundAnimals(ds::dsList2_s* list) {
  return FindAllOfClass(app::appSceneGetReallyActiveScene(), kClassGroundAnimals, list);
}
DETIP_NATIVE(sub_82546440, scenePinataSearchGroupFindAllGroundAnimals);

}  // namespace detip::native::scene
