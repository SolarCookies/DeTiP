// The misc loader's kinds of the camera tool (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_ida.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool ToolCamera(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolCameraParamsRecord_s params{};
  fields.Read("skin", params.skin);
  fields.Read("fov", params.fov);
  fields.Read("farDist", params.farDist);
  fields.Read("shutterCue", params.shutterCue);
  fields.Read("zoomCue", params.zoomCue);
  fields.Read("statNeeded", params.statNeeded);
  fields.Read("statChance", params.statChance);
  fields.Aid("pipTextFull", params.pipTextFull);
  fields.Aid("pipTextNoDevice", params.pipTextNoDevice);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"cursor tool camera", ToolCamera},
};

}  // namespace

std::span<const MiscKind> MiscKindsCursorCamera() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
