#pragma once

// The words for "has eaten one of these" on the journal's variant pages (docs/native_fabric_variants.md 9). The game has no
// sentence with a gap for the item: each species' requirement has a text asset of its own, written out in every language. So a
// mod's requirement borrows the text of a game's requirement that asks for the same item, and shows the item's name alone
// where no species of the game eats one.

#include <cstdint>
#include <string>
#include <vector>

namespace detip::native::modding::variants {

// Makes a text asset for a requirement of one meal, any of these tags. False when there are no words for them. Called while
// the mods' assets are made (assets/asset_made.h).
bool MakeMealTexts(const std::string& name, const std::vector<int32_t>& items);

}  // namespace detip::native::modding::variants
