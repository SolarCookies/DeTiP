// The misc loader's kinds of the attract sequence (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_frontend_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AttractSequenceParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiAttractSequenceParams_s params{};
  fields.Read("unknown_00", params.unknown_00);
  fields.Read("idleTime", params.idleTime);
  fields.Read("attractLength", params.attractLength);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"attract sequence params", AttractSequenceParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiFrontend() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
