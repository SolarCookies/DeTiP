#include "game/modding/strategies/strategy_names.h"

#include <algorithm>
#include <iterator>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/table/table_types.h"

namespace detip::native::modding::strategies {

namespace {

using json = nlohmann::json;

constexpr const char* kInterruptAsset = "aid_interruptmethods_pinata_default";
constexpr const char* kLeftToStrategy = "HandledByCurrent";
constexpr std::string_view kLatePrefix = "ZZ";

// What the interrupt table's asset says, read once: the game's program has no names for its interrupts.
struct InterruptTable {
  std::vector<std::string> strategies;
  std::vector<std::string> interrupts;
  std::vector<std::vector<std::string>> left;  // by strategy: the interrupts left to its own code
};

InterruptTable ReadInterruptTable() {
  std::string why;
  const json file = json::parse(assets::ReadAsset(kInterruptAsset, &why).Text(), nullptr, false);
  InterruptTable table;
  if (!file.is_object() || !file.contains("strategies") || !file.contains("interrupts") || !file.contains("tables") || file["tables"].empty()) {
    return table;
  }
  table.strategies = file["strategies"].get<std::vector<std::string>>();
  table.interrupts = file["interrupts"].get<std::vector<std::string>>();
  const json& rows = file["tables"][0]["strategies"];
  for (const std::string& strategy : table.strategies) {
    std::vector<std::string>& left = table.left.emplace_back();
    std::ranges::copy_if(table.interrupts, std::back_inserter(left), [&](const std::string& interrupt) { return rows[strategy][interrupt]["handlerMethod"] == kLeftToStrategy; });
  }
  return table;
}

const InterruptTable& Table() {
  static const InterruptTable table = ReadInterruptTable();
  return table;
}

}  // namespace

int32_t PlaceOf(std::string_view name, std::span<const std::string> names) {
  const std::string wanted = things::Lowered(name);
  const auto found = std::ranges::find(names, wanted, things::Lowered);
  return found != names.end() ? static_cast<int32_t>(found - names.begin()) : -1;
}

std::span<const std::string> StrategyNames() {
  return Table().strategies;
}

int32_t StrategyNamed(std::string_view name) {
  const int32_t place = PlaceOf(name, StrategyNames());
  return place >= 0 ? static_cast<int32_t>(table::kInterruptFirstStrategyId) + place : 0;
}

std::span<const std::string> InterruptNames() {
  return Table().interrupts;
}

std::vector<std::string> InterruptsLeftTo(int32_t strategy) {
  const size_t row = static_cast<size_t>(strategy - static_cast<int32_t>(table::kInterruptFirstStrategyId));
  return row < Table().left.size() ? Table().left[row] : std::vector<std::string>();
}

std::span<const std::string> MethodNames() {
  static const std::vector<std::string> names = {"DefaultWhenGoalsEmpty", "DefaultAfterCurrent", "DefaultImmediate", "HandledByCurrent", "Ignored", "SelectorImmediate", "SelectorWhenGoalsEmpty"};
  return names;
}

int32_t MethodNamed(std::string_view name) {
  const int32_t place = PlaceOf(name, MethodNames());
  if (place < 0) {
    return -1;
  }
  const auto found = std::ranges::find(table::kInterruptHandlerMethodNames, MethodNames()[place], [](const char* each) { return std::string_view(each); });
  return static_cast<int32_t>(found - std::begin(table::kInterruptHandlerMethodNames));
}

std::span<const std::string> TagClassNames() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> made;
    for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
      const std::string_view name = support::supportPinataTagClassName(tagClass);
      made.emplace_back(name.starts_with(kLatePrefix) ? name.substr(kLatePrefix.size()) : name);
    }
    return made;
  }();
  return names;
}

}  // namespace detip::native::modding::strategies
