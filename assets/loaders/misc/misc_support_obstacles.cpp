// The misc loader's kinds of the obstacle removal lookup (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

// The words of an entry the installer wrote as one run of zeros (the first entry, which names no obstacle): the stat is
// its first word and the price its last, its two names empty.
constexpr uint32_t kEntryWords = (sizeof(support::supportPinataObstacleRemovalEntry_s) - sizeof(int32_t)) / sizeof(uint32_t);

// Each entry: its tag, then the 264 bytes after it, which the installer writes by the loose rule (named by their
// offset in "unknown_04"): the stat, the two names and the price as fields of their own, or one run of words when
// they are all zero but the price.
bool ObstacleRemoval(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataObstacleRemovalLookup_s lookup{};
  for (uint32_t i = 0; i < support::kObstacleRemovalEntries; ++i) {
    support::supportPinataObstacleRemovalEntry_s& entry = lookup.entries[i];
    fields.Read(Fields::Item("entries", i, "tag"), entry.tag);
    const std::string rest = Fields::Item("entries", i, "unknown_04");
    if (fields.Has(rest + "+0x4")) {
      fields.Read(rest + "+0x0", entry.stat);
      fields.Text(rest + "+0x4", entry.texture);
      fields.Text(rest + "+0x84", entry.phrase);
      fields.Read(rest + "+0x104", entry.price);
    } else {
      uint32_t words[kEntryWords] = {};
      fields.Read(rest + "+0x0", words);
      entry.stat = words[0];
      entry.price = static_cast<int32_t>(words[kEntryWords - 1]);
    }
  }
  return fields.Give(std::move(lookup), sizeof(lookup), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"obstacle removal", ObstacleRemoval},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportObstacles() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
