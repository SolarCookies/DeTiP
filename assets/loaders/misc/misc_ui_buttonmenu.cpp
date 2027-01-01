// The misc loader's kinds of the button menu (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool ButtonMenuParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiButtonMenuParams_s params{};
  for (uint32_t i = 0; i < ui::kButtonMenuArts; ++i) {
    ui::uiButtonMenuArtRecord_s& art = params.art[i];
    fields.Aid(Fields::Item("art", i, "buttonAid"), art.buttonAid);
    fields.Aid(Fields::Item("art", i, "leafAid"), art.leafAid);
    fields.Aid(Fields::Item("art", i, "flashAid"), art.flashAid);
    fields.Colour(Fields::Item("art", i, "colour"), art.colour);
  }
  fields.Read("fadeTime", params.fadeTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui button menu params", ButtonMenuParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiButtonMenu() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
