// The misc loader's kinds of the credits sequence (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;
namespace scenecontrol = entity::scenecontrol;

bool CreditsSequence(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  scenecontrol::entitySceneControlPinataCreditsAnimals_s animals;
  const uint32_t count = fields.Count("records");
  for (uint32_t i = 0; i < count; ++i) {
    scenecontrol::entitySceneControlPinataCreditsAnimalRecord_s record{};
    fields.Read(Fields::Item("records", i, "kind"), record.kind);
    if (record.kind == 0) {
      break;
    }
    fields.Read(Fields::Item("records", i, "tag"), record.tag);
    fields.Read(Fields::Item("records", i, "name"), record.name);
    fields.Read(Fields::Item("records", i, "text"), record.text);
    animals.records.push_back(std::move(record));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(animals)) + BytesOf(animals.records);
  return fields.Give(std::move(animals), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"credits sequence", CreditsSequence},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityCredits() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
