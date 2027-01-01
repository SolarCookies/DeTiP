// The misc loader's kinds of the star menu rings (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool StarMenuItems(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiStarMenuItems_s items;
  for (uint32_t i = 0; i < ui::kStarMenuLeaves; ++i) {
    ui::uiStarMenuItemRecord_s& record = items.records[i];
    fields.Read(Fields::Item("items", i, "item"), record.item);
    fields.Aid(Fields::Item("items", i, "texture"), record.texture);
    fields.Read(Fields::Item("items", i, "label"), record.label);
    fields.Read(Fields::Item("items", i, "colour"), record.colour);
    fields.Aid(Fields::Item("items", i, "disabledTexture"), record.disabledTexture);
    fields.Read(Fields::Item("items", i, "disabledLabel"), record.disabledLabel);
    fields.Read(Fields::Item("items", i, "description"), record.description);
  }
  fields.Read("locText", items.locText);
  fields.Read("topText", items.topText);
  return fields.Give(std::move(items), sizeof(items), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"star menu items", StarMenuItems},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiStarMenu() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
