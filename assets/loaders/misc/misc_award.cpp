// The misc loader's kinds of the award categories (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/award/award_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AwardCategories(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  award::awardCategoryTable_s table;
  table.categories.resize(fields.Count("categories"));
  for (uint32_t i = 0; i < table.categories.size(); ++i) {
    award::awardCategory_Insert_Structure_s& category = table.categories[i];
    fields.Aid(Fields::Item("categories", i, "texture"), category.texture);
    fields.Aid(Fields::Item("categories", i, "pip"), category.pip);
    fields.Read(Fields::Item("categories", i, "category"), category.category);
    fields.Read(Fields::Item("categories", i, "subcategory"), category.subcategory);
    fields.Read(Fields::Item("categories", i, "kind"), category.kind);
    fields.Read(Fields::Item("categories", i, "rosette"), category.rosette);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table) + table.categories.size() * sizeof(award::awardCategory_Insert_Structure_s));
  return fields.Give(std::move(table), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"award categories", AwardCategories},
};

}  // namespace

std::span<const MiscKind> MiscKindsAward() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
