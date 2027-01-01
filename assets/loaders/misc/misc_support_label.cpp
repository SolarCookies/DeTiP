// The misc loader's kinds of the tags' globals and colours (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool LabelGlobals(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataLabelGlobals_s globals;
  for (uint32_t i = 0; i < support::kLabelGlobalsNames; ++i) {
    fields.Read(Fields::Item("names", i, "name"), globals.names[i]);
  }
  return fields.Give(std::move(globals), sizeof(globals), out, problem);
}

bool TagColours(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataLabelColourTable_s table;
  fields.Read("count", table.count);
  fields.Read("savedColours", table.savedColours);
  fields.Read("colours", table.colours);
  if (table.count < 0 || static_cast<size_t>(table.count) > table.colours.size()) {
    fields.Refuse(std::format("its count {} is not within its {} colours", table.count, table.colours.size()));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.colours);
  return fields.Give(std::move(table), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"label globals", LabelGlobals},
    {"tag colours", TagColours},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportLabel() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
