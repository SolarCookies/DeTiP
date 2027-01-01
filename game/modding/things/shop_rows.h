#pragma once

// shop rows, native only: the mods' things the shops sell (docs/native_fabric_pinatas.md 5.9). A row says a tag is sold from
// a level on; the shops it is in are the ones that sell its whole class, and the ones that sell the tag it is modelled on by
// name, less those that leave either out.
//
// The rows are looked at as a shop makes its list (uiGameShopUnlockablesManagerInstCreateUnlockedList) and are never among
// what the player has unlocked. So neither the profile nor another box ever hears of them, a mod added later has its things
// for sale at once and one taken away leaves nothing behind. Without mods there are none, and the shops are the game's.
//
// Game thread.

#include <cstdint>
#include <vector>

namespace detip::native::modding::things {

struct ShopRow {
  int32_t tag = 0;
  int32_t level = 0;  // the player's level it is sold from
};

// Adds a row, its tag one the registry has. In a feature's makeAssets; a shop shows the rows after its own things, in the
// order they were added.
void AddShopRow(const ShopRow& row);

// Whether there are any, sold yet or not.
bool HasShopRows();
// The rows whose level a player of this level has reached.
std::vector<ShopRow> ShopRowsAt(uint32_t level);
// Whether one of them is a tag's.
bool IsSoldAt(int32_t tag, uint32_t level);

}  // namespace detip::native::modding::things
