#pragma once

// The one pinata of a garden without a game, for variants_check: it wears what the check gives it, and a palette's graph
// recolours it (game/modding/variants/variant_palettes.h).

#include "fabric/game_api.h"
#include "game/modding/variants/variant_read.h"

namespace detip::native::modding::variants {

// The pinata wears the requirement from here on, null for none.
void StandInWears(const Requirement* requirement);
// The pinata as a script gets it.
fabric::Object StandInPinata();

}  // namespace detip::native::modding::variants
