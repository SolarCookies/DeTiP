// The misc loader's kinds of the bag display (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool BagDisplayParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiBagDisplayUiParams_s params{};
  fields.Read("errorHoldSeconds", params.errorHoldSeconds);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui bag display params", BagDisplayParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiBag() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
