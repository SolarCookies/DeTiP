// The misc loader's kinds of the garden's tables (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/garden/garden_types.h"
#include "game/tags/tags.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool GardenBudget(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenBudgetData_s budget;
  fields.Read("costs", budget.costs);
  if (budget.costs.size() < static_cast<size_t>(tags::kBaseEnd)) {
    fields.Refuse(std::format("it has {} costs, the game reads one a base tag ({})", budget.costs.size(), tags::kBaseEnd));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(budget)) + BytesOf(budget.costs);
  return fields.Give(std::move(budget), bytes, out, problem);
}

bool GardenClassBudget(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenBudgetCostTable_s table;
  table.classes.resize(fields.Count("classes"));
  for (uint32_t i = 0; i < table.classes.size(); ++i) {
    fields.Read(Fields::Item("classes", i, "limit"), table.classes[i].limit);
    fields.Read(Fields::Item("classes", i, "cost"), table.classes[i].cost);
    fields.Read(Fields::Item("classes", i, "memory"), table.classes[i].memory);
  }
  if (table.classes.size() < garden::kBudgetClasses) {
    fields.Refuse(std::format("it has {} classes, the game reads {}", table.classes.size(), garden::kBudgetClasses));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.classes);
  return fields.Give(std::move(table), bytes, out, problem);
}

bool GardenHiddenItems(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenHiddenItemsParams_s params{};
  fields.Read("batchSize", params.batchSize);
  fields.Read("itemRadius", params.itemRadius);
  fields.Read("chances", params.chances);
  fields.Read("cashAmount", params.cashAmount);
  fields.Read("digSound", params.digSound);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool GardenPerimeterStones(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenPerimeterNumStones_s stones{};
  fields.Read("counts", stones.stones);
  return fields.Give(std::move(stones), sizeof(stones), out, problem);
}

bool GardenWidth(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenWidthLevel_s level{};
  fields.Read("width", level.width);
  return fields.Give(std::move(level), sizeof(level), out, problem);
}

bool ButterflyEvolveTable(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  garden::gardenButterflyEvolveTable_s table;
  table.evolutions.resize(fields.Count("evolutions"));
  for (uint32_t i = 0; i < table.evolutions.size(); ++i) {
    fields.Aid(Fields::Item("evolutions", i, "requirement"), table.evolutions[i].requirement);
    fields.Read(Fields::Item("evolutions", i, "tag"), table.evolutions[i].tag);
  }
  if (table.evolutions.size() < garden::kButterflyTables) {
    fields.Refuse(std::format("it has {} evolutions, the garden reads {}", table.evolutions.size(), garden::kButterflyTables));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.evolutions);
  return fields.Give(std::move(table), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"garden budget", GardenBudget},
    {"garden class budget", GardenClassBudget},
    {"garden hidden items", GardenHiddenItems},
    {"garden perimeter stones", GardenPerimeterStones},
    {"garden width", GardenWidth},
    {"butterfly evolve table", ButterflyEvolveTable},
};

}  // namespace

std::span<const MiscKind> MiscKindsGarden() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
