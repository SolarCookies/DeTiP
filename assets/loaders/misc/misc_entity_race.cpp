// The misc loader's kind of the race's anim overrides (misc_kinds.h): fills the record the race copies from
// assetManOpen's pointer, from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <cstdint>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_anim_types.h"

namespace detip::native::assets::misc {

namespace {

using records::Fields;
namespace scenecontrol = entity::scenecontrol;

bool RaceAnimOverrides(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  scenecontrol::competitionRace2AnimOverrides_s overrides{};
  for (uint32_t i = 0; i < scenecontrol::kRaceAnimOverrideRows; ++i) {
    fields.Read(Fields::Item("rows", i, "speeds"), overrides.rows[i].speeds);
  }
  return fields.Give(std::move(overrides), sizeof(overrides), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"race anim overrides", RaceAnimOverrides},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityRace() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
