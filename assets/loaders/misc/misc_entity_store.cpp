// The misc loader's kinds of the store's globals (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;
namespace scenecontrol = entity::scenecontrol;

bool StoreGlobals(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  scenecontrol::entitySceneControlPinataStoreGlobals_s globals;
  const uint32_t count = fields.Count("records");
  for (uint32_t i = 0; i < count; ++i) {
    scenecontrol::entitySceneControlPinataStoreGlobalsRecord_s record{};
    fields.Read(Fields::Item("records", i, "type"), record.type);
    if (record.type == 0) {
      break;
    }
    fields.Read(Fields::Item("records", i, "value0"), record.value0);
    // A slot's class record (type 2) is three words; only the layout record (type 1) has the items a slot holds.
    if (fields.Has(Fields::Item("records", i, "value1"))) {
      fields.Read(Fields::Item("records", i, "value1"), record.value1);
    }
    globals.records.push_back(record);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(globals)) + BytesOf(globals.records);
  return fields.Give(std::move(globals), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"store globals", StoreGlobals},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityStore() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
