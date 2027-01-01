// desc_add_shop_unlockable, native: a shop unlockable's component (type 9, version 20): its 40 byte save unit.

#include <cstring>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/ui/ui_game/ui_game_shop_types.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kVersion = 20;

}  // namespace

// descAddShopUnlockable(saved, a, list): a shop unlockable component added to the list with a copy of the save unit.
// The original answers the component (or 0); the callers ignore it.
void descAddShopUnlockable(const ui::uiGameShopUnlockableSaved_s* saved, [[maybe_unused]] uint32_t unused, descList_s* desc) {
  uint8_t* entry = descComAdd(desc, kDescShopUnlockable, kVersion);
  if (entry == nullptr) {
    return;
  }
  uint8_t* data = entry + kDescData;
  if (static_cast<const void*>(data) != static_cast<const void*>(saved)) {
    std::memcpy(data, saved, sizeof(*saved));
  }
}
DETIP_NATIVE(sub_822EEEB8, descAddShopUnlockable);

}  // namespace detip::native::desc
