// The misc loader's kinds of the speech bubbles and the splash screen (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool SpeechBubbleParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiXuiSpeechBubbleParams_s params{};
  fields.Read("startShowTimeSecs", params.startShowTimeSecs);
  fields.Read("endShowTimeSecs", params.endShowTimeSecs);
  fields.Read("slowScrollSpeed", params.slowScrollSpeed);
  fields.Read("fastScrollSpeed", params.fastScrollSpeed);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool SplashScreenParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiSplashScreenParams_s params{};
  for (uint32_t i = 0; i < 7; ++i) {
    fields.Aid("pictures", params.pictures[i], i);
  }
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"speech bubble params", SpeechBubbleParams},
    {"ui splash screen params", SplashScreenParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiBubble() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
