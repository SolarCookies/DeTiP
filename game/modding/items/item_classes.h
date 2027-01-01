#pragma once

// The item classes of the old mods (docs/native_fabric_items.md 6): a class below "TiP/Item" names a tag of the game
// ("tag"), and its avatars were that item with the mod's components on it. Here each is an item of its own, a tag with the
// one it names as its base, and what an old mod's shop catalog says of it is its price and its place in the shops.

#include <vector>

#include "game/modding/items/item_asset.h"

namespace detip::native::modding::items {

std::vector<Item> ItemsOfClasses();

}  // namespace detip::native::modding::items
