// cursor_marker_message_exec, native: what the marker does to execute an action (stage 1 game/cursor/cursor_marker/
// cursor_marker_message.cpp, cursorMarker_meHandleActionExecuteMessage and its cases): buying fertiliser, marking up
// for sale, placing (shop items, bought items and accessories, delivered crates, unpacked items), planting seeds,
// feeding, leaving a mode, talking, a home's border, the slot machine, the frontend's back, the shop's undo, the
// crate's undo and unpack, baiting traps, the store's take backs, an accessory change finished, and tools hot swapped.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_message.h"
#include "game/cursor/cursor_marker/cursor_marker_message_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_message_types.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using namespace message_util;

// The kinds (tag classes) the actions read: a pinata and a home.
constexpr int32_t kKindPinata = 0;
constexpr int32_t kKindHome = 18;

// A juice's owner for an avatar bought from a shop, and what a missing juice counts as.
constexpr int32_t kOwnerBought = 15;
constexpr int32_t kNoJuiceOwner = 7;

// The shop service slot of the place item service.
constexpr int32_t kSlotPlaceItem = 7;

// A price nobody pays (-1).
constexpr uint32_t kPriceNone = 0xFFFFFFFFu;

// What a bought pinata unlocks: the player's tag stat message (652: 3 and 4, its tag, set), and the unlockables'
// trigger (5, the tag, 4).
constexpr uint32_t kMsgTagStat = 652;
constexpr uint32_t kStatUnlockA = 3;
constexpr uint32_t kStatUnlockB = 4;
constexpr uint32_t kUnlockTrigger = 5;
constexpr uint32_t kUnlockKind = 4;

// The journal's reason for a resident placed from the shop.
constexpr uint32_t kNewResidentPlaced = 7;

// The accessory a crate holds when it holds avatars (none).
constexpr int32_t kAccessoryNone = 1;

// The crate's abilities and removal: undo (129), the surprise types that open on the unpack (1 to 3) and the mode
// they open with.
constexpr uint32_t kAbilityCrateUndo = 129;
constexpr int32_t kSurpriseFirst = 1;
constexpr int32_t kSurpriseLast = 3;
constexpr int32_t kCrateModeSurprise = entity::kCrateModeSurprise;

// The slot machine's modes: closed (30), an animal picked (25) or none (24).
constexpr int32_t kSlotMachineClose = 30;
constexpr int32_t kSlotMachinePicked = 25;
constexpr int32_t kSlotMachineNone = 24;

// The frontend's back event, the phrase a pinata talks with, the callout of an accessory and the message an accessory
// change sends.
constexpr uint32_t kFrontendBack = 2;
constexpr uint32_t kTalkPhrase = 98;
constexpr uint32_t kCalloutAccessory = 45;
constexpr uint32_t kMsgAccessoryChanged = 598;

// The feeding steps of action 14 (the message's mode): passed to the carried avatar, the cursor held, let go.
constexpr uint32_t kFeedPass = 0;
constexpr uint32_t kFeedHold = 1;
constexpr uint32_t kFeedSteps = 3;

// The shop's and the store's undo modes: the last one (0) or all of them (1).
constexpr uint32_t kUndoLast = 0;
constexpr uint32_t kUndoAll = 1;

// The name a player remembers dropped: kept on a wildcard card for its seconds (the 76 bytes before the cards), then
// cleared.
void ForgetRememberedName(player::playerInst_s* player) {
  player::playerWildcardCard_s& remembered = player->vision.unknown_00;
  player::playerRememberedNameAdd(player, remembered.hexString, static_cast<double>(remembered.expirePinataTimeInSecs));
  gl::glMemClear1(&remembered, 0, sizeof(remembered));
}

// A price paid: false when the player cannot afford it (no price is -1).
bool PayPrice(player::playerInst_s* player, uint32_t price) {
  if (price == kPriceNone) {
    return true;
  }
  if (player::playerCreditsGetCanAfford(player, price) == 0) {
    return false;
  }
  // The original passes a third word, 1, which the debit does not take.
  player::playerCreditsDebit(player, price);
  return true;
}

// The carried avatar placed where it is carried (its position and rotation kept for the settle); null when it could
// not be.
avatarInst_s* PlaceCarried(avatarInst_s* carried, ml::mlVec* pos, ml::mlRot_s* rot) {
  avatar::avatarPosGet(carried, pos);
  avatar::avatarRotGetPYR(carried, rot);
  // The original passes a third word, 0, which the place does not take.
  return support::supportPinataAvatarPlace(carried, pos);
}

// A placed avatar takes the garden of the avatar it was placed from and is put where that one stood.
void SettlePlaced(avatarInst_s* placed, avatarInst_s* from, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(from);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  Juice(placed)->garden = garden;
  pinataobj::pinataobjPlaceHere(placed, pos, rot);
}

// The player of the cursor's session key.
player::playerInst_s* SessionPlayer(const cursorMarker_s* marker) {
  return player::playerInstGetFromKey(static_cast<uint8_t>(marker->cursor->sessionKey));
}

// The target info of the cursor's targeted avatar rebuilt, then the ui told.
void RefreshTarget(cursorMarker_s* marker) {
  cursorTarget_s* targets = marker->cursor->target;
  meFillTargetInfoStructureEx(targets, targets->info.avatar, &targets->info.pos, 1u, 1u);
  marker_util::NotifyUi();
}

// The target info cleared (refilled without a target).
void ClearTargetInfo(cursorMarker_s* marker) {
  meFillTargetInfoStructureEx(marker->cursor->target, nullptr, nullptr, 1u, 0u);
}

// A hold on the cursor (one of its locks) taken or let go, with the cursor's count of holds.
void TakeHold(cursorInst_s* cursor, int32_t* hold) {
  if (*hold == 0) {
    const int32_t holds = cursor->holdCount;
    *hold = 1;
    cursor->holdCount = holds + 1;
  }
}

void ReleaseHold(cursorInst_s* cursor, int32_t* hold) {
  if (*hold != 0) {
    const int32_t holds = cursor->holdCount;
    *hold = 0;
    cursor->holdCount = holds - 1;
  }
}

// The stats data of an avatar's own juice (the pinata avatar part's, guest +0x9A4), null without a unit.
const stats::statsCommon_s* OwnStats(avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = entity::avatar_support::PinataAvatarOf(avatar)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// A bought species' tag stat sent to the player.
void SendTagStat(player::playerInst_s* player, uint32_t stat, int32_t tag) {
  support::supportPinataMsgAutoStat_s msg;
  obj::objMsgInit(&msg.head, kMsgTagStat);
  msg.key = tag;
  msg.stat = stat;
  msg.value = 1;
  player::playerInstSendMessage(player, &msg);
}

// Action 12 in the place mode: the carried item placed in the garden, when the garden's budget allows it in the place
// item slot. A client in the active scene asks the host; anything else places it here, names a new pinata and makes it
// a resident.
void ExecPlaceShopItem(cursorMarker_s* marker, obj::objMsg_s* msg) {
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  cursorInst_s* cursor = marker->cursor;
  const uint32_t key = static_cast<uint8_t>(cursor->sessionKey);
  const int32_t slot = GiftSlot(cursor);
  if (slot == kSlotPlaceItem && live::liveSessionInstIsUserLocal(0u, key) != 0) {
    if (garden::gardenBudgetGetIsTagAvailable(carried->_pinata.tag, static_cast<int32_t>(carried->_pinata.tagClass)) == 0) {
      Handled(msg);
      return;
    }
  }
  if (!IsHosting() && marker->cursor->base.scene == app::appSceneGetActiveScene()) {
    // The original passes whether the slot is another than the place item one, which the request does not read.
    support::supportPinataShopNetSyncSendPlaceCarriedItemRequest();
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    Handled(msg);
    return;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatarInst_s* placed = PlaceCarried(carried, &pos, &rot);
  if (placed == nullptr) {
    Handled(msg);
    return;
  }
  SettlePlaced(placed, carried, &pos, &rot);
  if (static_cast<int32_t>(placed->_pinata.tagClass) == kKindPinata) {
    if (Juice(placed)->userDefinedName == nullptr) {
      const char16_t* name = ui::uiGameAvatarGetDefaultNameForAvatar(placed, 0u);
      pinatajuice::pinatajuiceRenameAvatar(placed, name);
    }
    ui::uiGameAvatarNewResident(placed, kNewResidentPlaced);
  }
  cursorMarkerShopDebugOrHunterPlacementComplete(marker);
  Handled(msg);
}

// Action 12 in the carry mode: a bought avatar (its juice's owner 15) is paid for and unlocked: its journal entry and
// species, and for a pinata the two tag stats to the player and the unlockables' trigger. Then the marker drops it,
// this box's cursor in the active scene sends the drop, and a bought avatar's value changed.
void ExecBuyShopItem(cursorMarker_s* marker, obj::objMsg_s* msg) {
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  bool bought = false;
  // The original reads the carried avatar's juice without checking the avatar.
  const pinatajuice::pinatajuiceInst_s* juice = Juice(carried);
  if (juice != nullptr && juice->owner == kOwnerBought) {
    bought = true;
    player::playerInst_s* player = SessionPlayer(marker);
    ForgetRememberedName(player);
    if (!PayPrice(player, static_cast<uint32_t>(marker->shopCost))) {
      Handled(msg);
      return;
    }
    ui::uiGameShopUnlockablesManagerInst_s* unlockables = player->profile->unlockables;
    support::supportPinataMsg_Send_JournalEntryUnlock(marker->placeTag);
    ui::uiGameShopUnlockablesManagerInstUnlockSpecies(unlockables, static_cast<uint32_t>(marker->placeTag));
    const int32_t species = marker->placeTag;
    if (support::supportPinataTagClassify(species) == 0) {
      SendTagStat(player, kStatUnlockA, species);
      SendTagStat(player, kStatUnlockB, marker->placeTag);
      ui::uiGameShopUnlockablesManagerInstCheckTrigger(unlockables, kUnlockTrigger, marker->placeTag, kUnlockKind);
    }
  }
  cursorMarkerDrop(marker, 1u);
  cursorInst_s* cursor = marker->cursor;
  if (util::IsLocal(cursor) && cursor->base.scene == app::appSceneGetActiveScene()) {
    avatarInst_s* sent = support::supportPinataTagGetNumberOfLamps(carried->_pinata.tag) != 0 ? carried : nullptr;
    cursorMarkerNetSyncSendDrop(cursor, sent, 0u);
  }
  if (bought) {
    support::supportPinataMsg_Send_ValueChanged(carried);
  }
  Handled(msg);
  Handled(msg);
}

// Action 12 in the accessory mode: the accessory paid for and added to the pinata for good; then the target info is
// cleared and, once the marker says it was given, the marker recoils and the player's remembered name goes.
void ExecBuyAccessory(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  player::playerInst_s* player = SessionPlayer(marker);
  if (!PayPrice(player, static_cast<uint32_t>(marker->accessory.price))) {
    Handled(msg);
    return;
  }
  if (meAddAccessoryPermanently(marker, picked) == 0) {
    Handled(msg);
    return;
  }
  ClearTargetInfo(marker);
  if (marker->accessory.given == 0) {
    Handled(msg);
    return;
  }
  cursorMarkerRecoil(marker, 1u, 0u);
  ForgetRememberedName(player);
  Handled(msg);
}

// Action 12 in the unpack mode: the carried item placed from the crate: a client asks the host to place an avatar
// (accessory 1) or to drop an unpacked accessory (taken off the item), the host drops the carried item.
void ExecPlaceUnpacked(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (IsClient()) {
    const int32_t accessory = marker->accessory.tag;
    if (accessory == kAccessoryNone) {
      cursorMarkerNetSyncRequestPlaceAvatar(marker, picked);
    } else {
      cursorMarkerNetSyncRequestDropUnpackedItem(marker->cursor, picked, accessory, marker->accessory.colour);
      // The original passes a third word, 0, which the remove does not take.
      pinataactor::pinataactorAccessoryRemove(picked, marker->accessory.tag);
    }
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    Handled(msg);
    Handled(msg);
    return;
  }
  cursorMarkerCrateDropCarried(marker, picked, 0u);
  cursorMarkerCrateShowTargetInfo(marker, picked);
  Handled(msg);
  Handled(msg);
}

// Action 12: placing, by the marker's mode.
void ExecPlace(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  switch (marker->mode) {
    case kMarkerModePlace:
      ExecPlaceShopItem(marker, msg);
      return;
    case kMarkerModeCarry:
      ExecBuyShopItem(marker, msg);
      return;
    case kMarkerModeAccessory:
      ExecBuyAccessory(marker, msg, picked);
      return;
    case kMarkerModeDeliverCrate:
      cursorMarkerDropDeliveredCrate(marker);
      Handled(msg);
      return;
    case kMarkerModeUnpackCrate:
      ExecPlaceUnpacked(marker, msg, picked);
      return;
    default:
      Handled(msg);
      return;
  }
}

// Action 13: the carried seed planted on the picked spot (asked of the host remotely unless it was bought, whose buyer
// forgets the remembered name); a client asks the host.
void ExecPlantSeed(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (picked == nullptr) {
    return;
  }
  // The original reads the juice of the carried seed without checking the seed.
  avatarInst_s* seed = cursorMarkerGetPickedUp(marker);
  const pinatajuice::pinatajuiceInst_s* juice = Juice(seed);
  const int32_t owner = juice != nullptr ? juice->owner : kNoJuiceOwner;
  const uint32_t remote = owner != kOwnerBought ? 1u : 0u;
  if (juice != nullptr && juice->owner == kOwnerBought) {
    player::playerInst_s* player = SessionPlayer(marker);
    if (player != nullptr) {
      ForgetRememberedName(player);
    }
  }
  if (!IsClient()) {
    avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
    cursorMarkerPlantAvatar(marker, carried, picked, remote);
    Handled(msg);
    return;
  }
  // The original passes a fourth word, 1, which the request does not read.
  cursorMarkerNetSyncSendPlantSeedRequest(marker->cursor, picked, remote);
  Handled(msg);
}

// Action 16: leaving, by the marker's mode: the slot machine closed (place), a bought item taken back (carry), the
// marker recoils when the cursor is not busy (outer, pack crate, store), the tool opened again (head cam, mind meld),
// the accessory given up, or the crate's unpacking cleared (unpack, a client asks the host).
void ExecLeave(cursorMarker_s* marker, obj::objMsg_s* msg) {
  switch (marker->mode) {
    case kMarkerModePlace: {
      if (marker->shopShortcut != 0) {
        entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s* slotMachine = marker->shop;
        app::appScene_s* scene = slotMachine->gardenScene;
        cursorInst_s* user = nullptr;
        if (scene != nullptr) {
          // The original tests the cursor block's address, never null.
          user = util::SceneCursors(scene)->main;
        }
        // The original reads the user's tool without checking the user.
        if (user != nullptr && user->tool != nullptr) {
          cursorToolKill(&user->tool, 0u);
          cursor_meSetCursorMode(user, 0u, 0u);
        }
        entity::scenecontrol::entitySceneControlPinataSlotMachine_meSetMode(slotMachine, kSlotMachineClose);
        marker->shopShortcut = 0;
        garden::gardenShopTransToShop(CursorGarden(marker));
      }
      cursorMarkerRecoil(marker, 1u, 0u);
      Unhandled(msg);
      return;
    }
    case kMarkerModeCarry: {
      avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
      // The original reads the juice without checking the carried avatar.
      const pinatajuice::pinatajuiceInst_s* juice = Juice(carried);
      if (juice == nullptr || juice->owner != kOwnerBought) {
        return;
      }
      cursorMarkerRecoil(marker, 1u, 0u);
      scene::sceneAvatarRemoveInstX(carried);
      Handled(msg);
      return;
    }
    case kMarkerModeOuter:
    case kMarkerModePackCrate:
    case kMarkerModeStore:
      if (cursorInstIsBusy(marker->cursor) == 0) {
        cursorMarkerRecoil(marker, 1u, 0u);
      }
      Handled(msg);
      return;
    case kMarkerModeHeadCam:
    case kMarkerModeMindMeld:
      cursorInstOpenToolEx(marker->cursor, 0u, 1u, 1u, nullptr, 0u);
      Handled(msg);
      return;
    case kMarkerModeAccessory:
      ClearTargetInfo(marker);
      cursorMarkerRecoil(marker, 1u, 0u);
      Unhandled(msg);
      return;
    case kMarkerModeUnpackCrate:
      if (IsClient()) {
        cursorMarkerNetSyncRequestClearUnpacked(marker, marker->cursor->crate);
        return;
      }
      if (marker->accessory.shown != 0) {
        ClearTargetInfo(marker);
      }
      if (cursorInstIsBusy(marker->cursor) != 0) {
        return;
      }
      cursorMarkerRecoil(marker, 1u, 0u);
      marker_util::NotifyUi();
      return;
    default:
      return;
  }
}

// Action 14: feeding, by the message's mode: 0 passes the message to the carried avatar, 1 holds the cursor while the
// pinata eats (the axis kept), 2 lets it go (the juice's axis settled first).
void ExecFeed(cursorMarker_s* marker, obj::objMsg_s* msg) {
  const uint32_t mode = ActionMode(msg);
  if (mode == kFeedPass) {
    avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
    obj::objInstSendMsg(&carried->objectInstance, msg);
    Handled(msg);
    return;
  }
  if (mode == kFeedHold) {
    TakeHold(marker->cursor, &marker->cursor->locks.feed);
    marker->axisKept = 1;
    Handled(msg);
    return;
  }
  if (mode >= kFeedSteps) {
    return;
  }
  // The original reads the juice without checking the carried avatar.
  pinatajuice::pinatajuiceInst_s* juice = Juice(cursorMarkerGetPickedUp(marker));
  if (juice->rotate.flags != 0) {
    juice->rotate.flags = 0;
    juice->rotate.axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
  }
  ReleaseHold(marker->cursor, &marker->cursor->locks.feed);
  marker->axisKept = 0;
  Handled(msg);
}

// Action 129: the crate's last step undone: packing (the host takes the last stored item back when the crate allows
// it, a client asks) or unpacking (the host undoes it, a client asks and puts the carried item back), then the ui told.
void ExecCrateUndo(cursorMarker_s* marker, obj::objMsg_s* msg) {
  avatarInst_s* crate = TokenPickedUp(marker);
  if (crate == nullptr) {
    Handled(msg);
    return;
  }
  const int32_t mode = marker->mode;
  if (mode == kMarkerModePackCrate) {
    if (IsHosting()) {
      if (support::supportPinataMsg_Send_AbilityQuery(crate, kAbilityCrateUndo, 0u, player::playerMainGetHost()) != 0) {
        avatarInst_s* item = entity::entityAvatarPinataCrateStorageRemoveLast(crate);
        cursorMarkerCrateShowTargetInfo(marker, item);
      }
    } else {
      cursorMarkerNetSyncRequestUndoPacking(marker, crate);
      cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
      --marker->shopCount;
    }
  } else if (mode == kMarkerModeUnpackCrate) {
    if (IsHosting()) {
      cursorMarkerCrateUndoUnpack(marker, crate, nullptr);
      cursorMarkerCrateShowTargetInfo(marker, nullptr);
    } else {
      avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
      cursorMarkerNetSyncRequestUndoUnpacking(marker, crate, marker->shopCount, carried);
      cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
      const uint32_t stored = entity::CrateOf(crate)->storage.numOfObj;
      avatarInst_s* item = cursorMarkerGetPickedUp(marker);
      if (item != nullptr) {
        support::supportPinataPickUpPutMeDownBoth(item, 0u);
        if (IsHosting()) {
          entity::entityAvatarPinataCrateStorageUndo(crate, stored - marker->shopCount - 1u);
        } else {
          scene::sceneAvatarRemoveInstX(item);
        }
      }
      --marker->shopCount;
      cursorMarkerCrateShowTargetInfo(marker, nullptr);
    }
  }
  marker_util::NotifyUi();
  Handled(msg);
}

// Action 130: the crate unpacked: in the unpack mode its items go to the garden (a client asks the host to finish); a
// picked crate with a surprise (1 to 3) opens it, any other is unpacked here unless a client of a running session must
// ask the host.
void ExecCrateUnpack(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->mode == kMarkerModeUnpackCrate) {
    if (IsHosting()) {
      cursorMarkerCrateGiveUnpackedItemsToGarden(marker, 0xFFFFFFFFu, 0xFFFFFFFFu);
    } else {
      cursorMarkerNetSyncRequestFinishUnpacking(marker, marker->cursor->crate);
    }
    Handled(msg);
    return;
  }
  if (picked == nullptr) {
    Handled(msg);
    return;
  }
  // The original reads the surprise type without checking that the picked avatar is a crate (the action is a crate's).
  const int32_t surprise = entity::CrateOf(picked)->surprise.surpriseType;
  if (surprise >= kSurpriseFirst && surprise <= kSurpriseLast) {
    if (IsClient()) {
      entity::entityAvatarPinataCrateNetSyncSendUnpack(picked);
    } else {
      entity::_entityAvatarPinataCrateInstSetMode(picked, kCrateModeSurprise);
    }
    Handled(msg);
    return;
  }
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0u);
  const bool askHost = session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
  if (askHost) {
    cursorMarkerNetSyncRequestStartUnpackCrate(marker, picked);
  } else {
    const uint32_t key = static_cast<uint8_t>(marker->cursor->sessionKey);
    if (entity::entityAvatarPinataCrateStorageTryUnpack(picked, marker->tokens[kMarkerTokenFirst], 1u, nullptr, key) != 0) {
      _cursorMarkerSelectTarget(marker);
    }
  }
  cursorMarkerCrateShowTargetInfo(marker, picked);
  Handled(msg);
}

// Action 9: the targeted avatar marked up for sale: the host moves it to the head of the excluded list, syncs the
// marker's target and takes it out of the scene graph; a client asks the host.
void ExecMarkUpForSale(cursorMarker_s* marker, obj::objMsg_s* msg) {
  if (IsClient()) {
    cursorInst_s* cursor = marker->cursor;
    support::supportPinataShopNetSyncRequestMarkupForSale(cursor, cursor->target->info.avatar);
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    Handled(msg);
    return;
  }
  cursorTarget_s* targets = marker->cursor->target;
  avatarInst_s* avatar = targets->info.avatar;
  if (avatar == nullptr) {
    Handled(msg);
    return;
  }
  cursorTargetHandleSystemAvatarRemove(targets, avatar);
  // The original also passes the list's insert two zero floats and a word it does not read.
  cursorTargetListAddAvatarToHead(targets->excluded, avatar, targets->cursor);
  cursorMarkerSyncTarget(marker, avatar);
  if (avatar->deleteListNode.prevPtr != nullptr) {
    Handled(msg);
    return;
  }
  scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
  scene::meRemoveInst(avatar);
  Handled(msg);
}

// Action 104: the shop's last item undone (mode 0) or all of them (mode 1), then the ui and the shop's display box.
void ExecShopUndo(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  const uint32_t mode = ActionMode(msg);
  if (mode == kUndoLast) {
    cursorMarkerShopUndoSingle(marker);
  } else if (mode == kUndoAll) {
    cursorMarkerShopUndoAll(marker, picked);
  }
  marker_util::NotifyUi();
  // The original calls the box without checking it.
  auto* box = reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get());
  if (box != nullptr) {
    ui::ShopDisplayBox__ShowItemInfo(box);
  }
  Handled(msg);
}

// Action 80 at the slot machine (select accessory animal mode): the picked avatar dressed on it (mode 25, or 24
// without one), the cursor's tool killed, the marker recoils and the shop shown again.
void ExecSlotMachine(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->mode != kMarkerModeSelectAccessoryAnimal) {
    Handled(msg);
    return;
  }
  entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s* slotMachine = marker->shop;
  slotMachine->dressed = picked;
  entity::scenecontrol::entitySceneControlPinataSlotMachine_meSetMode(slotMachine, picked != nullptr ? kSlotMachinePicked : kSlotMachineNone);
  cursorInst_s* cursor = marker->cursor;
  if (cursor->tool != nullptr) {
    cursorToolKill(&cursor->tool, 1u);
    cursor_meSetCursorMode(cursor, 0u, 0u);
  }
  cursorMarkerRecoil(marker, 1u, 0u);
  garden::gardenShopTransToShop(CursorGarden(marker));
  Handled(msg);
}

// Action 26: the border of the picked home shown when its home type has one (below 2); decoys show nothing.
void ExecShowHouseBorder(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (picked == nullptr || support::supportPinataObjIsDecoy(picked) != 0) {
    return;
  }
  if (static_cast<int32_t>(picked->_pinata.tagClass) == kKindHome) {
    if (stats::statsAvatarHomeGetType(OwnStats(picked)) < 2) {
      ui::uiGameShowHouseBorder(picked, 1, marker->cursor);
    }
  }
  Handled(msg);
}

// Action 175: the carried bait placed in the picked trap: a client in the active scene asks the host; anything else
// places it where it was carried, baits the trap, ends the placement, and a client tells the host the bait is gone.
void ExecPlaceBait(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* trap) {
  if (IsClient() && marker->cursor->base.scene == app::appSceneGetActiveScene()) {
    // The original passes a word, 0, which the request does not read.
    support::supportPinataShopNetSyncSendPlaceCarriedItemRequest();
    Handled(msg);
    return;
  }
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatarInst_s* placed = PlaceCarried(carried, &pos, &rot);
  if (placed == nullptr) {
    Handled(msg);
    return;
  }
  SettlePlaced(placed, carried, &pos, &rot);
  traps::trapsManagerBaitTrap(trap, placed);
  cursorMarkerShopDebugOrHunterPlacementComplete(marker);
  if (IsClient()) {
    traps::trapsManagerNetSendBaitRemoved(trap, placed);
  }
  Handled(msg);
}

// Actions 190 and 191: the targeted pinata's accessory change finished: it reacts (190) or is told (message 598, then
// the accessory callout, 191); a client sends it to the host instead. The tool is closed and the linked tag actions
// updated.
void ExecAccessoryDone(cursorMarker_s* marker, obj::objMsg_s* msg, uint32_t action) {
  avatarInst_s* targeted = marker->cursor->target->info.avatar;
  if (targeted == nullptr) {
    Handled(msg);
    return;
  }
  if (action == 190) {
    if (IsClient()) {
      support::meSendAvatarToHost(targeted);
    } else {
      cursorMarker_meReactToAccessory(targeted);
    }
  } else if (IsClient()) {
    pinataactor::pinataactorNetSyncSendToHost(targeted);
  } else {
    support::supportPinataMsgEmpty_s changed;
    obj::objMsgInit(&changed.head, kMsgAccessoryChanged);
    obj::objInstSendMsg(&targeted->objectInstance, &changed.head);
    cursorInstRunCallout(marker->cursor, targeted, kCalloutAccessory, nullptr);
  }
  cursorInstCloseTool(marker->cursor);
  support::supportPinataTag_meModifyLinkedTagActions(targeted, marker->cursor, 0u);
  Handled(msg);
}

// Actions 207 to 211: the cursor's tool hot swapped when the player may act.
void ExecHotSwap(cursorMarker_s* marker, obj::objMsg_s* msg, uint32_t tool) {
  if (ui::uiGameCanDoCursorAction(1u) != 0) {
    support::supportPinataMsg_Send_CursorHotSwapTool(marker->cursor->base.scene, tool, 1u);
  }
  Handled(msg);
}

// Action 187: the store takes back everything on sale (mode 1) or the last one (mode 0); a client also asks the host
// and waits. The target info and the ui follow.
void ExecStoreTakeBack(cursorMarker_s* marker, obj::objMsg_s* msg) {
  const uint32_t mode = ActionMode(msg);
  if (mode == kUndoAll) {
    if (!IsClient()) {
      entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
    } else {
      entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
      // The original passes a second word, 1, which the request does not take.
      entity::scenecontrol::meSendTakeBackAll(marker->cursor);
      cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    }
  } else if (mode == kUndoLast) {
    if (!IsClient()) {
      entity::scenecontrol::entitySceneControlPinataStoreTakeBackLastOnSale();
    } else {
      avatarInst_s* last = entity::scenecontrol::entitySceneControlPinataStoreTakeBackLastOnSale();
      if (last != nullptr) {
        entity::scenecontrol::meSendSellRequest(marker->cursor, last, 0u);
        cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
      }
    }
  }
  RefreshTarget(marker);
  Handled(msg);
}

}  // namespace

// cursorMarker_meHandleActionExecuteMessage(marker, msg, picked): what the marker does to execute an action (message
// 295), unless it is placing, its scene is not the drawn one or it waits on a select; picked (the picked up avatar when
// none is given) must allow the action. Most actions mark the message handled; talking answers what the talk message
// does.
void cursorMarker_meHandleActionExecuteMessage(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->placing != 0) {
    return;
  }
  if (app::appSceneGetIsTheDrawnScene(marker->cursor->base.scene) == 0) {
    return;
  }
  if (marker->busy != 0) {
    return;
  }
  const support::supportPinataActionExec_s* data = ActionData(msg);
  if (picked == nullptr) {
    picked = cursorMarkerGetPickedUp(marker);
  }
  if (picked != nullptr) {
    cursorInst_s* cursor = marker->cursor;
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    const uint32_t queried = data != nullptr ? data->action : kNoAction;
    if (support::supportPinataMsg_Send_AbilityQuery(picked, queried, static_cast<uint32_t>(cursor->couch), player) == 0) {
      return;
    }
  }
  const uint32_t action = data != nullptr ? data->action : kNoAction;
  cursorInst_s* cursor = marker->cursor;
  switch (action) {
    case 7:
      cursorMarkerShopBuyFertiliser(marker);
      Handled(msg);
      return;
    case 9:
      ExecMarkUpForSale(marker, msg);
      return;
    case 12:
      ExecPlace(marker, msg, picked);
      return;
    case 13:
      ExecPlantSeed(marker, msg, picked);
      return;
    case 14:
      ExecFeed(marker, msg);
      return;
    case 16:
      ExecLeave(marker, msg);
      return;
    case 19:
      ActionMsg(msg)->answer = support::supportPinataMsg_Send_TalkToPlayerStart(picked, nullptr, 1u, kTalkPhrase, 0u, cursor);
      return;
    case 20:
      ActionMsg(msg)->answer = support::supportPinataMsg_Send_TalkToPlayerStop(cursor->target->info.avatar, &cursor->base.objInstance);
      return;
    case 26:
      ExecShowHouseBorder(marker, msg, picked);
      return;
    case 80:
      ExecSlotMachine(marker, msg, picked);
      return;
    case 82:
      if (marker->mode != kMarkerModeTutorial) {
        return;
      }
      entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(marker->frontend, kFrontendBack);
      Handled(msg);
      return;
    case 100:
    case 101:
    case 102:
      Handled(msg);
      return;
    case 104:
      ExecShopUndo(marker, msg, picked);
      return;
    case 129:
      ExecCrateUndo(marker, msg);
      return;
    case 130:
      ExecCrateUnpack(marker, msg, picked);
      return;
    case 175:
      ExecPlaceBait(marker, msg, picked);
      return;
    case 187:
      ExecStoreTakeBack(marker, msg);
      return;
    case 190:
    case 191:
      ExecAccessoryDone(marker, msg, action);
      return;
    case 207:
      ExecHotSwap(marker, msg, 1u);
      return;
    case 208:
      ExecHotSwap(marker, msg, 3u);
      return;
    case 209:
      ExecHotSwap(marker, msg, 2u);
      return;
    case 211:
      ExecHotSwap(marker, msg, 5u);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822CF9D8, cursorMarker_meHandleActionExecuteMessage);

}  // namespace detip::native::cursor
