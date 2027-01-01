// misc_check's kind checks of SupportObstacles (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_msg_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckObstacleRemoval(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataObstacleRemovalLookup_s*>(data);
  for (uint32_t i = 0; i < support::kObstacleRemovalEntries; ++i) {
    const size_t at = 4 + i * sizeof(support::supportPinataObstacleRemovalEntry_s);
    const support::supportPinataObstacleRemovalEntry_s& entry = r.entries[i];
    c.I32(at, entry.tag, "tag");
    c.U32(at + 0x4, entry.stat, "stat");
    c.T(at + 0x8, sizeof(entry.texture), entry.texture, "texture");
    c.T(at + 0x88, sizeof(entry.phrase), entry.phrase, "phrase");
    c.I32(at + 0x108, entry.price, "price");
  }
}

constexpr KindCheck kChecks[] = {
    {"obstacle removal", CheckObstacleRemoval},
};

}  // namespace

std::span<const KindCheck> ChecksSupportObstacles() {
  return kChecks;
}

}  // namespace detip::tests::misc
