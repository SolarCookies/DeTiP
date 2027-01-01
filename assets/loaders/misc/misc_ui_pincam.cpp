// The misc loader's kinds of the fight view's camera table (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_pincam_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool RemoteCameraFightParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityPincamCameraTuning_s tuning{};
  fields.Read("unknown_00", tuning.unknown_00);
  fields.Read("sideOnPitchLate", tuning.sideOnPitchLate);
  fields.Read("sideOnPitchEarly", tuning.sideOnPitchEarly);
  fields.Read("overShoulderYawOffset", tuning.overShoulderYawOffset);
  fields.Read("overShoulderDistance", tuning.overShoulderDistance);
  fields.Read("overShoulderHeight", tuning.overShoulderHeight);
  fields.Read("fightShotEnds", tuning.fightShotEnds);
  return fields.Give(std::move(tuning), sizeof(tuning), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"remote camera fight params", RemoteCameraFightParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiPincam() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
