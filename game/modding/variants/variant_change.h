#pragma once

// The change into a mod's custom variant (docs/native_fabric_variants.md 6.4), as the game's eat and Evolve strategies step
// through it: the meal asks for it, the Evolve strategy puts the variant on in its middle (VariantPutOn) and ends it.

#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// The evolve type a meal gives beside the game's own: kEvolveTypeCustomVariant when it makes a custom variant of the pinata,
// or when one was asked for before and has not come yet; 0 for neither.
int32_t VariantTypeOfMeal(avatar::avatarInst_s* actor, const avatar::avatarInst_s* food);

// The Evolve strategy of a custom variant is over: a pinata that is one now counts as made by the player.
void VariantChangeEnded(const avatar::avatarInst_s* actor);

}  // namespace detip::native::modding::variants
