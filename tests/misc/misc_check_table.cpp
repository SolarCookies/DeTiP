// misc_check's kind checks of Table (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/table/table_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckInteractAnimalAction(Check& c, const void* data) {
  const auto& r = *static_cast<const table::tableInteractWeights_s*>(data);
  // Five weights a row, read as bytes; the rows are the asset's whole rows (its last bytes pad it to a word).
  c.Count("rows", c.Size() / 5, r.rows.size());
  for (size_t i = 0; i < r.rows.size(); ++i) {
    for (uint32_t w = 0; w < table::kInteractWeights; ++w) c.U8(i * 5 + w, r.rows[i].weights[w], "weights");
  }
}

void CheckInteractAnimalResponse(Check& c, const void* data) {
  const auto& r = *static_cast<const table::tableInteractResponses_s*>(data);
  c.Count("levels", c.Size() / 20, r.levels.size());
  for (size_t i = 0; i < r.levels.size(); ++i) {
    for (uint32_t w = 0; w < table::kInteractWeights; ++w) c.U32(i * 20 + w * 4, r.levels[i].responses[w], "responses");
  }
}

constexpr KindCheck kChecks[] = {
    {"interact animal action", CheckInteractAnimalAction},
    {"interact helper response", CheckInteractAnimalAction},
    {"interact animal response", CheckInteractAnimalResponse},
};

}  // namespace

std::span<const KindCheck> ChecksTable() {
  return kChecks;
}

}  // namespace detip::tests::misc
