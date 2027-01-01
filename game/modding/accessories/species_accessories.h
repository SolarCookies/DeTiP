#pragma once

// What a mod's species wears (docs/native_fabric_models.md, 8). The game has each accessory once for every species of its own,
// made to that one's shape and bound to its joints. A mod's species wears those of the species whose body it has. With a model
// of the mod's own they are put on joint by joint, as large as that model's head, body and feet are.

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "assets/authored/body_shape.h"
#include "game/anim/anim_types.h"
#include "game/ml/ml_types.h"

namespace detip::native::modding::accessories {

// The species whose accessory models a species wears: itself for one of the game's.
int32_t WornBySpecies(int32_t species);

// How a species' accessories are put on a model that is not the one they were made for.
class Fitting {
 public:
  // By the joints the accessories are bound to: how most are put on, and how those are that go by the eyes.
  using Joints = std::vector<assets::authored::WornJoint>;

  Fitting() = default;
  Fitting(Joints joints, Joints byEyes) : joints_(std::move(joints)), byEyes_(std::move(byEyes)) {}

  // An accessory's pose from its wearer's: each of its joints where the wearer's own one for it is. `position` is where it is
  // worn (pinataactorAccessoryPos_e).
  void Pose(int32_t position, const anim::animPose_s& wearer, anim::animPose_s& accessory) const;
  // How much larger the wearer's body is than the one they were made for.
  float Size() const;

 private:
  Joints joints_;
  Joints byEyes_;
};

// None for a species that wears what was made for its model, as every one of the game's does. Read at the first ask.
const Fitting* FittingOf(int32_t species);

}  // namespace detip::native::modding::accessories
