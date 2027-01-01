// misc_check's kind checks of SupportLabel (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_label_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckLabelGlobals(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataLabelGlobals_s*>(data);
  for (uint32_t i = 0; i < support::kLabelGlobalsNames; ++i) c.T(i * 128, 128, r.names[i], "names");
}

void CheckTagColours(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataLabelColourTable_s*>(data);
  c.I32(0, r.count, "count");
  for (uint32_t i = 0; i < support::kLabelSavedColours; ++i) c.U32(4 + i * 4, r.savedColours[i], "savedColours");
  c.Count("colours", (c.Size() - 48) / 4, r.colours.size());
  for (size_t i = 0; i < r.colours.size(); ++i) c.U32(48 + i * 4, r.colours[i], "colours");
}

constexpr KindCheck kChecks[] = {
    {"label globals", CheckLabelGlobals},
    {"tag colours", CheckTagColours},
};

}  // namespace

std::span<const KindCheck> ChecksSupportLabel() {
  return kChecks;
}

}  // namespace detip::tests::misc
