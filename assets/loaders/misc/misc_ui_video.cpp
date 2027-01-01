// The misc loader's kinds of the videos and their subtitles (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_system_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool MovieDescriptor(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::sharedVideoAsset_s video{};
  fields.Read("movie", video.movie);
  fields.Aid("subtitles", video.subtitles);
  fields.Read("volume", video.volume);
  return fields.Give(std::move(video), sizeof(video), out, problem);
}

bool MovieSubtitles(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::sharedVideoSubtitleAsset_s subtitles{};
  fields.Aid("textAid", subtitles.textAid);
  subtitles.entries.resize(fields.Count("entries"));
  for (uint32_t i = 0; i < subtitles.entries.size(); ++i) {
    fields.Read(Fields::Item("entries", i, "tag"), subtitles.entries[i].tag);
    fields.Read(Fields::Item("entries", i, "frame"), subtitles.entries[i].frame);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(subtitles) + subtitles.entries.size() * sizeof(ui::sharedVideoSubtitleEntry_s));
  return fields.Give(std::move(subtitles), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"movie descriptor", MovieDescriptor},
    {"movie subtitles", MovieSubtitles},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiVideo() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
