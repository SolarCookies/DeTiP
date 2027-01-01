// The misc loader's kinds of the asset references (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/game/game_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AssetReferences(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  game::gameAssetRefTable_s table;
  table.links.resize(fields.Count("links"));
  for (uint32_t i = 0; i < table.links.size(); ++i) {
    fields.Read(Fields::Item("links", i, "label"), table.links[i].aidLabel);
    fields.Read(Fields::Item("links", i, "aid"), table.links[i].assetId);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.links);
  return fields.Give(std::move(table), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"asset references", AssetReferences},
};

}  // namespace

std::span<const MiscKind> MiscKindsGameRef() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
