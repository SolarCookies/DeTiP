// The misc loader's kind of a plant's catalyst items (misc_kinds.h): it fills the record its readers cast assetManOpen's
// pointer to, from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/bif/bif_types.h"

namespace detip::native::assets::misc {

namespace {

using records::Fields;

bool PlantCatalysts(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  bif::bifCatalystItems_s items{};
  fields.Read("catalystMask", items.catalystMask);
  return fields.Give(std::move(items), sizeof(items), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"plant catalysts", PlantCatalysts},
};

}  // namespace

std::span<const MiscKind> MiscKindsBif() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
