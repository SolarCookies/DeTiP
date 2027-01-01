// misc_check's kind checks of Award (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/award/award_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAwardCategories(Check& c, const void* data) {
  const auto& r = *static_cast<const award::awardCategoryTable_s*>(data);
  c.Count("categories", c.Size() / 64, r.categories.size());
  for (size_t i = 0; i < r.categories.size(); ++i) {
    const award::awardCategory_Insert_Structure_s& category = r.categories[i];
    c.A(i * 64, category.texture, "texture");
    c.A(i * 64 + 8, category.pip, "pip");
    c.T(i * 64 + 0x10, 16, category.category, "category");
    c.T(i * 64 + 0x20, 24, category.subcategory, "subcategory");
    c.U32(i * 64 + 0x38, category.kind, "kind");
    c.U32(i * 64 + 0x3C, category.rosette, "rosette");
  }
}

constexpr KindCheck kChecks[] = {
    {"award categories", CheckAwardCategories},
};

}  // namespace

std::span<const KindCheck> ChecksAward() {
  return kChecks;
}

}  // namespace detip::tests::misc
