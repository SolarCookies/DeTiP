// budget_type, native only: the garden's budget type (docs/native_budget.md 4.5, 6.2 and 6.4): which type the loaded
// garden has, the type a new garden takes, changing it (a lower type refused while the garden is over it), the lowest
// type the garden fits, and the type in the garden's save.

#include <cstdint>
#include <string>
#include <string_view>

#include "game/budget/budget.h"
#include "game/budget/budget_internal.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/loc/loc_detip.h"
#include "game/serialise/serialise.h"
#include "game/settings/settings.h"
#include "platform/platform_log.h"

namespace detip::native::budget {

using garden::gardenBudgetWorkspace_s;

namespace {

// The 360's level a garden is refused at, and the counted classes' most in the trap areas and Langston's shop.
constexpr float kRefuseLevel = 0.975f;
constexpr uint32_t kTrapMost = 6;
constexpr uint32_t kCountedMost = 17;
constexpr uint64_t kRefuseThousandths = 975;

// The settings value of "auto" (budget.default_type).
constexpr std::string_view kAutoKey = "auto";

constexpr std::string_view kTypeKeys[kBudgetTypes] = {"original", "large", "huge", "unlimited"};

struct TypeState {
  BudgetType type = BudgetType::kOriginal;
  bool tableUpdated = false;
};

TypeState& State() {
  static TypeState state;
  return state;
}

// Whether every count limit holds at a count factor (0: none): every class's limit, the gates, the lamps, the disco
// control, the toys and props, and the counted classes of the trap areas. A garden at a limit holds it: it got there
// within the rules.
bool LimitsHold(const gardenBudgetWorkspace_s& budget, uint32_t factor) {
  if (factor == 0) {
    return true;
  }
  const auto within = [factor](uint32_t count, uint32_t limit) { return limit == 0 || static_cast<uint64_t>(count) <= static_cast<uint64_t>(limit) * factor; };
  for (uint32_t tagClass = 0; tagClass < garden::kBudgetClasses; ++tagClass) {
    if (!within(budget.typeCounts[tagClass], budget.costs->classes[tagClass].limit)) {
      return false;
    }
  }
  return within(budget.gateCount, kMostGates) && within(budget.lampTagCount, kMostLampTags) && within(budget.tag767Count, kMostDiscoControls) && within(budget.tagLimitUnits, kMostTagLimitUnits) && within(budget.limitedCount, kTrapMost) && within(budget.countedCount, kCountedMost);
}

// Whether the garden as it is now passes a type's rules: Original's level under its refusal and its limits at the
// 360's; a points type's lines under the refusal mark of their capacities and its limits times its count factor.
bool GardenFits(BudgetType type) {
  const gardenBudgetWorkspace_s& budget = *garden::gardenBudgetGet();
  if (budget.costs == nullptr) {
    return true;
  }
  if (type == BudgetType::kOriginal) {
    return budget.occupancyLevel < kRefuseLevel && LimitsHold(budget, 1);
  }
  const TypeFigures& figures = CurrentTable().types[static_cast<uint32_t>(type)];
  const Points& use = LedgerUse();
  for (uint32_t line = 0; line < kPointLines; ++line) {
    const uint64_t capacity = figures.capacity.line[line];
    if (capacity != 0 && use.line[line] * 1000 >= capacity * kRefuseThousandths) {
      return false;
    }
  }
  return LimitsHold(budget, figures.countFactor);
}

void SetType(BudgetType type) {
  if (State().type != type) {
    State().type = type;
    Touch();
  }
}

}  // namespace

std::string_view TypeKey(BudgetType type) {
  return kTypeKeys[static_cast<uint32_t>(type)];
}

bool TypeFromKey(std::string_view key, BudgetType* type) {
  for (uint32_t index = 0; index < kBudgetTypes; ++index) {
    if (key == kTypeKeys[index]) {
      *type = static_cast<BudgetType>(index);
      return true;
    }
  }
  return false;
}

BudgetType CurrentType() {
  return State().type;
}

BudgetType FitsType() {
  for (uint32_t index = 0; index + 1 < kBudgetTypes; ++index) {
    if (GardenFits(static_cast<BudgetType>(index))) {
      return static_cast<BudgetType>(index);
    }
  }
  return BudgetType::kUnlimited;
}

std::string TypeLockedReason() {
  if (garden::gardenMainGetGarden() == nullptr) {
    return std::string(loc::locDetipText("budget.help.type.nogarden"));
  }
  if (garden::gardenBudgetIsSubGardenOrLangstonShowing() != 0) {
    return std::string(loc::locDetipText("budget.help.type.travelling"));
  }
  return {};
}

bool SetCurrentType(BudgetType type, std::string* whyNot) {
  const BudgetType current = CurrentType();
  if (type == current) {
    return true;
  }
  if (const std::string locked = TypeLockedReason(); !locked.empty()) {
    if (whyNot != nullptr) {
      *whyNot = locked;
    }
    return false;
  }
  if (static_cast<uint32_t>(type) < static_cast<uint32_t>(current) && !GardenFits(type)) {
    if (whyNot != nullptr) {
      *whyNot = loc::locDetipFormat("budget.help.type.over", {TypeName(type)});
    }
    platform::LogInfo("budget: lowering the garden from {} to {} is refused: the garden is over {}", TypeKey(current), TypeKey(type), TypeKey(type));
    return false;
  }
  platform::LogInfo("budget: the garden's type changes from {} to {}", TypeKey(current), TypeKey(type));
  SetType(type);
  return true;
}

BudgetType NewGardenType() {
  const std::string& wanted = settings::settingsText(settings::kBudgetDefaultType);
  BudgetType type = BudgetType::kOriginal;
  if (wanted == kAutoKey) {
    TypeFromKey(settings::settingsText(settings::kBudgetDefaultTypeResolved), &type);
  } else {
    TypeFromKey(wanted, &type);
  }
  return type;
}

void NewGardenStarted() {
  const BudgetType type = NewGardenType();
  State().tableUpdated = false;
  SetType(type);
  platform::LogInfo("budget: a new garden takes the {} type", TypeKey(type));
}

void TakeHostGardenType(uint32_t type) {
  const BudgetType taken = type < kBudgetTypes ? static_cast<BudgetType>(type) : BudgetType::kOriginal;
  SetType(taken);
  platform::LogInfo("budget: the host's garden is {}, which this box's views now show", TypeKey(taken));
}

bool TableUpdatedSinceSave() {
  return State().tableUpdated;
}

void SerialiseGardenBudget(serialise::serialiseStream_s* stream) {
  // The fields are the native program's own and a save made before them lacks them: the stream's success is kept as
  // the garden's own fields left it, so their absence never fails the garden's read.
  const uint32_t success = stream->success;
  uint32_t type = static_cast<uint32_t>(CurrentType());
  uint32_t table = TableVersion();
  uint32_t rules = TableRules();
  const int32_t typeRead = serialise::RWInt(stream, &type, "budgetType");
  serialise::RWInt(stream, &table, "budgetTable");
  serialise::RWInt(stream, &rules, "budgetRules");
  stream->success = success;
  if (stream->streamType != serialise::kStreamRead) {
    return;
  }
  // A save without the fields (from before the types) loads as Original (6.2).
  const BudgetType loaded = typeRead != 0 && type < kBudgetTypes ? static_cast<BudgetType>(type) : BudgetType::kOriginal;
  State().tableUpdated = typeRead != 0 && table != TableVersion();
  SetType(loaded);
  platform::LogInfo("budget: the garden loads with the {} type (saved under table {}, rules {})", TypeKey(loaded), table, rules);
}

}  // namespace detip::native::budget
