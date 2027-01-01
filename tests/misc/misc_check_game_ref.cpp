// misc_check's kind checks of GameRef (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/game/game_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAssetReferences(Check& c, const void* data) {
  const auto& r = *static_cast<const game::gameAssetRefTable_s*>(data);
  // The record's links are sorted by label once registered; the loader gives them in the asset's order.
  c.Count("links", c.Size() / 192, r.links.size());
  for (size_t i = 0; i < r.links.size(); ++i) {
    c.T(i * 192, 64, r.links[i].aidLabel, "label");
    c.T(i * 192 + 64, 128, r.links[i].assetId, "aid");
  }
}

constexpr KindCheck kChecks[] = {
    {"asset references", CheckAssetReferences},
};

}  // namespace

std::span<const KindCheck> ChecksGameRef() {
  return kChecks;
}

}  // namespace detip::tests::misc
