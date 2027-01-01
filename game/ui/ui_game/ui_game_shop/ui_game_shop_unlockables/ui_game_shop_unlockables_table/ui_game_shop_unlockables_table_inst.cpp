// ui_game_shop_unlockables_table_inst, native: a shopUnlockables table loaded into the unlockables manager (stage 1
// game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_table/
// ui_game_shop_unlockables_table_inst.cpp, docs/re/shop.md 2.1): its records copied into rows and each row handed to
// the manager as it is made.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_support.h"

namespace detip::native::ui {

using namespace unlockables;

// uiGameShopUnlockablesTableInstInit(aid, callback, manager): the table made from the shopUnlockables asset (a
// uiGameShopUnlockablesAsset_s): each record becomes a 48 byte row (its first word and waiting bits cleared) and goes to
// meNewRowCallback. Returns the table.
//
// Retail quirk: the callback argument is ignored; the compiler folded in the only one passed (meNewRowCallback).
uiGameShopUnlockablesTableInst_s* uiGameShopUnlockablesTableInstInit(const uint8_t* aid, [[maybe_unused]] uiGameShopUnlockablesRowCallback callback, uiGameShopUnlockablesManagerInst_s* manager) {
  const auto* const data = static_cast<const uiGameShopUnlockablesAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  const uint32_t count = data != nullptr ? static_cast<uint32_t>(data->records.size()) : 0u;
  uiGameShopUnlockablesTableInst_s* const table = static_cast<uiGameShopUnlockablesTableInst_s*>(Alloc(static_cast<uint32_t>(sizeof(uiGameShopUnlockablesTableInst_s))));
  uiGameShopUnlockablesRow_s* const rows = static_cast<uiGameShopUnlockablesRow_s*>(Alloc(count * static_cast<uint32_t>(sizeof(uiGameShopUnlockablesRow_s))));
  table->rows = rows;
  table->count = count;
  for (uint32_t index = 0; index < count; ++index) {
    uiGameShopUnlockablesRow_s* const row = &rows[index];
    row->unknown_00 = 0;
    row->record = data->records[index];
    row->waiting = 0;
    meNewRowCallback(manager, row);
  }
  asset::assetManCloseData(data);
  return table;
}
DETIP_NATIVE(sub_825B2DF8, uiGameShopUnlockablesTableInstInit);

}  // namespace detip::native::ui
