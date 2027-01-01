// misc_check's kind checks of Garden (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/garden/garden_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckGardenBudget(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenBudgetData_s*>(data);
  c.Count("costs", c.Size() / 4, r.costs.size());
  for (size_t i = 0; i < r.costs.size(); ++i) c.U32(i * 4, r.costs[i], "costs");
}

void CheckGardenClassBudget(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenBudgetCostTable_s*>(data);
  c.Count("classes", c.Size() / 12, r.classes.size());
  for (size_t i = 0; i < r.classes.size(); ++i) {
    c.U32(i * 12, r.classes[i].limit, "limit");
    c.U32(i * 12 + 4, r.classes[i].cost, "cost");
    c.U32(i * 12 + 8, r.classes[i].memory, "memory");
  }
}

void CheckGardenHiddenItems(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenHiddenItemsParams_s*>(data);
  c.I32(0, r.batchSize, "batchSize");
  c.F32(4, r.itemRadius, "itemRadius");
  for (uint32_t i = 0; i < garden::kHiddenItemsChances; ++i) c.F32(8 + i * 4, r.chances[i], "chances");
  for (uint32_t i = 0; i < 3; ++i) c.U32(0x28 + i * 4, r.cashAmount[i], "cashAmount");
  c.T(0x34, 128, r.digSound, "digSound");
}

void CheckGardenPerimeterStones(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenPerimeterNumStones_s*>(data);
  for (uint32_t i = 0; i < 3; ++i) c.I32(i * 4, r.stones[i], "stones");
}

void CheckGardenWidth(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenWidthLevel_s*>(data);
  c.I32(0, r.width, "width");
}

void CheckButterflyEvolveTable(Check& c, const void* data) {
  const auto& r = *static_cast<const garden::gardenButterflyEvolveTable_s*>(data);
  c.Count("evolutions", c.Size() / 16, r.evolutions.size());
  for (size_t i = 0; i < r.evolutions.size(); ++i) {
    c.A(i * 16, r.evolutions[i].requirement, "requirement");
    c.I32(i * 16 + 8, r.evolutions[i].tag, "tag");
  }
}

constexpr KindCheck kChecks[] = {
    {"garden budget", CheckGardenBudget},
    {"garden class budget", CheckGardenClassBudget},
    {"garden hidden items", CheckGardenHiddenItems},
    {"garden perimeter stones", CheckGardenPerimeterStones},
    {"garden width", CheckGardenWidth},
    {"butterfly evolve table", CheckButterflyEvolveTable},
};

}  // namespace

std::span<const KindCheck> ChecksGarden() {
  return kChecks;
}

}  // namespace detip::tests::misc
