// The misc loader's kinds of the guide text (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"

namespace detip::native::assets::misc {

namespace {

using records::Fields;

bool GuideTextParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::GuideTextParams_s params{};
  fields.Read("delayFrames", params.delayFrames);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui guide text params", GuideTextParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiGuideText() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
