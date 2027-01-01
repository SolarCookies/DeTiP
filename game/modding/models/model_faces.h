#pragma once

// The faces a pinata pulls in the game's clips (docs/native_fabric_models.md, 5). On the game's own models the clips do that:
// they blink, shut the eyes in sleep and look angry in a fight. A model of a mod's own that has the shape keys for it seldom
// has clips that move them all, so each clip that leaves them alone is given what most of the game's pinatas do in it.

#include <string_view>

#include "assets/authored/authored_clip.h"

namespace detip::native::modding::models {

// Gives a clip the face that goes with the game's clip of that name, in the blend shapes the model has.
void PullFace(std::string_view gameClip, assets::authored::SampledClip& clip);

}  // namespace detip::native::modding::models
