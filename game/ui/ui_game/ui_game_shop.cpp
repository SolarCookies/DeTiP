// ui_game_shop, native: the shops' assets and day pricing (stage 1 game/ui/ui_game/ui_game_shop.cpp, docs/re/shop.md 1
// and 2.2): a shop's asset ids by its index, its pricing rolled once a day, its list of unlocked items made again when
// more were unlocked, and the script and service a shopkeeper opens. Also the shops' parameter tables, which the guest
// keeps in the ui system's tweaks (0x83D1E024) and natively are globals of this module.

#include <cstdint>
#include <iterator>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cheats/cheats.h"
#include "game/cheats/cheats_shops.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/things/shop_rows.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_support.h"
#include "game/ui/ui_game/ui_game_shop_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

// The shops' names by index (0x820D3464): an asset's name is its kind's suffix, then the shop's.
constexpr const char* kShopNames[] = {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston", "MAX_SHOP", "ArcticSubgarden", "DesertSubgarden"};
constexpr uint32_t kParamsNameSize = 2048;  // the static buffer the name is printed into (0x83E9ECB0)
constexpr const char* kFormatParams = "%s%s";        // 0x82111144
constexpr const char* kSuffixPricing = "shopPricing";  // 0x82149FFC
constexpr const char* kSuffixItems = "shopItems";      // 0x8214A008

constexpr float kSecondsToDays = 1.0f / 86400.0f;  // 0x82161198 (0x37422E45)

// The script of each shopkeeper by shop index, and the service of the first (services 36 to 44).
constexpr const char* kShopScripts[] = {
    "aid_script_pinata_game_shop_generalstore",  // 0x8214A014
    "aid_script_pinata_game_shop_postoffice",    // 0x8214A040
    "aid_script_pinata_game_shop_doctor",        // 0x8214A088
    "aid_script_pinata_game_shop_inn",           // 0x8214A068
    "aid_script_pinata_game_shop_builder",       // 0x8214A0F4
    "aid_script_pinata_game_shop_petshop",       // 0x8214A118
    "aid_script_pinata_game_shop_tinker",        // 0x8214A0AC
    "aid_script_pinata_game_shop_hunter",        // 0x8214A0D0
    "aid_script_pinata_game_shop_langston",      // 0x8214A13C
};
constexpr uint32_t kFirstShopService = 36;
constexpr uint32_t kScriptNameSize = 128;
constexpr uint32_t kScriptNameCount = 127;

// The block growth of a shop's list.
constexpr int32_t kShopListGrowth = 4;

// The shops' parameter tables (the guest's tweaks: calloutCost at +8, hunterParams at +124, petShopParams at +1268,
// tinkerParams at +4724).
uiGameShopCalloutParams_s sCalloutParams{};
uiGameShopHunterParams_s sHunterParams{};
uiGameShopPetShopParams_s sPetShopParams{};
uiGameShopTinkerParams_s sTinkerParams{};

}  // namespace

uiGameShopCalloutParams_s* uiGameShopCalloutGetParams() {
  return &sCalloutParams;
}

uiGameShopHunterParams_s* uiGameShopHunterGetParams() {
  return &sHunterParams;
}

uiGameShopPetShopParams_s* uiGameShopPetShopGetParams() {
  return &sPetShopParams;
}

uiGameShopTinkerParams_s* uiGameShopTinkerGetParams() {
  return &sTinkerParams;
}

const char* uiGameShopHunterGetServiceLocAid(uint32_t service) {
  return sHunterParams.services[service].locAid;
}

const char* uiGameShopHunterGetServiceName(uint32_t service) {
  return sHunterParams.services[service].name;
}

const char* uiGameShopTinkerGetTicketStatsName(uint32_t ticket) {
  return sTinkerParams.tickets[ticket].statsName;
}

const char* uiGameShopTinkerGetTicketLocAid(uint32_t ticket) {
  return sTinkerParams.tickets[ticket].locAid;
}

const char* uiGameShopTinkerGetTicketName(uint32_t ticket) {
  return sTinkerParams.tickets[ticket].name;
}

const char* uiGameShopTinkerGetTicketAppearance(uint32_t ticket) {
  return sTinkerParams.tickets[ticket].appearance;
}

// The guest's three tables lie end to end from the hunter's (0x83D1E0A0): the slot machine reads its icon names by
// their byte offset from it, so the offset picks the table, then the text in it.
const char* uiGameShopGetIconTableText(uint32_t offset) {
  if (offset < sizeof(sHunterParams)) {
    return reinterpret_cast<const char*>(&sHunterParams) + offset;
  }
  offset -= static_cast<uint32_t>(sizeof(sHunterParams));
  if (offset < sizeof(sPetShopParams)) {
    return reinterpret_cast<const char*>(&sPetShopParams) + offset;
  }
  offset -= static_cast<uint32_t>(sizeof(sPetShopParams));
  return reinterpret_cast<const char*>(&sTinkerParams) + offset;
}

// meGetParamsAid(shop, aid, suffix): the aid of the shop's asset named suffix then shop ("shopPricingGeneralStore").
// Returns gameAssetRefGetAid's answer. The original prints the name into a 2048 byte static (0x83E9ECB0); natively it
// is a local buffer.
int32_t meGetParamsAid(uint32_t shop, uint8_t* aid, const char* suffix) {
  char name[kParamsNameSize];
  libcmt::sprintf_s(name, kParamsNameSize, kFormatParams, suffix, kShopNames[shop]);
  return game::gameAssetRefGetAid(name, aid);
}
DETIP_NATIVE(sub_825B3300, meGetParamsAid);

// meCalculateDefaultPricing(list, shop): the day's pricing rolled from the shop's shopPricing: a factor of 1, or a sale
// at a factor between the sale's bounds, or 1 varied by up to the variance either way; the sell back factor copied.
// The shop's flags hold whether a sale is on, its rate the factor.
void meCalculateDefaultPricing(garden::gardenShopUnit_s* list, uint32_t shop) {
  uint8_t aid[asset::kAidSize];
  meGetParamsAid(shop, aid, kSuffixPricing);
  const uiGameShopPricing_s* const pricing = static_cast<const uiGameShopPricing_s*>(asset::assetManOpen_821D1CD0(aid));
  list->flags = 0;
  list->rate = 1.0f;
  list->sellRate = pricing->sellBack;
  // Each test is the original's bgt: a NaN roll goes on as a lower one does.
  if (!(ml::RandomUnit() > pricing->noChange)) {
    if (!(ml::RandomUnit() > pricing->noSale)) {
      const float low = pricing->saleMin;
      const float range = pricing->saleMax - low;
      const float roll = ml::RandomUnit();
      list->flags = 1;
      list->rate = low + range * roll;
    } else {
      const float variance = pricing->variance;
      const float low = -variance;
      const float range = variance - low;
      const float roll = ml::RandomUnit();
      list->rate += low + range * roll;
    }
  }
  asset::assetManCloseData(pricing);
}
DETIP_NATIVE(sub_825B3370, meCalculateDefaultPricing);

// uiGameShopOpenService(shop, script, service): the script of the shop's keeper (copied into a 128 byte buffer) and its
// service id; both stay empty for a shop past Langston.
void uiGameShopOpenService(uint32_t shop, void* script, void* service) {
  char* const scriptName = static_cast<char*>(script);
  uint32_t* const serviceId = static_cast<uint32_t*>(service);
  scriptName[0] = 0;
  *serviceId = 0;
  if (shop >= std::size(kShopScripts)) {
    return;
  }
  libcmt::strncpy_s(scriptName, kScriptNameSize, kShopScripts[shop], kScriptNameCount);
  *serviceId = kFirstShopService + shop;
}
DETIP_NATIVE(sub_825B3508, uiGameShopOpenService);

namespace {

// Native only: how many of the mods' things are for sale, more of them as the player's level rises. None without mods.
uint32_t ModsThingsForSale() {
  return modding::things::HasShopRows() ? static_cast<uint32_t>(modding::things::ShopRowsAt(uiGameShopGetSellingLevel()).size()) : 0u;
}

}  // namespace

// meUpdateItems(list, shop): as a shop opens, its pricing rolled again on a new day (the general store rolls it, the
// others go back to 1 without a sale), and its list made again from shopItems when the host has unlocked more since.
// The shop's budget entry holds the day it was priced, its last word how many items were unlocked when its list was
// made.
//
// Retail quirk: a host without unlockables reads its count from guest address 24 and makes the list from a manager at
// guest address 0; natively the list is left as it is then.
void meUpdateItems(garden::gardenShopUnit_s* list, int32_t shop) {
  const player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    const int32_t day = ml::fpu::ConvertToInt32TowardZero(player->time.playedPinataSecs * kSecondsToDays);
    if (day > list->budgetEntry) {
      if (shop != 0) {
        list->flags = 0;
        list->rate = 1.0f;
      } else {
        meCalculateDefaultPricing(list, 0u);
      }
    }
    list->budgetEntry = day;
  }
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return;
  }
  uiGameShopUnlockablesManagerInst_s* const manager = unlockables::ManagerOfPlayer(host);
  if (manager == nullptr) {
    return;
  }
  const uint32_t unlocked = manager->unlocked.listSize + ModsThingsForSale();
  // Native only: the cheat Unlock All Shop Items (game/cheats) makes a list again that it made in its other state.
  if (unlocked == static_cast<uint32_t>(list->unknown_24) && !cheats::cheatsShopListStale(list)) {
    return;
  }
  ds::dsList2Destruct(&list->items);
  ds::dsList2ConstructX(&list->items, static_cast<int32_t>(sizeof(uiGameShopUnlockedEntry_s)), kShopListGrowth, 0);
  uint8_t aid[asset::kAidSize];
  meGetParamsAid(static_cast<uint32_t>(shop), aid, kSuffixItems);
  const db::dbUIMenuItems_s* const items = static_cast<const db::dbUIMenuItems_s*>(asset::assetManOpen_821D1CD0(aid));
  cheats::ShopItemsManager from(manager, list);  // native only: the cheat Unlock All Shop Items
  uiGameShopUnlockablesManagerInstCreateUnlockedList(from.Get(), items, &list->items, 0u);
  asset::assetManCloseData(items);
  list->unknown_24 = static_cast<int32_t>(unlocked);
}
DETIP_NATIVE(sub_825B3688, meUpdateItems);

uint32_t uiGameShopGetSellingLevel() {
  constexpr uint32_t kStatLevel = 9343;  // the experience bar's level
  if (cheats::cheatsOn(cheats::Cheat::kUnlockShopItems)) {
    return UINT32_MAX;
  }
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatLevel, player::playerMainGetHost());
}

uint32_t uiGameShopObstacleGetAvailableStat(uint32_t removal) {
  return static_cast<uint32_t>(support::supportPinataObstacleRemovalGetEntry(removal).tag);
}

uint32_t uiGameShopObstacleGetStat(uint32_t removal) {
  return support::supportPinataObstacleRemovalGetEntry(removal).stat;
}

const char* uiGameShopObstacleGetPhrase(uint32_t removal) {
  return support::supportPinataObstacleRemovalGetEntry(removal).phrase;
}

int32_t uiGameShopObstacleGetPrice(uint32_t removal) {
  return support::supportPinataObstacleRemovalGetEntry(removal).price;
}

}  // namespace detip::native::ui
