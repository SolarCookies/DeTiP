#pragma once

// The mods' items put into the game before it starts (docs/native_fabric_items.md): a tag for each, then the assets the game
// would have for an item of its own, its place in the shops and what it takes of the garden's budget. The classes the old
// mods have below "TiP/Item" are read as items too, each with the tag it names as its base.

#include <cstdint>
#include <string_view>
#include <vector>

#include "game/modding/items/item_asset.h"
#include "game/tags/tags.h"

namespace detip::native::modding::items {

// The tag of every item asset that passed its checks and of every old item class.
void AddTags(std::vector<tags::ModTag>& tags);

// The assets of every item with a tag. One that cannot be made is said: its tag stays, and the game takes it for one it has
// no assets of, as it has many of its own.
void MakeAssets();

// The tag of the item asset or item class at `path`; tags::kNoTag for none.
int32_t TagOf(std::string_view path);

// The item a mod's tag was made of; null for one of something else.
const Item* ItemOf(int32_t tag);

}  // namespace detip::native::modding::items
