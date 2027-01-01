// cursor_marker_message_pre, native: what the marker does for an action before it executes (stage 1 game/cursor/
// cursor_marker/cursor_marker_message.cpp, cursorMarker_meHandleActionPreExecuteMessage and its cases): the star menu,
// an avatar's information, selecting, picking up and dropping, planting a seed, the frontend's signposts, the shops'
// checkouts, shortcuts, undo and unmarking, crates sent, packed and opened, fertiliser piles, traps baited, turning on
// and off, the store's purchases and sales, and the co-op hud.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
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
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/garden/garden.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/tags.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using namespace message_util;

// The kinds (tag classes) the actions read: a pinata, a hired helper, a crate, a fertiliser pile; and the kinds whose
// information is their journal entry.
constexpr int32_t kKindPinata = 0;
constexpr uint32_t kKindHelper = 2;
constexpr int32_t kKindCrate = 10;
constexpr int32_t kKindFertiliserPile = 15;

// The garden region a star menu may open in, the crate's surprise types that open on the star menu or the unpack (1 to
// 3) and the mode they open with.
constexpr int32_t kRegionGarden = 3;
constexpr int32_t kSurpriseFirst = 1;
constexpr int32_t kSurpriseLast = 3;
constexpr int32_t kCrateModeSurprise = entity::kCrateModeSurprise;

// The pinata body's flag byte that lets it react (+1120 of the body).
constexpr uint32_t kBodyFlagMayReact = pinataactor::kFlagWantResident;

// The journal page an avatar's entry opens on, and the journal's no source.
constexpr uint32_t kJournalPage = 22;
constexpr uint32_t kJournalFromNone = 0xFFFFFFFFu;

// A juice's property that keeps it from being picked up, and the pick up ability.
constexpr uint32_t kJuicePropNoPickUp = 0x200000;
constexpr uint32_t kAbilityPickUp = 10;

// The houses the frontend's signposts show: the first (tag 2176, interior 3) and the second (2173 and 2174, interior
// 4); the slot machine's house (2242, interior 5).
constexpr int32_t kTagHouseA = 2176;
constexpr int32_t kTagHouseB = 2173;
constexpr int32_t kTagHouseC = 2174;
constexpr uint32_t kInteriorHouseA = 3;
constexpr uint32_t kInteriorHouseB = 4;
constexpr int32_t kTagSlotMachineHouse = 2242;
constexpr uint32_t kInteriorSlotMachine = 5;

// The flags a crate is sent with, and the fertiliser pile's use mode.
constexpr uint32_t kCrateSendFlags = 167;
constexpr int32_t kFertiliserPileUse = 5;

// The store's interaction state when nobody uses it, and the message that opens it.
constexpr int32_t kStoreFree = -2;
constexpr uint32_t kMsgStoreOpen = 370;

// A shop service slot no session holds, the services the doctor's and the tinker's unmark actions name, and the slot
// of the shortcut shop.
constexpr uint8_t kKeyFree = 254;
constexpr uint32_t kServiceDoctor = 2;
constexpr uint32_t kServiceTinker = 6;
constexpr int32_t kSlotShortcutShop = 4;

// The callouts the shop's callout mode retargets with (tags 1832 and 1837, else none).
constexpr int32_t kTagCalloutA = 1832;
constexpr int32_t kTagCalloutB = 1837;
constexpr uint32_t kCalloutA = 14;
constexpr uint32_t kCalloutB = 15;
constexpr uint32_t kCalloutNone = 23;
constexpr uint32_t kCalloutCarried = 10;

// The crate's abilities the pack asks for (a target it may take).
constexpr uint32_t kAbilityCrateTarget = 122;
constexpr uint32_t kCrateRemoveTaken = 2;

// How far a carried bait may be from a trap in x and in z (0x82BF7BFC and 0x8210A9F4).
constexpr float kBaitReachMin = -10.0f;
constexpr float kBaitReachMax = 10.0f;

// The word at the avatar's +0x974, the tag the store reads: a pinata avatar's own juice's tag; for an actor (a pinata)
// the actor's unnamed word there.
int32_t StoreTag(avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kKindPinata) {
    int32_t word;
    std::memcpy(&word, actor::ActorOf(avatar)->unknown_974, sizeof(word));
    return word;
  }
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.tag;
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopMostGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? SceneGarden(scene) : nullptr;
}

// The star menu opened by the marker's cursor on the target; the scene's handle, which the marker keeps.
int32_t StarMenuOpen(cursorMarker_s* marker, avatarInst_s* target) {
  return static_cast<int32_t>(ui::_uiXuiIngameStarMenuOpen(&marker->cursor->base.objInstance, target));
}

// The target info of the cursor's targeted avatar rebuilt, then the ui told.
void RefreshTarget(cursorMarker_s* marker) {
  cursorTarget_s* targets = marker->cursor->target;
  meFillTargetInfoStructureEx(targets, targets->info.avatar, &targets->info.pos, 1u, 1u);
  marker_util::NotifyUi();
}

// Action 1: the star menu opened on the picked avatar (dropped when it is outside the garden region, or a pinata whose
// body may not react), the cursor attached to it; a crate with a surprise (1 to 3) opens it instead (asked of the host
// by a client).
void PreStarMenu(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->attached != 0) {
    Handled(msg);
    return;
  }
  if (picked != nullptr) {
    app::appScene_s* scene = picked->scene;
    if (scene != nullptr) {
      if (garden::gardenRegionGetRegionIdFromPosition(SceneGarden(scene), &picked->position) != kRegionGarden) {
        picked = nullptr;
      } else if (static_cast<int32_t>(picked->_pinata.tagClass) == kKindPinata) {
        actor::actorBodyInst_s* body = actor::ActorOf(picked)->body;
        if (body != nullptr && pinataactor::PinataBodyOf(body)->flags[kBodyFlagMayReact] == 0) {
          picked = nullptr;
        }
      }
    }
  }
  cursorInstAttachToAvatar(marker->cursor, picked);
  if (picked != nullptr && static_cast<int32_t>(picked->_pinata.tagClass) == kKindCrate) {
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
  }
  marker->starMenuScene = StarMenuOpen(marker, picked);
  Handled(msg);
}

// Action 2: the picked avatar's information: a helper that is not hired help and the kinds with a journal entry show
// the entry for its tag, anything else its info panel.
void PreShowInfo(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->attached != 0 || picked == nullptr) {
    Handled(msg);
    return;
  }
  const uint32_t kind = picked->_pinata.tagClass;
  bool journal = false;
  if (kind == kKindHelper) {
    journal = support::supportPinataTagIsHiredHelp(picked->_pinata.tag) == 0;
  } else {
    switch (kind) {
      case 9: case 12: case 16: case 17: case 18: case 21: case 25: case 27:
      case 28: case 35: case 36: case 39: case 40: case 41: case 42: case 43:
        journal = true;
        break;
      default:
        break;
    }
  }
  if (!journal) {
    ui::uiGameAvatarShowInfo(marker->cursor, picked);
    Handled(msg);
    return;
  }
  const int32_t tag = picked->_pinata.tag;
  ui::uiSystemPinataShowJournalEntryForTag(marker->cursor->base.scene, kJournalFromNone, tag, kJournalPage);
  Handled(msg);
}

// Action 10: the targeted avatar picked up, when it has a juice with no owner and no property against it and says it
// can be (asked of the host by a client in the active scene).
void PrePickUp(cursorMarker_s* marker, obj::objMsg_s* msg) {
  cursorInst_s* cursor = marker->cursor;
  avatarInst_s* avatar = cursor->target->info.avatar;
  if (avatar == nullptr) {
    Handled(msg);
    return;
  }
  const pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
  if (juice == nullptr || juice->owner != 0 || (juice->props & kJuicePropNoPickUp) != 0) {
    Handled(msg);
    return;
  }
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityPickUp, static_cast<uint32_t>(cursor->couch), player) == 0) {
    Handled(msg);
    return;
  }
  if (IsClient() && marker->cursor->base.scene == app::appSceneGetActiveScene()) {
    cursorMarkerNetSyncRequestPickUp(marker, avatar, 0u);
    Handled(msg);
    return;
  }
  cursorMarkerCarry(marker, avatar, 0u, 0u, 0u);
  Handled(msg);
}

// Action 15: what the marker carries dropped, and for this box's cursor in the active scene the drop sent (a lamp
// carrying avatar sends itself, anything else none).
void PreDrop(cursorMarker_s* marker, obj::objMsg_s* msg) {
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  cursorMarkerDrop(marker, 1u);
  cursorInst_s* cursor = marker->cursor;
  if (!util::IsLocal(cursor) || cursor->base.scene != app::appSceneGetActiveScene()) {
    Handled(msg);
    return;
  }
  avatarInst_s* sent = nullptr;
  if (carried != nullptr && support::supportPinataTagGetNumberOfLamps(carried->_pinata.tag) != 0) {
    sent = carried;
  }
  cursorMarkerNetSyncSendDrop(cursor, sent, 0u);
  Handled(msg);
}

// Action 22: the carried seed planted at the picked spot (a client asks the host).
void PrePlantSeed(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (IsClient()) {
    // The original passes a fourth word, 0, which the request does not read.
    cursorMarkerNetSyncSendPlantSeedRequest(marker->cursor, picked, 0u);
    Handled(msg);
    return;
  }
  avatarInst_s* seed = cursorMarkerGetPickedUp(marker);
  cursorMarkerNetSyncSendPlantSeed(marker->cursor, seed, picked);
  cursorMarkerPlantAvatar(marker, seed, picked, 0u);
  cursorMarkerRecoil(marker, 0u, 0u);
  Handled(msg);
}

// Action 80 (in the frontend only): a house signpost views its interior (tag 2176 the first house, 2173 and 2174 the
// second); anything else, or a house that cannot be viewed, is a signpost selected on the frontend.
void PreFrontendSignpost(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->mode != kMarkerModeTutorial) {
    return;
  }
  // The original reads the tag without checking the picked avatar; natively a missing one is no house.
  const int32_t tag = picked != nullptr ? picked->_pinata.tag : 0;
  uint32_t house = 0;
  if (tag == kTagHouseA) {
    house = kInteriorHouseA;
  } else if (tag == kTagHouseB || tag == kTagHouseC) {
    house = kInteriorHouseB;
  }
  if (house != 0 && ui::uiGameViewHouseInterior(house, ui::uiSystemInstGetUserIndex()) != 0) {
    Handled(msg);
    return;
  }
  entity::scenecontrol::entitySceneControlPinataFrontendSignpostSelected(marker->frontend, picked);
  Handled(msg);
}

// Actions 82 and 106: the shop checked out from a shop service slot (82 outside the frontend): a client whose checkout
// needs the host waits on its reply, else the shop is left (82) or goes back to its items (106).
void PreShopCheckout(cursorMarker_s* marker, obj::objMsg_s* msg, uint32_t action) {
  if (action == 82) {
    if (marker->mode == kMarkerModeTutorial || GiftSlot(marker->cursor) == kNoSlot) {
      return;
    }
  }
  Handled(msg);
  if (marker->placing != 0) {
    return;
  }
  const uint32_t waits = cursorMarkerShopCheckout(marker);
  if (IsClient() && waits != 0) {
    marker->replyAction = static_cast<int32_t>(action);
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    return;
  }
  if (action == 82) {
    cursorMarkerShopExit(marker, 0u);
    return;
  }
  cursorMarkerShopReturnToItems(marker);
  garden::gardenShopTransToShop(CursorGarden(marker));
}

// Action 83: the targeted crate sent to the signed in user (or to nobody, an empty name and xuid, when not signed in),
// or a fertiliser pile (targeted, else carried) used (asked of the host by a client).
void PreCrateOrPile(cursorMarker_s* marker) {
  avatarInst_s* targeted = marker->cursor->target->info.avatar;
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  if (targeted != nullptr) {
    const int32_t kind = static_cast<int32_t>(targeted->_pinata.tagClass);
    if (kind == kKindCrate) {
      const uint32_t user = ui::uiSystemInstGetUserIndex();
      if (live::liveUserGroupIsSignedIn(user) != 0) {
        entity::entityAvatarPinataCrateInstSend(targeted, live::liveUserGroupGetUserXuid(user), live::liveUserGroupGetUserName(user), kCrateSendFlags);
        return;
      }
      const char16_t gamertag[1] = {0};
      entity::entityAvatarPinataCrateInstSend(targeted, 0u, gamertag, kCrateSendFlags);
      return;
    }
    if (kind != kKindFertiliserPile) {
      return;
    }
  } else if (carried == nullptr || static_cast<int32_t>(carried->_pinata.tagClass) != kKindFertiliserPile) {
    return;
  }
  avatarInst_s* pile = targeted != nullptr ? targeted : carried;
  if (IsClient()) {
    cursorMarkerNetSyncRequestFertiliserPileUse(marker->cursor, pile);
    return;
  }
  entity::entityAvatarPinataFertiliserPileSetMode(pile, kFertiliserPileUse, marker->cursor);
}

// Action 84 (in the store): everything on sale taken back (asked of the host by a client) and the marker recoils.
void PreStoreTakeBackAll(cursorMarker_s* marker) {
  if (marker->mode != kMarkerModeStore) {
    return;
  }
  if (!IsClient()) {
    entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
    entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(kStoreFree);
  } else {
    entity::scenecontrol::meSendTakeBack(marker->cursor, 0u);
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  }
  cursorMarkerRecoil(marker, 1u, 0u);
}

// Actions 94 and 152: a shop service shortcut opened on the picked avatar: a client asks the host and keeps the
// avatar's game id and the request's kind, the host opens the top garden's shop when the service's slot is free.
void PreShopShortcut(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked, uint32_t service, uint32_t kind, int32_t shop, int32_t withTool) {
  if (IsClient()) {
    support::supportPinataServiceNetSyncSendShortcutRequest(marker->cursor, service);
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
    marker->request.kind = kind;
    std::memcpy(&marker->request.gameId, &picked->objectInstance._id.complete, sizeof(marker->request.gameId));
    Handled(msg);
    return;
  }
  if (static_cast<uint8_t>(player::playerMainGetKeys()[service]) != kKeyFree) {
    Handled(msg);
    return;
  }
  garden::gardenShopOpenShop(TopMostGarden(), marker->cursor, shop, withTool, 0xFFFFFFFFu, picked);
  Handled(msg);
}

// Actions 103, 105 and 112: the shop checked out, selling in the sell mode, else buying, and the shortcut shop's slot
// (4) leaves the shop afterwards.
void PreShopCheckoutTrade(cursorMarker_s* marker, obj::objMsg_s* msg) {
  if (marker->mode == kMarkerModeSellToShop) {
    cursorMarkerShopCheckoutSell(marker);
    Handled(msg);
    return;
  }
  cursorMarkerShopCheckoutBuy(marker);
  if (GiftSlot(marker->cursor) == kSlotShortcutShop) {
    cursorMarkerShopExit(marker, 0u);
  }
  Handled(msg);
}

// Action 107: the cursor's target sent again in the shop's modes (the carried item with callout 10 when buying; when
// calling out the targeted avatar, else the active token, with the gift's callout: 14 for tag 1832, 15 for 1837, else
// 23), then the shop's display box shows its item.
void PreShopRetarget(cursorMarker_s* marker, obj::objMsg_s* msg) {
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeBuyFromShop) {
    avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
    // The original passes a sixth word, 0, which the message does not take.
    support::supportPinataMsg_Send_CursorHasNewTargetEx(marker->cursor, carried, nullptr, kCalloutCarried, kSceneTypeNone);
  } else if (mode == kMarkerModeCallOut) {
    const int32_t tag = marker->gift.tag;
    const uint32_t callout = tag == kTagCalloutA ? kCalloutA : tag == kTagCalloutB ? kCalloutB : kCalloutNone;
    cursorInst_s* cursor = marker->cursor;
    avatarInst_s* target = cursor->target->info.avatar;
    if (target == nullptr) {
      target = cursorMarkerGetActiveToken(marker);
    }
    support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, target, nullptr, callout, kSceneTypeNone);
  }
  auto* box = reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get());
  if (box != nullptr) {
    ui::ShopDisplayBox__ShowItemInfo(box);
  }
  Handled(msg);
}

// Actions 154 and 156: the picked avatar unmarked for the doctor (2, action 154) or the tinker (6): inside that
// service's shop it is unmarked, the ui updated and the player paid back; outside it, when the service's slot is not
// held by a session (a key below -1 or from 4), it is unmarked from outside the shop.
void PreShopUnmarkService(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  const support::supportPinataActionExec_s* data = ActionData(msg);
  const uint32_t service = data != nullptr && data->action == 154 ? kServiceDoctor : kServiceTinker;
  const int32_t slot = GiftSlot(marker->cursor);
  if (slot == static_cast<int32_t>(service)) {
    const int32_t cost = cursorMarkerShopUnMarkItemForDoctorOrTinker(marker, picked, 0u);
    cursorMarkerShopUpdateUIAfterUnmarkingItem(marker, static_cast<uint32_t>(slot), picked);
    cursorMarkerShopUnBillPlayerForItem(marker, picked, service, &cost);
    Handled(msg);
    return;
  }
  const int32_t key = player::playerMainGetKeys()[service];
  if (key < -1 || key >= 4) {
    support::supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop(marker, picked, service);
  }
  Handled(msg);
}

// Action 171: the picked avatar turned on (the slot machine house's interior viewed first, for the message's user).
void PreTurnOn(obj::objMsg_s* msg, avatarInst_s* picked) {
  if (picked == nullptr) {
    Handled(msg);
    return;
  }
  if (tags::BehaviourTag(picked->_pinata.tag) == kTagSlotMachineHouse) {
    ui::uiGameViewHouseInterior(kInteriorSlotMachine, ActionUser(msg));
  }
  support::supportPinataMsg_Send_TurnOn(picked);
  Handled(msg);
}

// Action 174: the carried bait put in the picked trap when it is within 10 of it along x and z: moved onto the trap's
// x and z, put down on it, synced and baited, the marker recoils, and a client tells the host the bait is gone.
void PreBaitTrap(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* trap) {
  avatarInst_s* bait = cursorMarkerGetPickedUp(marker);
  ml::mlVec baitPos;
  ml::mlVec trapPos;
  avatar::avatarPosGet(bait, &baitPos);
  avatar::avatarPosGet(trap, &trapPos);
  const float trapX = trapPos.x;
  const float dx = baitPos.x - trapX;
  if (dx < kBaitReachMin || dx > kBaitReachMax) {
    Handled(msg);
    return;
  }
  const float trapZ = trapPos.z;
  const float dz = baitPos.z - trapZ;
  if (dz < kBaitReachMin || dz > kBaitReachMax) {
    Handled(msg);
    return;
  }
  baitPos.x = trapX;
  baitPos.z = trapZ;
  avatar::avatarPosSet(bait, &baitPos);
  avatar::avatarMtxBuild(bait);
  // The put down's value is the trap (the original passes it in r4); the support module keeps it as a word.
  support::supportPinataPickUpPutMeDownBoth(bait, trap);
  cursorMarkerSyncTarget(marker, bait);
  traps::trapsManagerBaitTrap(trap, bait);
  cursorMarkerRecoil(marker, 0u, 0u);
  if (IsClient()) {
    traps::trapsManagerNetSendBaitRemoved(trap, bait);
  }
  Handled(msg);
}

// Action 183: a store purchase: the carried avatar packed (a client asks the host), or outside the store the picked
// avatar bought through the marker; on a free store the host opens it (message 370 to the avatar, the marker in the
// store mode, the store held by the cursor's session key). The ui and the target info follow.
void PreStorePurchase(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  if (carried != nullptr) {
    if (IsClient()) {
      entity::scenecontrol::entitySceneControlPinataStore_meSendCursorPurchase(marker->cursor, carried);
    } else {
      cursorMarkerDrop(marker, 1u);
      entity::scenecontrol::entitySceneControlPinataStorePackAvatar(carried, 1u);
    }
  } else if (marker->mode != kMarkerModeStore) {
    if (IsClient()) {
      entity::scenecontrol::entitySceneControlPinataStore_meSendMarkerPurchase(marker, picked);
    } else if (static_cast<int8_t>(entity::scenecontrol::entitySceneControlPinataStoreGetInteractionState()) == kStoreFree) {
      support::supportPinataMsgEmpty_s open;
      obj::objMsgInit(&open.head, kMsgStoreOpen);
      obj::objInstSendMsg(&picked->objectInstance, &open.head);
      cursorMarkerSetMarkerMode(marker, kMarkerModeStore, kMarkerModeStore);
      entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(static_cast<uint8_t>(marker->cursor->sessionKey));
      meFillTargetInfoStructureEx(marker->cursor->target, nullptr, nullptr, 1u, 1u);
    }
  }
  marker_util::NotifyUi();
  RefreshTarget(marker);
  Handled(msg);
}

// Action 185: the targeted avatar sold when the store can pack its tag (a client asks the host).
void PreStoreSell(cursorMarker_s* marker, obj::objMsg_s* msg) {
  avatarInst_s* targeted = marker->cursor->target->info.avatar;
  if (targeted != nullptr && entity::scenecontrol::entitySceneControlPinataStoreCanPackTag(StoreTag(targeted), 1u) != 0) {
    if (!IsClient()) {
      entity::scenecontrol::entitySceneControlPinataStoreTryToSellAvatar(targeted);
    } else {
      entity::scenecontrol::meSendSellRequest(marker->cursor, targeted, 1u);
    }
  }
  RefreshTarget(marker);
  Handled(msg);
}

// Action 186: everything on sale packed (a client asks the host to take it all back) and the marker recoils.
void PreStorePackAll(cursorMarker_s* marker, obj::objMsg_s* msg) {
  if (!IsClient()) {
    entity::scenecontrol::entitySceneControlPinataStorePackAvatarsOnSale();
    entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(kStoreFree);
  } else {
    entity::scenecontrol::meSendTakeBack(marker->cursor, 1u);
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  }
  cursorMarkerRecoil(marker, 1u, 0u);
  RefreshTarget(marker);
  Handled(msg);
}

// Action 145: the pad hud chosen by the huds' count (the last one, the first for none) activated for the marker.
void PreCoOpHud(cursorMarker_s* marker) {
  int32_t index = static_cast<int32_t>(ui::uiGamePadHudGetCount()) - 1;
  index = std::max(index, 0);
  ui::uiXuiScene_s* hud = ui::uiGamePadHudGet(static_cast<uint32_t>(index));
  if (hud != nullptr) {
    ui::CoOpHud__Activate(reinterpret_cast<ui::uiCoOpHud_s*>(hud), marker);
  }
}

// The marker's two display boxes closed.
void CloseDisplayBoxes(cursorMarker_s* marker) {
  for (Ptr<ui::uiXuiScene_s>* box : {&marker->shopBox, &marker->crateBox}) {
    if (*box != nullptr) {
      ui::XuiClass_Scene__Close(*box);
      *box = nullptr;
    }
  }
}

}  // namespace

// cursorMarker_meHandleActionPreExecuteMessage(marker, msg, picked): what the marker does for an action before it
// executes (message 294), unless it is placing, its scene is not the drawn one or it waits on a select: picked is the
// avatar it acts on (the picked up one when none is given). Most actions mark the message handled.
void cursorMarker_meHandleActionPreExecuteMessage(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* picked) {
  if (marker->placing != 0) {
    return;
  }
  if (app::appSceneGetIsTheDrawnScene(marker->cursor->base.scene) == 0) {
    return;
  }
  if (marker->busy != 0) {
    return;
  }
  if (picked == nullptr) {
    picked = cursorMarkerGetPickedUp(marker);
  }
  const support::supportPinataActionExec_s* data = ActionData(msg);
  const uint32_t action = data != nullptr ? data->action : kNoAction;
  if (action - 1u >= kPreActionCount) {
    return;
  }
  cursorInst_s* cursor = marker->cursor;
  switch (action) {
    case 1:
      PreStarMenu(marker, msg, picked);
      return;
    case 2:
      PreShowInfo(marker, msg, picked);
      return;
    case 3:
    case 4:
      _cursorMarkerSelectTarget(marker);
      Handled(msg);
      return;
    case 10:
      PrePickUp(marker, msg);
      return;
    case 15:
      PreDrop(marker, msg);
      return;
    case 16:
      CloseDisplayBoxes(marker);
      return;
    case 17:
      _cursorMarkerDirectTowardsTarget(marker);
      Handled(msg);
      return;
    case 22:
      PrePlantSeed(marker, msg, picked);
      return;
    case 80:
      PreFrontendSignpost(marker, msg, picked);
      return;
    case 82:
    case 106:
      PreShopCheckout(marker, msg, action);
      return;
    case 83:
      PreCrateOrPile(marker);
      return;
    case 84:
      PreStoreTakeBackAll(marker);
      return;
    case 94:
      PreShopShortcut(marker, msg, picked, 0u, 2u, 0, 2);
      return;
    case 100:
      cursorMarkerShopPlaceItem(marker, data, 0u, 0u);
      Handled(msg);
      return;
    case 101:
      cursorMarkerShopPlaceItem(marker, data, 1u, 0u);
      Handled(msg);
      return;
    case 102:
      cursorMarkerShopPlaceItem(marker, data, 0u, 1u);
      Handled(msg);
      return;
    case 103:
    case 105:
    case 112:
      PreShopCheckoutTrade(marker, msg);
      return;
    case 107:
      PreShopRetarget(marker, msg);
      return;
    case 108:
      cursorMarkerShopReturnToSelling(marker, picked);
      Handled(msg);
      return;
    case 109:
      cursorMarkerShopExit(marker, 0u);
      Handled(msg);
      return;
    case 110:
      cursorMarkerShopMarkItemForSale(marker, picked);
      Handled(msg);
      return;
    case 111:
      cursorMarkerShopUnMarkItem(marker, picked);
      Handled(msg);
      return;
    case 117:
      if (picked != nullptr) {
        ui::uiSystemPinataShowJournalEntryForTag(cursor->base.scene, kJournalFromNone, picked->_pinata.tag, kJournalPage);
      }
      Handled(msg);
      return;
    case 128:
      if (picked != nullptr) {
        _cursorMarkerSelectTarget(marker);
      }
      Handled(msg);
      return;
    case 131:
      support::supportPinataCrateBeginSend(TokenPickedUp(marker), nullptr, marker->cursor);
      Handled(msg);
      return;
    case 132:
    case 133:
    case 134: {
      avatarInst_s* item = TokenPickedUp(marker);
      marker->starMenuScene = StarMenuOpen(marker, item);
      Handled(msg);
      return;
    }
    case 135:
      if (marker->mode == kMarkerModeDeliverCrate) {
        cursorInstOpenToolEx(marker->cursor, 0u, 1u, 1u, nullptr, 0u);
      } else {
        cursorMarkerRecoil(marker, 1u, 0u);
      }
      Handled(msg);
      return;
    case 136: {
      if (picked == nullptr) {
        Handled(msg);
        return;
      }
      avatarInst_s* crate = TokenPickedUp(marker);
      if (crate != nullptr && support::supportPinataMsg_Send_AbilityQuery(crate, kAbilityCrateTarget, 0u, player::playerMainGetHost()) != 0) {
        cursorMarkerCrateSendTargetToCrate(marker, crate, picked);
      }
      cursorMarkerCrateShowTargetInfo(marker, picked);
      Handled(msg);
      return;
    }
    case 137: {
      avatarInst_s* crate = TokenPickedUp(marker);
      if (IsHosting()) {
        entity::entityAvatarPinataCrateStorageRemove(crate, picked, kCrateRemoveTaken);
      }
      cursorMarkerCrateShowTargetInfo(marker, picked);
      Handled(msg);
      return;
    }
    case 145:
      PreCoOpHud(marker);
      return;
    case 152:
      PreShopShortcut(marker, msg, picked, 2u, 3u, 2, 1);
      return;
    case 153:
    case 155:
      cursorMarkerShopMarkItemForDoctorOrTinker(marker, picked);
      Handled(msg);
      return;
    case 154:
    case 156:
      PreShopUnmarkService(marker, msg, picked);
      return;
    case 157:
    case 158:
    case 159:
      marker->gift.extra = action - 157u;
      _cursorMarkerDirectTowardsTarget(marker);
      return;
    case 171:
      PreTurnOn(msg, picked);
      return;
    case 172:
      if (picked != nullptr) {
        support::supportPinataMsg_Send_TurnOff(picked);
      }
      Handled(msg);
      return;
    case 173:
      entity::entityAvatarPinataSignpostHandleActionPreExecute(picked, msg, marker->cursor);
      return;
    case 174:
      PreBaitTrap(marker, msg, picked);
      return;
    case 183:
      PreStorePurchase(marker, msg, picked);
      return;
    case 185:
      PreStoreSell(marker, msg);
      return;
    case 186:
      PreStorePackAll(marker, msg);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822CE3B8, cursorMarker_meHandleActionPreExecuteMessage);

}  // namespace detip::native::cursor
