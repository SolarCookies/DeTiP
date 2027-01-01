#pragma once

// cheats, native only: the shop cheats' calls from the game's own functions (cheats_shops.cpp, docs/native_cheats.md).

#include <cstdint>

#include "game/ui/ui_game/ui_game_shop_types.h"

namespace detip::native::garden {

struct gardenShopUnit_s;

}  // namespace detip::native::garden

namespace detip::native::cheats {

// Unlock All Shops: while a star menu that has shop leaves builds them (StarMenu::_MeRefreshOrBuildMenu of the tool ring,
// type 0, or the village ring, type 2) or a pressed leaf opens its shop (StarMenu::_MeOpenService), for as long as it
// lives, the shopkeepers' stats read as set (cheatsShopStatAnswer).
class ShopsOpen {
 public:
  explicit ShopsOpen(bool opens);
  ~ShopsOpen();
  ShopsOpen(const ShopsOpen&) = delete;
  ShopsOpen& operator=(const ShopsOpen&) = delete;

 private:
  bool counted_;
};

// Unlock All Shops, from playerInstSendMessage's stat query (646): the value the player's stat is answered with, set
// for a shopkeeper's stat (4632 to 4640) inside a ShopsOpen, else the player's own.
uint32_t cheatsShopStatAnswer(uint32_t stat, uint32_t value);

// Unlock All Shop Items, from meUpdateItems: whether a shop's list was made with the cheat in the other state, so it is
// made again although the player's unlocked count is the same.
bool cheatsShopListStale(const garden::gardenShopUnit_s* list);

// Unlock All Shop Items, in meUpdateItems: the manager a shop's list is made from, for as long as it lives. With the
// cheat off, the player's own; on, a manager of its own holding the player's unlocked entries and an entry for every
// row of the shop unlock tables the player has not unlocked, made as unlocking it would make it. The player's manager
// and save are never touched.
class ShopItemsManager {
 public:
  ShopItemsManager(ui::uiGameShopUnlockablesManagerInst_s* player, const garden::gardenShopUnit_s* list);
  ~ShopItemsManager();
  ShopItemsManager(const ShopItemsManager&) = delete;
  ShopItemsManager& operator=(const ShopItemsManager&) = delete;

  ui::uiGameShopUnlockablesManagerInst_s* Get() { return every_ ? &own_ : player_; }

 private:
  ui::uiGameShopUnlockablesManagerInst_s* player_;
  bool every_ = false;
  ui::uiGameShopUnlockablesManagerInst_s own_{};
};

}  // namespace detip::native::cheats
