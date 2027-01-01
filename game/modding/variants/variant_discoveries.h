#pragma once

// The custom variants the player has made (docs/native_fabric_variants.md 7 and 9): counted apart from the game's own, whose
// stats and awards a mod's variant never touches, and kept in the garden's save by their requirements' paths, so one whose
// mod is gone is found again when it is back.
//
// Game thread.

#include <string_view>

namespace detip::native::modding::variants {

// Declares the part of the save, after the wearers' (variant_wearers.h): a save from before discoveries were kept counts the
// variants its pinatas are.
void VariantDiscoveriesDeclare();

// The player made this variant.
void VariantDiscover(std::string_view requirement);
bool VariantDiscovered(std::string_view requirement);

}  // namespace detip::native::modding::variants
