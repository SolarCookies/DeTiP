// cursor_marker_shop, native: the marker in a shop (stage 1 game/cursor/cursor_marker/cursor_marker_shop.cpp): billing
// and unbilling the player for marked items, unmarking items and the doctor's and tinker's markups, the display box's
// speech and float icon, the markup and checkout buttons, the ui after unmarking, selling at the checkout, back to the
// items or selling, the special action after placing and the debug or hunter placement, whether an item can be bought,
// marking an item for sale, buying at the checkout and placing a bought item, the undo of one or all marked items,
// leaving the shop, and the sell and callout ui for a new cursor target.
//
// The service a function works for is the shop whose slot holds the cursor's session key (docs/re/shop.md 1: 0 the
// general store, 2 the doctor, 4 the builder, 6 the tinker, 8 Langston), 12 when it holds none. Each shop keeps a list
// of the items its player marked in the services' workspace (support_pinata_shop_types.h), which stage 1 reads at
// 0x83DC1FA8.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_player.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker/cursor_marker_shop_pending.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/garden/garden.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_support.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using player::playerInst_s;
using support::supportPinataShopItem_s;
using ShopInst = entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s;
namespace fpu = ml::fpu;

// The shops by their service index (docs/re/shop.md 1), and none.
constexpr int32_t kShopGeneralStore = 0;
constexpr int32_t kShopDoctor = 2;
constexpr int32_t kShopBuilder = 4;
constexpr int32_t kShopTinker = 6;
constexpr int32_t kShopLangston = 8;
constexpr int32_t kShopNone = 12;
constexpr int32_t kShopNotFound = -1;
constexpr int32_t kShopLastWithIcon = 8;

// A player's list holds at most 50 marked items.
constexpr uint32_t kMaxMarked = 50;

// The tag classes the shop names: a seed, a trap crate.
constexpr int32_t kClassSeed = 9;
constexpr int32_t kClassTrapCrate = 43;

// The single crate (tag 171), of which a garden holds one; the sell stat a sale clears (9316) for tags of class 0.
constexpr int32_t kTagSingleCrate = 171;
constexpr int32_t kCrateGardenScene = 1;
constexpr uint32_t kStatTagSell = 9316;

// The display box's speeches: no credits (31), no room (32), the mark speech (32 too), the unmark speech (10), not in
// the budget (10), the list full or the sell speech (34) and already have one (49).
constexpr uint32_t kSpeechCannotAfford = 31;
constexpr uint32_t kSpeechNoRoom = 32;
constexpr uint32_t kSpeechMark = 32;
constexpr uint32_t kSpeechUnmark = 10;
constexpr uint32_t kSpeechNotInBudget = 10;
constexpr uint32_t kSpeechListFull = 34;
constexpr uint32_t kSpeechSell = 34;
constexpr uint32_t kSpeechAlreadyHave = 49;

// The shop keepers' speech phrase lists released on leaving a shortcutted shop.
constexpr int32_t kPhrasesGeneralStore = 1830;
constexpr int32_t kPhrasesDoctor = 1832;

// The interface actions and abilities the shop sets: affordable (7), the builder's second ability (12), bought (104,
// also the checkout action in slot 1), the checkout (106), the plain sell (110) and the markup (111).
constexpr uint32_t kAbilityAffordable = 7;
constexpr uint32_t kAbilityBuilderExtra = 12;
constexpr uint32_t kAbilityBought = 104;
constexpr uint32_t kActionCheckoutMarked = 104;
constexpr uint32_t kAbilityCheckout = 106;
constexpr uint32_t kActionSellItem = 110;
constexpr uint32_t kActionMarkup = 111;

// The ui groups (buy 10, sell 11) and slots (the action 0, the checkout marked 1, the checkout 3).
constexpr uint32_t kGroupBuy = 10;
constexpr uint32_t kGroupSell = 11;
constexpr uint32_t kSlotAction = 0;
constexpr uint32_t kSlotCheckoutMarked = 1;
constexpr uint32_t kSlotCheckout = 3;

// An interface action as the action messages fill it (16 bytes): the action first, +12 set to change it.
constexpr uint32_t kActionWords = 4;
constexpr uint32_t kActionValue = 0;
constexpr uint32_t kActionSet = 3;

// The ability query (292) the active token's checkout is asked with.
constexpr uint32_t kMsgAbilityQuery = 292;

// The juice's props bit that says an avatar is marked for sale (and can be marked up).
constexpr uint32_t kPropsMarkedForSale = 0x200000;

// The callout's net properties a doctor's or tinker's mark carries over the network.
constexpr uint32_t kCalloutNetProperties = 240;

// A placement target (an object of tag 72) a client's placement request names.
constexpr uint32_t kObjTagPlacement = 72;

// The float icon each shop shows over the cursor.
constexpr int32_t kShopFloatIcons[] = {31, 33, 17, 35, 23, 36, 27, 32, 34};

// The float icons drawn 5 above the cursor, with no size limit (-1); a full volume coin sound.
constexpr float kFloatIconHeight = 5.0f;  // 0x820E6E90
constexpr float kFullVolume = 1.0f;
constexpr char kCoinsCue[] = "XACT_CUE_COINS_COINS";  // 0x8212B514

// The slot machine shop's modes ReturnToItems sets.
constexpr int32_t kShopModeItems = 10;
constexpr int32_t kShopModeItemsAlt = 19;
constexpr int32_t kShopModeSell = 6;

// The callout ui of a shop: its group and actions (plain and marked up), the doctor's and the tinker's their own, the
// others' none (220 in group 23).
struct CalloutUi {
  uint32_t group;
  uint32_t plain;
  uint32_t markup;
};

CalloutUi CalloutUiFor(int32_t service) {
  if (service == kShopDoctor) {
    return {14, 153, 154};
  }
  if (service == kShopTinker) {
    return {15, 155, 156};
  }
  return {23, 220, 220};
}

// The index of the shop whose slot holds the cursor's session key, `none` when no shop's does.
int32_t ServiceIndex(const cursorMarker_s* marker, int32_t none) {
  const int8_t key = marker->cursor->sessionKey;
  const support::supportPinataServiceWorkspace_s* services = support::supportPinataServiceGetWorkspace();
  for (uint32_t index = 0; index < support::kShopCount; ++index) {
    if (static_cast<int8_t>(services->slotKeys[index]) == key) {
      return static_cast<int32_t>(index);
    }
  }
  return none;
}

// A shop's list of marked items, null for no shop. Retail quirk: for no shop (12) the original reads and writes past
// the nine lists, into the guest statics after them; natively there is no list there.
ds::dsList2_s* ShopList(int32_t service) {
  if (service < 0 || service >= static_cast<int32_t>(support::kShopCount)) {
    return nullptr;
  }
  return cursorMarkerShopGetList(service);
}

// The count of a shop's marked items (its list's size), 0 for no shop.
uint32_t MarkedCount(int32_t service) {
  const ds::dsList2_s* list = ShopList(service);
  return list != nullptr ? list->listSize : 0u;
}

uint32_t NoMarkup(int32_t service) {
  return MarkedCount(service) == 0 ? 1u : 0u;
}

// A shop's list emptied as the original inlines it: no item marked and its top back at its start.
void ClearList(int32_t service) {
  ds::dsList2_s* list = ShopList(service);
  if (list == nullptr) {
    return;
  }
  list->listSize = 0;
  list->top = list->base;
}

// Whether the avatar is on a shop's list of marked items.
bool IsOnList(int32_t service, const avatarInst_s* avatar) {
  const ds::dsList2_s* list = ShopList(service);
  if (list == nullptr) {
    return false;
  }
  const auto* end = reinterpret_cast<const supportPinataShopItem_s*>(list->top.get());
  for (const auto* item = reinterpret_cast<const supportPinataShopItem_s*>(list->base.get()); item < end; ++item) {
    if (item->avatar.get() == avatar) {
      return true;
    }
  }
  return false;
}

// The display box, as the box's own functions and the support module's text and image setters see it.
ui::uiShopDisplayBox_s* Box(const cursorMarker_s* marker) {
  return reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get());
}

// The display box shows the total, when there is a box.
void SetBoxTotal(const cursorMarker_s* marker, int32_t total) {
  if (marker->shopBox != nullptr) {
    support::supportPinataXuiTextSetFormatted(Box(marker), total);
  }
}

// The display box shows a speech of the shop for the cursor's shop.
void ShowSpeech(cursorMarker_s* marker, uint32_t speech) {
  pinataactor::pinataactorSpeechPhrase_s* phrase = entity::scenecontrol::meGetDisplayBoxSpeechForShortcutted(marker->shop, speech, ServiceIndex(marker, kShopNone));
  ui::ShopDisplayBox__SetAndShowSpeech(Box(marker), phrase);
}

// The player settled with: selling, a positive amount goes through `sellPositive` and any other through `other`
// negated; outside selling the amount goes through `other`.
using CreditsFunc = void (*)(playerInst_s* player, uint32_t amount);

void Settle(cursorMarker_s* marker, int32_t amount, CreditsFunc sellPositive, CreditsFunc other) {
  playerInst_s* player = marker->shopPlayer;
  if (marker->mode == kMarkerModeSellToShop) {
    if (amount > 0) {
      sellPositive(player, static_cast<uint32_t>(amount));
      return;
    }
    other(player, 0u - static_cast<uint32_t>(amount));
    return;
  }
  other(player, static_cast<uint32_t>(amount));
}

// The coins the paying player has: all but unlimited for the just for fun mode's tutorial player.
int32_t PlayerCredits(const cursorMarker_s* marker) {
  const playerInst_s* player = marker->shopPlayer;
  // Native only: the cheat Unlimited Coins makes every price affordable here too, as for that player.
  if (player::IsJustForFunPlayer(player) || cheats::cheatsCoinsAffordAnything()) {
    return static_cast<int32_t>(player::kJustForFunCredits);
  }
  return static_cast<int32_t>(player->credits);
}

int32_t AddWords(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t SubtractWords(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

// The avatar the cursor targets.
avatarInst_s* CursorTarget(const cursorInst_s* cursor) {
  return cursor->target->info.avatar;
}

// The garden of the cursor's scene.
garden::gardenMain_s* GardenOf(const cursorInst_s* cursor) {
  return cursor->base.scene->game->garden;
}

// The scene of the first scene stack unit in the active state (its type 1), null when none is.
app::appScene_s* ActiveScene() {
  constexpr uint32_t kUnits = 5;
  for (uint32_t unit = 0; unit < kUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == 1) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

void AbilityModify(avatarInst_s* target, uint32_t ability, uint32_t state) {
  support::supportPinataMsg_Send_AbilityModify(target, ability, state);
}

// The cursor's tool put away and the cursor back to mode 0.
void PutToolAway(cursorInst_s* cursor) {
  if (cursor->tool != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, 0, 0);
  }
}

// The target's action in a group's slot set to `action` (and enabled) unless it is already.
void SetGroupAction(avatarInst_s* target, uint32_t group, uint32_t slot, uint32_t action) {
  uint32_t query[kActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(target, group, slot, query);
  if (static_cast<int32_t>(query[kActionValue]) == static_cast<int32_t>(action)) {
    return;
  }
  query[kActionSet] = 1;
  query[kActionValue] = action;
  support::supportPinataMsg_Send_ActionModify(target, group, slot, query);
}

// The display box emptied: no cost, no name and the texture of its picture closed.
void ClearDisplayBox(cursorMarker_s* marker, ui::uiXuiScene_s* box) {
  marker->shopCost = 0;
  ui::ShopDisplayBox__SetItemValue(reinterpret_cast<ui::uiShopDisplayBox_s*>(box), 0);
  ui::ShopDisplayBox__SetItemName(Box(marker), nullptr);
  ui::uiShopDisplayBox_s* shown = Box(marker);
  if (shown->unitB != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(shown->unitB));
    shown->unitB = nullptr;
  }
  ui::uiXuiSystemImageElementSetTexture(shown->iconItem, shown->unitB);
}

// The checkout's ability on the target after its ui: off when the marker came shortcutted, and for the builder on only
// while nothing is marked.
void UpdateCheckoutAbility(cursorMarker_s* marker, avatarInst_s* target) {
  if (marker->fromShop != 0) {
    AbilityModify(target, kAbilityCheckout, 0);
  }
  if (ServiceIndex(marker, kShopNotFound) == kShopBuilder) {
    AbilityModify(target, kAbilityCheckout, NoMarkup(ServiceIndex(marker, kShopNone)));
  }
}

// The display box shows the target's name and its icon (none without stats).
void ShowTargetInBox(cursorMarker_s* marker, avatarInst_s* target) {
  ui::ShopDisplayBox__SetItemValue(Box(marker), marker->shopCost);
  ui::ShopDisplayBox__SetItemName(Box(marker), pinataobj::pinataobjGetLocName(target->_pinata.tag));
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(target);
  const stats::statsManagerUnit_s* unit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  uint8_t icon[asset::kAidSize] = {};
  // Retail quirk: without stats the original hands the icon getter a null stats, which it reads through.
  stats::statsCommonGetIconAid(unit != nullptr ? unit->common.get() : nullptr, icon);
  support::supportPinataXuiImageSetAsset(Box(marker), icon);
}

// The new avatar put on the trap crate the cursor targets (its x and z) as the crate's bait.
void BaitTrap(const cursorMarker_s* marker, avatarInst_s* placed) {
  avatarInst_s* trap = CursorTarget(marker->cursor);
  if (trap == nullptr || static_cast<int32_t>(trap->_pinata.tagClass) != kClassTrapCrate) {
    return;
  }
  ml::mlVec trapAt{};
  ml::mlVec placedAt{};
  avatar::avatarPosGet(trap, &trapAt);
  avatar::avatarPosGet(placed, &placedAt);
  placedAt.x = trapAt.x;
  placedAt.z = trapAt.z;
  avatar::avatarPosSet(placed, &placedAt);
  traps::trapsManagerBaitTrap(trap, placed);
}

}  // namespace

ds::dsList2_s* cursorMarkerShopGetList(int32_t shop) {
  return &support::supportPinataServiceGetWorkspace()->lists[shop];
}

// cursorMarkerShopPerformSpecialPostPlacementAction(marker): in the builder's shop once all items are placed, the
// carried avatar's abilities 7 and 12 cleared.
void cursorMarkerShopPerformSpecialPostPlacementAction(cursorMarker_s* marker) {
  const int32_t service = ServiceIndex(marker, kShopNotFound);
  if (service < 0) {
    return;
  }
  if (service != kShopBuilder || marker->shopCount < marker->shopLimit) {
    return;
  }
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  if (picked == nullptr) {
    return;
  }
  AbilityModify(picked, kAbilityAffordable, 0);
  AbilityModify(picked, kAbilityBuilderExtra, 0);
}
DETIP_NATIVE(sub_822D6D50, cursorMarkerShopPerformSpecialPostPlacementAction);

// cursorMarkerShopShowMarkSpeech(marker) (name proposed): the display box's mark speech for the cursor's shop.
void cursorMarkerShopShowMarkSpeech(cursorMarker_s* marker) {
  ShowSpeech(marker, kSpeechMark);
}
DETIP_NATIVE(sub_822D7320, cursorMarkerShopShowMarkSpeech);

// cursorMarkerShopShowUnmarkSpeech(marker) (name proposed): with a display box, its unmark speech for the cursor's shop.
void cursorMarkerShopShowUnmarkSpeech(cursorMarker_s* marker) {
  if (marker->shopBox == nullptr) {
    return;
  }
  ShowSpeech(marker, kSpeechUnmark);
}
DETIP_NATIVE(sub_822D90C8, cursorMarkerShopShowUnmarkSpeech);

// cursorMarkerShopUpdateUIAfterUnmarkingItem(marker, service, avatar): for a local cursor, the service's plain callout
// action in its group, flagged when the service has nothing marked.
void cursorMarkerShopUpdateUIAfterUnmarkingItem(cursorMarker_s* marker, uint32_t service, avatarInst_s* avatar) {
  if (!marker_util::IsLocal(marker)) {
    return;
  }
  const CalloutUi ui = CalloutUiFor(static_cast<int32_t>(service));
  cursorMarkerShopPerformMarkupInterfaceActions(marker, avatar, ui.plain, ui.group, NoMarkup(static_cast<int32_t>(service)));
}
DETIP_NATIVE(sub_822D9150, cursorMarkerShopUpdateUIAfterUnmarkingItem);

// cursorMarkerShopBillPlayerForSelectedItem(marker): one more item marked, its cost added to the total and the player
// billed (credited when selling). The original leaves the credit call's r3, which no caller reads.
void cursorMarkerShopBillPlayerForSelectedItem(cursorMarker_s* marker) {
  const int32_t total = AddWords(marker->shopCost, marker->shopTotal);
  ++marker->shopCount;
  marker->shopTotal = total;
  SetBoxTotal(marker, total);
  Settle(marker, marker->shopCost, player::playerCreditsCredit, player::playerCreditsDebit);
}
DETIP_NATIVE(sub_822D9890, cursorMarkerShopBillPlayerForSelectedItem);

// cursorMarkerShopUnBillPlayerForItem(marker, avatar, service, cost): an item unmarked: its cost (the callout's for the
// doctor, else the avatar's value, or the given cost when there is one) taken off the total and given back to the
// player (taken when selling). Both costs are asked for even when one is given.
void cursorMarkerShopUnBillPlayerForItem(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t service, const int32_t* cost) {
  int32_t amount;
  if (static_cast<int32_t>(service) == kShopDoctor) {
    amount = static_cast<int32_t>(ui::uiGameShopCalloutGetCost(avatar));
  } else {
    amount = support::supportPinataMsg_Send_CalculateValue(avatar, 0, 1);
  }
  if (cost != nullptr) {
    amount = *cost;
  }
  const int32_t total = SubtractWords(marker->shopTotal, amount);
  marker->shopTotal = total;
  --marker->shopCount;
  SetBoxTotal(marker, total);
  const cheats::CoinsUnbilling unbilling(marker->mode == kMarkerModeSellToShop);  // native only: the cheat Unlimited Coins
  Settle(marker, amount, player::playerCreditsDebit, player::playerCreditsCredit);
}
DETIP_NATIVE(sub_822D9928, cursorMarkerShopUnBillPlayerForItem);

// cursorMarkerShopUnBillPlayerForSelectedItem(marker, avatar, cost): an item unmarked: its cost taken off the total,
// and half of it (toward zero) kept back when it is not negative, the rest given back to the player (taken when
// selling). The avatar is not read.
void cursorMarkerShopUnBillPlayerForSelectedItem(cursorMarker_s* marker, [[maybe_unused]] avatarInst_s* avatar, int32_t cost) {
  const int32_t total = SubtractWords(marker->shopTotal, cost);
  --marker->shopCount;
  marker->shopTotal = total;
  SetBoxTotal(marker, total);
  int32_t amount = cost;
  if (!(cost < 0)) {
    const float half = static_cast<float>(cost) * 0.5f;  // 0x820CC70C
    amount = SubtractWords(cost, fpu::ConvertToInt32TowardZero(static_cast<double>(half)));
  }
  const cheats::CoinsUnbilling unbilling(marker->mode == kMarkerModeSellToShop);  // native only: the cheat Unlimited Coins
  Settle(marker, amount, player::playerCreditsDebit, player::playerCreditsCredit);
}
DETIP_NATIVE(sub_822D99E0, cursorMarkerShopUnBillPlayerForSelectedItem);

// cursorMarkerShopDebugOrHunterPlacementComplete(marker): one more item placed; once all are, a shortcutted slot
// machine is told an animal was collected (and the garden goes back to the shop), and the marker recoils.
void cursorMarkerShopDebugOrHunterPlacementComplete(cursorMarker_s* marker) {
  ++marker->shopCount;
  if (marker->shopLimit > marker->shopCount) {
    return;
  }
  if (marker->shopShortcut != 0) {
    entity::scenecontrol::entityScenecontrolPinataSlotmachineNotifyAnimalCollected(marker->shop, 1);
    marker->shopShortcut = 0;
    garden::gardenShopTransToShop(GardenOf(marker->cursor));
  }
  cursorMarkerRecoil(marker, 1, 0);
}
DETIP_NATIVE(sub_822D9AA8, cursorMarkerShopDebugOrHunterPlacementComplete);

// cursorMarkerShopUnMarkItemForDoctorOrTinker(marker, avatar, remote): the avatar unmarked for its callout (a client
// asks the host and waits, unless this comes from the host), taken off the shop's list and the display box's info
// shown. Returns the cost the list held for it (0 when it was not on the list).
int32_t cursorMarkerShopUnMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t remote) {
  int32_t result = 0;
  cursorInst_s* cursor = marker->cursor;
  const int32_t service = ServiceIndex(marker, kShopNone);
  if (live::IsClient()) {
    if (remote == 0) {
      support::supportPinataShopNetSyncRequestUnmarkForCallout(cursor, avatar, kCalloutNetProperties);
      cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
    }
  } else {
    support::supportPinataShopUnmarkAvatarForCallout(avatar, kCalloutNetProperties);
  }
  support::supportPinataShopDeleteItemFromList(avatar, &result, static_cast<uint32_t>(service));
  if (marker->shopBox != nullptr) {
    ui::ShopDisplayBox__ShowItemInfo(Box(marker));
  }
  return result;
}
DETIP_NATIVE(sub_822D82D0, cursorMarkerShopUnMarkItemForDoctorOrTinker);

// cursorMarkerShopUpdateUIForCalloutMarkup(marker, avatar): the item billed and the service's markup callout action in
// its group, flagged when the service has nothing marked.
void cursorMarkerShopUpdateUIForCalloutMarkup(cursorMarker_s* marker, avatarInst_s* avatar) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  const CalloutUi ui = CalloutUiFor(service);
  cursorMarkerShopBillPlayerForSelectedItem(marker);
  cursorMarkerShopPerformMarkupInterfaceActions(marker, avatar, ui.markup, ui.group, NoMarkup(service));
}
DETIP_NATIVE(sub_822D8588, cursorMarkerShopUpdateUIForCalloutMarkup);

// cursorMarkerShopReturnToBuying(marker): the total cleared (on the display box too); for a carried seed or trap crate
// the marked items leave the count to place; nothing marked. The original also looks the cursor's shop up first and
// keeps nothing of it. Retail quirk: the active token and the carried avatar are read without a null check.
void cursorMarkerShopReturnToBuying(cursorMarker_s* marker) {
  ui::uiXuiScene_s* box = marker->shopBox;
  marker->shopTotal = 0;
  if (box != nullptr) {
    support::supportPinataXuiTextSetFormatted(Box(marker), 0);
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursorMarkerGetActiveToken(marker));
  if (juice != nullptr && pinatajuice::pinatajuiceGetPickingUp(juice) != nullptr) {
    const int32_t kind = static_cast<int32_t>(cursorMarkerGetPickedUp(marker)->_pinata.tagClass);
    if (kind == kClassSeed || kind == kClassTrapCrate) {
      marker->shopLimit -= marker->shopCount;
    }
  }
  marker->shopCount = 0;
  marker->shopTotal = 0;
}
DETIP_NATIVE(sub_822D7248, cursorMarkerShopReturnToBuying);

// cursorMarkerShopBuyFertiliser(marker): the player debited for the fertiliser, its cost added to the total, and the
// tool avatar's affordable ability kept on while the player can afford another and more remain to place. Retail quirk:
// the display box is written without a null check.
void cursorMarkerShopBuyFertiliser(cursorMarker_s* marker) {
  avatarInst_s* avatar = marker->cursor->tool->avatar;
  player::playerCreditsDebit(marker->shopPlayer, static_cast<uint32_t>(marker->shopCost));
  const int32_t total = AddWords(marker->shopTotal, marker->shopCost);
  marker->shopTotal = total;
  support::supportPinataXuiTextSetFormatted(Box(marker), total);
  uint32_t enable = 0;
  if (!(PlayerCredits(marker) < marker->shopCost) && marker->shopCount < marker->shopLimit) {
    enable = 1;
  }
  AbilityModify(avatar, kAbilityAffordable, enable);
}
DETIP_NATIVE(sub_822D73A0, cursorMarkerShopBuyFertiliser);

// cursorMarkerShopUnMarkItem(marker, avatar): the item taken off the shop's list (the display box's info shown): a host
// clears its sale mark, a client asks the host and waits; the player unbilled and the sell actions refreshed.
void cursorMarkerShopUnMarkItem(cursorMarker_s* marker, avatarInst_s* avatar) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  if (marker->shopBox != nullptr) {
    ui::ShopDisplayBox__ShowItemInfo(Box(marker));
  }
  // The cost the list removal fills (the original's frame slot, not cleared first).
  int32_t cost = 0;
  if (support::supportPinataShopDeleteItemFromList(avatar, &cost, static_cast<uint32_t>(service)) == 0) {
    return;
  }
  if (!live::IsClient()) {
    support::supportPinataShopSetMarkedForSale(avatar, 0);
  } else {
    support::supportPinataShopNetSyncSendDeleteSell(marker->cursor, avatar);
    cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
  }
  if (!live::IsClient()) {
    cursorMarkerShopUnBillPlayerForItem(marker, avatar, static_cast<uint32_t>(service), &cost);
  } else {
    cursorMarkerShopUnBillPlayerForSelectedItem(marker, avatar, cost);
  }
  cursorMarkerShopPerformMarkupInterfaceActions(marker, avatar, kActionSellItem, kGroupSell, NoMarkup(service));
}
DETIP_NATIVE(sub_822D76A8, cursorMarkerShopUnMarkItem);

// cursorMarkerShopMarkItemForDoctorOrTinker(marker, item): in the outer mode the marker goes for the target; in the
// callout mode an item the player may mark is put on the list for the callout (a client asks the host and waits,
// keeping the cost on show).
void cursorMarkerShopMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatarInst_s* item) {
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeOuter) {
    _cursorMarkerDirectTowardsTarget(marker);
    return;
  }
  if (mode != kMarkerModeCallOut) {
    return;
  }
  if (cursorMarkerShopIsAbleToMarkupItemForDoctorOrTinker(marker) == 0) {
    return;
  }
  const int32_t service = ServiceIndex(marker, kShopNone);
  if (item == nullptr || support::supportPinataShopCanItemReallyBeMarkedForCallout(item, static_cast<uint32_t>(service)) == 0) {
    return;
  }
  if (!live::IsClient()) {
    support::supportPinataShopPushItemOnList(item, marker->shopCost, static_cast<uint32_t>(service), 0);
    support::supportPinataShopMarkAvatarForCallout(item, marker->gift.imageSize);
    cursorMarkerShopUpdateUIForCalloutMarkup(marker, item);
    return;
  }
  support::supportPinataShopNetSyncRequestMarkForCallout(marker->cursor, item, marker->gift.imageSize);
  cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
  marker->shopPrice = marker->shopCost;
}
DETIP_NATIVE(sub_822D81B8, cursorMarkerShopMarkItemForDoctorOrTinker);

// cursorMarkerShopReturnToSelling(marker, target): the cursor told its new target (the active token without one) in
// the sell group, and the display box shows the sell speech once the shop's list is full, else the item's info.
void cursorMarkerShopReturnToSelling(cursorMarker_s* marker, avatarInst_s* target) {
  if (target == nullptr) {
    target = cursorMarkerGetActiveToken(marker);
  }
  // The native message still takes the target as a word (consolidation retypes it); the original's sixth argument (0)
  // is not read.
  support::supportPinataMsg_Send_CursorHasNewTargetEx(marker->cursor, target, nullptr, kGroupSell, 29);
  const int32_t service = ServiceIndex(marker, kShopNone);
  if (MarkedCount(service) < kMaxMarked) {
    ui::ShopDisplayBox__ShowItemInfo(Box(marker));
    return;
  }
  ShowSpeech(marker, kSpeechSell);
}
DETIP_NATIVE(sub_822D8A98, cursorMarkerShopReturnToSelling);

// cursorMarkerShopHandleItemOnListBeingRemoved(marker, data, avatar, service): an item leaving the list (data the cost
// it held): a host unmarks it for its callout, its sale mark is cleared, and for a local cursor the callout ui is
// updated (doctor and tinker), the player unbilled (a client selling unbills the selected item) and the checkout ui
// updated.
void cursorMarkerShopHandleItemOnListBeingRemoved(cursorMarker_s* marker, int32_t data, avatarInst_s* avatar, uint32_t service) {
  // The cost stays in its home slot, which unbilling reads it from, as the original does.
  int32_t cost = data;
  if (!live::IsClient()) {
    cursorMarkerShopUnMarkItemForDoctorOrTinker(marker, avatar, 1);
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice != nullptr) {
    const uint32_t props = juice->props;
    const uint32_t cleared = props & ~kPropsMarkedForSale;
    if (cleared != props) {
      juice->props = cleared;
    }
  }
  if (!marker_util::IsLocal(marker)) {
    return;
  }
  if (static_cast<int32_t>(service) == kShopDoctor || static_cast<int32_t>(service) == kShopTinker) {
    cursorMarkerShopUpdateUIAfterUnmarkingItem(marker, service, avatar);
  }
  if (live::IsClient() && marker->mode == kMarkerModeSellToShop) {
    cursorMarkerShopUnBillPlayerForSelectedItem(marker, avatar, cost);
  } else {
    cursorMarkerShopUnBillPlayerForItem(marker, avatar, service, &cost);
  }
  cursorMarkerShopUpdateUiForItemBeingRemoved(marker, service);
}
DETIP_NATIVE(sub_822D9B30, cursorMarkerShopHandleItemOnListBeingRemoved);

// cursorMarkerShopUnBillAll(marker) (name proposed): the marked total settled back with the player: given back when
// buying, taken back when selling (a client's from its share of the list's value).
void cursorMarkerShopUnBillAll(cursorMarker_s* marker) {
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeBuyFromShop || mode == kMarkerModeCallOut) {
    player::playerCreditsCredit(marker->shopPlayer, static_cast<uint32_t>(marker->shopTotal));
    return;
  }
  if (mode != kMarkerModeSellToShop) {
    return;
  }
  int32_t amount;
  if (live::IsClient()) {
    // The split's two parts (the original's frame slots, not cleared first); the second is the amount.
    int32_t half = 0;
    int32_t rest = 0;
    support::supportPinataShop_meSplitListValue(static_cast<uint32_t>(ServiceIndex(marker, kShopNone)), &half, &rest);
    amount = rest;
  } else {
    amount = marker->shopTotal;
  }
  playerInst_s* player = marker->shopPlayer;
  if (amount > 0) {
    player::playerCreditsDebit(player, static_cast<uint32_t>(amount));
  } else {
    player::playerCreditsCredit(player, 0u - static_cast<uint32_t>(amount));
  }
}
DETIP_NATIVE(sub_822D9D90, cursorMarkerShopUnBillAll);

// cursorMarkerShopCleanUpAfterLeavingShortcutted(marker): leaving a shop reached by its shortcut: the shop's service
// left, the credits closed, the shop keeper's speech released (the general store's and the doctor's), the tool put
// away and the marker recoiled, then the cursor asked for the default tool and set to mode 2 unless it holds the plain
// cursor tool at level 1.
void cursorMarkerShopCleanUpAfterLeavingShortcutted(cursorMarker_s* marker) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  // supportPinataServiceLeavingShop takes the session key, the byte the original loaded for the search.
  support::supportPinataServiceLeavingShop(static_cast<uint32_t>(service), static_cast<uint8_t>(marker->cursor->sessionKey), 0);
  ui::uiGameCloseCredits();
  int32_t phrases = 0;
  if (service == kShopGeneralStore) {
    phrases = kPhrasesGeneralStore;
  } else if (service == kShopDoctor) {
    phrases = kPhrasesDoctor;
  }
  support::supportPinataSpeechphraseListRelease(phrases);
  cursorInst_s* cursor = marker->cursor;
  if (cursor == nullptr) {
    return;
  }
  PutToolAway(cursor);
  cursorMarkerRecoil(marker, 1, 0);
  cursor = marker->cursor;
  cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->type == 0 && tool->level == 1) {
    return;
  }
  cursor->nextSub = 1;
  cursor->nextKind = 0;
  if (tool != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, 0, 0);
  }
  cursor_meSetCursorMode(cursor, 2, 0);
}
DETIP_NATIVE(sub_822D9C38, cursorMarkerShopCleanUpAfterLeavingShortcutted);

// cursorMarkerShopUpdateCheckOutButton(marker, avatar, group): the checkout action put in the group's slot 3 of the
// avatar and of the active token, enabled unless the marker came shortcutted (for the builder only while nothing is
// marked).
void cursorMarkerShopUpdateCheckOutButton(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t group) {
  uint32_t action[kActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(avatar, group, kSlotCheckout, action);
  if (marker->fromShop != 0) {
    AbilityModify(avatar, kAbilityCheckout, 0);
  }
  action[kActionValue] = kAbilityCheckout;
  action[kActionSet] = 1;
  AbilityModify(avatar, kAbilityCheckout, marker->fromShop == 0 ? 1u : 0u);
  if (ServiceIndex(marker, kShopNotFound) == kShopBuilder) {
    AbilityModify(avatar, kAbilityCheckout, NoMarkup(ServiceIndex(marker, kShopNone)));
  }
  support::supportPinataMsg_Send_ActionModify(avatar, group, kSlotCheckout, action);
  support::supportPinataMsg_Send_ActionModify(cursorMarkerGetActiveToken(marker), group, kSlotCheckout, action);
}
DETIP_NATIVE(sub_822D8BA8, cursorMarkerShopUpdateCheckOutButton);

// cursorMarkerShopPerformMarkupInterfaceActions(marker, avatar, action, group, noMarkup): the action put in the avatar's
// slot 0 (in the doctor's group 14 or the tinker's 15 for those shops) when it differs and enabled, the checkout buttons
// refreshed for the avatar and the active token, the active token's slot 1 given the checkout of marked items (none
// with nothing marked), and the ui told.
void cursorMarkerShopPerformMarkupInterfaceActions(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t action, uint32_t group, uint32_t noMarkup) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  uint32_t current[kActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(avatar, group, kSlotAction, current);
  uint32_t used = group;
  if (service == kShopDoctor) {
    used = 14;
  } else if (service == kShopTinker) {
    used = 15;
  }
  if (static_cast<int32_t>(current[kActionValue]) != static_cast<int32_t>(action)) {
    current[kActionValue] = action;
    current[kActionSet] = 1;
    support::supportPinataMsg_Send_ActionModify(avatar, used, kSlotAction, current);
    AbilityModify(avatar, action, 1);
  }
  cursorMarkerShopUpdateCheckOutButton(marker, avatar, used);
  cursorMarkerShopUpdateCheckOutButton(marker, cursorMarkerGetActiveToken(marker), used);
  support::supportPinataMsg_Send_ActionQuery(cursorMarkerGetActiveToken(marker), used, kSlotCheckoutMarked, current);
  current[kActionSet] = 1;
  current[kActionValue] = noMarkup == 0 ? kActionCheckoutMarked : 0u;
  support::supportPinataMsg_Send_ActionModify(cursorMarkerGetActiveToken(marker), used, kSlotCheckoutMarked, current);
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822D77D0, cursorMarkerShopPerformMarkupInterfaceActions);

// cursorMarkerShopIsAbleToMarkupItemForDoctorOrTinker(marker): whether the player can mark another callout item: room
// left to place (else the no room speech), credits for it (else the no credits speech) and, for the tinker, a target
// the list can take (else the unmark speech).
uint32_t cursorMarkerShopIsAbleToMarkupItemForDoctorOrTinker(cursorMarker_s* marker) {
  const bool affordable = !(PlayerCredits(marker) < marker->shopCost);
  const bool room = marker->shopCount < marker->shopLimit;
  bool takes = true;
  if (ServiceIndex(marker, kShopNotFound) == kShopTinker) {
    avatarInst_s* target = CursorTarget(marker->cursor);
    takes = support::supportPinataShop_meIsTagAvailableWithList(static_cast<uint32_t>(ServiceIndex(marker, kShopNone)), target) != 0;
  }
  if (!room) {
    ShowSpeech(marker, kSpeechNoRoom);
    return 0;
  }
  if (!affordable) {
    ShowSpeech(marker, kSpeechCannotAfford);
    return 0;
  }
  if (!takes) {
    cursorMarkerShopShowUnmarkSpeech(marker);
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_822D83A0, cursorMarkerShopIsAbleToMarkupItemForDoctorOrTinker);

// cursorMarkerShopDisplayShopFloatIcon(marker): the marker's float icons ticked by the scene's step (none while its
// time stands still), raised to the shop's icon, and drawn 5 above the cursor when its scene is the drawn one.
void cursorMarkerShopDisplayShopFloatIcon(cursorMarker_s* marker) {
  const app::appScene_s* scene = marker->cursor->base.scene;
  float step = 0.0f;
  if (!(scene->timer.pauseTimer > 0.0f)) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  const int32_t service = ServiceIndex(marker, kShopNotFound);
  if (service >= 0 && service <= kShopLastWithIcon) {
    const int32_t icon = kShopFloatIcons[service];
    marker->floatIcons.highestPriority = std::max(marker->floatIcons.highestPriority, icon);
  }
  pinatajuice::pinatajuiceFloatIconsTick(&marker->floatIcons, step, -1.0f);
  const cursorInst_s* cursor = marker->cursor;
  if (app::appSceneGetIsTheDrawnScene(cursor->base.scene) == 0) {
    return;
  }
  ml::mlVec pos{};
  pos = {cursor->position.x, cursor->position.y + kFloatIconHeight, cursor->position.z};
  pinatajuice::pinatajuiceFloatIconsDraw(&marker->floatIcons, &pos, -1.0f);
}
DETIP_NATIVE(sub_822D8F30, cursorMarkerShopDisplayShopFloatIcon);

// cursorMarkerShopCheckoutSell(marker): the sale finished: a host deletes the sold items from the garden (clearing the
// sell stat for each of tag class 0), a client sends the sale and clears its list; the coins play when anything was
// sold and the total is cleared. Returns 1.
uint32_t cursorMarkerShopCheckoutSell(cursorMarker_s* marker) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  marker->placeDone = marker->shopCount != 0 ? 1u : 0u;
  if (!live::IsClient()) {
    const ds::dsList2_s* list = ShopList(service);
    if (list != nullptr) {
      const auto* end = reinterpret_cast<const supportPinataShopItem_s*>(list->top.get());
      for (const auto* item = reinterpret_cast<const supportPinataShopItem_s*>(list->base.get()); item < end; ++item) {
        if (support::supportPinataTagClassify(item->avatar->_pinata.tag) == 0) {
          support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTagSell);
        }
      }
    }
    support::supportPinataShopDeleteItemsOnListFromGarden(static_cast<uint32_t>(service));
  } else {
    support::supportPinataShopNetSyncSendSell(marker->cursor);
    ClearList(service);
  }
  if (marker->placeDone != 0) {
    char cue[kMarkerCueNameSize] = {};
    std::memcpy(cue, kCoinsCue, sizeof(kCoinsCue));
    app::appScene_s* scene = ui::XuiSystem_c__meGetSceneWorkspace(ui::uiSystemInstGetXuiSystem());
    const uint32_t token = audio::audioCueIdGetToken(cue);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kFullVolume);
  }
  ui::uiXuiScene_s* box = marker->shopBox;
  marker->shopTotal = 0;
  if (box != nullptr) {
    support::supportPinataXuiTextSetFormatted(Box(marker), 0);
  }
  marker->shopCount = 0;
  marker->shopTotal = 0;
  return 1;
}
DETIP_NATIVE(sub_822D7980, cursorMarkerShopCheckoutSell);

// cursorMarkerShopUpdateUiForItemBeingRemoved(marker, service): the active token's checkout put back in slot 3 of the
// marker's action group when the token's ability for its action is on (off when the marker came shortcutted), for the
// builder on only while nothing is marked, and the checkout of marked items taken off slot 1 once the service has none.
void cursorMarkerShopUpdateUiForItemBeingRemoved(cursorMarker_s* marker, uint32_t service) {
  const uint32_t group = static_cast<uint32_t>(marker->helpMode);
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  const uint32_t noMarkup = NoMarkup(static_cast<int32_t>(service));
  uint32_t action[kActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(token, group, kSlotCheckout, action);
  const cursorInst_s* cursor = marker->cursor;
  playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  const int32_t remote = cursor->couch;
  const uint32_t current = action[kActionValue];
  support::supportPinataMsgAbilityQuery_s query{};
  obj::objMsgInit(&query.head, kMsgAbilityQuery);
  query.ability = current;
  query.answered = 0;
  query.a = static_cast<uint32_t>(remote);
  query.player = player;
  obj::objInstSendMsg(&token->objectInstance, &query.head);
  if (query.answer != 0) {
    action[kActionSet] = 1;
    action[kActionValue] = kAbilityCheckout;
    if (marker->fromShop != 0) {
      AbilityModify(token, kAbilityCheckout, 0);
    }
    support::supportPinataMsg_Send_ActionModify(token, static_cast<uint32_t>(marker->helpMode), kSlotCheckout, action);
  }
  if (ServiceIndex(marker, kShopNotFound) == kShopBuilder) {
    AbilityModify(token, kAbilityCheckout, NoMarkup(ServiceIndex(marker, kShopNone)));
  }
  support::supportPinataMsg_Send_ActionQuery(token, group, kSlotCheckoutMarked, action);
  if (static_cast<int32_t>(action[kActionValue]) == static_cast<int32_t>(kActionCheckoutMarked) && noMarkup != 0) {
    action[kActionValue] = 0;
    action[kActionSet] = 1;
    support::supportPinataMsg_Send_ActionModify(token, static_cast<uint32_t>(marker->helpMode), kSlotCheckoutMarked, action);
  }
}
DETIP_NATIVE(sub_822D8D18, cursorMarkerShopUpdateUiForItemBeingRemoved);

// cursorMarkerShopReturnToItems(marker): the slot machine shop set to the mode the marker's mode leads back to (the
// item lists with or without marked items, the sell list, the crates received, the accessory animals), then the tool
// put away and the marker recoiled. Returns 1.
uint32_t cursorMarkerShopReturnToItems(cursorMarker_s* marker) {
  ShopInst* shop = marker->shop;
  int32_t mode = -1;
  // The lists' modes by the shop's mode (10 or 19), with marked items or without.
  const auto listMode = [&](bool marked) {
    const int32_t state = shop->mode;
    if (state == kShopModeItems) {
      mode = marked ? 12 : 11;
    } else if (state == kShopModeItemsAlt) {
      mode = marked ? 21 : 20;
    }
  };
  switch (marker->mode) {
    case kMarkerModeBuyFromShop:
    case kMarkerModeCallOut:
      listMode(marker->placeDone != 0);
      break;
    case kMarkerModeSellToShop:
      if (shop->mode == kShopModeSell) {
        mode = marker->placeDone != 0 ? 8 : 7;
      }
      break;
    case kMarkerModeFertiliserFromShop: {
      // Retail quirk: the tool is read without a null check. Its avatar is the fertiliser, whose pours say whether any
      // was bought.
      const uint32_t poured = entity::FertiliserOf(marker->cursor->tool->avatar)->pourCount;
      listMode(poured != 0);
      break;
    }
    case kMarkerModeDeliverCrate: {
      avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
      ShopInst* machine = marker->shop;
      entity::scenecontrol::entitySceneControlPinataSlotMachine_meSetMode(machine, picked == nullptr ? 15 : 16);
      entity::entityAvatarPinataSlotMachine_meDisplayReceivedCrates(machine->machine);
      break;
    }
    case kMarkerModeSelectAccessoryAnimal:
      shop->dressed = nullptr;
      mode = 24;
      break;
    default:
      break;
  }
  if (mode >= 0) {
    entity::scenecontrol::entitySceneControlPinataSlotMachine_meSetMode(shop, mode);
  }
  PutToolAway(marker->cursor);
  cursorMarkerRecoil(marker, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_822D88C8, cursorMarkerShopReturnToItems);

// cursorMarkerShopCheckoutBuy(marker): the purchase finished at the checkout (in the buy and callout modes): a host
// gives the marked items to the garden (at Langston's, trap crates only while the scene has room for that many traps,
// else the mark speech); a client sends the purchase (or, at Langston's, the traps to place or bait) and waits for the
// host's reply. Then, but after Langston's request or speech, back to buying.
void cursorMarkerShopCheckoutBuy(cursorMarker_s* marker) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  marker->placeDone = marker->shopCount > 0 ? 1u : 0u;
  bool crate = false;
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursorMarkerGetActiveToken(marker));
  if (juice != nullptr) {
    const avatarInst_s* picked = pinatajuice::pinatajuiceGetPickingUp(juice);
    crate = picked != nullptr && static_cast<int32_t>(picked->_pinata.tagClass) == kClassTrapCrate;
  }
  const int32_t mode = marker->mode;
  if (mode != kMarkerModeBuyFromShop && mode != kMarkerModeCallOut) {
    cursorMarkerShopReturnToBuying(marker);
    return;
  }
  if (live::IsClient()) {
    if (service == kShopLangston) {
      if (crate) {
        traps::trapsManagerNetSendPlaceTraps();
      } else {
        traps::trapsManagerNetSendBaitTraps();
      }
      cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
      return;
    }
    support::supportPinataShopNetSyncSendBuy(marker->cursor, marker->gift.extra);
    ClearList(service);
    cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
    cursorMarkerShopReturnToBuying(marker);
    return;
  }
  if (service == kShopLangston) {
    const int32_t sceneType = util::AppSceneType(marker->cursor->base.scene);
    if (crate && static_cast<int32_t>(marker->shopCount) > static_cast<int32_t>(traps::trapsManagerGetNumberOfTrapsThatCanBeCreated(static_cast<uint32_t>(sceneType)))) {
      cursorMarkerShopShowMarkSpeech(marker);
      return;
    }
  }
  support::supportPinataShopGiveItemsOnListToGarden(1, static_cast<uint32_t>(service), marker->gift.extra);
  cursorMarkerShopReturnToBuying(marker);
}
DETIP_NATIVE(sub_822D7050, cursorMarkerShopCheckoutBuy);

// cursorMarkerShopIsAbleToBuyItem(marker, item): whether the player can buy the item: room for one more, the tag within
// the garden's budget, for the single crate none in the garden yet, and enough coins. When it cannot the display box
// says why: no coins (when the rest holds), else by whether the tag counts toward the tag limit and is available: no
// room, not in the budget or already have one.
uint32_t cursorMarkerShopIsAbleToBuyItem(cursorMarker_s* marker, avatarInst_s* item) {
  const bool affordable = !(PlayerCredits(marker) < marker->shopCost);
  const bool room = marker->shopCount < marker->shopLimit;
  const int32_t tag = item->_pinata.tag;
  const int32_t available = garden::gardenBudgetGetIsTagAvailable(tag, static_cast<int32_t>(item->_pinata.tagClass));
  if (room && available != 0) {
    if (item->_pinata.tag != kTagSingleCrate || support::supportPinataCrateIsCrateInGarden(kTagSingleCrate, kCrateGardenScene) == 0) {
      if (affordable) {
        return 1;
      }
      ShowSpeech(marker, kSpeechCannotAfford);
      return 0;
    }
  }
  uint32_t speech;
  if (support::supportPinataTag_meCountsTowardsTagLimit(item->_pinata.tag) == 0) {
    speech = available != 0 ? kSpeechNoRoom : kSpeechNotInBudget;
  } else {
    speech = available != 0 ? kSpeechNoRoom : kSpeechAlreadyHave;
  }
  ShowSpeech(marker, speech);
  return 0;
}
DETIP_NATIVE(sub_822D6E00, cursorMarkerShopIsAbleToBuyItem);

// cursorMarkerShopMarkItemForSale(marker, item): the item marked for sale unless the shop's list is full (the box shows
// itself and says so) or the selling fee (a negative cost) cannot be afforded; an item that cannot be sold plays the
// access denied sound. A host pushes it on the list, marks it, bills the player and updates the sell and checkout ui; a
// client asks the host and waits for its reply, keeping the cost on show. Retail quirk: a full list shows the box
// without a null check.
void cursorMarkerShopMarkItemForSale(cursorMarker_s* marker, avatarInst_s* item) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  if (MarkedCount(service) >= kMaxMarked) {
    pinataactor::pinataactorSpeechPhrase_s* text = entity::scenecontrol::meGetDisplayBoxSpeechForShortcutted(marker->shop, kSpeechListFull, ServiceIndex(marker, kShopNone));
    ui::uiXuiScene_s* box = marker->shopBox;
    box->vtable->show(box);
    ui::ShopDisplayBox__SetAndShowSpeech(Box(marker), text);
    return;
  }
  const int32_t cost = marker->shopCost;
  if (cost < 0 && player::playerCreditsGetCanAfford(marker->shopPlayer, 0u - static_cast<uint32_t>(cost)) == 0) {
    ShowSpeech(marker, kSpeechCannotAfford);
    return;
  }
  if (item == nullptr) {
    return;
  }
  if (support::supportPinataShopCanItemReallyBeMarkedForSale(item) == 0) {
    player::mePlayAccessDeniedSound();
    return;
  }
  if (live::IsClient()) {
    support::supportPinataShopNetSyncRequestMarkupForSale(marker->cursor, item);
    cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
    marker->shopPrice = marker->shopCost;
    return;
  }
  support::supportPinataShopPushItemOnList(item, marker->shopCost, static_cast<uint32_t>(service), 0);
  support::supportPinataShopSetMarkedForSale(item, 1);
  cursorMarkerShopBillPlayerForSelectedItem(marker);
  cursorMarkerShopPerformMarkupInterfaceActions(marker, item, kActionMarkup, kGroupSell, NoMarkup(service));
  cursorMarkerShopUpdateCheckOutButton(marker, item, kGroupSell);
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822D7478, cursorMarkerShopMarkItemForSale);

// cursorMarkerShopPlaceItem(marker, data, plantAfterBuy, bait): the item the active token is picking up in the buy mode
// placed when it can be bought: a client (but at Langston's) asks the host to place it (with the placement target the
// cursor aims at) and waits; else the item is placed where it is, kept local outside the active scene, flagged to be
// planted once bought, put on the targeted trap crate as bait, the player billed and the checkout ui updated. The ui is
// told either way. Returns the placed avatar, or null. The action's data is not read.
avatarInst_s* cursorMarkerShopPlaceItem(cursorMarker_s* marker, [[maybe_unused]] const void* data, uint32_t plantAfterBuy, uint32_t bait) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursorMarkerGetActiveToken(marker));
  avatarInst_s* item = juice != nullptr ? pinatajuice::pinatajuiceGetPickingUp(juice) : nullptr;
  if (marker->mode != kMarkerModeBuyFromShop || item == nullptr || cursorMarkerShopIsAbleToBuyItem(marker, item) == 0) {
    return nullptr;
  }
  avatarInst_s* placed = nullptr;
  if (live::IsClient() && service != kShopLangston) {
    cursorInst_s* cursor = marker->cursor;
    avatarInst_s* target = CursorTarget(cursor);
    avatarInst_s* placement = target != nullptr && target->objectInstance.tag == kObjTagPlacement ? target : nullptr;
    support::supportPinataShopNetSyncRequestPlacement(cursor, plantAfterBuy, placement);
    cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
  } else {
    ml::mlVec pos{};
    ml::mlRot_s rot{};
    avatar::avatarPosGet(item, &pos);
    avatar::avatarRotGetPYR(item, &rot);
    placed = support::supportPinataShopPlaceItem(marker, item, &pos, &rot, static_cast<uint32_t>(service), 0, marker->shopCost);
    if (marker->cursor->base.scene.get() != ActiveScene()) {
      placed->objectInstance._netsync.properties |= 1u;
      placed->objectInstance._netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&placed->objectInstance);
    }
    if (plantAfterBuy != 0) {
      entity::SeedOf(placed)->plantOnBuy = 1;  // only a seed is placed to be planted once bought
    }
    if (bait != 0) {
      BaitTrap(marker, placed);
    }
    cursorMarkerShopBillPlayerForSelectedItem(marker);
    AbilityModify(item, kAbilityBought, 1);
    marker_util::NotifyUi();
    cursorMarkerShopPerformSpecialPostPlacementAction(marker);
    cursorMarkerShopUpdateCheckOutButton(marker, item, kGroupBuy);
  }
  marker_util::NotifyUi();
  return placed;
}
DETIP_NATIVE(sub_822D6AD0, cursorMarkerShopPlaceItem);

// cursorMarkerShopExit(marker, a): leaving the shop, the marked items dropped: in the callout mode unmarked (a client
// asks the host), selling given back (a client cancels the sale), buying taken off the garden (a client in the main
// garden cancels the purchase instead). In a shop the totals are cleared, the tool put away, the marker recoiled (and a
// shortcutted shop cleaned up after) and the garden's shop left with `a`; in none the cursor asks for the default tool
// and goes to mode 2 unless it holds the plain cursor tool at level 1.
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a) {
  cursorInst_s* cursor = marker->cursor;
  const uint32_t key = static_cast<uint8_t>(cursor->sessionKey);
  const int32_t service = ServiceIndex(marker, kShopNone);
  switch (marker->mode) {
    case kMarkerModeCallOut:
      if (!live::IsClient()) {
        support::supportPinataShopUnmarkAllCallout(key, static_cast<uint32_t>(service));
      } else {
        support::supportPinataShopNetSyncSendUnmarkAllCallout(cursor);
        ClearList(service);
        cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
      }
      break;
    case kMarkerModeSellToShop:
      if (!live::IsClient()) {
        support::supportPinataShopGiveItemsOnListToGarden(0, static_cast<uint32_t>(service), 0);
      } else {
        support::supportPinataShopNetSyncSendSellCancel(cursor, 0);
        ClearList(service);
      }
      break;
    case kMarkerModeBuyFromShop:
      if (live::IsClient() && support::supportSceneIsThisASubGardenScene(cursor->base.scene) == 0) {
        support::supportPinataShopNetSyncSendBuyCancel(cursor);
        ClearList(service);
        cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
      } else {
        support::supportPinataShopDeleteItemsOnListFromGarden(static_cast<uint32_t>(service));
      }
      break;
    default:
      break;
  }
  cursorInst_s* owner = marker->cursor;
  if (service != kShopNone) {
    marker->shopCount = 0;
    marker->shopTotal = 0;
    PutToolAway(owner);
    cursorMarkerRecoil(marker, 1, 1);
    if (marker->fromShop != 0) {
      cursorMarkerShopCleanUpAfterLeavingShortcutted(marker);
    }
    cursorInst_s* shopper = marker->cursor;
    garden::gardenShopExitShopping(GardenOf(shopper), shopper, 1, a);
    marker->fromShop = 0;
    return;
  }
  const cursorTool_s* tool = owner->tool;
  if (tool == nullptr || tool->type != 0 || tool->level != 1) {
    owner->nextKind = 0;
    owner->nextSub = 1;
    PutToolAway(owner);
    cursor_meSetCursorMode(owner, 2, 0);
  }
  marker->fromShop = 0;
}
DETIP_NATIVE(sub_822D8658, cursorMarkerShopExit);

// cursorMarkerShopUndoSingle(marker): the last marked item given up: in the callout mode the last of the list unmarked
// for the doctor or tinker, its ui updated and the player paid back; selling the last item off the list unmarked (a
// client asks the host) and unbilled, its sell action restored; buying the last placed item removed (a client asks the
// host to undo it), the total and count taken down, the player paid back, and the carried item told whether another is
// affordable.
void cursorMarkerShopUndoSingle(cursorMarker_s* marker) {
  const int32_t service = ServiceIndex(marker, kShopNone);
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeCallOut) {
    // Retail quirk: an empty list gives no last item, which the original reads through (guest address 0).
    const ds::dsList2_s* list = ShopList(service);
    uint8_t* top = list->top.get();
    auto* last = top != list->base.get() ? reinterpret_cast<supportPinataShopItem_s*>(top - list->blockSize) : nullptr;
    cursorMarkerShopUnMarkItemForDoctorOrTinker(marker, last->avatar, 0);
    cursorMarkerShopUpdateUIAfterUnmarkingItem(marker, static_cast<uint32_t>(service), last->avatar);
    const uint32_t group = static_cast<uint32_t>(marker->helpMode);
    cursorMarkerShopUpdateCheckOutButton(marker, cursorMarkerGetActiveToken(marker), group);
    cursorMarkerShopUnBillPlayerForItem(marker, last->avatar, static_cast<uint32_t>(service), &last->data);
    return;
  }
  // The item popped off the list (the original's frame slot, not cleared first).
  supportPinataShopItem_s popped{};
  if (mode == kMarkerModeSellToShop) {
    support::supportPinataShopPopItemFromList(&popped, static_cast<uint32_t>(service));
    const bool client = live::IsClient();
    avatarInst_s* item = popped.avatar;
    if (!client) {
      support::supportPinataShopSetMarkedForSale(item, 0);
      cursorMarkerShopUnBillPlayerForItem(marker, item, static_cast<uint32_t>(service), &popped.data);
    } else {
      support::supportPinataShopNetSyncSendDeleteSell(marker->cursor, item);
      cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
      cursorMarkerShopUnBillPlayerForSelectedItem(marker, item, popped.data);
    }
    if (item != nullptr) {
      uint32_t action[kActionWords] = {};
      support::supportPinataMsg_Send_ActionQuery(item, kGroupSell, kSlotAction, action);
      action[kActionValue] = kActionSellItem;
      action[kActionSet] = 1;
      support::supportPinataMsg_Send_ActionModify(item, kGroupSell, kSlotAction, action);
    }
    cursorMarkerShopUpdateCheckOutButton(marker, cursorMarkerGetActiveToken(marker), kGroupSell);
    cursorMarkerShopUpdateCheckOutButton(marker, item, kGroupSell);
    return;
  }
  if (mode != kMarkerModeBuyFromShop) {
    return;
  }
  support::supportPinataShopPopItemFromList(&popped, static_cast<uint32_t>(service));
  if (live::IsClient() && service != kShopLangston) {
    support::supportPinataShopNetSyncSendUndoPlacement(marker->cursor, popped.avatar);
    cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
  } else {
    scene::sceneAvatarRemoveInstX(popped.avatar);
  }
  const int32_t total = SubtractWords(marker->shopTotal, marker->shopCost);
  --marker->shopCount;
  marker->shopTotal = total;
  SetBoxTotal(marker, total);
  Settle(marker, marker->shopCost, player::playerCreditsDebit, player::playerCreditsCredit);
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  const bool affordable = !(PlayerCredits(marker) < marker->shopCost) && marker->shopCount < marker->shopLimit;
  AbilityModify(carried, kAbilityAffordable, affordable ? 1u : 0u);
  cursorMarkerShopUpdateCheckOutButton(marker, carried, kGroupBuy);
}
DETIP_NATIVE(sub_822D7B18, cursorMarkerShopUndoSingle);

// cursorMarkerShopUndoAll(marker, target): every marked item given up, one by one off the list: in the callout mode
// each item's plain callout action put back and the item unbilled and unmarked (a client asks the host to unmark them
// all), then the callout and checkout ui updated; selling each item unbilled and unmarked (a client cancels the sale),
// then the sell ui updated for the target (the active token without one); buying each placed item unbilled and removed
// (a client but at Langston's asks the host to cancel the purchase), the carried item's checkout updated and made
// affordable. The ui is told the list changed.
void cursorMarkerShopUndoAll(cursorMarker_s* marker, void* target) {
  avatarInst_s* token = static_cast<avatarInst_s*>(target);
  const int32_t service = ServiceIndex(marker, kShopNone);
  // The item popped off the list each time (the original's frame slot, not cleared first).
  supportPinataShopItem_s popped{};
  const auto pop = [&] { return support::supportPinataShopPopItemFromList(&popped, static_cast<uint32_t>(service)) != 0; };
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeCallOut) {
    if (pop()) {
      const CalloutUi ui = CalloutUiFor(service);
      do {
        avatarInst_s* item = popped.avatar;
        uint32_t action[kActionWords] = {};
        support::supportPinataMsg_Send_ActionQuery(item, ui.group, kSlotAction, action);
        if (static_cast<int32_t>(action[kActionValue]) != static_cast<int32_t>(ui.plain)) {
          action[kActionValue] = ui.plain;
          action[kActionSet] = 1;
          support::supportPinataMsg_Send_ActionModify(item, ui.group, kSlotAction, action);
        }
        cursorMarkerShopUnBillPlayerForItem(marker, item, static_cast<uint32_t>(service), &popped.data);
        if (!live::IsClient()) {
          support::supportPinataShopUnmarkAvatarForCallout(item, marker->gift.imageSize);
        }
      } while (pop());
      if (live::IsClient()) {
        support::supportPinataShopNetSyncSendUnmarkAllCallout(marker->cursor);
        cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
      }
      cursorMarkerShopPerformMarkupInterfaceActions(marker, cursorMarkerGetActiveToken(marker), ui.plain, ui.group, 1);
      const uint32_t group = static_cast<uint32_t>(marker->helpMode);
      cursorMarkerShopUpdateCheckOutButton(marker, cursorMarkerGetActiveToken(marker), group);
      avatarInst_s* targeted = CursorTarget(marker->cursor);
      if (targeted != nullptr) {
        cursorMarkerShopUpdateCheckOutButton(marker, targeted, static_cast<uint32_t>(marker->helpMode));
      }
    }
  } else if (mode == kMarkerModeSellToShop) {
    if (token == nullptr) {
      token = cursorMarkerGetActiveToken(marker);
    }
    while (pop()) {
      avatarInst_s* item = popped.avatar;
      if (marker->mode == kMarkerModeSellToShop && live::IsClient()) {
        cursorMarkerShopUnBillPlayerForSelectedItem(marker, item, popped.data);
      } else {
        cursorMarkerShopUnBillPlayerForItem(marker, item, static_cast<uint32_t>(service), &popped.data);
      }
      if (!live::IsClient()) {
        support::supportPinataShopSetMarkedForSale(item, 0);
      }
    }
    if (live::IsClient()) {
      support::supportPinataShopNetSyncSendSellCancel(marker->cursor, 1);
      cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
    }
    cursorMarkerShopPerformMarkupInterfaceActions(marker, token, kActionSellItem, kGroupSell, 1);
  } else if (mode == kMarkerModeBuyFromShop) {
    while (pop()) {
      avatarInst_s* item = popped.avatar;
      cursorMarkerShopUnBillPlayerForItem(marker, item, static_cast<uint32_t>(service), &popped.data);
      if ((!live::IsClient() || service == kShopLangston) && !avatar::IsBeingDeleted(item)) {
        scene::meRecursiveRemove(item->tickTreeNode.childPtr, item);
        scene::meRemoveInst(item);
      }
    }
    if (live::IsClient() && service != kShopLangston) {
      support::supportPinataShopNetSyncSendBuyCancel(marker->cursor);
      cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
    }
    avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
    cursorMarkerShopUpdateCheckOutButton(marker, carried, static_cast<uint32_t>(marker->helpMode));
    AbilityModify(carried, kAbilityAffordable, 1);
  }
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822D7E20, cursorMarkerShopUndoAll);

// cursorMarkerShopUpdateSellUIForNewCursorTarget(marker, target): while selling, the display box shows the new target
// (its price, the shop's share of its value, its name and icon) and the target offers the markup or the plain sell
// action as it is marked for sale; the active token itself or no target empties the box and takes both away. Then the
// checkout's ability and the target's checkout in slot 3. Retail quirk: the target's juice is read without a null
// check.
void cursorMarkerShopUpdateSellUIForNewCursorTarget(cursorMarker_s* marker, avatarInst_s* target) {
  ui::uiXuiScene_s* box = marker->shopBox;
  if (box == nullptr) {
    return;
  }
  if (target == nullptr) {
    ClearDisplayBox(marker, box);
    avatarInst_s* token = cursorMarkerGetActiveToken(marker);
    AbilityModify(token, kActionMarkup, 0);
    AbilityModify(token, kActionSellItem, 0);
    return;
  }
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(target);
  if (target != cursorMarkerGetActiveToken(marker)) {
    const int32_t value = support::supportPinataMsg_Send_CalculateValue(target, 0, 1);
    const ShopInst* shop = marker->shop;
    marker->shopCost = value;
    if (shop != nullptr) {
      const float price = shop->shopRate * static_cast<float>(value);
      marker->shopCost = fpu::ConvertToInt32TowardZero(static_cast<double>(price));
    }
    ShowTargetInBox(marker, target);
    if ((juice->props & kPropsMarkedForSale) != 0) {
      SetGroupAction(target, kGroupSell, kSlotAction, kActionMarkup);
      AbilityModify(target, kActionMarkup, 1);
    } else {
      SetGroupAction(target, kGroupSell, kSlotAction, kActionSellItem);
      AbilityModify(target, kActionSellItem, 1);
    }
  } else {
    ClearDisplayBox(marker, box);
    AbilityModify(target, kActionMarkup, 0);
    AbilityModify(target, kActionSellItem, 0);
  }
  UpdateCheckoutAbility(marker, target);
  SetGroupAction(target, kGroupSell, kSlotCheckout, kAbilityCheckout);
}
DETIP_NATIVE(sub_822D91F0, cursorMarkerShopUpdateSellUIForNewCursorTarget);

// cursorMarkerShopUpdateCalloutUIForNewCursorTarget(marker, target): in the callout mode the display box shows the new
// target (for the doctor or tinker their cost of it, its name and icon) and the target offers the shop's markup action
// when its props match the marker's callout properties (the ability on while it is on the list), else the plain one;
// the checkout's ability and the target's checkout are updated in the marker's action group. The active token itself
// or no target empties the box. Retail quirk: the target's juice is read without a null check.
void cursorMarkerShopUpdateCalloutUIForNewCursorTarget(cursorMarker_s* marker, avatarInst_s* target) {
  if (marker->shopBox == nullptr) {
    return;
  }
  bool shown = false;
  if (target != nullptr) {
    const int32_t service = ServiceIndex(marker, kShopNone);
    if (target != cursorMarkerGetActiveToken(marker)) {
      const CalloutUi ui = CalloutUiFor(service);
      if (service == kShopDoctor) {
        marker->shopCost = static_cast<int32_t>(ui::uiGameShopCalloutGetCost(target));
      } else if (service == kShopTinker) {
        marker->shopCost = static_cast<int32_t>(ui::uiGameShopTinkerGetCost(static_cast<int32_t>(marker->gift.extra), target));
      }
      ShowTargetInBox(marker, target);
      uint32_t query[kActionWords] = {};
      support::supportPinataMsg_Send_ActionQuery(target, ui.group, kSlotAction, query);
      shown = true;
      if ((pinatajuice::JuiceOf(target)->props & marker->gift.imageSize) != 0) {
        if (static_cast<int32_t>(query[kActionValue]) != static_cast<int32_t>(ui.markup)) {
          query[kActionValue] = ui.markup;
          query[kActionSet] = 1;
          support::supportPinataMsg_Send_ActionModify(target, ui.group, kSlotAction, query);
        }
        AbilityModify(target, ui.markup, IsOnList(service, target) ? 1u : 0u);
      } else if (static_cast<int32_t>(query[kActionValue]) != static_cast<int32_t>(ui.plain)) {
        query[kActionValue] = ui.plain;
        query[kActionSet] = 1;
        support::supportPinataMsg_Send_ActionModify(target, ui.group, kSlotAction, query);
      }
    }
    UpdateCheckoutAbility(marker, target);
    SetGroupAction(target, static_cast<uint32_t>(marker->helpMode), kSlotCheckout, kAbilityCheckout);
    if (shown) {
      return;
    }
  }
  ClearDisplayBox(marker, marker->shopBox);
}
DETIP_NATIVE(sub_822D9538, cursorMarkerShopUpdateCalloutUIForNewCursorTarget);

}  // namespace detip::native::cursor
