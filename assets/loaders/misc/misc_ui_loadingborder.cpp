// The misc loader's kinds of the loading border (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool LoadingBorderParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiLoadingBorderStaticParams_s params{};
  fields.Read("tipSeconds", params.tipSeconds);
  fields.Read("tipGap", params.tipGap);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"loading border params", LoadingBorderParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiLoadingBorder() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
