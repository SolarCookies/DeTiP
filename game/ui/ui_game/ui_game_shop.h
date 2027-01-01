#pragma once

// ui_game_shop, native: the shops (stage 1 game/ui/ui_game/ui_game_shop.cpp and its ui_game_shop folder): a shop's
// assets and day pricing, the script and service a shopkeeper opens, the prices of a callout, the hunter and the
// tinker, the hunter's fetched animal, and the unlockables manager each profile keeps (its tables, trigger lists, net
// sync and profile save). The structs are in ui_game_shop_types.h. Functions are named after their stage 1 symbols.

#include <cstdint>

#include "game/ui/ui_game/ui_game_shop_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::desc {

struct descList_s;  // a save's description (stage 1 game/desc)

}  // namespace detip::native::desc

namespace detip::native::garden {

struct gardenShopUnit_s;  // one of the garden's shops: its item list and pricing (garden_types.h)

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (game/player)

}  // namespace detip::native::player

namespace detip::native::platform::online {

struct liveMsg_s;         // a received live message
struct liveMsgAddress_s;  // where a live message goes

}  // namespace detip::native::platform::online

namespace detip::native::ui {

// The shops' parameter tables (native only). The ui system's init copies the params assets' records into them
// (stage 1 ui_system/ui_system_pinata.cpp, uiSystemPinata_meOnInit); everything else reads them.
uiGameShopCalloutParams_s* uiGameShopCalloutGetParams();
uiGameShopHunterParams_s* uiGameShopHunterGetParams();
uiGameShopPetShopParams_s* uiGameShopPetShopGetParams();
uiGameShopTinkerParams_s* uiGameShopTinkerGetParams();

// The tables' text fields other modules read inline (native only): a hunter service's loc text aid and name, a tinker
// ticket's stats name, loc text aid, name and marking appearance, and the reel icon names the slot machine reads by
// their byte offset from the hunter's table (0x83D1E0A0), across the hunter's, the pet shop's and the tinker's tables
// as they lie in the guest's tweaks.
const char* uiGameShopHunterGetServiceLocAid(uint32_t service);
const char* uiGameShopHunterGetServiceName(uint32_t service);
const char* uiGameShopTinkerGetTicketStatsName(uint32_t ticket);
const char* uiGameShopTinkerGetTicketLocAid(uint32_t ticket);
const char* uiGameShopTinkerGetTicketName(uint32_t ticket);
const char* uiGameShopTinkerGetTicketAppearance(uint32_t ticket);
const char* uiGameShopGetIconTableText(uint32_t offset);

// The player's level the shops sell the mods' things by (native only, modding/things/shop_rows.h): the host's, or above
// every level with the cheat Unlock All Shop Items.
uint32_t uiGameShopGetSellingLevel();

// The obstacle removals the shops sell, read inline from support's table (supportPinataObstacleRemovalGetEntry) by the
// shops (native only): the player stat that makes a removal for sale (its obstacle's tag), the stat its purchase sets,
// the speech phrase list the shopkeeper tells of it with, and its price.
uint32_t uiGameShopObstacleGetAvailableStat(uint32_t removal);
uint32_t uiGameShopObstacleGetStat(uint32_t removal);
const char* uiGameShopObstacleGetPhrase(uint32_t removal);
int32_t uiGameShopObstacleGetPrice(uint32_t removal);

// ui_game_shop.
int32_t meGetParamsAid(uint32_t shop, uint8_t* aid, const char* suffix);
void meCalculateDefaultPricing(garden::gardenShopUnit_s* list, uint32_t shop);
void uiGameShopOpenService(uint32_t shop, void* script, void* service);
void meUpdateItems(garden::gardenShopUnit_s* list, int32_t shop);

// ui_game_shop_callout.
uint32_t uiGameShopCalloutGetCost(avatar::avatarInst_s* avatar);

// ui_game_shop_hunter.
void uiGameShopHunterClearFetchedAnimal();
int32_t uiGameShopHunterGetCost(uint32_t service, int32_t tag);
int32_t uiGameShopHunterHasFetchedAnimal();
int32_t uiGameShopHunterGetFetchedAnimal(int32_t* animal, uint32_t* service);

// ui_game_shop_tinker.
uint32_t uiGameShopTinkerGetCost(int32_t service, avatar::avatarInst_s* avatar);
int32_t uiGameShopTinkerGetTinkeredTag(avatar::avatarInst_s* avatar);

// ui_game_shop_unlockables_manager_inst.
uiGameShopUnlockablesManagerInst_s* uiGameShopUnlockablesManagerInstInit();
void uiGameShopUnlockablesManagerInstRelease(uiGameShopUnlockablesManagerInst_s* manager);
void meNewRowCallback(uiGameShopUnlockablesManagerInst_s* manager, uiGameShopUnlockablesRow_s* row);
uint32_t uiGameShopUnlockablesManagerInstMessageHandler(uiGameShopUnlockablesManagerInst_s* manager, obj::objMsg_s* msg);
void meClearLists(uiGameShopUnlockablesManagerInst_s* manager);
void meItemUnlockedCallback(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, uint32_t triggers, uint32_t sortKey);
void meUpdateLookupTable(uiGameShopUnlockablesManagerInst_s* manager, uint32_t tagClass);
uint32_t _uiGameShopUnlockablesManagerUnlockItem(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, uint32_t isNew, uint32_t sortKey, uint32_t sort);
int32_t meCompareSortKeys(const void* a, const void* b);
uint32_t uiGameShopUnlockablesManagerInstLoadUnlockable(uiGameShopUnlockablesManagerInst_s* manager, const void* saved);
void uiGameShopUnlockablesManagerInstCreateUnlockedList(uiGameShopUnlockablesManagerInst_s* manager, const db::dbUIMenuItems_s* items, ds::dsList2_s* list, uint32_t flags);
void meAddUnlockedEntryOfTag(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, ds::dsList2_s* list);
int32_t uiGameShopUnlockablesManagerInstIsTagUnlocked(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);
int32_t uiGameShopUnlockablesManagerInstHasUnlockedEntry(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);  // native only
void uiGameShopUnlockablesManagerInstUnlockSpecies(uiGameShopUnlockablesManagerInst_s* manager, uint32_t tag);

// ui_game_shop_unlockables_netsync.
uiGameShopUnlockablesRow_s* meTryToUnlockForHost(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);
void meCompressUnlockedItem(uint8_t* buffer, uint32_t* bit, int32_t tag);
void uiGameShopUnlockablesNetSyncSendUnlockSingleItem(int32_t tag);
void uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void uiGameShopUnlockablesNetSyncSendUnlockedItems(player::playerInst_s* player, const platform::online::liveMsgAddress_s* address);
void uiGameShopUnlockablesNetSyncHandleUnlockedItems(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void uiGameShopUnlockablesManagerInstCheckTrigger(uiGameShopUnlockablesManagerInst_s* manager, uint32_t trigger, int32_t tag, uint32_t kind);
void uiGameShopUnlockablesManagerInstSave(uiGameShopUnlockablesManagerInst_s* manager, uint32_t a, desc::descList_s* desc);

// ui_game_shop_unlockables_table_inst.
uiGameShopUnlockablesTableInst_s* uiGameShopUnlockablesTableInstInit(const uint8_t* aid, uiGameShopUnlockablesRowCallback callback, uiGameShopUnlockablesManagerInst_s* manager);

// ui_game_shop_unlockables_trigger_list.
uint32_t uiGameShopUnlockablesTriggerListAddEntry(uiGameShopUnlockablesTriggerList_s* triggers, uiGameShopUnlockablesRow_s* row);
int32_t uiGameShopUnlockablesTriggerListCompare(const void* a, const void* b);
int32_t uiGameShopUnlockablesTriggerListSearch(void* element, void* key);
void uiGameShopUnlockablesTriggerListCheckU32(uiGameShopUnlockablesTriggerList_s* triggers, uint32_t value, uiGameShopUnlockablesItemCallback callback, uiGameShopUnlockablesManagerInst_s* manager);
void uiGameShopUnlockablesTriggerListCheckTag(uiGameShopUnlockablesTriggerList_s* triggers, int32_t tag, uiGameShopUnlockablesItemCallback callback, uiGameShopUnlockablesManagerInst_s* manager);

}  // namespace detip::native::ui
