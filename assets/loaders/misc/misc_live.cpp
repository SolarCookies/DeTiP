// The misc loader's kinds of the search values (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/game_live/game_live_search_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool SearchValues(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  game::gameLiveSearchValues_s values{};
  fields.Read("values", values.thresholds);
  return fields.Give(std::move(values), sizeof(values), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"search values", SearchValues},
};

}  // namespace

std::span<const MiscKind> MiscKindsLive() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
