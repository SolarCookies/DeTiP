// misc_check's kind checks of UiVideo (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/ui/ui_xui/ui_xui_system_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckMovieDescriptor(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::sharedVideoAsset_s*>(data);
  c.T(0, 128, r.movie, "movie");
  c.A(0x80, r.subtitles, "subtitles");
  c.F32(0x88, r.volume, "volume");
}

void CheckMovieSubtitles(Check& c, const void* data) {
  const auto& r = *static_cast<const ui::sharedVideoSubtitleAsset_s*>(data);
  c.A(0, r.textAid, "textAid");
  c.Count("entries", (c.Size() - 8) / 64, r.entries.size());
  for (size_t i = 0; i < r.entries.size(); ++i) {
    c.T(8 + i * 64, 60, r.entries[i].tag, "tag");
    c.U32(8 + i * 64 + 60, r.entries[i].frame, "frame");
  }
}

constexpr KindCheck kChecks[] = {
    {"movie descriptor", CheckMovieDescriptor},
    {"movie subtitles", CheckMovieSubtitles},
};

}  // namespace

std::span<const KindCheck> ChecksUiVideo() {
  return kChecks;
}

}  // namespace detip::tests::misc
