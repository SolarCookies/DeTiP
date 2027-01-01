// requirements_met, native: whether an object meets a requirement, the evaluator, and the requirement tests it calls
// through its test table for each entry of a requirement's data.
//
// A test is called as test(self, result, cursor, percent, depth, section, target, mode) with the evaluator's stack
// arguments (requirements.h); requirementsMet(self, requirement, target, mode, actor, repeat) starts the evaluation.
// The tests stage 1 keeps in scene_main_pinata_construct.cpp are pending (requirements_pending.h).

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <vector>

#include "game/asset/asset.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_pending.h"
#include "game/requirements/requirements_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "core/native.h"

namespace detip::native::requirements {

namespace {

constexpr float kOneTwentyFourth = std::bit_cast<float>(0x3D2AAAABu);  // 0x821612BC: 1 / 24
constexpr float kSecondsPerDay = 86400.0f;                             // 0x821611B0
constexpr float kSunrise = 6.0f;                                       // 0x821319B0
constexpr float kSunset = 18.0f;                                       // 0x8212B3E0

// The search flags requirementsMetGetClosestInGarden hands meFindClose (the guest constant at 0x820DA098: attribute
// 0x800, in the garden).
constexpr scene::scenePinataSearchFlags_s kGardenSearch = {0x800, scene::kSearchLocationGarden, 0};

constexpr uint32_t kModeAny = 2;             // the evaluator's mode in which a target passes on its tag alone
constexpr int32_t kEventEaten = 9;           // requirementsEvents_e: has eaten
constexpr uint32_t kAutoStatTestsLow = 11;   // the auto player stat of the tests a species was seen to pass, types 0 to 31
constexpr uint32_t kAutoStatTestsHigh = 12;  // and of types 32 on
constexpr uint32_t kJustForFunLevel = 9999;         // the level of the just for fun mode's own player
constexpr uint32_t kJustForFunCredits = 999999999;  // 0x3B9AC9FF: its credits
constexpr uint32_t kFilterWeight = 0x04000000;      // the scene filter's flag for an entry that counts by weight
constexpr uint32_t kLookUpEnter = 1;                // the requirement index an object enters the garden by
constexpr uint32_t kOwnRequirementIndex = 2;
constexpr int32_t kTagOwnMateA = 32;
constexpr int32_t kTagOwnMateB = 29;
constexpr uint32_t kAidTextSize = 128;
constexpr char kTwoStrings[] = "%s%s";  // 0x82111144

// The test of each entry type (funcList, 0x8213C608: 8 bytes an entry, the test first).
constexpr requirementsTestFunc kTests[kEntryTypes] = {
    nullptr,
    meTimeIsBetween,
    meDoesNotJustComeIn,
    requirementsMetSectionBegin,
    requirementsMetSectionEnd,
    requirementsMetLogicalAnd,
    requirementsMetLogicalOr,
    requirementsMetLogicalNot,
    scene::meGardenSurfaceCoverMultipleTagGroup,
    mePlayerHasAttainedLevel,
    requirementsMetTargetIsOfType,
    requirementsMetTargetIsLogicallySmaller,
    requirementsMetTargetIsLogicallyLarger,
    requirementsMetTargetIsOfClass,
    meGardenContainsTagGroup,
    mePlayerPoints,
    mePlayerHasAward,
    mePlayerHasCredits,
    meActorHasEatenRequiredAmountOfAvatars,
    meGardenHasEnoughSpace,
    meInsertRequirementAsset,
    meAnimalHasAccessory,
    meAnimalCheckEvents,
    meGameTimeReached,
    meGamePlayTimeReached,
    scene::meGardenSurfaceCoverSingle,
    scene::meGardenValue,
    scene::meGardenSurfaceCoverMultiple,
    scene::mePlayerHasEvent,
    requirementsMetTargetIsOfTagGroup,
    mePlayerHasAwardFilter,
    scene::mePlayerHasStat,
    scene::meAnimalGeneratorFlagSet,
    meLocalPlayerPoints,
    meLocalPlayerHasAttainedLevel,
    scene::mePlayerIsClient,
    meLocalPlayerHasCredits,
    meLocalGamePlayTimeReached,
    scene::meCurrentGardenIsOfType,
    scene::meDummy,
    OnlineGamePlayTimeReached,
    scene::CouchSocialGamePlayTimeReached,
    scene::SelfIsOfTag,
    scene::LearntTrick,
};

// The tests requirementsCompare runs, by entry type (funcList_0, 0x8213C768): the ones that can tell how much more one
// requirement asks.
constexpr requirementsTestFunc kCompareTests[kEntryTypes] = {
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    scene::meGardenSurfaceCoverMultipleTagGroup,
    mePlayerHasAttainedLevel,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    meGardenContainsTagGroup,
    mePlayerPoints,
    nullptr,
    mePlayerHasCredits,
    meActorHasEatenRequiredAmountOfAvatars,
    meGardenHasEnoughSpace,
    nullptr,
    nullptr,
    meAnimalCheckEvents,
    nullptr,
    nullptr,
    scene::meGardenSurfaceCoverSingle,
    nullptr,
    scene::meGardenSurfaceCoverMultiple,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    meLocalPlayerPoints,
    meLocalPlayerHasAttainedLevel,
    scene::mePlayerIsClient,
    meLocalPlayerHasCredits,
    meLocalGamePlayTimeReached,
    scene::meCurrentGardenIsOfType,
    nullptr,
    OnlineGamePlayTimeReached,
    scene::CouchSocialGamePlayTimeReached,
    nullptr,
    nullptr,
};

// The type of each tag class (ClassTypes, 0x820D36F0): 1 for the first three, 2 for the fourth, 3 for the rest.
constexpr uint32_t kClassTypes[45] = {1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3};

// The comparison of a "type, value" entry: type 0 passes below the value, type 1 at or above it, others fail.
int32_t CompareAgainst(uint32_t type, uint32_t have, uint32_t value) {
  if (type < 1) {
    return have < value ? 1 : 0;
  }
  if (type == 1) {
    return have >= value ? 1 : 0;
  }
  return 0;
}

// slw: value shifted left by the low six bits of amount, 0 from 32 on.
uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) != 0 ? 0u : value << (amount & 0x1F);
}

// Whether tag is in an entry's tag group or that group's classes, or else in the entry's other tag group when it
// names one.
bool EntryTagGroupHasTag(const uint8_t* tagGroup, const uint8_t* otherTagGroup, int32_t tag) {
  support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(tagGroup);
  const bool found = GroupHasTag(group, tag) || GroupClassHasTag(group, tag);
  CloseTagGroup(group);
  if (found) {
    return true;
  }
  if (!HoldsAid(otherTagGroup)) {
    return false;
  }
  support::supportPinataTagGroup_Unit_s* other = OpenTagGroup(otherTagGroup);
  const bool inOther = GroupHasTag(other, tag);
  CloseTagGroup(other);
  return inOther;
}

// Whether the target passes the filters the target entries share (each 0 for any; a target of residency 3 passes any
// residency, maturity bit 0 passes any), but there must be an actor. Target is a TargetIsOfType, TargetIsOfClass or
// TargetIsOfTagGroup entry: its state (the size class), residency, maturity mask, when (the mode) and myResidency.
template <typename Target>
bool TargetPasses(const Target& filter, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor) {
  const uint32_t size = static_cast<uint32_t>(filter.state);
  if (size != 0 && SizeClass(target) != size) {
    return false;
  }
  const int32_t residency = support::supportPinataObjGetResidency(target);
  const int32_t wanted = filter.residency;
  if (wanted != 0 && residency != wanted && residency != kResidencyAny) {
    return false;
  }
  if ((filter.maturityMask & 1) == 0 && (support::supportPinataObjGetMaturity(target) & filter.maturityMask) == 0) {
    return false;
  }
  const int32_t entryMode = filter.when;
  if (entryMode != 0 && entryMode != static_cast<int32_t>(mode)) {
    return false;
  }
  if (actor == nullptr) {
    return false;
  }
  const int32_t actorResidency = filter.myResidency;
  return actorResidency == 0 || support::supportPinataObjGetResidency(actor) == actorResidency;
}

// The actor's memories of having eaten, of the state, no extra, all time.
int32_t CountEaten(const avatar::avatarInst_s* actor, int32_t tag, int32_t tagClass, int32_t minValue, uint32_t state) {
  return requirementsMemoryGetMemoryCount(MemoryOf(actor), kEventEaten, nullptr, tag, tagClass, minValue, 0, 0, static_cast<int32_t>(state), 0, 0u);
}

// Whether player is the just for fun mode's own player (its tutorial player while that mode runs), which counts as the
// highest level with unlimited credits.
bool IsJustForFunPlayer(const player::playerInst_s* player) {
  return player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player;
}

// An entry's count type folding one tag's count into the total: 0 adds it, 1 counts the tags present, 2 keeps the
// largest, others leave the total.
int32_t FoldCount(uint32_t countType, int32_t total, int32_t count) {
  if (countType < 1) {
    return count + total;
  }
  if (countType == 1) {
    return count != 0 ? total + 1 : total;
  }
  if (countType < 3 && total < count) {
    return count;
  }
  return total;
}

// scenePinataCount_meCountSceneObjects for a GardenContainsTagGroup entry: its state, residency, maturity and value,
// then its level, size and owner and three more (the accessory tag or 1, whether to count what avatars carry, and a
// last flag).
int32_t CountSceneObjects(const reqAnimal_GardenContainsTagGroup_s* entry, int32_t tag, const requirementsCountFilter_s& filter, uint32_t accessory, uint32_t onAvatar, uint32_t last) {
  const scene::scenePinataSearchFlags_s flags = {filter.flags, filter.where, filter.unknown_08};
  return scene::scenePinataCount_meCountSceneObjects(1, tag, kClassAny, &flags, entry->state, entry->residency, entry->maturity, entry->value, entry->level, entry->size, entry->owner, accessory, onAvatar, last);
}

// The play time played against an entry's hours and minutes counted in seconds: passes at or past it, with percent 100.
// Sets the tested flag before it compares.
int32_t PlayTimeReached(const requirementsTestStack_s& stack, const reqAnimal_GamePlayTimeReached_s& entry, int32_t* percent, float played) {
  const float time = played;
  const uint32_t minutes = entry.hours * 60 + entry.minutes;
  const float seconds = static_cast<float>(minutes) * 60.0f;
  SetTestedFlag(stack);
  if (!(time < seconds)) {
    *percent = 100;
    return 1;
  }
  return 0;
}

// The requirement of an object's index: the default one for index 2 unless the object keeps its own (its params' flag,
// or a unit of tag 29 or 32).
const reqAnimal_Structure_s* ObjectRequirement(const avatar::avatarInst_s* obj, uint32_t index) {
  const requirementsManagerUnit_s* unit = avatar::avatarInstGetRequirementsUnit(obj);
  if (avatar::avatarInstGetJuiceOwnerIsMature(obj) == 0 && index == kOwnRequirementIndex && (unit == nullptr || (unit->tag != kTagOwnMateA && unit->tag != kTagOwnMateB))) {
    return requirementsGetWorkspace()->defaultRequirement;
  }
  return requirementsManagerLookUp(unit, index);
}

}  // namespace

// The tag requirementsMetFromTag evaluates for (g_requirementsMetFromTagTag, 0x82BA6ED4), 1 otherwise.
int32_t& requirementsMetFromTagTag() {
  static int32_t tag = 1;
  return tag;
}

// requirementsGetLoctextKey(type) (read inline in the original): the name of an entry's test (RequirementsIdStrings,
// 0x82BA6ED8), the key of its lines in the requirement texts; null for a type past the last test.
const char* requirementsGetLoctextKey(uint32_t type) {
  return type < kEntryTypes ? kRequirementTestNames[type] : nullptr;
}

// requirementsMet(self, requirement, target, mode, actor, repeat): whether self meets the requirement (a pointer to
// its data); one without data is met.
int32_t requirementsMet(garden::gardenMain_s* self, const reqAnimal_Structure_s* requirement, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, int32_t* repeat) {
  if (cheats::cheatsRequirementMet(requirement)) {  // native only: the cheats Always Visit, Always Reside, Always Romanceable (game/cheats)
    return 1;
  }
  const reqAnimal_Structure_s* cursor = requirement;
  int32_t percent = 0;
  if (requirement == nullptr || requirement->type == 0) {
    return 1;
  }
  uint32_t tested = 0;
  return _requirementsMet(self, &cursor, &percent, 0, 0, target, mode, actor, &tested, repeat);
}
DETIP_NATIVE(sub_82537ED0, requirementsMet);

// requirementsExist(tag, index): whether the requirements manager of tag has requirement index.
int32_t requirementsExist(int32_t tag, uint32_t index) {
  int32_t exists = 0;
  requirementsManagerUnit_s* unit = requirementsManagerOpen(tag);
  if (unit != nullptr) {
    if (requirementsManagerLookUp(unit, index) != nullptr) {
      exists = 1;
    }
    --unit->refCount;
  }
  return exists;
}
DETIP_NATIVE(sub_82537F50, requirementsExist);

// requirementsMetFromTag(self, tag, index, target, actor): whether self meets requirement index of the tag's
// requirements manager; met when the tag has none. The tag is kept in requirementsMetFromTagTag while it is evaluated.
int32_t requirementsMetFromTag(garden::gardenMain_s* self, int32_t tag, uint32_t index, avatar::avatarInst_s* target, avatar::avatarInst_s* actor) {
  requirementsManagerUnit_s* unit = requirementsManagerOpen(tag);
  if (unit == nullptr) {
    return 1;
  }
  const reqAnimal_Structure_s* requirement = requirementsManagerLookUp(unit, index);
  requirementsMetFromTagTag() = tag;
  const int32_t met = requirementsMet(self, requirement, target, 0, actor, nullptr);
  requirementsMetFromTagTag() = 1;
  --unit->refCount;
  return met;
}
DETIP_NATIVE(sub_82537FB8, requirementsMetFromTag);

// meDoesNotJustComeIn(self, result, cursor): an 8 byte entry that never passes.
int32_t meDoesNotJustComeIn([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  StepCursor(cursor);
  return 0;
}
DETIP_NATIVE(sub_825383B8, meDoesNotJustComeIn);

// mePlayerPoints(self, result, cursor): the highest score compared against the entry's points.
int32_t mePlayerPoints([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerPoints_s& entry = StepCursor(cursor).playerPoints;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  return CompareAgainst(static_cast<uint32_t>(entry.operatorOption), player::playerInstGetHighestScore(), entry.points);
}
DETIP_NATIVE(sub_825383D0, mePlayerPoints);

// meLocalPlayerPoints(self, result, cursor): the active player's points (none while it has no points block) compared
// against the entry's value, as mePlayerPoints. Retail quirk: the player is never tested for null.
int32_t meLocalPlayerPoints([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerPoints_s& entry = StepCursor(cursor).playerPoints;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* active = playerInstGetCurrentPlayer();
  const uint32_t points = player::playerInstGetPointsBlock(active) != 0 ? player::playerInstGetPoints(active) : 0;
  return CompareAgainst(static_cast<uint32_t>(entry.operatorOption), points, entry.points);
}
DETIP_NATIVE(sub_82538450, meLocalPlayerPoints);

// mePlayerHasCredits(self, result, cursor): type 1 passes when the highest credits reach the value, type 0 when the
// lowest credits are at most the entry's credits.
int32_t mePlayerHasCredits([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasCredits_s& entry = StepCursor(cursor).playerHasCredits;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t type = static_cast<uint32_t>(entry.operatorOption);
  if (type < 1) {
    return entry.credits >= player::playerInstGetLowestCredits() ? 1 : 0;
  }
  if (type == 1) {
    return player::playerInstGetHighestCredits() >= entry.credits ? 1 : 0;
  }
  return 0;
}
DETIP_NATIVE(sub_82538770, mePlayerHasCredits);

// meTimeIsBetween(self, result, cursor, percent): passes when the garden's time of day lies between the entry's two
// hours, over midnight when the first is later; result is returned otherwise. Sets the tested flag either way.
int32_t meTimeIsBetween([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_TimeIsBetween_s& entry = StepCursor(cursor).timeIsBetween;
  const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  const float end = (entry.before * kOneTwentyFourth) * kSecondsPerDay;
  const float start = (entry.after * kOneTwentyFourth) * kSecondsPerDay;
  const float time = pinata::pinataClockStateGetSecondsOfDay(garden::gardenMainGetClockState(garden));
  bool between;
  if (start > end) {
    between = !(time < start) || time < end;
  } else {
    between = !(time < start) && time < end;
  }
  if (between) {
    *percent = 100;
    result = 1;
  }
  SetTestedFlag(stack);
  return result;
}
DETIP_NATIVE(sub_82538D28, meTimeIsBetween);

// mePlayerHasAttainedLevel(self, result, cursor, percent): passes when the highest level reaches the entry's, with
// percent 100 per level past it plus one; result is returned otherwise. Sets the tested flag.
int32_t mePlayerHasAttainedLevel([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasAttainedLevel_s& entry = StepCursor(cursor).playerHasAttainedLevel;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t level = static_cast<uint32_t>(entry.level);
  const uint32_t highest = player::playerInstGetHighestLevel();
  if (!(highest < level)) {
    result = 1;
    *percent = static_cast<int32_t>((highest - level + 1) * 100);
  }
  SetTestedFlag(stack);
  return result;
}
DETIP_NATIVE(sub_82538DD0, mePlayerHasAttainedLevel);

// meActorHasEatenRequiredAmountOfAvatars(self, result, cursor): an entry that only passes on a repeat.
int32_t meActorHasEatenRequiredAmountOfAvatars([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  StepCursor(cursor);
  if (CountDownRepeat(stack)) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82538F20, meActorHasEatenRequiredAmountOfAvatars);

// meGardenHasEnoughSpace(self, result, cursor): an entry that always passes and sets the tested flag.
int32_t meGardenHasEnoughSpace([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  StepCursor(cursor);
  SetTestedFlag(stack);
  return 1;
}
DETIP_NATIVE(sub_82538F60, meGardenHasEnoughSpace);

// meInsertRequirementAsset(self, result, cursor, percent, depth, section, target, mode, stack): the requirement of the
// asset the entry names, evaluated in place of the entry: opened, run through _requirementsMet with the test's own
// arguments and closed again.
int32_t meInsertRequirementAsset(garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_InsertRequirementAsset_s& entry = StepCursor(cursor).insertRequirementAsset;
  char name[kAidTextSize];
  asset::assetIdGetNameCopy(name, entry.reqAid);
  const auto* data = static_cast<const reqAnimal_Structure_s*>(asset::assetManOpen(name));
  const reqAnimal_Structure_s* inserted = data;
  const int32_t met = _requirementsMet(self, &inserted, percent, depth, section, target, mode, stack.actor, stack.tested, stack.repeat);
  asset::assetManCloseData(data);
  return met;
}
DETIP_NATIVE(sub_82538F88, meInsertRequirementAsset);

// meAnimalHasAccessory(self, result, cursor, percent): passes when the actor wears the accessory of the entry's tag.
int32_t meAnimalHasAccessory([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_AnimalHasAccessory_s& entry = StepCursor(cursor).animalHasAccessory;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  avatar::avatarInst_s* actor = stack.actor;
  if (actor != nullptr && pinataactor::pinataactorAccessoryHasAccessory(actor, entry.tag) != 0) {
    *percent = 100;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82539028, meAnimalHasAccessory);

// meGamePlayTimeReached(self, result, cursor, percent): passes when the highest play time reaches the entry's hours and
// minutes, counted in seconds. Sets the tested flag before it compares.
int32_t meGamePlayTimeReached([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_GamePlayTimeReached_s& entry = StepCursor(cursor).gamePlayTimeReached;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const uint32_t minutes = entry.hours * 60 + entry.minutes;
  const float seconds = static_cast<float>(minutes) * 60.0f;
  const float played = player::playerInstGetHighestTime();
  SetTestedFlag(stack);
  if (!(played < seconds)) {
    *percent = 100;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825392F0, meGamePlayTimeReached);

// requirementsMetTargetIsOfClass(self, result, cursor, percent, depth, section, target, mode, stack): passes when the
// target is of the entry's class and passes the target filters, or in mode 2 on its class alone; result is
// returned otherwise, 0 without a target. Fails once the actor has eaten the entry's limit of that class.
int32_t requirementsMetTargetIsOfClass([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_TargetIsOfClass_s& entry = StepCursor(cursor).targetIsOfClass;
  if (target == nullptr) {
    return 0;
  }
  const uint32_t targetClass = avatar::avatarInstGetClass(target);
  if (static_cast<int32_t>(targetClass) != entry.tagClass) {
    return result;
  }
  avatar::avatarInst_s* actor = stack.actor;
  int32_t met = result;
  if (mode == kModeAny || TargetPasses(entry, target, mode, actor)) {
    met = 1;
  }
  const int32_t limit = entry.maxEatenToday;
  if (actor == nullptr || met == 0 || limit <= 0) {
    return met;
  }
  if (CountEaten(actor, 1, static_cast<int32_t>(targetClass), limit, static_cast<uint32_t>(entry.state)) < limit) {
    return met;
  }
  return 0;
}
DETIP_NATIVE(sub_82537158, requirementsMetTargetIsOfClass);

// requirementsMetTargetIsOfTagGroup(self, result, cursor, percent, depth, section, target, mode, stack): passes when
// the target's tag is in the entry's tag groups and it passes the target filters and is of the entry's
// variant (0 any), or in mode 2 on its tag alone; result is returned otherwise, 0 without a target. Fails once the
// actor has eaten the entry's limit of the group's usable tags together.
int32_t requirementsMetTargetIsOfTagGroup([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_TargetIsOfTagGroup_s& entry = StepCursor(cursor).targetIsOfTagGroup;
  if (target == nullptr) {
    return 0;
  }
  const int32_t tag = avatar::avatarInstGetTag(target);
  const bool inGroup = EntryTagGroupHasTag(entry.taggroup, entry.altTaggroup, tag);
  avatar::avatarInst_s* actor = stack.actor;
  int32_t met = result;
  if (inGroup) {
    if (mode == kModeAny) {
      met = 1;
    } else if (TargetPasses(entry, target, mode, actor)) {
      const int32_t variant = entry.variant;
      if (variant == 0 || static_cast<int32_t>(support::supportPinataAnimalGetVariantType(target)) == variant) {
        met = 1;
      }
    }
  }
  const int32_t limit = entry.maxEatenToday;
  if (actor == nullptr || met == 0 || limit <= 0) {
    return met;
  }
  support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(entry.taggroup);
  const int32_t count = static_cast<int32_t>(GroupTagCount(group));
  uint32_t eaten = 0;
  for (int32_t index = 0; index < count; ++index) {
    const int32_t groupTag = GroupTag(group, static_cast<uint32_t>(index));
    if (support::supportPinataTagIsUsable(groupTag) == 0) {
      continue;
    }
    eaten += static_cast<uint32_t>(CountEaten(actor, groupTag, kClassAny, 0, static_cast<uint32_t>(entry.state)));
    if (static_cast<int32_t>(eaten) >= limit) {
      met = 0;
      break;
    }
  }
  CloseTagGroup(group);
  return met;
}
DETIP_NATIVE(sub_825372E0, requirementsMetTargetIsOfTagGroup);

// requirementsMetTargetIsLogicallySmaller(self, result, cursor, percent, depth, section, target): passes when the
// target passes the entry's size class, residency (residency 3 passes any) and maturity and is not an animal, or is an
// animal of a logical size below the entry's; result is returned otherwise. Retail quirk: the target is never tested
// for null.
int32_t requirementsMetTargetIsLogicallySmaller([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  const reqAnimal_TargetIsLogicallySmaller_s& entry = StepCursor(cursor).targetIsLogicallySmaller;
  const uint32_t size = static_cast<uint32_t>(entry.state);
  if (size != 0 && SizeClass(target) != size) {
    return result;
  }
  const int32_t residency = support::supportPinataObjGetResidency(target);
  const int32_t wanted = entry.residency;
  if (wanted != 0 && residency != wanted && residency != kResidencyAny) {
    return result;
  }
  if ((entry.maturityMask & 1) == 0 && (support::supportPinataObjGetMaturity(target) & entry.maturityMask) == 0) {
    return result;
  }
  if (avatar::avatarInstGetClass(target) != 0) {
    return 1;
  }
  return static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(target)) < static_cast<int32_t>(entry.smallerThan) ? 1 : result;
}
DETIP_NATIVE(sub_82537570, requirementsMetTargetIsLogicallySmaller);

// requirementsMetTargetIsLogicallyLarger(self, result, cursor, percent, depth, section, target): as the smaller test,
// but the residency must be the entry's exactly and the logical size above the entry's.
int32_t requirementsMetTargetIsLogicallyLarger([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, [[maybe_unused]] const requirementsTestStack_s& stack) {
  const reqAnimal_TargetIsLogicallyLarger_s& entry = StepCursor(cursor).targetIsLogicallyLarger;
  const uint32_t size = static_cast<uint32_t>(entry.state);
  if (size != 0 && SizeClass(target) != size) {
    return result;
  }
  const int32_t wanted = entry.residency;
  if (wanted != 0 && support::supportPinataObjGetResidency(target) != wanted) {
    return result;
  }
  if ((entry.maturityMask & 1) == 0 && (support::supportPinataObjGetMaturity(target) & entry.maturityMask) == 0) {
    return result;
  }
  if (avatar::avatarInstGetClass(target) != 0) {
    return 1;
  }
  return static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(target)) > static_cast<int32_t>(entry.largerThan) ? 1 : result;
}
DETIP_NATIVE(sub_82537650, requirementsMetTargetIsLogicallyLarger);

// meIsReqValidForRecording(type): whether passing an entry of type is worth recording as seen: not the end entry, the
// logical and section entries (3 to 7) or type 44.
int32_t meIsReqValidForRecording(uint32_t type) {
  switch (type) {
    case kEntryEnd:
    case kEntrySectionBegin:
    case kEntrySectionEnd:
    case kEntryLogicalAnd:
    case kEntryLogicalOr:
    case kEntryLogicalNot:
    case kEntryTypes:
      return 0;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_82537728, meIsReqValidForRecording);

// requirementsMetEntry(self, cursor, percent, depth, section, target, mode, actor, testedOut, repeat) (IDA:
// requirementsMet): the one entry at the cursor run through its test. When it was tested for an animal actor, the
// entry's type is recorded in the player's auto stats of the actor's species (stat 11 for types 0 to 31, 12 for the
// rest, a bit per type), so the species' requirement lines show as learned. The tested value goes back through
// testedOut.
int32_t requirementsMetEntry(garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, uint32_t* testedOut, int32_t* repeat) {
  *percent = 0;
  uint32_t tested = 0;
  const uint32_t type = (*cursor)->type;
  const requirementsTestFunc test = kTests[type];
  uint32_t testedType = kEntryTypes;
  int32_t met = 0;
  if (test != nullptr) {
    testedType = type;
    met = test(self, 0, cursor, percent, depth, section, target, mode, requirementsTestStack_s{actor, &tested, repeat});
  }
  if (actor != nullptr && tested != 0 && meIsReqValidForRecording(testedType) != 0 && avatar::avatarInstGetClass(actor) == 0) {
    const int32_t species = avatar::avatarInstGetTag(actor);
    uint32_t stat;
    uint32_t bit;
    if (static_cast<int32_t>(testedType) < 32) {
      bit = ShiftLeftWord(1, testedType);
      stat = kAutoStatTestsLow;
    } else {
      bit = ShiftLeftWord(1, testedType - 32);
      stat = kAutoStatTestsHigh;
    }
    const uint32_t seen = support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, species, playerInstGetCurrentPlayer());
    if ((seen & bit) == 0) {
      support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(stat, species, seen | bit);
    }
  }
  if (testedOut != nullptr) {
    *testedOut = tested;
  }
  return met;
}
DETIP_NATIVE(rex_requirementsMet_82537810, requirementsMetEntry);

// _requirementsMet(self, cursor, percent, depth, section, target, mode, actor, testedOut, repeat): the entries from the
// cursor on run through their tests, each given the result so far, up to the program's end or a section's end entry;
// the last result. Nothing passes while no player plays the garden. *percent starts at 0, and the tested value goes
// back through testedOut. Retail quirk: an entry whose type has no test is never stepped past, as in the original.
int32_t _requirementsMet(garden::gardenMain_s* self, const reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, avatar::avatarInst_s* actor, uint32_t* testedOut, int32_t* repeat) {
  *percent = 0;
  uint32_t tested = 0;
  if (playerInstGetCurrentPlayer() == nullptr) {
    return 0;
  }
  int32_t result = 0;
  uint32_t lastType = kEntryTypes;
  for (;;) {
    const uint32_t type = (*cursor)->type;
    const requirementsTestFunc test = kTests[type];
    if (test != nullptr) {
      lastType = type;
      result = test(self, result, cursor, percent, depth, section, target, mode, requirementsTestStack_s{actor, &tested, repeat});
    }
    const reqAnimal_Structure_s* entry = *cursor;
    if (entry == nullptr || lastType == kEntrySectionEnd || entry->type == 0) {
      break;
    }
  }
  if (testedOut != nullptr) {
    *testedOut = tested;
  }
  return result;
}
DETIP_NATIVE(sub_82537968, _requirementsMet);

// requirementsCompare(self, other, program, depth, section, target, mode, actor) (IDA: _requirementsCompare): whether
// *program asks more than *other. For each entry of *program whose type has a compare test, the entry of that type in
// *other is tested and counts when it passes over 100 percent; when *other has none, the program's own entry is tested
// and counts over 0 percent.
int32_t requirementsCompare(garden::gardenMain_s* self, const reqAnimal_Structure_s* const* other, const reqAnimal_Structure_s* const* program, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, avatar::avatarInst_s* actor) {
  const reqAnimal_Structure_s* otherData = *other;
  int32_t percent = 0;
  uint32_t tested = 0;
  const requirementsTestStack_s stack{actor, &tested, nullptr};
  for (const reqAnimal_Structure_s* entry = *program; entry->type != 0; entry = NextEntry(entry)) {
    const uint32_t type = entry->type;
    if (kCompareTests[type] == nullptr) {
      continue;
    }
    const reqAnimal_Structure_s* match = otherData;
    while (match->type != 0 && match->type != type) {
      match = NextEntry(match);
    }
    if (match->type == 0) {
      match = nullptr;
    }
    percent = 0;
    if (match != nullptr) {
      const reqAnimal_Structure_s* matchCursor = match;
      const int32_t passed = kCompareTests[match->type](self, 0, &matchCursor, &percent, 0, 0, nullptr, 0, stack);
      if (passed != 0 && percent > 100) {
        return 1;
      }
    } else {
      const reqAnimal_Structure_s* entryCursor = entry;
      kCompareTests[entry->type](self, 0, &entryCursor, &percent, 0, 0, nullptr, 0, stack);
      if (percent > 0) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82537A88, requirementsCompare);

// requirementsGetIsEventRequirement(requirement, event, tag): whether the requirement has an AnimalCheckEvents entry of
// the event whose tag group holds tag (or tag 1, or tag's class).
int32_t requirementsGetIsEventRequirement(const reqAnimal_Structure_s* requirement, int32_t eventId, int32_t tag) {
  for (const reqAnimal_Structure_s* entry = requirement; entry != nullptr;) {
    const uint32_t type = entry->type;
    if (type == 0) {
      break;
    }
    const reqAnimal_Structure_s* next = NextEntry(entry);
    if (type == kEntryAnimalCheckEvents) {
      const reqAnimal_AnimalCheckEvents_s& events = entry->animalCheckEvents;
      support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(events.taggroup);
      const bool found = eventId == events.eventId && (GroupHasTag(group, tag) || GroupHasTag(group, 1) || GroupClassHasTag(group, tag));
      if (group != nullptr) {
        CloseTagGroup(group);
      }
      if (found) {
        return 1;
      }
    }
    entry = next;
  }
  return 0;
}
DETIP_NATIVE(sub_82537BE8, requirementsGetIsEventRequirement);

// requirementGetIsItemATargetOf(requirement, tag, skipSmall): whether tag is what a target entry of the requirement
// asks for: TargetIsOfType by its tag, TargetIsOfClass by its class, TargetIsOfTagGroup by its tag groups. With
// skipSmall, entries asking for a small target (size class 2) are left out.
int32_t requirementGetIsItemATargetOf(const reqAnimal_Structure_s* requirement, int32_t tag, uint32_t skipSmall) {
  const auto skipped = [skipSmall](int32_t sizeClass) { return skipSmall != 0 && sizeClass == static_cast<int32_t>(kSizeClassSmall); };
  for (const reqAnimal_Structure_s* entry = requirement; entry != nullptr; entry = NextEntry(entry)) {
    switch (entry->type) {
      case kEntryEnd:
        return 0;
      case kEntryTargetIsOfType: {
        const reqAnimal_TargetIsOfType_s& of = entry->targetIsOfType;
        if (!skipped(of.state) && of.tag == tag) {
          return 1;
        }
        break;
      }
      case kEntryTargetIsOfClass: {
        const reqAnimal_TargetIsOfClass_s& of = entry->targetIsOfClass;
        const int32_t tagClass = support::supportPinataTagClassify(tag);
        if (!skipped(of.state) && of.tagClass == tagClass) {
          return 1;
        }
        break;
      }
      case kEntryTargetIsOfTagGroup: {
        const reqAnimal_TargetIsOfTagGroup_s& of = entry->targetIsOfTagGroup;
        if (!skipped(of.state) && EntryTagGroupHasTag(of.taggroup, of.altTaggroup, tag)) {
          return 1;
        }
        break;
      }
      default:
        break;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82537CF0, requirementGetIsItemATargetOf);

// requirementsMetGetClosestInGarden(obj): the closest pinata of the object's scene that one of its enter requirement's
// GardenContainsTagGroup entries asks for. The entries are tried in turn from one picked at random, each tag of their
// tag groups in turn; null when none is found. Retail quirks: the requirement is never tested for null, and the tag
// groups' references are never given back.
avatar::avatarInst_s* requirementsMetGetClosestInGarden(avatar::avatarInst_s* obj) {
  const reqAnimal_Structure_s* requirement = requirementsManagerLookUp(avatar::avatarInstGetRequirementsUnit(obj), kLookUpEnter);
  app::appScene_s* scene = avatar::avatarInstGetScene(obj);
  if (requirement->type == 0) {
    return nullptr;
  }
  int32_t count = 0;
  for (const reqAnimal_Structure_s* entry = requirement; entry->type != 0; entry = NextEntry(entry)) {
    if (entry->type == kEntryGardenContainsTagGroup) {
      ++count;
    }
  }
  if (count == 0) {
    return nullptr;
  }
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  const float scale = static_cast<float>(count);
  int32_t pick = static_cast<int32_t>((random - 1.0f) * scale);
  const reqAnimal_Structure_s* entry = requirement;
  for (;; entry = NextEntry(entry)) {
    if (entry->type == kEntryGardenContainsTagGroup) {
      const bool picked = pick <= 0;
      --pick;
      if (picked) {
        break;
      }
    }
  }
  const reqAnimal_Structure_s* first = entry;
  do {
    if (entry->type == kEntryGardenContainsTagGroup) {
      const support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(entry->gardenContainsTagGroup.taggroup);
      const uint32_t tags = GroupTagCount(group);
      for (uint32_t index = 0; index < tags; ++index) {
        const int32_t tag = GroupTag(group, index);
        const int32_t tagClass = support::supportPinataTagClassify(tag);
        const uint32_t classType = tagClass == kClassAny ? 0u : kClassTypes[tagClass];
        avatar::avatarInst_s* found = scene::meFindClose(scene, obj, nullptr, classType == 1 ? 1u : 0u, scene::meMatchPinataTag, &tag, &kGardenSearch, 0u, 0.0f, nullptr, 1u, nullptr, nullptr, nullptr);
        if (found != nullptr) {
          return found;
        }
      }
    }
    entry = NextEntry(entry);
    if (entry->type == 0) {
      entry = requirement;
    }
  } while (entry != first);
  return nullptr;
}
DETIP_NATIVE(sub_82538040, requirementsMetGetClosestInGarden);

// requirementsMetResetMemory(obj, index): the memories of the actor that requirement index's AnimalCheckEvents entries
// count are forgotten. Requirement 2 is the default one unless the object keeps its own. Retail quirk: the tag groups'
// references are never given back.
void requirementsMetResetMemory(avatar::avatarInst_s* obj, uint32_t index) {
  const reqAnimal_Structure_s* requirement = ObjectRequirement(obj, index);
  for (const reqAnimal_Structure_s* entry = requirement; entry->type != 0; entry = NextEntry(entry)) {
    if (entry->type != kEntryAnimalCheckEvents) {
      continue;
    }
    const reqAnimal_AnimalCheckEvents_s& events = entry->animalCheckEvents;
    const support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(events.taggroup);
    ds::dsList_s* list = MemoryOf(obj)->memory;
    const int32_t eventId = events.eventId;
    bool removed;
    do {
      removed = false;
      for (uint8_t* memory = list->base; memory < list->top; memory += list->blockSize) {
        const auto* remembered = reinterpret_cast<const requirementsMemory_s*>(memory);
        if (remembered->eventId != eventId) {
          continue;
        }
        if (meCheckOneMemory(remembered, group, 0, kClassAny, events.value, events.level, events.size, events.state, events.variant, static_cast<uint32_t>(events.thisVisit)) != 0) {
          ds::dsListRemoveBlockQuick(list, memory);
          removed = true;
          break;
        }
      }
    } while (removed);
  }
}
DETIP_NATIVE(sub_82538268, requirementsMetResetMemory);

namespace {

// The aids of the requirements that give the player's awards ("aid_reqspinata_pinata_awards_<name>"), by the award's
// place in the player's list. Native only: the original prints and hashes every name each time it asks. An entry holds as
// long as the award there has the name it was made for, so a list that changed or another player's makes it anew.
struct AwardAid {
  char name[sizeof(award::awardId_s::string)] = {};
  uint8_t aid[8] = {};
  bool made = false;
};

const uint8_t* RequirementAidOf(const award::awardId_s& award, size_t place) {
  thread_local std::vector<AwardAid> aids;
  if (place >= aids.size()) {
    aids.resize(place + 1);
  }
  AwardAid& entry = aids[place];
  if (!entry.made || std::strncmp(entry.name, award.string, sizeof(entry.name)) != 0) {
    char text[kAidTextSize];
    asset::assetIdPrintf(text, kTwoStrings, award::kReqsAidPrefix, award.string);
    asset::statsCommonGetStatsAidFromTag(text, entry.aid);
    std::copy(std::begin(award.string), std::end(award.string), entry.name);
    entry.made = true;
  }
  return entry.aid;
}

}  // namespace

// mePlayerHasAward(self, result, cursor, percent): passes when the player has the award the entry's asset id names: an
// award whose requirement (RequirementAidOf) has the same aid. The original also tests the address of the player's award
// list for null, which a player's field never is.
int32_t mePlayerHasAward([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasAward_s& entry = StepCursor(cursor).playerHasAward;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* player = playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  char name[kAidTextSize];
  uint8_t wanted[8];
  asset::assetIdGetNameCopy(name, entry.aidRequirements);
  asset::statsCommonGetStatsAidFromTag(name, wanted);
  const award::awardId_s* const base = player::playerInstGetAwardsBase(player);
  const award::awardId_s* const top = player::playerInstGetAwardsTop(player);
  for (const award::awardId_s* award = base; award < top; ++award) {
    if (std::equal(wanted, wanted + 8, RequirementAidOf(*award, static_cast<size_t>(award - base)))) {
      *percent = 100;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82538518, mePlayerHasAward);

// mePlayerHasAwardFilter(self, result, cursor): passes when at least the entry's number of the player's awards match
// its wildcard pattern as "aid_reqspinata_pinata_awards_<name>".
int32_t mePlayerHasAwardFilter([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasAwardFilter_s& entry = StepCursor(cursor).playerHasAwardFilter;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* player = playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  char awardAid[kAidTextSize];
  int32_t matched = 0;
  const award::awardId_s* previous = nullptr;
  for (;;) {
    const award::awardId_s* top = player::playerInstGetAwardsTop(player);
    const award::awardId_s* found = nullptr;
    for (const award::awardId_s* award = previous != nullptr ? previous + 1 : player::playerInstGetAwardsBase(player); award < top; ++award) {
      asset::assetIdPrintf(awardAid, kTwoStrings, award::kReqsAidPrefix, award->string);
      if (gl::glStringCompareWithExtendedWildcards(awardAid, entry.aidRequirements) == 0) {
        found = award;
        break;
      }
    }
    if (found == nullptr) {
      break;
    }
    previous = found;
    ++matched;
  }
  return matched >= entry.count ? 1 : 0;
}
DETIP_NATIVE(sub_82538640, mePlayerHasAwardFilter);

// meLocalPlayerHasCredits(self, result, cursor): the active player's credits (unlimited for the just for fun mode's
// own player) compared as mePlayerHasCredits: type 0 passes at or below the entry's credits, type 1 at or above them.
int32_t meLocalPlayerHasCredits([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, [[maybe_unused]] int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasCredits_s& entry = StepCursor(cursor).playerHasCredits;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* player = playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  const uint32_t credits = IsJustForFunPlayer(player) ? kJustForFunCredits : player::playerInstGetCredits(player);
  const uint32_t type = static_cast<uint32_t>(entry.operatorOption);
  if (type < 1) {
    return entry.credits >= credits ? 1 : 0;
  }
  if (type == 1) {
    return credits >= entry.credits ? 1 : 0;
  }
  return 0;
}
DETIP_NATIVE(sub_82538800, meLocalPlayerHasCredits);

// meGardenContainsTagGroup(self, result, cursor, percent): passes when the garden holds the entry's number of
// objects of its tag group, or of that and its other tag group carried by avatars, as the entry filters them (in the
// forest, the perimeter, the garden; by weight); result is returned otherwise. *percent is the share of the number
// found, and the tested value is the count when there is one.
int32_t meGardenContainsTagGroup([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  requirementsCountFilter_s filter{};
  filter.flags = 0;
  filter.where = 0;
  filter.unknown_08 = 0;
  const reqAnimal_GardenContainsTagGroup_s& entry = StepCursor(cursor).gardenContainsTagGroup;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  uint32_t where = 0;
  if (entry.inForest != 0) {
    where |= 1;
  }
  if (entry.inPerimeter != 0) {
    where |= 2;
  }
  if (entry.inGarden != 0) {
    where |= 4;
  }
  filter.where = where;
  if (entry.weight != 0) {
    filter.flags |= kFilterWeight;
  }
  if (asset::assetDbExists(entry.taggroup) == 0) {
    return 0;
  }
  support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(entry.taggroup);
  uint32_t count = static_cast<uint32_t>(meCountNumObjectsUpToLimit(&entry, filter, &group->tagGroup, static_cast<int32_t>(GroupTagCount(group)), entry.number));
  int32_t met = result;
  if (static_cast<int32_t>(count) >= entry.number) {
    met = 1;
  } else if (HoldsAid(entry.altTaggroup)) {
    support::supportPinataTagGroup_Unit_s* other = OpenTagGroup(entry.altTaggroup);
    count += static_cast<uint32_t>(meCountNumObjectsOnAvatar(&entry, filter, &other->tagGroup, GroupTagCount(other)));
    if (static_cast<int32_t>(count) >= entry.number) {
      met = 1;
    }
    CloseTagGroup(other);
  }
  const uint32_t share = count * 100;
  *percent = static_cast<int32_t>(share);
  const int32_t number = entry.number;
  if (number > 0) {
    *percent = static_cast<int32_t>(share) / number;
  }
  if (stack.tested != nullptr && count != 0) {
    *stack.tested = count;
  }
  CloseTagGroup(group);
  return met;
}
DETIP_NATIVE(sub_825388E0, meGardenContainsTagGroup);

// meCountNumObjectsUpToLimit(entry, filter, tags, count, limit): the objects of the garden matching a
// GardenContainsTagGroup entry for the first count tags of a tag group's tags, folded by the entry's count type and
// stopped once the total reaches limit. A tag the garden's tag cache has none of counts 0, and a client leaves out the
// crates still on their way. The original also copies the tag group's aid string, which nothing reads.
int32_t meCountNumObjectsUpToLimit(const reqAnimal_GardenContainsTagGroup_s* entry, requirementsCountFilter_s filter, const ds::dsList2_s* tags, int32_t count, int32_t limit) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  garden::gardenMainUpdateGardenTagTableCache(garden);
  char name[kAidTextSize];
  asset::assetIdGetNameCopy(name, entry->taggroup);
  int32_t total = 0;
  for (int32_t index = 0; index < count; ++index) {
    const int32_t tag = ListTag(tags, static_cast<uint32_t>(index));
    int32_t found = 0;
    if (tag == 1 || garden::gardenMainGetTagCached(garden, tag) != 0) {
      found = CountSceneObjects(entry, tag, filter, static_cast<uint32_t>(entry->accessoryTag), 0, 0);
      if (live::liveSessionInstIsClient(0u) != 0) {
        int32_t pending = 0;
        const ds::dsList2_s* crates = garden::gardenMainGetPendingCrates(garden);
        if (crates != nullptr) {
          const auto* top = reinterpret_cast<const garden::gardenPendingCrate_s*>(static_cast<const uint8_t*>(crates->top));
          for (const auto* crate = reinterpret_cast<const garden::gardenPendingCrate_s*>(static_cast<const uint8_t*>(crates->base)); crate < top; ++crate) {
            if (crate->tag == tag) {
              ++pending;
            }
          }
        }
        found -= pending;
        found = std::max(found, 0);
      }
    }
    total = FoldCount(static_cast<uint32_t>(entry->countType), total, found);
    if (total >= limit) {
      break;
    }
  }
  return total;
}
DETIP_NATIVE(sub_82538AB8, meCountNumObjectsUpToLimit);

// meCountNumObjectsOnAvatar(entry, filter, tags, count): as meCountNumObjectsUpToLimit, but the objects avatars carry,
// for every one of the count tags.
int32_t meCountNumObjectsOnAvatar(const reqAnimal_GardenContainsTagGroup_s* entry, requirementsCountFilter_s filter, const ds::dsList2_s* tags, uint32_t count) {
  int32_t total = 0;
  for (uint32_t index = 0; index < count; ++index) {
    const int32_t tag = ListTag(tags, index);
    total = FoldCount(static_cast<uint32_t>(entry->countType), total, CountSceneObjects(entry, tag, filter, 1, 1, 0));
  }
  return total;
}
DETIP_NATIVE(sub_82538C40, meCountNumObjectsOnAvatar);

// meLocalPlayerHasAttainedLevel(self, result, cursor, percent): passes when the active player's level (9999 for the
// just for fun mode's own player) reaches the entry's, with percent 100 per level past it plus one; result
// is returned otherwise. Sets the tested flag. Retail quirk: with no player the level is read through null.
int32_t meLocalPlayerHasAttainedLevel([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_PlayerHasAttainedLevel_s& entry = StepCursor(cursor).playerHasAttainedLevel;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* player = playerInstGetCurrentPlayer();
  const uint32_t level = IsJustForFunPlayer(player) ? kJustForFunLevel : player::playerInstGetLevel(player);
  const uint32_t wanted = static_cast<uint32_t>(entry.level);
  if (!(level < wanted)) {
    result = 1;
    *percent = static_cast<int32_t>((level - wanted + 1) * 100);
  }
  SetTestedFlag(stack);
  return result;
}
DETIP_NATIVE(sub_82538E50, meLocalPlayerHasAttainedLevel);

// meAnimalCheckEvents(self, result, cursor, percent): passes when the actor (of the entry's maturity) remembers the
// entry's event of its tag group at least its number of times, as the entry filters the memories. The tested value is the count when there is one. Retail quirk: the actor is never tested for null.
int32_t meAnimalCheckEvents([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_AnimalCheckEvents_s& entry = StepCursor(cursor).animalCheckEvents;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  avatar::avatarInst_s* actor = stack.actor;
  if ((entry.maturity & 1) == 0 && (support::supportPinataObjGetMaturity(actor) & entry.maturity) == 0) {
    return 0;
  }
  support::supportPinataTagGroup_Unit_s* group = OpenTagGroup(entry.taggroup);
  const int32_t count = requirementsMemoryGetMemoryCount(MemoryOf(actor), entry.eventId, group, 0, kClassAny, entry.value, entry.level, entry.size, entry.state, entry.variant, static_cast<uint32_t>(entry.thisVisit));
  if (stack.tested != nullptr && count != 0) {
    *stack.tested = static_cast<uint32_t>(count);
  }
  const int32_t met = count >= entry.number ? 1 : 0;
  CloseTagGroup(group);
  if (met != 0) {
    *percent = 100;
  }
  return met;
}
DETIP_NATIVE(sub_825390C0, meAnimalCheckEvents);

// meGameTimeReached(self, result, cursor, percent): passes when the highest game time reaches the entry's years, weeks
// and days in seconds, at night only when the entry asks (outside 6 to 18 hours); result is returned
// otherwise. Sets the tested flag.
int32_t meGameTimeReached([[maybe_unused]] garden::gardenMain_s* self, int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_GameTimeReached_s& entry = StepCursor(cursor).gameTimeReached;
  const uint32_t days = (entry.years * 52 + entry.weeks) * 7 + entry.days;
  const uint32_t seconds = days * 86400;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const float wanted = static_cast<float>(seconds);
  if (!(player::playerInstGetHighestTime() < wanted)) {
    bool daytime = false;
    if (entry.onlyAtNight != 0) {
      const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      daytime = support::supportPinataTimeIsBetweenHours(garden::gardenMainGetClockState(garden), kSunrise, kSunset) != 0;
    }
    if (!daytime) {
      *percent = 100;
      result = 1;
    }
  }
  SetTestedFlag(stack);
  return result;
}
DETIP_NATIVE(sub_825391E0, meGameTimeReached);

// meLocalGamePlayTimeReached(self, result, cursor, percent): the active player's play time against the entry's; fails
// without a player.
int32_t meLocalGamePlayTimeReached([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_GamePlayTimeReached_s& entry = StepCursor(cursor).gamePlayTimeReached;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  const player::playerInst_s* player = playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  return PlayTimeReached(stack, entry, percent, player::playerInstGetLocalPlayTime(player));
}
DETIP_NATIVE(sub_82539398, meLocalGamePlayTimeReached);

// OnlineGamePlayTimeReached(self, result, cursor, percent): the active player's online play time against the entry's.
// Retail quirk: the player is never tested for null.
int32_t OnlineGamePlayTimeReached([[maybe_unused]] garden::gardenMain_s* self, [[maybe_unused]] int32_t result, const reqAnimal_Structure_s** cursor, int32_t* percent, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t section, [[maybe_unused]] avatar::avatarInst_s* target, [[maybe_unused]] uint32_t mode, const requirementsTestStack_s& stack) {
  const reqAnimal_GamePlayTimeReached_s& entry = StepCursor(cursor).gamePlayTimeReached;
  if (CountDownRepeat(stack)) {
    return 1;
  }
  return PlayTimeReached(stack, entry, percent, player::playerInstGetOnlinePlayTime(playerInstGetCurrentPlayer()));
}
DETIP_NATIVE(sub_82539478, OnlineGamePlayTimeReached);

}  // namespace detip::native::requirements
