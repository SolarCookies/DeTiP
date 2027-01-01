// garden_shop, native: the garden's shops (stage 1 game/garden/garden_shop.cpp): their price entries, the shop border
// screen (a ShopBorder XUI scene the UI system holds), opening a shop for a cursor, the move into it, and leaving it.

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_shop_pending.h"
#include "game/garden/garden_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_game/ui_game_shop_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_border_types.h"

namespace detip::native::garden {

using namespace support;

namespace {

// No XUI handle id.
constexpr int32_t kNoId = -1;

// The border's substates: the shop, and the two it leaves through; the ambient tune events of the shop and the garden.
constexpr uint32_t kBorderSubstateShop = 5;
constexpr uint32_t kBorderSubstateLeaveA = 6;
constexpr uint32_t kBorderSubstateLeaveB = 8;
constexpr uint32_t kTuneEventShop = 6;
constexpr uint32_t kTuneEventGarden = 7;

// The cursor's two pending shop visits (the first taken by opening a shop, the second by its tool or the move in).
constexpr uint32_t kVisitOpened = 0;
constexpr uint32_t kVisitShop = 1;

// The shops with price entries, their names and the pricing asset's label ("shopPricing" and the shop's name).
constexpr const char* kShopNames[kGardenPricedShops] = {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston"};
constexpr uint32_t kPricingNameSize = 2048;

// The app scenes popped for a shop: the first of ids 35 to 44 on the stack. The shops are 36 to 44 (docs/native_budget.md
// 2.7) and no scene is pushed with 35, but the original's loop starts there (0x824E8888), so this one does too.
constexpr int32_t kFirstShopSceneId = 35;
constexpr int32_t kEndShopSceneId = 45;

// The services in use, a signed byte a player slot.
constexpr uint32_t kServiceSlots = 9;

// The shop kinds: 0 selling, 1 a sub garden's shop, 2 the doctor (or tinker), 6 one a guest cannot open; the player
// permissions of a guest.
constexpr int32_t kShopSell = 0;
constexpr int32_t kShopSubGarden = 1;
constexpr int32_t kShopDoctor = 2;
constexpr int32_t kShopGuestRefused = 6;
constexpr uint32_t kPlayerPermissionsGuest = 1;

// The shop's XUI scene, the abilities it sets and the message the UI is told with.
constexpr uint32_t kSceneShop = 85;
constexpr uint32_t kAbilityShopping = 106;
constexpr uint32_t kAbilitySubGardenShop = 194;
constexpr uint32_t kMsgShopOpened = 661;

// The marker token's shop words the tool set up clears and sets.
constexpr uint32_t kTokenRecoil = 308;
constexpr uint32_t kTokenItemCost = 328;
constexpr uint32_t kTokenPlacedA = 332;
constexpr uint32_t kTokenPlacedB = 340;
constexpr uint32_t kTokenCount = 344;
constexpr uint32_t kTokenHuntedItem = 348;
constexpr uint32_t kToken836 = 836;
constexpr uint32_t kTokenShortcut = 840;

// The speech lists of the shopkeepers (selling and the doctor; the doctor's is also its tool image's tag), the
// doctor's look flags, and the tools a shop opens (none, selling and the doctor's).
constexpr int32_t kSpeechSell = 1830;
constexpr int32_t kSpeechDoctor = 1832;
constexpr uint32_t kDoctorLook = 0x404800;
constexpr uint32_t kToolNone = 1;
constexpr uint32_t kToolSell = 3;
constexpr uint32_t kToolDoctor = 6;
constexpr uint32_t kToolKindSell = 11;
constexpr uint32_t kToolKindDoctor = 14;
constexpr uint32_t kToolCount = 50;
constexpr uint32_t kDoctorImageSize = 16;

// The bit of a pinata's juice props that keeps it from being sold.
constexpr uint32_t kPropsNotForSale = 0x200000;

// The shop tool's parameters (40 bytes on the guest), laid out as the slot machine's cursorToolParams_s
// (entity_scenecontrol_pinata_slotmachine_pending.h) for cursorInstOpenToolEx.
struct gardenShopToolParams_s {
  uint32_t kind;
  int32_t tag;
  int32_t price;
  Ptr<player::playerInst_s> player;
  Ptr<void> owner;
  uint32_t count;
  Ptr<void> image;
  uint32_t imageSize;
  Ptr<uint32_t> look;
  uint32_t extra;
};

// The garden's shop border as the ShopBorder scene it is (ui_xui_ingame_shop_border_types.h).
ui::uiShopBorder_s* ShopBorderOf(gardenShopBorder_s* border) {
  return reinterpret_cast<ui::uiShopBorder_s*>(border);
}

// The border told to leave: closed at once with closeNow (its scene's close immediately, the class's +136), else told
// its service scene is no longer to be shown (+580) and, for a service shop (+576, whose border showed at once),
// closed, or else moved to its leaving substate (+588: 6 from substates 0, 1, 2 and 5; 8 from 3, 4 and 9; none from 6
// to 8).
void LeaveBorder(gardenShopBorder_s* border, uint32_t closeNow) {
  ui::uiShopBorder_s* const shop = ShopBorderOf(border);
  ui::uiXuiScene_s* const scene = &shop->border.scene.scene;
  if (closeNow != 0) {
    scene->vtable->closeImmediately(scene, 0u);
    return;
  }
  shop->loading = 1;
  if (shop->service != 0) {
    ui::XuiClass_Scene__Close(scene);
    return;
  }
  switch (shop->substate) {
    case 0:
    case 1:
    case 2:
    case 5:
      ui::ShopBorder___MeSetSubstate(ShopBorderOf(border), kBorderSubstateLeaveA);
      break;
    case 3:
    case 4:
    case 9:
      ui::ShopBorder___MeSetSubstate(ShopBorderOf(border), kBorderSubstateLeaveB);
      break;
    default:
      break;
  }
}

// A pending shop visit of the cursor taken, when there is one.
void TakeVisit(cursor::cursorInst_s* cursor, uint32_t visit) {
  uint32_t* const pending = cursor::cursorInstGetShopVisit(cursor, visit);
  if (*pending == 0) {
    return;
  }
  uint32_t* const count = cursor::cursorInstGetShopVisitCount(cursor);
  *pending = 0;
  --*count;
}

// A pending shop visit of the cursor added, unless it is pending already.
void AddVisit(cursor::cursorInst_s* cursor, uint32_t visit) {
  uint32_t* const pending = cursor::cursorInstGetShopVisit(cursor, visit);
  if (*pending != 0) {
    return;
  }
  uint32_t* const count = cursor::cursorInstGetShopVisitCount(cursor);
  *pending = 1;
  ++*count;
}

// The cursor a shop works on: the one given, or the garden scene's (null without a scene).
cursor::cursorInst_s* ShopCursor(gardenMain_s* garden, cursor::cursorInst_s* cursor) {
  if (cursor != nullptr) {
    return cursor;
  }
  return garden->scene != nullptr ? cursor::sceneGetCursor(garden->scene) : nullptr;
}

// The owner a scene opened on the first XUI instance gets: that instance's handle.
//
// Retail quirk: without an instance the original reads the handle at guest address 12; natively it is 0.
void* FirstInstanceOwner(ui::uiXuiSystem_s* xuiSystem) {
  void* const instance = ui::XuiSystem_c_GetInstance(ui::uiXuiSystemGetHandleManager(xuiSystem), ui::uiXuiHandleManagerGetFirstInstanceId(ui::uiXuiSystemGetHandleManager(xuiSystem)));
  if (instance == nullptr) {
    return nullptr;
  }
  return ui::uiXuiInstanceGetHandle(instance);
}

// The shop's XUI scene (85, a ShopBorder) opened on the first XUI instance with its init block (the kind, the tool flag
// and whether the given cursor is the couch one); the border's and the scene's ids kept.
//
// Retail quirk: without a given cursor the original reads the couch flag at guest address 1280; natively it is 0.
void OpenShopScene(ui::uiXuiSystem_s* xuiSystem, gardenMain_s* garden, cursor::cursorInst_s* given, int32_t kind, int32_t withTool, uint32_t sceneId) {
  void* const owner = FirstInstanceOwner(xuiSystem);
  ui::uiShopBorderInit_s parameters{};
  parameters.shop = static_cast<uint32_t>(kind);
  parameters.service = static_cast<uint32_t>(withTool);
  parameters.otherCursor = given != nullptr ? static_cast<uint32_t>(cursor::cursorInstIsCouch(given)) : 0u;
  const uint32_t border = ui::uiXuiSystemOpenScene(xuiSystem, kSceneShop, &parameters, ui::uiSystemInstGetSceneParent(), owner, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
  garden->shopBorder = static_cast<int32_t>(border);
  garden->shopMenu = static_cast<int32_t>(sceneId);
}

// Whether an item may be offered for sale: it has juice, belongs to no one, is not kept from sale, no cursor carries
// it, and the scene's cursors do not ignore it.
//
// Retail quirk: with no scene the original hands the ignore list check guest address 0; natively nothing is ignored
// then.
bool MaySell(cursor::cursorInst_s* cursor, avatar::avatarInst_s* item) {
  const pinatajuice::pinatajuiceInst_s* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(item->_teamData.get());
  if (juice == nullptr || juice->owner != 0 || (juice->props & kPropsNotForSale) != 0) {
    return false;
  }
  if (cursor::cursorMainGetCursorCarryingAvatar(item) != nullptr) {
    return false;
  }
  app::appScene_s* const scene = cursor::cursorInstGetScene(cursor);
  cursor::cursorMain_s* const cursors = scene != nullptr ? cursor::sceneGetCursorMain(scene) : nullptr;
  if (cursors == nullptr) {
    return true;
  }
  return cursor::cursorMainIsAvatarInIgnoreList(cursors, item, static_cast<uint32_t>(cursor::cursorInstIsCouch(cursor))) == 0;
}

// The shop's tool opened on the cursor's marker token: the token set up for the player, the shopkeeper's speech
// lists, and the tool of the kind (selling marks the item for sale when it may be sold; the doctor marks it for the
// doctor, with the doctor's image); then the credits shown and the second pending visit added.
//
// Retail quirk: the original leaves the tool's image words as its stack had them for the selling tool; natively they
// are cleared.
void OpenShopTool(cursor::cursorInst_s* cursor, cursor::cursorMarker_s* token, player::playerInst_s* player, int32_t kind, avatar::avatarInst_s* item) {
  gardenShopToolParams_s tool{};
  uint8_t image[kDoctorImageSize] = {};
  uint32_t look[3] = {};
  cursor::cursorMarkerSetShopPlayer(token, player);
  tool.player = player;
  *cursor::cursorMarkerGetShopWord(token, kTokenRecoil) = 0;
  *cursor::cursorMarkerGetShopWord(token, kTokenItemCost) = 0;
  *cursor::cursorMarkerGetShopWord(token, kTokenCount) = kToolCount;
  *cursor::cursorMarkerGetShopWord(token, kTokenPlacedB) = 0;
  *cursor::cursorMarkerGetShopWord(token, kTokenHuntedItem) = 0;
  *cursor::cursorMarkerGetShopWord(token, kToken836) = 0;
  *cursor::cursorMarkerGetShopWord(token, kTokenShortcut) = 1;
  tool.kind = kToolKindSell;
  tool.tag = 1;
  tool.price = -1;
  tool.count = kToolCount;
  tool.owner = nullptr;
  tool.extra = 0;
  int32_t speech = 0;
  if (kind == kShopSell) {
    speech = kSpeechSell;
  } else if (kind == kShopDoctor) {
    speech = kSpeechDoctor;
  }
  ::detip::native::support::supportPinataSpeechphraseListInitShopkeeperList(speech);
  entity::scenecontrol::entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable(speech);
  *cursor::cursorMarkerGetShopWord(token, kTokenPlacedB) = 0;
  *cursor::cursorMarkerGetShopWord(token, kTokenPlacedA) = 0;
  if (kind == kShopSell) {
    cursor::cursorInstOpenToolEx(cursor, 0u, kToolSell, 1u, &tool, static_cast<uint32_t>(sizeof(tool)));
    if (item != nullptr && MaySell(cursor, item)) {
      *cursor::cursorMarkerGetShopWord(token, kTokenItemCost) = static_cast<uint32_t>(::detip::native::support::supportPinataMsg_Send_CalculateValue(item, 0u, 1u));
      cursor::cursorMarkerShopMarkItemForSale(token, item);
    }
  } else if (kind == kShopDoctor) {
    look[1] = 0;
    look[2] = 0;
    tool.kind = kToolKindDoctor;
    look[0] = kDoctorLook;
    ui::uiGameGetImageFromTag(kSpeechDoctor, image);
    tool.image = image;
    tool.imageSize = kDoctorImageSize;
    tool.look = look;
    tool.tag = kSpeechDoctor;
    cursor::cursorInstOpenToolEx(cursor, 0u, kToolDoctor, 1u, &tool, static_cast<uint32_t>(sizeof(tool)));
    if (item != nullptr) {
      *cursor::cursorMarkerGetShopWord(token, kTokenItemCost) = ui::uiGameShopCalloutGetCost(item);
      cursor::cursorMarkerShopMarkItemForDoctorOrTinker(token, item);
    }
  }
  ui::uiGameShowCredits(static_cast<uint32_t>(cursor::cursorInstIsCouch(cursor)));
  AddVisit(cursor, kVisitShop);
}

}  // namespace

// gardenShopGetShopBorder(garden): the shop's border object, from its handle id through the UI system's handle
// manager (the border's XUI classes looked up the first time, 0x83D21620 and 0x83D2161C on the guest). Null without a
// UI system, a border id or its handle.
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden) {
  ui::uiXuiSystem_s* const xuiSystem = ui::uiSystemInstGetXuiSystem();
  if (xuiSystem == nullptr) {
    return nullptr;
  }
  const int32_t id = garden->shopBorder;
  if (id == kNoId) {
    return nullptr;
  }
  const uint32_t handle = ui::uiXuiHandleManagerGetObj(static_cast<ui::uiXuiHandleManager_s*>(ui::uiXuiSystemGetHandleManager(xuiSystem)), static_cast<uint32_t>(id));
  if (handle == 0) {
    return nullptr;
  }
  return reinterpret_cast<gardenShopBorder_s*>(ui::uiXuiObjectFromHandleOfClass(handle, u"ShopBorder", u"XuiScene"));
}
DETIP_NATIVE(sub_824E8AB0, gardenShopGetShopBorder);

// gardenShopTransToShop(garden): the move into the shop: the border set to the shop substate, the shop's ambient tune
// started, and the garden scene's cursor's pending shop visit taken.
//
// Retail quirk: without a scene the original reads and writes the pending visit at guest address 3780; natively
// nothing is taken.
void gardenShopTransToShop(gardenMain_s* garden) {
  gardenShopBorder_s* const border = gardenShopGetShopBorder(garden);
  ui::ShopBorder___MeSetSubstate(ShopBorderOf(border), kBorderSubstateShop);
  entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventShop);
  cursor::cursorInst_s* const cursor = ShopCursor(garden, nullptr);
  if (cursor != nullptr) {
    TakeVisit(cursor, kVisitShop);
  }
}
DETIP_NATIVE(sub_824E8800, gardenShopTransToShop);

// gardenShopInit(garden): the nine priced shops' entries reset (no budget entry, no flags, rate 0, the last word -1),
// each with the sell scale of its pricing asset ("shopPricing" and the shop's name, opened and closed again); the
// border, the shop scene and the held avatar cleared, and the shop support set up when this is the main garden.
//
// Retail quirk: a pricing asset that does not open hands the original guest address 0, whose +20 it reads as the
// scale; natively the scale is 0 then. The original prints the label into a 2048 byte static (0x83E9ECB0); natively
// it is a local buffer.
void gardenShopInit(gardenMain_s* garden) {
  char pricingName[kPricingNameSize];
  char aidName[stats::kAidTextSize];
  uint8_t aid[asset::kAidSize];
  for (uint32_t index = 0; index < kGardenPricedShops; ++index) {
    gardenShopUnit_s& shop = garden->shops[index];
    shop.rate = 0.0f;
    shop.budgetEntry = -1;
    shop.flags = 0;
    shop.unknown_24 = -1;
    libcmt::sprintf_s(pricingName, kPricingNameSize, "%s%s", "shopPricing", kShopNames[index]);
    if (game::gameAssetRefGetAidString(pricingName, aidName) != 0) {
      asset::statsCommonGetStatsAidFromTag(aidName, aid);
    } else {
      std::memset(aid, 0, sizeof(aid));
    }
    // The shop pricing asset (its record ui::uiGameShopPricing_s): the sell back scale.
    const ui::uiGameShopPricing_s* const pricing = static_cast<const ui::uiGameShopPricing_s*>(asset::assetManOpen_821D1CD0(aid));
    if (pricing == nullptr) {
      shop.sellRate = 0.0f;
      continue;
    }
    shop.sellRate = pricing->sellBack;
    asset::assetManCloseUnitX(asset::meFindUnitByData(pricing));
  }
  garden->shopBorder = kNoId;
  garden->shopMenu = kNoId;
  garden->menuTarget = nullptr;
  if (garden == gardenMainGetGarden()) {
    ::detip::native::support::supportPinataShopInit();
  }
}
DETIP_NATIVE(sub_824E8238, gardenShopInit);

// gardenShopExitShopping(garden, cursor, how, a): out of the shop: the border told to leave (at once with a) and the
// garden's ambient tune started; the shop's XUI scene closed and destroyed when how is set; the cursor (the garden
// scene's, when none is given) relieved of its pending visits and, without how, given back the avatar it held; with a,
// the first shop app scene (ids 35 to 44) on the stack popped.
//
// Retail quirk: with no cursor and no scene the original reads and writes the visits at guest addresses 3776 and 3780
// and attaches guest address 0 to the held avatar; natively the cursor's part is skipped.
void gardenShopExitShopping(gardenMain_s* garden, cursor::cursorInst_s* cursor, uint32_t how, uint32_t a) {
  gardenShopBorder_s* const border = gardenShopGetShopBorder(garden);
  if (border != nullptr) {
    LeaveBorder(border, a);
    garden->shopBorder = kNoId;
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventGarden);
  }
  const int32_t sceneId = garden->shopMenu;
  if (sceneId != kNoId) {
    if (how != 0) {
      void* const instance = ui::XuiSystem_c_GetInstance(ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem()), static_cast<uint32_t>(sceneId));
      if (instance != nullptr) {
        ui::XuiClass_Scene___MeCloseFromHandle(instance);
        const uint32_t handle = ui::uiXuiHandleManagerGetObj(static_cast<ui::uiXuiHandleManager_s*>(ui::uiXuiSystemGetHandleManager(ui::uiXuiInstanceGetSystem(instance))), ui::uiXuiInstanceGetSceneId(instance));
        if (handle != 0) {
          ui::uiXuiSceneInterruptTransitions(handle);
          ui::uiXuiDestroyObject(handle);
        }
      }
    }
    garden->shopMenu = kNoId;
  }
  cursor::cursorInst_s* const target = ShopCursor(garden, cursor);
  if (target != nullptr) {
    TakeVisit(target, kVisitOpened);
    TakeVisit(target, kVisitShop);
    if (how == 0) {
      cursor::cursorInstAttachToAvatar(target, garden->menuTarget);
    }
  }
  garden->menuTarget = nullptr;
  if (a == 0) {
    return;
  }
  for (int32_t id = kFirstShopSceneId; id < kEndShopSceneId; ++id) {
    const app::appSceneUnit_s* const unit = AppSceneOfId(id);
    if (unit != nullptr && unit->scene != nullptr) {
      app::appScenePop(unit->scene, 0u);
      return;
    }
  }
}
DETIP_NATIVE(sub_824E8888, gardenShopExitShopping);

// gardenShopOpenShop(garden, cursor, kind, withTool, sceneId, item): into the shop of kind for a cursor (the given one,
// or the garden scene's). A player whose partner cursor's slot is using a service only leaves it (0). Refused (0)
// without a player, for a player with no permissions, or for a guest at kind 6. Otherwise the shopping ability set,
// the service marked in use, the shop's XUI scene opened, a sub garden's shop leaves its sub garden, a pending visit
// added, the held avatar kept and let go, the shop's tool opened with the item (or without a tool the shop's service
// opened), and the UI told (message 661). Returns 1.
//
// Retail quirks: the original tests the found service slot against 12, which it never is, so a match always leaves.
// Without a given cursor it reads that cursor's slot at guest address 172 (natively slot 0), and with no scene either
// the player key at guest address 173 (natively refused).
uint32_t gardenShopOpenShop(gardenMain_s* garden, cursor::cursorInst_s* cursor, int32_t kind, int32_t withTool, uint32_t sceneId, avatar::avatarInst_s* item) {
  if (cursor != nullptr) {
    cursor::cursorInst_s* const partner = cursor::cursorInstGetPartnerCursor(cursor);
    if (partner != nullptr) {
      const int8_t slot = cursor::cursorInstGetSlot(partner);
      for (uint32_t service = 0; service < kServiceSlots; ++service) {
        if (static_cast<int8_t>(gardenMainGetPlayerKeys()[service]) != slot) {
          continue;
        }
        ::detip::native::support::supportPinataServiceLeavingShop(static_cast<uint32_t>(kind), static_cast<uint8_t>(cursor::cursorInstGetSlot(cursor)), 0u);
        return 0;
      }
    }
  }
  cursor::cursorInst_s* const shopper = ShopCursor(garden, cursor);
  if (shopper == nullptr) {
    return 0;
  }
  player::playerInst_s* const player = player::playerInstGetFromKey(cursor::cursorInstGetPlayerKey(shopper));
  if (player == nullptr) {
    return 0;
  }
  const uint32_t permissions = player->permissions;
  if (permissions == 0 || (permissions == kPlayerPermissionsGuest && kind == kShopGuestRefused)) {
    return 0;
  }
  cursor::cursorMarker_s* const token = cursor::cursorInstGetMarker(shopper);
  const uint32_t mainCursor = cursor::cursorInstIsCouch(shopper) == 0 ? 1u : 0u;
  ::detip::native::support::supportPinataMsg_Send_AbilityModify(cursor::cursorMarkerGetActiveToken(token), kAbilityShopping, mainCursor);
  const uint32_t givenSlot = cursor != nullptr ? static_cast<uint8_t>(cursor::cursorInstGetSlot(cursor)) : 0u;
  ui::uiXuiSystem_s* const xuiSystem = ui::uiSystemInstGetXuiSystem();
  ::detip::native::support::supportPinataServiceSetServiceInUse(1u, static_cast<uint32_t>(kind), givenSlot);
  if (xuiSystem != nullptr) {
    OpenShopScene(xuiSystem, garden, cursor, kind, withTool, sceneId);
  }
  if (kind == kShopSubGarden && ::detip::native::support::supportSceneIsThisASubGardenScene(gardenMainGetTopMostGardenScene()) != 0) {
    cursor::cursorInst_s* const subGardenCursor = cursor::sceneGetCursor(gardenMainGetTopMostGardenScene());
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(cursor::cursorMarkerGetActiveToken(cursor::cursorInstGetMarker(subGardenCursor)), kAbilitySubGardenShop, 1u);
    app::appScenePop(gardenMainGetTopMostGardenScene(), 0u);
  }
  AddVisit(shopper, kVisitOpened);
  garden->menuTarget = cursor::cursorInstGetHeldAvatar(shopper);
  cursor::cursorInstAttachToAvatar(shopper, nullptr);
  if (withTool != 0) {
    OpenShopTool(shopper, token, player, kind, item);
  } else {
    char scriptAid[stats::kAidTextSize];
    uint32_t scriptId = 0;
    cursor::cursorInstOpenToolEx(shopper, 0u, kToolNone, 1u, nullptr, 0u);
    ui::uiGameShopOpenService(static_cast<uint32_t>(kind), scriptAid, &scriptId);
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgShopOpened);
  ui::uiSystemMessageHandler(&msg);
  return 1;
}
DETIP_NATIVE(sub_824E8370, gardenShopOpenShop);

}  // namespace detip::native::garden
