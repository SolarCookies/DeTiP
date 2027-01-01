// budget_rules, native only: the garden budget's checks (docs/native_budget.md 2.3 and 4.3). The 360's checks live
// here, moved from game/garden (SpaceCheck1 0x824DC380, gardenBudgetGetIsTagAvailable 0x824DC2B8, the item check
// 0x824DC840, CheckSpace 0x824DD4B0, SpaceCheck2 0x824DD508), run under the type's rules: under Original exactly as the
// 360 ran them.

#include "game/budget/budget.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/budget/budget_internal.h"
#include "game/cheats/cheats_garden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::budget {

using garden::gardenBudgetCost_s;
using garden::gardenBudgetException_s;
using garden::gardenBudgetWorkspace_s;

namespace {

// The occupancy a new tag is refused at (0x821617F0), the one CheckSpace calls nearly full and the share of a class's
// limit SpaceCheck2 calls full (0x821617EC), and that share for Fruit (0x8212BF74).
constexpr float kNearlyFull = std::bit_cast<float>(0x3F79999Au);   // 0.975
constexpr float kFull = std::bit_cast<float>(0x3F733333u);         // 0.95
constexpr float kFruitFull = std::bit_cast<float>(0x3F400000u);    // 0.75

// The budget turned off, a scene exception that lets nothing through, and the client session.
constexpr int32_t kBudgetOff = 1;
constexpr int32_t kNoTag = 1;
constexpr uint32_t kSessionClient = 101;

// The classes the checks treat apart: SeedHole (29), which a client still checks outside a sub garden; Accessory (4),
// whose memory to load is padded; Vegetable (36), whose limit counts tags 1060 to 1069 too; Plant (5), whose second tag
// the item check sends through Vegetable's rules; Fruit (17), which SpaceCheck2 measures against its own share.
constexpr int32_t kClassSeedHole = 29;
constexpr int32_t kClassAccessory = 4;
constexpr int32_t kClassPlant = 5;
constexpr int32_t kClassVegetable = 36;
constexpr uint32_t kClassFruit = 17;
constexpr uint32_t kFirstVegetableTag = 1060;
constexpr uint32_t kLastVegetableTag = 1069;

// The counted classes of the trap areas and Langston's shop (16 to 43, gardenBudget_meIsCountedType of the class less
// 16): ZZTrap (43) with a limit of its own, the others together.
constexpr uint32_t kFirstCountedClass = 16;
constexpr uint32_t kCountedClassSpan = 27;
constexpr int32_t kClassTrap = 43;
constexpr uint32_t kTrapMost = 6;
constexpr uint32_t kCountedMost = 17;

// The padding of an accessory's memory to load: its first size and its second.
constexpr uint32_t kPaddedFirst = 0xC000;
constexpr uint32_t kPaddedSecond = 0x40000;

// The single tags the budget counts: the sword (757), the disco control (767), the main store (2221) and the wishing
// well (798). Their most and the other count limits are in budget_internal.h.
constexpr int32_t kTagSword = 757;
constexpr int32_t kTagDiscoControl = 767;
constexpr int32_t kTagMainStore = 2221;
constexpr int32_t kTagWishingWell = 798;

// The class table's costs at their most (the save container's 14 MiB).
constexpr uint32_t kMostCosts = 0xE00000;

// The memory left: the 512 MB address range less the audio and the memory in use, less the 64 MB mark while neither a
// trap area nor Langston's shop shows.
constexpr uint32_t kAddressRange = 0x20000000;
constexpr uint32_t kMemoryMark = 0x4000000;

// The refusal and nearly full marks in thousandths, for the points types' integer lines.
constexpr uint64_t kRefuseThousandths = 975;
constexpr uint64_t kNearlyFullThousandths = 950;
constexpr uint64_t kFruitFullThousandths = 750;
constexpr float kHighestLevel = 0.995f;  // 82161330, the most the occupancy level reads

// The figures a type's checks run with (docs/native_budget.md 4.3). Original's are the 360's code as it is; the points
// types multiply the count limits by their count factor (0: none) and measure capacity by the ledger's lines against
// the table's capacities (0: none).
struct TypeRules {
  BudgetType type = BudgetType::kOriginal;
  uint32_t countFactor = 1;
  Points capacity;

  bool Original() const { return type == BudgetType::kOriginal; }

  // A count at or past a limit of the 360's, scaled: never under a type without count limits.
  bool AtLimit(uint32_t count, uint32_t limit) const { return countFactor != 0 && static_cast<uint64_t>(count) >= static_cast<uint64_t>(limit) * countFactor; }
};

TypeRules RulesOf(BudgetType type) {
  TypeRules rules;
  rules.type = type;
  if (type != BudgetType::kOriginal) {
    const TypeFigures& figures = CurrentTable().types[static_cast<uint32_t>(type)];
    rules.countFactor = figures.countFactor;
    rules.capacity = figures.capacity;
  }
  return rules;
}

// A points line at or past a share (in thousandths) of its capacity; never for a line without one.
bool LinePast(const TypeRules& rules, PointLine line, uint64_t use, uint64_t thousandths) {
  const uint64_t capacity = rules.capacity[line];
  return capacity != 0 && use * 1000 >= capacity * thousandths;
}

// What one more of tag (counted as tagClass) would add to the lines: its instance part, and its species part when it is
// the first of its tag.
Points ItemPoints(const gardenBudgetWorkspace_s* budget, int32_t tag, int32_t tagClass) {
  const Table& table = CurrentTable();
  Points points = InstancePoints(table, tag, tagClass);
  if (PerTag().counts[tag] == 0) {
    const Points species = SpeciesPoints(table, tag, tagClass);
    for (uint32_t line = 0; line < kPointLines; ++line) {
      points.line[line] += species.line[line];
    }
  }
  return points;
}

// The points types' capacity refusal of a line: its use and the item's points would pass its capacity.
bool LineOverflows(const TypeRules& rules, const Points& item, PointLine line) {
  const uint64_t capacity = rules.capacity[line];
  return capacity != 0 && LedgerUse()[line] + item[line] > capacity;
}

// While the cheat No Garden Limits is on every check lets the tag in, as with the budget turned off.
bool LimitsLifted() {
  return cheats::cheatsNoGardenLimits();
}

// The refusal recorded for the tag won't fit messages. Returns 0.
int32_t Refuse(gardenBudgetWorkspace_s* budget, int32_t tag, int32_t tagClass, uint32_t message) {
  budget->refusedTag = static_cast<uint32_t>(tag);
  budget->refusedType = static_cast<uint32_t>(tagClass);
  budget->refusedMessage = message;
  return 0;
}

// The tag let through: it and its class remembered, the refusal cleared. Returns 1.
int32_t Accept(gardenBudgetWorkspace_s* budget, int32_t tag, int32_t tagClass) {
  budget->acceptedTag = static_cast<uint32_t>(tag);
  budget->acceptedClass = static_cast<uint32_t>(tagClass);
  budget->refusedMessage = 0;
  return 1;
}

// The exception of a scene id for the item check, null for an id past the table.
//
// Retail quirk: the original indexes the table with any id; one past it (49) reaches budgetOff. Natively such an id
// has no exception; the shipped scene ids stay below 49.
const gardenBudgetException_s* Exception(const gardenBudgetWorkspace_s* budget, uint32_t sceneId) {
  return sceneId < garden::kBudgetSceneIds ? &budget->exceptions[sceneId] : nullptr;
}

// The memory a tag's first instance loads (its stats asset's package), first size and second.
void MemoryToLoad(int32_t tag, uint32_t* first, uint32_t* second) {
  char name[stats::kAidTextSize];
  uint8_t aid[asset::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerGetMemoryToLoad(aid, first, second);
}

// The memory room left for the garden: the address range less the audio and the memory in use, less the 64 MB mark
// while neither a trap area nor Langston's shop shows.
uint32_t MemoryRoom(const gardenBudgetWorkspace_s* budget) {
  const uint32_t free = kAddressRange - budget->audioInUse - budget->memoryInUse;
  if (garden::gardenBudgetIsSubGardenOrLangstonShowing() != 0) {
    return free;
  }
  return free >= kMemoryMark ? free - kMemoryMark : 0u;
}

// The single tags at their most (messages 8 to 12): the refusal, kRefusedNone when the tag is none of them or has room.
// The lamps and the disco control scale under the points types; the sword, the main store and the wishing well stay one
// a garden.
uint32_t SingleTagRefusal(const gardenBudgetWorkspace_s* budget, int32_t tag, const TypeRules& rules) {
  if (tag == kTagSword) {
    return budget->tag757Count == 1 ? kRefusedTag757 : kRefusedNone;
  }
  if (support::supportPinataTagGetNumberOfLamps(tag) != 0) {
    const bool full = rules.Original() ? budget->lampTagCount == kMostLampTags : rules.AtLimit(budget->lampTagCount, kMostLampTags);
    return full ? kRefusedLamps : kRefusedNone;
  }
  if (tag == kTagDiscoControl) {
    const bool full = rules.Original() ? budget->tag767Count == kMostDiscoControls : rules.AtLimit(budget->tag767Count, kMostDiscoControls);
    return full ? kRefusedTag767 : kRefusedNone;
  }
  if (tag == kTagMainStore) {
    return budget->tag2221Count == 1 ? kRefusedTag2221 : kRefusedNone;
  }
  if (tag == kTagWishingWell) {
    return budget->tag798Count == 1 ? kRefusedTag798 : kRefusedNone;
  }
  return kRefusedNone;
}

// Vegetable's count with the vegetable plants (tags 1060 to 1069), which count against its limit too.
uint32_t VegetableCount(const gardenBudgetWorkspace_s* budget) {
  uint32_t count = budget->typeCounts[kClassVegetable];
  for (uint32_t tag = kLastVegetableTag; tag >= kFirstVegetableTag; --tag) {
    count += PerTag().counts[tag];
  }
  return count;
}

// The points types' space check (4.3), in SpaceCheck1's order with its replacements: the occupancy is the ledger's lines
// against the type's capacities (16); the class limits, the lamps, the disco control, the vegetables, the toys and props
// and the gates scale by the count factor; the sword, the main store, the wishing well and the hired helpers stay as they
// are; the memory, drawing and simulation lines take the place of the memory room (1), the class costs (15) and the tag
// cost (4), refused with those messages so the game's own lines are spoken.
uint32_t PointsRefusal(gardenBudgetWorkspace_s* budget, int32_t tag, int32_t tagClass, const TypeRules& rules, bool vegetableRule) {
  const Points& use = LedgerUse();
  for (uint32_t line = 0; line < kPointLines; ++line) {
    if (LinePast(rules, static_cast<PointLine>(line), use.line[line], kRefuseThousandths)) {
      return kRefusedNearlyFull;
    }
  }
  const gardenBudgetCost_s* costs = budget->costs->classes.data();
  const uint32_t limit = costs[tagClass].limit;
  if (limit != 0 && rules.AtLimit(budget->typeCounts[tagClass], limit)) {
    return kRefusedClassFull;
  }
  const uint32_t single = SingleTagRefusal(budget, tag, rules);
  if (single != kRefusedNone) {
    return single;
  }
  if (vegetableRule && costs[kClassVegetable].limit != 0 && rules.AtLimit(VegetableCount(budget), costs[kClassVegetable].limit)) {
    return kRefusedLimitedTags;
  }
  const Points item = ItemPoints(budget, tag, tagClass);
  if (LineOverflows(rules, item, PointLine::kMemory)) {
    return kRefusedNoMemory;
  }
  if (LineOverflows(rules, item, PointLine::kDrawing)) {
    return kRefusedCosts;
  }
  const uint32_t units = support::supportPinataTag_meCountsTowardsTagLimit(tag);
  if (units != 0 && rules.AtLimit(units + budget->tagLimitUnits, kMostTagLimitUnits)) {
    return kRefusedTagLimit;
  }
  if (support::supportPinataTagIsGate(tag) != 0) {
    if (rules.AtLimit(budget->gateCount, kMostGates)) {
      return kRefusedGates;
    }
  } else if (support::supportPinataTagIsHiredHelp(tag) != 0) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (entity::Space_823DA2C0(garden) == 0 || entity::Space_823DA328(garden, tag) == 0) {
      return kRefusedHelpers;
    }
  }
  if (LineOverflows(rules, item, PointLine::kSimulation)) {
    return kRefusedCost;
  }
  return kRefusedNone;
}

// The space check's rules from the occupancy on, for one more of tag counted as tagClass (the class whose limit,
// memory and costs it takes). The refusal, kRefusedNone when it fits. The vegetable rule is SpaceCheck1's for class 36
// only; the item check runs it for a plant's second tag, which it counts as class 36, whatever its own class.
uint32_t SpaceRefusal(gardenBudgetWorkspace_s* budget, int32_t tag, int32_t tagClass, const TypeRules& rules, bool vegetableRule) {
  if (!rules.Original()) {
    return PointsRefusal(budget, tag, tagClass, rules, vegetableRule);
  }
  if (!(budget->occupancyLevel < kNearlyFull)) {
    return kRefusedNearlyFull;
  }
  const gardenBudgetCost_s* costs = budget->costs->classes.data();
  const uint32_t limit = costs[tagClass].limit;
  if (limit != 0 && budget->typeCounts[tagClass] >= limit) {
    return kRefusedClassFull;
  }
  const uint32_t single = SingleTagRefusal(budget, tag, rules);
  if (single != kRefusedNone) {
    return single;
  }
  if (vegetableRule && !(VegetableCount(budget) < costs[kClassVegetable].limit)) {
    return kRefusedLimitedTags;
  }
  const uint32_t room = MemoryRoom(budget);
  if (PerTag().counts[tag] == 0) {
    uint32_t first = 0;
    uint32_t second = 0;
    MemoryToLoad(tag, &first, &second);
    if (tagClass == kClassAccessory) {
      first += kPaddedFirst;
      second += kPaddedSecond;
    }
    if (first + second > room) {
      return kRefusedNoMemory;
    }
  }
  const uint32_t memory = costs[tagClass].memory;
  if (memory > room) {
    return kRefusedNoMemory;
  }
  if (costs[tagClass].cost + memory + budget->totalCosts > kMostCosts) {
    return kRefusedCosts;
  }
  if (support::supportPinataTag_meCountsTowardsTagLimit(tag) + budget->tagLimitUnits >= kMostTagLimitUnits) {
    return kRefusedTagLimit;
  }
  if (support::supportPinataTagIsGate(tag) != 0) {
    if (budget->gateCount == kMostGates) {
      return kRefusedGates;
    }
  } else if (support::supportPinataTagIsHiredHelp(tag) != 0) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (entity::Space_823DA2C0(garden) == 0 || entity::Space_823DA328(garden, tag) == 0) {
      return kRefusedHelpers;
    }
  }
  if (!(budget->budgetData->costs[tag] + budget->totalTagCost < budget->memoryLimit)) {
    return kRefusedCost;
  }
  return kRefusedNone;
}

// SpaceCheck1 (sub_824DC380) under a type: everything fits while the budget is off, on a client outside a sub garden
// (but SeedHole), and when the active scene's exception names the tag; else the rules of SpaceRefusal decide.
int32_t SpaceCheck(int32_t tag, int32_t tagClass, const TypeRules& rules) {
  gardenBudgetWorkspace_s* budget = garden::gardenBudgetGet();
  if (budget->budgetOff == kBudgetOff) {
    return 1;
  }
  if (live::liveSessionInstIsClient(kSessionClient) != 0) {
    if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) == 0 && tagClass != kClassSeedHole) {
      return 1;
    }
  }
  const int32_t exception = budget->exceptions[app::appSceneGetActiveSceneId()].tag;
  if (exception != kNoTag && tag == exception) {
    return 1;
  }
  const uint32_t refusal = SpaceRefusal(budget, tag, tagClass, rules, tagClass == kClassVegetable);
  if (refusal != kRefusedNone) {
    return Refuse(budget, tag, tagClass, refusal);
  }
  return Accept(budget, tag, tagClass);
}

// gardenBudgetGetIsTagAvailable (sub_824DC2B8) under a type: in a trap area or Langston's shop a counted class (16 to
// 43) over its limit is refused (13 for ZZTrap at 6, 14 for the others together at 17); else the space check decides.
int32_t TagAvailable(int32_t tag, int32_t tagClass, const TypeRules& rules) {
  const uint32_t counted = static_cast<uint32_t>(tagClass) - kFirstCountedClass;
  if (garden::gardenBudgetIsInSubGardenOrLangston() != 0 && counted <= kCountedClassSpan && garden::gardenBudget_meIsCountedType(counted) != 0) {
    gardenBudgetWorkspace_s* budget = garden::gardenBudgetGet();
    if (tagClass == kClassTrap) {
      if (rules.Original() ? !(budget->limitedCount < kTrapMost) : rules.AtLimit(budget->limitedCount, kTrapMost)) {
        return Refuse(budget, tag, kClassTrap, kRefusedCountedLimited);
      }
    } else if (rules.Original() ? !(budget->countedCount < kCountedMost) : rules.AtLimit(budget->countedCount, kCountedMost)) {
      return Refuse(budget, tag, tagClass, kRefusedCounted);
    }
  }
  return SpaceCheck(tag, tagClass, rules);
}

// The item's tag and a plant's second tag, from their stats; 0 without stats.
//
// Retail quirk: without a stats asset the original reads the field at its offset from guest address 0 and lowers the
// word at guest address 8; natively the field reads as 0 and nothing is lowered.
int32_t ItemTagOf(int32_t item) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(item);
  if (unit == nullptr) {
    return 0;
  }
  const int32_t tag = stats::statsCommonGetItemTag(unit->common);
  --unit->refCount;
  return tag;
}

int32_t PlantTagOf(int32_t tag) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return 0;
  }
  const int32_t plant = stats::statsCommonGetPlantTag(unit->common);
  --unit->refCount;
  return plant;
}

// The item let through, as the item check records it: the item and its tag's class, the refusal cleared. Returns 1.
int32_t AcceptItem(gardenBudgetWorkspace_s* budget, int32_t item) {
  return Accept(budget, item, support::supportPinataTagClassify(item));
}

// The plant tag's refusal, as the item check records it (Vegetable the class, in the order its own path stores it).
void RefusePlantTag(gardenBudgetWorkspace_s* budget, int32_t tag, uint32_t message) {
  budget->refusedTag = static_cast<uint32_t>(tag);
  budget->refusedMessage = message;
  budget->refusedType = kClassVegetable;
}

// The item check (0x824DC840) under a type: the space check decides first; a plant's second tag then goes through
// Vegetable's rules, unless the budget is off, a client is outside a sub garden or the scene lets that tag through.
int32_t ItemAvailable(int32_t item, int32_t* refusedTag, const TypeRules& rules, bool lifted) {
  const int32_t itemTag = ItemTagOf(item);
  const int32_t itemClass = support::supportPinataTagClassify(itemTag);
  if (!lifted && SpaceCheck(itemTag, itemClass, rules) == 0) {
    if (refusedTag != nullptr) {
      *refusedTag = itemTag;
    }
    return 0;
  }
  gardenBudgetWorkspace_s* budget = garden::gardenBudgetGet();
  if (itemClass != kClassPlant) {
    return AcceptItem(budget, item);
  }
  const int32_t plantTag = PlantTagOf(itemTag);
  if (plantTag == kNoTag) {
    return AcceptItem(budget, item);
  }
  if (support::supportPinataTagIsUsable(plantTag) != 0) {
    if (budget->budgetOff == kBudgetOff || lifted) {
      return AcceptItem(budget, item);
    }
    if (live::liveSessionInstIsClient(kSessionClient) != 0) {
      if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) == 0) {
        return AcceptItem(budget, item);
      }
    }
    const gardenBudgetException_s* exception = Exception(budget, app::appSceneGetActiveSceneId());
    if (exception != nullptr && exception->tag != kNoTag && plantTag == exception->tag) {
      return AcceptItem(budget, item);
    }
    const uint32_t refusal = SpaceRefusal(budget, plantTag, kClassVegetable, rules, true);
    if (refusal == kRefusedNone) {
      return AcceptItem(budget, item);
    }
    RefusePlantTag(budget, plantTag, refusal);
  }
  if (refusedTag != nullptr) {
    *refusedTag = plantTag;
  }
  return 0;
}

// The occupancy brought up to date when it is out of date.
void UpdateOccupancy() {
  if (garden::gardenBudgetGet()->occupancyDirty != 0) {
    garden::meUpdateOccupancyLevels();
  }
}

}  // namespace

int32_t CheckTag(int32_t tag, int32_t tagClass, CheckFrom from) {
  if (LimitsLifted()) {
    return 1;
  }
  const TypeRules rules = RulesOf(CurrentType());
  return from == CheckFrom::kTagAvailable ? TagAvailable(tag, tagClass, rules) : SpaceCheck(tag, tagClass, rules);
}

int32_t CheckItem(int32_t item, int32_t* refusedTag) {
  return ItemAvailable(item, refusedTag, RulesOf(CurrentType()), LimitsLifted());
}

bool NearlyFull() {
  UpdateOccupancy();
  if (LimitsLifted()) {
    return false;
  }
  const TypeRules rules = RulesOf(CurrentType());
  if (!rules.Original()) {
    const Points& use = LedgerUse();
    for (uint32_t line = 0; line < kPointLines; ++line) {
      const uint64_t capacity = rules.capacity.line[line];
      if (capacity != 0 && use.line[line] * 1000 > capacity * kNearlyFullThousandths) {
        return true;
      }
    }
    return false;
  }
  return garden::gardenBudgetGet()->occupancyLevel > kFull;
}

bool ClassNearlyFull(uint32_t tagClass) {
  if (NearlyFull()) {
    return true;
  }
  if (LimitsLifted()) {
    return false;
  }
  const gardenBudgetWorkspace_s* budget = garden::gardenBudgetGet();
  const TypeRules rules = RulesOf(CurrentType());
  if (!rules.Original()) {
    const uint64_t limit = static_cast<uint64_t>(budget->costs->classes[tagClass].limit) * rules.countFactor;
    const uint64_t share = tagClass == kClassFruit ? kFruitFullThousandths : kNearlyFullThousandths;
    return limit != 0 && static_cast<uint64_t>(budget->typeCounts[tagClass]) * 1000 >= limit * share;
  }
  const float count = static_cast<float>(static_cast<int64_t>(budget->typeCounts[tagClass]));
  const float share = tagClass == kClassFruit ? kFruitFull : kFull;
  const float limit = static_cast<float>(static_cast<int64_t>(budget->costs->classes[tagClass].limit));
  return count >= limit * share;
}

float Fullness() {
  UpdateOccupancy();
  const TypeRules rules = RulesOf(CurrentType());
  if (rules.Original()) {
    return garden::gardenBudgetGet()->occupancyLevel;
  }
  // The highest line's share, held under 0.995 as the 360's level is.
  const Points& use = LedgerUse();
  float highest = 0.0f;
  for (uint32_t line = 0; line < kPointLines; ++line) {
    const uint64_t capacity = rules.capacity.line[line];
    if (capacity != 0) {
      highest = std::max(highest, static_cast<float>(static_cast<double>(use.line[line]) / static_cast<double>(capacity)));
    }
  }
  return std::min(highest, kHighestLevel);
}

uint32_t TagLimitUnits() {
  const TypeRules rules = RulesOf(CurrentType());
  if (rules.Original()) {
    return kMostTagLimitUnits;
  }
  return rules.countFactor != 0 ? kMostTagLimitUnits * rules.countFactor : UINT32_MAX;
}

bool VisitorLimitHolds() {
  return !LimitsLifted();
}

}  // namespace detip::native::budget
