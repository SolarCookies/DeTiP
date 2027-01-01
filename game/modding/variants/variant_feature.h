#pragma once

// The custom variants as a feature of the mods (game/modding/modding_features.h): what each step of it does, in order.

namespace detip::native::modding::variants {

void DeclareVariants();  // the asset kinds and the parts of a garden's save
void ReadVariants();     // the assets, once the mods are loaded, and what they change of the game's requirements
void TickVariants(float seconds);

}  // namespace detip::native::modding::variants
