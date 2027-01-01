// The misc loader's kinds of the cocoon's scale spline (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool CocoonScaleSpline(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStatePinataCocoonScaleSpline_s spline{};
  fields.Read("x", spline.x);
  fields.Read("y", spline.y);
  fields.Read("z", spline.z);
  return fields.Give(std::move(spline), sizeof(spline), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"cocoon scale spline", CocoonScaleSpline},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityCocoon() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
