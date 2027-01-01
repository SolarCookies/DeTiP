// The misc loader's kinds of the localised movies (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool LocMovie(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  pinatascript::pinatascriptLocVideos_s videos;
  videos.names.resize(fields.Count("videos"));
  for (uint32_t i = 0; i < videos.names.size(); ++i) {
    fields.Read(Fields::Item("videos", i, "name"), videos.names[i]);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(videos) + videos.names.size() * sizeof(std::string));
  return fields.Give(std::move(videos), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"loc movie", LocMovie},
};

}  // namespace

std::span<const MiscKind> MiscKindsPinataScript() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
