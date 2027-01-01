#pragma once

// A home of a mod is two things of the game (docs/native_fabric_items.md 10): the building site Willy Builder sells and the home
// that comes out of it. A file makes the home; its site is an item too, made here from the site of the home whose body it has.

#include <optional>

#include "game/modding/items/item_asset.h"

namespace detip::native::modding::items {

// The site of a home, which takes the home's place in the shop. None for one with the body of a home nobody builds (the
// village's own).
std::optional<Item> TakeSite(Item& home);

// The home is no home of those who live in its base's: it leaves the tag group that stands for that one alone, unless its file
// asks for it.
void LeaveBaseHome(Item& home);

}  // namespace detip::native::modding::items
