// The misc loader's kinds of the special abilities (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool SpecialAbility(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataSpecialAbilityParams_s ability{};
  fields.Read("id", ability.id);
  fields.Read("duration", ability.duration);
  if (fields.Has("strength")) {
    fields.Read("strength", ability.strength);
  }
  if (fields.Has("firstFx")) {
    fields.Read("firstFx", ability.firstFx);
  }
  if (fields.Has("secondFx")) {
    fields.Read("secondFx", ability.secondFx);
  }
  if (fields.Has("locator")) {
    fields.Read("locator", ability.locator);
  }
  return fields.Give(std::move(ability), sizeof(ability), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"special ability", SpecialAbility},
    {"special ability strength", SpecialAbility},
    {"special ability fx", SpecialAbility},
    {"special ability fx pair", SpecialAbility},
    {"special ability fx locator", SpecialAbility},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportAnimal() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
