// The misc loader's kinds of the alerts (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AlertParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiAlertParams_s params{};
  fields.Read("speed", params.speed);
  fields.Read("lifetime", params.lifetime);
  fields.Read("hiddenOpacity", params.hiddenOpacity);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui alert params", AlertParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiAlert() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
