// entity_avatar_pinata_bag_place, native: what the bag places and how: the avatars it creates where an item is placed
// (the real one and the hidden one shown where it would go), the items' prices, sort order and callouts, the target, the
// place ability and what keeps an item from being placed.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace bag;

namespace {

constexpr float kDieNow = -1.0f;                          // 0x820F5ABC

constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassBifPlant = 5;
constexpr int32_t kClassBifTree = 6;
constexpr uint32_t kPlantMaskVegetable = 0x8;  // a plant's stats' plantMask: it is a vegetable
constexpr int32_t kClassVegetable = 36;
constexpr int32_t kClassNoDiscount = 46;
constexpr int32_t kTagEveryTag = 1;
constexpr int32_t kTagFreeFertiliser = 1658;
constexpr int32_t kTagStarterFirst = 467;   // tags a player in the starter stage cannot place
constexpr int32_t kTagStarterLast = 474;
constexpr int32_t kStageStarter = 2;
constexpr uint32_t kTagClassSeedHole = 29;  // the seed hole's tag class
constexpr uint32_t kTagClassTrap = 43;
constexpr int32_t kSeedModeShop = 2;
constexpr int32_t kSeedGrowthFast = 8;
constexpr int32_t kSeedGrowthNormal = 4;
constexpr uint32_t kHiddenSpawnFlags = 11;  // r10 of the hidden avatar's spawn
constexpr int32_t kNoBudgetException = 1;   // the exception cleared (tag 1, class 46)
constexpr int32_t kNoBudgetExceptionClass = 46;

constexpr uint32_t kStatFreeFertiliser = 9190;
constexpr uint32_t kStatFreeFertiliserUsedA = 9201;
constexpr uint32_t kStatFreeFertiliserUsedB = 9191;

// What keeps a placement: the surfaces the cursor must not point at (dried ground, water and the garden's edge).
constexpr uint32_t kBlockingSurfaces[] = {677u, 674u, 675u};

// The place reasons and the display's error texts.
constexpr uint32_t kReasonNone = 0;
constexpr uint32_t kReasonMoney = 1;
constexpr uint32_t kReasonSpace = 2;
constexpr uint32_t kReasonPlace = 3;
constexpr uint32_t kReasonPlants = 4;
constexpr uint32_t kReasonVegetables = 5;
constexpr const char* kErrorOutOfMoney = "outOfMoney";                // 0x8212C4C0
constexpr const char* kErrorOutOfSpace = "outOfSpace";                // 0x8212C4CC
constexpr const char* kErrorTooManyPlants = "tooManyPlants";          // 0x8212C4D8
constexpr const char* kErrorTooManyVegetables = "tooManyVegetables";  // 0x8212C4E8

// The abilities the place ability switches.
constexpr uint32_t kAbilityPlace = 12;
constexpr uint32_t kAbilityPlaceAlt = 175;
constexpr uint32_t kAbilityRotate = 13;
constexpr uint32_t kAbilityUse = 27;

// Whether the bag display's list is stepping between items (the list's state, the word the original reads at its
// +472). A missing display (see Display) is not.
bool DisplayBusy(const ui::uiBagDisplay_s* display) {
  return display != nullptr && display->list->state != 0;
}

// The display's error text let go (its target scale to 0) and an error shown; both pass over a missing display.
void ClearError(ui::uiBagDisplay_s* display) {
  if (display != nullptr) {
    display->targetScale = 0.0f;
  }
}

void ShowError(ui::uiBagDisplay_s* display, const char* key, uint32_t hold) {
  if (display != nullptr) {
    ui::BagDisplay__ShowErrorText(display, key, hold);
  }
}

}  // namespace

// entityAvatarPinataBag_meCreateRealAvatar(inst, scene, pos, rot, tag, fromShop, trapBait, target): the avatar of a
// placed item. A seed from the shop grows at once (killing a seed hole it lands in), any other seed goes into the seed
// hole it targets; bait placed into a trap baits it; then the place defaults (not for a shop seed), the journal entry
// and the bag's placing effect. Returns the avatar, or null.
avatarInst_s* entityAvatarPinataBag_meCreateRealAvatar(avatarInst_s* inst, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t fromShop, uint32_t trapBait, avatarInst_s* target) {
  // The guest leaves the rotation in r6 (unread), the tag in r7 and fromShop in r8; r9 and r10 are cleared.
  avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, pos, rot, AddressWord(rot), tag, fromShop, 0u, 0u, 1.0f, 1.0f);
  if (avatar == nullptr) {
    return nullptr;
  }
  bool applyDefaults = true;
  if (support::supportPinataTagClassify(tag) == kClassSeed) {
    if (fromShop != 0) {
      const stats::statsAvatarSeed_s* data = StatsData<stats::statsAvatarSeed_s>(avatar_support::PinataAvatarOf(avatar)->juice.statsUnit);
      *entityAvatarPinataSeedGetMode(avatar) = kSeedModeShop;
      const int32_t yes = entityAvatarPinataSeedBigBrotherSaysYes(avatar, data->produceDb, 0u);
      *entityAvatarPinataSeedGetGrowth(avatar) = yes != 0 ? kSeedGrowthFast : kSeedGrowthNormal;
      if (target != nullptr && target->_pinata.tagClass == kTagClassSeedHole) {
        support::supportPinataMsg_Send_Die(target, 0u, kDieNow);
        *entityAvatarPinataSeedGetFromShop(avatar) = 1;
      }
      applyDefaults = false;
    } else if (target != nullptr && target->_pinata.tagClass == kTagClassSeedHole) {
      *entityAvatarPinataSeedGetHole(avatar) = target;
      *entityAvatarPinataSeedGetFromShop(avatar) = 1;
      entityAvatarPinataSeedHoleSetShopSeed(target, avatar);
    }
  }
  if (trapBait != 0 && target != nullptr && target->_pinata.tagClass == kTagClassTrap) {
    ml::mlVec trapPos;
    ml::mlVec baitPos;
    avatar::avatarPosGet(target, &trapPos);
    avatar::avatarPosGet(avatar, &baitPos);
    baitPos.x = trapPos.x;
    baitPos.z = trapPos.z;
    avatar::avatarPosSet(avatar, &baitPos);
    traps::trapsManagerBaitTrap(target, avatar);
    if (live::liveSessionInstIsClient(0u) != 0) {
      traps::trapsManagerNetSendBaitRemoved(target, avatar);
    }
  }
  if (applyDefaults) {
    support::supportPinataAvatarPlaceApplyDefaults(avatar, scene);
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  support::supportFxNextGenQuickPos(scene, BagOf(inst)->fx, pos);
  return avatar;
}
DETIP_NATIVE(sub_82305898, entityAvatarPinataBag_meCreateRealAvatar);

// entityAvatarPinataBag_meCreateHiddenAvatar(inst): for a bag that is not fertiliser, the avatar of the current item
// shown where it would go (facing back to front), once its bundles are loaded and the display is free; a hidden avatar
// of another item is removed first. The garden's budget lets the item's class through while it is made.
void entityAvatarPinataBag_meCreateHiddenAvatar(avatarInst_s* inst) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  if (part->kind == kKindFertiliser) {
    return;
  }
  avatarInst_s* hidden = part->hidden;
  if (hidden != nullptr) {
    if (part->currentItem->tag == hidden->_pinata.tag) {
      return;
    }
    scene::sceneAvatarRemoveInstX(hidden);
    part->hidden = nullptr;
  }
  if (DisplayBusy(Display(inst)) || inst->scene == nullptr) {
    return;
  }
  const int32_t tag = part->currentItem->tag;
  if (tag == kTagNone) {
    return;
  }
  const int32_t loaded = part->bundleTag;
  if (tag != loaded) {
    if (loaded != kTagNone) {
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->loadUnit.unit);
    }
    char statsAid[128];
    uint8_t aid[avatar::kAidSize];
    stats::statsCommonGetStatsAidFromTag(part->currentItem->tag, statsAid);
    asset::statsCommonGetStatsAidFromTag(statsAid, aid);
    asset::assetDbPackageManagerLoadBundlesX(aid, &part->loadUnit.unit, 0u, 0);
    part->bundleTag = part->currentItem->tag;
  }
  if (asset::assetDbPackageManagerIsUnitLoaded(&part->loadUnit.unit) == 0) {
    return;
  }
  const entityAvatarPinataBagItem_s* item = part->currentItem;
  const float yaw = part->targetRot.y;
  ml::mlRot_s rot;
  ml::mlVec pos = part->targetPos;
  rot.p = part->targetRot.p;
  rot.r = part->targetRot.r;
  garden::gardenBudgetSetException(item->tag, item->tagClass);
  rot.y = yaw + ml::kPi;
  // The guest leaves the item in r6 (unread) and r8 and r9 cleared; r10 is 11.
  avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(inst->scene, &pos, &rot, AddressWord(part->currentItem.get()), part->currentItem->tag, 0u, 0u, kHiddenSpawnFlags, 1.0f, 1.0f);
  // Retail quirk: the new avatar is used without a null test.
  part->hidden = avatar;
  avatar->privateFlag = 1;
  avatar->scene = inst->scene;
  ds::dsLinkedListNode_s& node = avatar->avatarListNode;
  if (node.prevPtr != nullptr) {
    node.prevPtr->nextPtr = node.nextPtr;
  }
  if (node.nextPtr != nullptr) {
    node.nextPtr->prevPtr = node.prevPtr;
  }
  node.prevPtr = nullptr;
  node.nextPtr = nullptr;
  garden::gardenBudgetSetException(kNoBudgetException, kNoBudgetExceptionClass);
}
DETIP_NATIVE(sub_82305A60, entityAvatarPinataBag_meCreateHiddenAvatar);

// entityAvatarPinataBag_meSetCalloutFromTag(inst, tag) (name proposed): the avatar's callouts set to the ones of the
// tag's stats.
void entityAvatarPinataBag_meSetCalloutFromTag(avatarInst_s* inst, int32_t tag) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, StatsData(unit)->callout, sizeof(aid));
  avatar::avatarCalloutInstSetCallout(&inst->_callout, aid);
  StatsClose(unit);
}
DETIP_NATIVE(sub_82307228, entityAvatarPinataBag_meSetCalloutFromTag);

// entityAvatarPinataBag_meGetItemPriceFromTag(tag): what an item costs: its stats' price times its scale, times the
// discount when it is on offer and the class discount when its class has one; 1 at least, rounded. The free fertiliser
// costs nothing while the player has stat 9190 but neither 9201 nor 9191.
int32_t entityAvatarPinataBag_meGetItemPriceFromTag(int32_t tag) {
  if (tag == kTagFreeFertiliser && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFreeFertiliser, player::playerInstGetCurrentPlayer()) != 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFreeFertiliserUsedA, player::playerInstGetCurrentPlayer()) == 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFreeFertiliserUsedB, player::playerInstGetCurrentPlayer()) == 0) {
    return ml::fpu::ConvertToInt32TowardZero(0.0f);
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* data = StatsData(unit);
  // The price is a word converted through a 64 bit integer.
  const float price = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(data->pricing.price)))));
  const float scaled = price * data->pricing.buyRate;
  float rate = 1.0f;
  const int32_t onOffer = ui::uiGameShopGetTagOnOffer();
  if (onOffer == kTagEveryTag || tag == onOffer) {
    rate = ui::uiGameShopGetDiscountRate();
  }
  const int32_t discountClass = ui::uiGameShopGetDiscountClass();
  if (discountClass != kClassNoDiscount && support::supportPinataTagClassify(tag) == discountClass) {
    rate *= ui::uiGameShopGetClassDiscountRate();
  }
  float cost = rate * scaled;
  if (!(cost > 0.0f)) {
    cost = 1.0f;
  }
  StatsClose(unit);
  cost += 0.5f;
  return ml::fpu::ConvertToInt32TowardZero(cost);
}
DETIP_NATIVE(sub_823072E8, entityAvatarPinataBag_meGetItemPriceFromTag);

// entityAvatarPinataBag_meDebitPlayerForItem(tag): the current player pays for an item.
void entityAvatarPinataBag_meDebitPlayerForItem(int32_t tag) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const int32_t price = entityAvatarPinataBag_meGetItemPriceFromTag(tag);
  player::playerCreditsDebit(player, price);
}
DETIP_NATIVE(sub_823074B8, entityAvatarPinataBag_meDebitPlayerForItem);

// entityAvatarPinataBagSetTargetEx(inst, pos, rot, force): where the owner (when local) wants the item: the position
// when it moved far enough or force is set, and the rotation; the hidden avatar follows.
void entityAvatarPinataBagSetTargetEx(avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t force) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  if (!IsLocal(CursorObj(part->owner))) {
    return;
  }
  ml::mlVec* target = &part->targetPos;
  if (ml::mlNetVecIsNear(pos, target, inst->scene) == 0 || force != 0) {
    *target = *pos;
  }
  part->targetRot = *rot;
  if (part->hidden == nullptr) {
    return;
  }
  avatar::avatarPosSet(part->hidden, target);
  avatar::avatarRotSetPYR(part->hidden, &part->targetRot);
  avatar::avatarMtxBuild(part->hidden);
}
DETIP_NATIVE(sub_82307528, entityAvatarPinataBagSetTargetEx);

// entityAvatarPinataBag_meShowPlaceReason(inst, reason, a): the display's progress cleared (no reason), the marked
// avatars' tints refreshed (nothing takes the item), or the reason an item cannot be placed shown.
void entityAvatarPinataBag_meShowPlaceReason(avatarInst_s* inst, uint32_t reason, uint32_t a) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  ui::uiBagDisplay_s* display = Display(inst);
  switch (reason) {
    case kReasonNone:
      ClearError(display);
      return;
    case kReasonMoney:
      ShowError(display, kErrorOutOfMoney, a);
      return;
    case kReasonSpace:
      ShowError(display, kErrorOutOfSpace, a);
      return;
    case kReasonPlace: {
      auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(part->markers.top.get());
      for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(part->markers.base.get()); entry < end; ++entry) {
        cursor::cursorMarkerAdjustAvatarColourAndTransparency(cursor::cursorInstGetMarker(part->owner), *entry, 0u, 0u, 0u, 0u);
      }
      ClearError(display);
      return;
    }
    case kReasonPlants:
      ShowError(display, kErrorTooManyPlants, a);
      return;
    case kReasonVegetables:
      ShowError(display, kErrorTooManyVegetables, a);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823075E0, entityAvatarPinataBag_meShowPlaceReason);

// entityAvatarPinataBag_meUpdatePlaceAbility(inst): the marked avatars cleared; while the local owner places from the
// bag, the cursor marker's tints and whether the item can go where it points (a client keeps the last answer while it
// waits for the host's); then the place, rotate and related abilities switched to match.
void entityAvatarPinataBag_meUpdatePlaceAbility(avatarInst_s* inst) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  uint32_t rotate = 0;
  uint32_t reason = 0;
  uint32_t can = 0;
  ClearMarkers(inst);
  if (part->mode == kBagModeIdle) {
    if (!DisplayBusy(Display(inst))) {
      cursor::cursorInst_s* owner = part->owner;
      if (IsLocal(CursorObj(owner))) {
        cursor::cursorMarkerTickBlockedPlacementColours(cursor::cursorInstGetMarker(owner));
        can = meCanPlaceItem(inst, &reason, &rotate, 0u);
        if (live::liveSessionInstIsClient(0u) != 0) {
          const float timer = part->placeTimer;
          if (timer > 0.0f) {
            part->placeTimer = timer - inst->_timer.secs;
            if (can == 0) {
              can = part->placeReason;
            }
          }
        }
        entityAvatarPinataBag_meShowPlaceReason(inst, can, 0u);
        can = reason;
      }
    }
  }
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityPlace, can);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityPlaceAlt, can);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityRotate, rotate);
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityUse, can);
}
DETIP_NATIVE(sub_82306180, entityAvatarPinataBag_meUpdatePlaceAbility);

// entityAvatarPinataBag_meGetItemSortGroup(tag) (name proposed; the linker put it with the plant's anim code): where an
// item sorts in the bag: an animal 5 when its stats flag bit 3, else 2 for the single kind and 1 for the others; a plant
// 4 or 3 by its stats' kind count; anything else -1 (sorting last, the groups compare unsigned).
uint32_t entityAvatarPinataBag_meGetItemSortGroup(int32_t tag) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  uint32_t group = 0xFFFFFFFFu;
  const int32_t itemClass = support::supportPinataTagClassify(tag);
  if (itemClass == kClassBifPlant) {
    // A vegetable sorts first; then a plant that grows none (its vegetable's tag 1) before the rest.
    const stats::statsAvatarBifPlant_s* data = StatsData<stats::statsAvatarBifPlant_s>(unit);
    if ((data->plantMask & kPlantMaskVegetable) != 0) {
      group = 5;
    } else {
      group = (data->vegetable.tagDb == 1 ? 1u : 0u) + 1u;
    }
  } else if (itemClass == kClassBifTree) {
    // A bush, then the trees.
    group = (StatsData<stats::statsAvatarBifTree_s>(unit)->isABush != 0 ? 1u : 0u) + 3u;
  }
  StatsClose(unit);
  return group;
}
DETIP_NATIVE(sub_823077D8, entityAvatarPinataBag_meGetItemSortGroup);

// entityAvatarPinataBag_meCompareItemPrices(a, b) (name proposed): the qsort order of two bag items by price.
int32_t entityAvatarPinataBag_meCompareItemPrices(const void* a, const void* b) {
  const int32_t priceA = entityAvatarPinataBag_meGetItemPriceFromTag(static_cast<const entityAvatarPinataBagItem_s*>(a)->tag);
  const int32_t priceB = entityAvatarPinataBag_meGetItemPriceFromTag(static_cast<const entityAvatarPinataBagItem_s*>(b)->tag);
  if (priceA < priceB) {
    return -1;
  }
  return priceA > priceB ? 1 : 0;
}
DETIP_NATIVE(sub_82307960, entityAvatarPinataBag_meCompareItemPrices);

// entityAvatarPinataBag_meCompareItems(a, b) (name proposed): the qsort order of two bag items: by the sort group of the
// plant each seed grows, then by price.
int32_t entityAvatarPinataBag_meCompareItems(const void* a, const void* b) {
  stats::statsManagerUnit_s* unitA = stats::meLoadStats(static_cast<const entityAvatarPinataBagItem_s*>(a)->tag);
  const int32_t plantA = StatsData<stats::statsAvatarSeed_s>(unitA)->produceDb;
  StatsClose(unitA);
  stats::statsManagerUnit_s* unitB = stats::meLoadStats(static_cast<const entityAvatarPinataBagItem_s*>(b)->tag);
  const int32_t plantB = StatsData<stats::statsAvatarSeed_s>(unitB)->produceDb;
  StatsClose(unitB);
  const uint32_t groupA = entityAvatarPinataBag_meGetItemSortGroup(plantA);
  const uint32_t groupB = entityAvatarPinataBag_meGetItemSortGroup(plantB);
  if (groupA < groupB) {
    return -1;
  }
  if (groupA > groupB) {
    return 1;
  }
  return entityAvatarPinataBag_meCompareItemPrices(a, b);
}
DETIP_NATIVE(sub_823078A0, entityAvatarPinataBag_meCompareItems);

// meCanPlaceItem(inst, placeable, rotate, checkBudget): why the current item cannot be placed (0 when it can or nothing
// is decided): 1 the player cannot afford it, 2 the garden's budget is full for its class, 3 nothing takes it where the
// hidden avatar stands (or the cursor targets dried ground, water or the edge), and with checkBudget 4 too many plants
// or 5 too many vegetables. *placeable and *rotate say whether it can go there and be turned.
uint32_t meCanPlaceItem(avatarInst_s* inst, uint32_t* placeable, uint32_t* rotate, uint32_t checkBudget) {
  entityAvatarPinataBagInst_s* part = BagOf(inst);
  *placeable = 0;
  *rotate = 0;
  const int32_t tag = part->currentItem->tag;
  if (part->currentItem->tag == kTagNone) {
    return kReasonNone;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const int32_t price = entityAvatarPinataBag_meGetItemPriceFromTag(tag);
  if (player == nullptr || player::playerCreditsGetCanAfford(player, price) == 0) {
    return kReasonMoney;
  }
  if (part->kind == kKindFertiliser) {
    *placeable = 1;
    return kReasonNone;
  }
  if (part->hidden == nullptr) {
    return kReasonNone;
  }
  // A player in the starter stage cannot place tags 467 to 474.
  if (static_cast<uint32_t>(player::playerInstGetStage(player)) < static_cast<uint32_t>(kStageStarter)) {
    const int32_t current = part->currentItem->tag;
    if (current >= kTagStarterFirst && current <= kTagStarterLast) {
      return kReasonNone;
    }
  }
  const int32_t currentTag = part->currentItem->tag;
  if (garden::gardenBudgetGetIsTagAvailable(currentTag, support::supportPinataTagClassify(currentTag)) == 0) {
    return kReasonSpace;
  }
  ds::dsList2_s traps{};
  ds::dsList2ConstructX(&traps, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 1, 0);
  support::meAddBaitableTrapUnderCursor(part->owner, &traps);
  avatarInst_s* hidden = part->hidden;
  *placeable = support::supportPinataMsg_Send_CanBePlaced(hidden, hidden->scene, nullptr, rotate, 0u, &part->markers, &traps, 1u);
  ds::dsList2Destruct(&traps);
  bool clear = *placeable != 0;
  if (clear) {
    cursor::cursorSurfaceMonitor_s* monitor = cursor::cursorInstGetSurfaceMonitor(part->owner);
    for (const uint32_t surface : kBlockingSurfaces) {
      *placeable = cursor::cursorSurfaceMonitorSurfaceTargeted(monitor, surface) == 0 ? 1u : 0u;
      if (*placeable == 0) {
        clear = false;
        break;
      }
    }
  }
  if (!clear) {
    *rotate = 0;
    return kReasonPlace;
  }
  if (checkBudget == 0) {
    return kReasonNone;
  }
  int32_t limit = 0;  // the original's frame slot, which the budget fills when it says no
  if (garden::gardenBudgetGetIsTagAvailableEx(part->currentItem->tag, &limit) != 0) {
    return kReasonNone;
  }
  *rotate = 0;
  const int32_t limitClass = support::supportPinataTagClassify(limit);
  if (limitClass < kClassBifPlant) {
    return kReasonNone;
  }
  if (limitClass <= kClassBifTree) {
    return kReasonPlants;
  }
  return limitClass == kClassVegetable ? kReasonVegetables : kReasonNone;
}
DETIP_NATIVE(sub_82305F30, meCanPlaceItem);

}  // namespace detip::native::entity
