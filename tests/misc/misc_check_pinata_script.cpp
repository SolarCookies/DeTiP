// misc_check's kind checks of PinataScript (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/pinatascript/pinatascript_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckLocMovie(Check& c, const void* data) {
  const auto& r = *static_cast<const pinatascript::pinatascriptLocVideos_s*>(data);
  c.Count("names", c.Size() / 128, r.names.size());
  for (size_t i = 0; i < r.names.size(); ++i) c.T(i * 128, 128, r.names[i], "names");
}

constexpr KindCheck kChecks[] = {
    {"loc movie", CheckLocMovie},
};

}  // namespace

std::span<const KindCheck> ChecksPinataScript() {
  return kChecks;
}

}  // namespace detip::tests::misc
