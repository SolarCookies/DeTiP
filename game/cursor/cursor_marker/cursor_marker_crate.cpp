// cursor_marker_crate, native: the marker's crate handling (stage 1 game/cursor/cursor_marker/cursor_marker_crate.cpp):
// packing the target into a crate, unpacking avatars from it one by one (asking the host when this box is a client),
// picking an unpacked avatar up and dropping what the marker carries, undoing an unpack, dropping an unpacked avatar,
// clearing what was unpacked, giving the unpacked items to the garden and showing what the crate or its target is in
// the crate's display box.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_crate_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_message.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/garden/garden.h"
#include "game/loc/loc.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/tags.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using pinatajuice::pinatajuiceInst_s;

// The ability the carrier loses when the unpacking ends, the owners the marker gives an avatar (8 while it holds it,
// 2 the garden's once dropped) and the kind of target the cursor then searches for after a seed (planting spots).
constexpr uint32_t kAbilityUnpack = 12;
constexpr int32_t kOwnerMarker = 8;
constexpr int32_t kOwnerGarden = 2;
constexpr int32_t kKindPlantingSpot = 29;

// The reply a client waits for after asking the host to pack an avatar.
constexpr int32_t kReplyPackIntoCrate = 136;

// The kinds (tag classes) the crate treats apart: a resident pinata, a plant counted in the garden's budget, a seed,
// and the kind shown for a crate holding any item; the tag class of none.
constexpr int32_t kKindResident = 0;
constexpr int32_t kKindPlant = 12;
constexpr int32_t kKindSeed = 28;
constexpr int32_t kKindAnyItem = 4;
constexpr int32_t kTagClassNone = 46;


// The cash crate (its tag), whose items are coins; and the crate's property set while it unpacks (counting down).
constexpr int32_t kTagCashCrate = 173;
constexpr uint32_t kCratePropertyCountingDown = entity::kCratePropertyHostOnly;

// The messages an unpacked item is sent: placed (260) and, for a resident, that it becomes one (478, with 1).
constexpr uint32_t kMsgPlaced = 260;
constexpr uint32_t kMsgBecomeResident = 478;

// What an unpacked resident does: the journal's new resident reason, and the player stats it sets (a default named
// one, one whose name holds "zz1", and the one the special resident checks).
constexpr uint32_t kNewResidentReason = 5;
constexpr uint32_t kStatNamedResident = 9187;
constexpr uint32_t kStatNamedZz1Resident = 9188;
constexpr uint32_t kStatSpecialResident = 9190;
constexpr int32_t kTagSpecialResident = 140;

// The game event a seed handed to the garden sends (its tag in the first alert word).
constexpr uint32_t kGameEventResident = 14;

// The crate's store action (137 when the target's juice has property 0x4) and the abilities it shows: the value and
// the crate.
constexpr uint32_t kActionStore = 136;
constexpr uint32_t kAbilityShowValue = 131;
constexpr uint32_t kAbilityShowCrate = 134;

// The interface group and slot of the store action, and the word of an interface action that marks it set.
constexpr uint32_t kInterfaceGroupStore = 1;
constexpr uint32_t kInterfaceSlotStore = 0;
constexpr int kInterfaceActionWords = 4;
constexpr int kInterfaceActionValue = 0;
constexpr int kInterfaceActionSet = 3;

// The tag the targeter looks for when any will do.
constexpr int32_t kTagAny = 1;

// The text the cash crate's name comes from, and the class icon's asset name.
constexpr const char* kTextPrefix = "text";                                     // 0x8210B468
constexpr const char* kFactoryCrateText = "FactoryCrateText";                   // 0x82152874
constexpr const char* kIconFormat = "aid_texture_pinata_ui_icon_class_%s";      // 0x8212B4F0

// The sizes of the original's buffers: a loc text id, a mangled tag, a localised name and an asset name.
constexpr uint32_t kLocIdSize = 128;
constexpr uint32_t kTagNameSize = 256;
constexpr uint32_t kNameSize = 128;
constexpr uint32_t kAidNameSize = 128;

// The avatar the marker's first token has picked up (its juice's).
avatarInst_s* TokenPickedUp(cursorMarker_s* marker) {
  return pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(marker->tokens[kMarkerTokenFirst]));
}

// Whether this box is a client of a running session, which the host unpacks for (the box's session is running and
// this box does not host it).
bool HostUnpacks() {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0u);
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
}

// The scene a crate is unpacked into: its own, or natively the cursor's for a picture's crate, which is in none.
app::appScene_s* UnpackScene(cursorMarker_s* marker, avatarInst_s* crate) {
  return crate->scene != nullptr ? crate->scene.get() : util::SceneOf(marker->cursor);
}

// The crate the marker works on: what the first token carries, else the cursor's crate.
avatarInst_s* MarkerCrate(cursorMarker_s* marker) {
  avatarInst_s* crate = TokenPickedUp(marker);
  return crate != nullptr ? crate : marker->cursor->crate.get();
}

// The crate a remote marker's cursor unpacks: a local cursor's is what the first token carries.
avatarInst_s* CursorCrate(cursorMarker_s* marker) {
  cursorInst_s* cursor = marker->cursor;
  return util::IsLocal(cursor) ? TokenPickedUp(marker) : cursor->crate.get();
}

// The unpack ability cleared on the carrier and the cursor's target info refilled.
void EndUnpacking(cursorMarker_s* marker) {
  support::supportPinataMsg_Send_AbilityModify(marker->tokens[kMarkerTokenCarrier], kAbilityUnpack, 0u);
  meFillTargetInfoStructureEx(marker->cursor->target, nullptr, nullptr, 1u, 1u);
}

// The scene's cursor block of an avatar's scene, null without a scene.
cursorMain_s* AvatarSceneCursors(avatarInst_s* avatar) {
  return util::SceneCursors(avatar->scene);
}

// The tag a plant's budget counts (its egg stats' produceDb, +852 on the console); the stats' reference is let go. The
// original reads the stats without checking them (a missing unit reads and writes guest address 8).
int32_t PlantBudgetTag(int32_t tag) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* common = unit != nullptr ? unit->common.get() : nullptr;
  --unit->refCount;
  return stats::StatsAs<stats::statsAvatarEgg_s>(common)->produceDb;
}

// The crate's cash handed out once it is emptied: the host cashes it in for the token, a client opens it in the garden
// (its cash placed with its sender's name), takes it out of play and sends the unpack.
void CashIn(avatarInst_s* crate, avatarInst_s* token) {
  if (live::liveSessionInstIsHosting(0u) != 0) {
    support::supportPinataCrateCashInCredits(crate, token);
    return;
  }
  entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  support::meOpenCrateCashInScene(part->cash, token, part->from);
  pinataobj::pinataobjSetInteractionPossible(crate, 0u);
  entity::entityAvatarPinataCrateNetSyncSendUnpack(crate);
}

// A one word message sent to an avatar.
void SendWord(avatarInst_s* avatar, uint32_t id, uint32_t value) {
  support::supportPinataMsgWord_s msg;
  obj::objMsgInit(&msg.head, id);
  msg.value = value;
  obj::objInstSendMsg(&avatar->objectInstance, &msg.head);
}

// The player stat set when the player whose stats count does not have it yet.
void SetStatOnce(uint32_t stat) {
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1u);
  }
}

// An unpacked resident handed to the garden: it becomes a resident (message 478), the journal shows it new unless the
// crate is of a stats kind, a still default named one counts for stat 9187 (9188 for a "zz1" name), and tag 140 copies
// the traps manager's first resident time onto the second once the player has stat 9190.
void WelcomeResident(avatarInst_s* avatar, avatarInst_s* crate, int32_t tag) {
  SendWord(avatar, kMsgBecomeResident, 1u);
  if (entity::entityAvatarPinataCrate_meGetStatsKind(crate) == 0) {
    ui::uiGameAvatarNewResident(avatar, kNewResidentReason);
  }
  if (support::supportPinataTag_meIsDefaultName(tag) != 0) {
    SetStatOnce(tags::RegionOf(tag) == tags::Region::kPinarctic ? kStatNamedZz1Resident : kStatNamedResident);
  }
  if (tag == kTagSpecialResident && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatSpecialResident, player::playerInstGetCurrentPlayer()) != 0) {
    traps::trapsManagerWorkspace_s* const traps = traps::trapsManagerGetWorkspace();
    traps->tutorialScarabTimer = traps->tutorialScarabTimeOut;
  }
}

// A plant counted in the garden's budget taken off it.
void RemoveFromBudget(int32_t tag) {
  const int32_t budgetTag = PlantBudgetTag(tag);
  garden::gardenBudgetRemoveTag(budgetTag, support::supportPinataTagClassify(budgetTag));
}

}  // namespace

// cursorMarkerCrateSendTargetToCrate(marker, crate, avatar): the avatar packed into the crate; a client asks the host
// and waits for its reply (returning 0).
uint32_t cursorMarkerCrateSendTargetToCrate(cursorMarker_s* marker, avatarInst_s* crate, avatarInst_s* avatar) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    cursorMarkerNetSyncSendPackIntoCrateRequest(marker, avatar, crate);
    marker->replyAction = kReplyPackIntoCrate;
    cursorMarkerSetWaitingForLiveReply(marker, 1u, 1u);
    return 0;
  }
  return entity::entityAvatarPinataCrateStorageAdd(crate, avatar, nullptr, marker->cursor);
}
DETIP_NATIVE(sub_822CCAA8, cursorMarkerCrateSendTargetToCrate);

// cursorMarkerCrateUnpackAvatarFromCrate(marker, crate): the next avatar made from the crate and picked up, when there
// is room for it; a client of a running session asks the host instead. Returns the avatar, or null.
avatarInst_s* cursorMarkerCrateUnpackAvatarFromCrate(cursorMarker_s* marker, avatarInst_s* crate) {
  const uint32_t index = entity::CrateOf(crate)->storage.numOfObj - marker->shopCount - 1u;
  if (HostUnpacks()) {
    cursorMarkerNetSyncRequestUnpackItem(marker, crate, static_cast<int32_t>(index));
    return nullptr;
  }
  const uint32_t key = static_cast<uint8_t>(marker->cursor->sessionKey);
  if (entity::entityAvatarPinataCrateInstIsRoomToUnpack(crate, 1u, key) == 0) {
    return nullptr;
  }
  avatarInst_s* avatar = entity::entityAvatarPinataCrateStorageCreate(crate, index, UnpackScene(marker, crate), 0u);
  cursorMarkerCratePickUpUnpackedAvatar(marker, crate, avatar);
  return avatar;
}
DETIP_NATIVE(sub_822CCB20, cursorMarkerCrateUnpackAvatarFromCrate);

// cursorMarkerCrateUndoUnpack(marker, crate, avatar): the last unpacked avatar dropped back into the crate (the garden
// budget exception of its tag set first) and the one before it unpacked; the budget exception cleared again. Returns
// that avatar, or null.
avatarInst_s* cursorMarkerCrateUndoUnpack(cursorMarker_s* marker, avatarInst_s* crate, avatarInst_s* avatar) {
  const int32_t tag = entity::entityAvatarPinataCrateStorageGetTag(crate, entity::CrateOf(crate)->storage.numOfObj - 1u);
  garden::gardenBudgetSetException(tag, support::supportPinataTagClassify(tag));
  _cursorMarkerDropCrateAvatar(marker, crate, avatar);
  const uint32_t unpacked = marker->shopCount - 1u;
  marker->shopCount = unpacked;
  entity::entityAvatarPinataCrateStorageUndo(crate, entity::CrateOf(crate)->storage.numOfObj - unpacked - 1u);
  avatarInst_s* next = cursorMarkerCrateUnpackAvatarFromCrate(marker, crate);
  garden::gardenBudgetSetException(kTagAny, kTagClassNone);
  return next;
}
DETIP_NATIVE(sub_822CCD78, cursorMarkerCrateUndoUnpack);

// cursorMarkerCrateUnpackNext(marker) (name proposed): the next avatar unpacked from the marker's crate while it has
// some left (the unpack ended when none could be made); with none left the unpack ends and a client tells the host
// (index -1). The original returns the avatar unpacked; no caller reads it.
void cursorMarkerCrateUnpackNext(cursorMarker_s* marker) {
  avatarInst_s* crate = MarkerCrate(marker);
  if (static_cast<int32_t>(entity::CrateOf(crate)->storage.numOfObj) > static_cast<int32_t>(marker->shopCount)) {
    if (cursorMarkerCrateUnpackAvatarFromCrate(marker, crate) == nullptr) {
      EndUnpacking(marker);
    }
    return;
  }
  EndUnpacking(marker);
  if (live::liveSessionInstIsClient(0u) != 0) {
    cursorMarkerNetSyncRequestUnpackItem(marker, crate, -1);
  }
}
DETIP_NATIVE(sub_822CCF70, cursorMarkerCrateUnpackNext);

// cursorMarkerCrateClearUnpackedItems(marker, avatar): the avatar dropped, and (unless the host unpacks for this box)
// every unpack undone, the last first.
void cursorMarkerCrateClearUnpackedItems(cursorMarker_s* marker, avatarInst_s* avatar) {
  avatarInst_s* crate = CursorCrate(marker);
  _cursorMarkerDropCrateAvatar(marker, crate, avatar);
  if (HostUnpacks()) {
    return;
  }
  const uint32_t total = entity::CrateOf(crate)->storage.numOfObj;
  for (uint32_t left = marker->shopCount; left != 0; --left) {
    entity::entityAvatarPinataCrateStorageUndo(crate, total - marker->shopCount);
    --marker->shopCount;
  }
}
DETIP_NATIVE(sub_822CD488, cursorMarkerCrateClearUnpackedItems);

// cursorMarkerCrateRelease(cursor) (name proposed): unless the host unpacks for this box, the cursor's crate made
// interactive again, its unpacked avatars taken out of the scene (those not on their way out already) and the crate
// forgotten; any game id patch up task cancelled.
void cursorMarkerCrateRelease(cursorInst_s* cursor) {
  if (!HostUnpacks() && cursor->crate != nullptr) {
    pinataobj::pinataobjSetInteractionPossible(cursor->crate, 1u);
    entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(cursor->crate.get());
    for (uint32_t index = 0; index < part->storage.numOfObj; ++index) {
      entity::entityAvatarPinataCrateStorageUnit_s& unit = part->storage.units[index];
      avatarInst_s* avatar = unit.target;
      if (avatar == nullptr) {
        continue;
      }
      if (avatar->deleteListNode.prevPtr == nullptr) {
        scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
        scene::meRemoveInst(avatar);
      }
      unit.target = nullptr;
    }
    cursor->crate = nullptr;
  }
  if (cursor->patchupTask != nullptr) {
    game::gameIdPatchupCancelTask(cursor->patchupTask);
  }
}
DETIP_NATIVE(sub_822CD548, cursorMarkerCrateRelease);

// cursorMarkerCrateDropUnpackedAvatar(marker, avatar): the avatar placed where it is, as from a crate: its juice's
// interaction cleared (and sent, unless the host unpacks for this box), counted as unpacked on its own box, taken off
// the cursors' ignore list, put down and landed; the marker's path object for it freed.
void cursorMarkerCrateDropUnpackedAvatar(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(avatar, &pos);
  avatar::avatarRotGetPYR(avatar, &rot);
  pinataobj::pinataobjPlaceHereFromCrate(avatar, &pos, &rot);
  pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice != nullptr) {
    juice->interactionPossible = 0;
    if (!HostUnpacks()) {
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 0u, juice->floaticons.pulseActive);
    }
  }
  if (marker_util::IsLocal(marker)) {
    ++marker->shopCount;
  }
  cursorMainRemoveAvatarFromIgnoreList(AvatarSceneCursors(avatar), avatar);
  // The put down's value is the avatar itself (the original passes it in r4); the support module keeps it as a word.
  support::supportPinataPickUpPutMeDownBoth(avatar, avatar);
  support::supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar);
  scene::scenePathObject_s* path = marker->pathObject;
  if (path != nullptr) {
    path->avatar = nullptr;
    scene::scenePathObjectFree(marker->pathObject);
    marker->pathObject = nullptr;
  }
}
DETIP_NATIVE(sub_822CDA30, cursorMarkerCrateDropUnpackedAvatar);

// cursorMarkerCratePickUpUnpackedAvatar(marker, crate, avatar) (name proposed): an avatar just unpacked from the crate
// handed to the marker: owned by it, picked up by the carrier at the marker's offset (held when this box is a client),
// put at the head of the scene's first ignore list and made the target; a plant goes back into the garden's budget, a
// seed makes the cursor search for planting spots (the talking lock let go, the mode set to clamp). The marker then
// syncs its target.
void cursorMarkerCratePickUpUnpackedAvatar(cursorMarker_s* marker, avatarInst_s* crate, avatarInst_s* avatar) {
  cursorTarget_s* targets = marker->cursor->target;
  support::supportPinataMsg_Send_SetOwner(avatar, kOwnerMarker);
  const uint32_t client = live::liveSessionInstIsClient(0u);
  const float offset = _cursorMarkerGetPickingUpOffset(marker, avatar);
  support::supportPinataPickUpPickingUp(marker->tokens[kMarkerTokenCarrier], avatar, offset, client);
  _cursorMarkerSetCarrySurfaceFlags(marker, avatar, 1u);
  // The original also passes the list's insert two zero floats and a word it does not read.
  cursorTargetListAddAvatarToHead(util::SceneCursors(UnpackScene(marker, crate))->ignoreLists[0], avatar, marker->cursor);
  meFillTargetInfoStructureEx(targets, avatar, nullptr, 1u, 0u);
  targets->kindCount = 0;
  const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (kind == kKindPlant) {
    const int32_t tag = PlantBudgetTag(avatar->_pinata.tag);
    garden::gardenBudgetAddTag(tag, support::supportPinataTagClassify(tag));
  } else if (kind == kKindSeed) {
    if (targets->mode == kCursorTargetModeTalking) {
      cursorInst_s* cursor = targets->cursor;
      if (cursor->locks.targetTalk != 0) {
        const int32_t holds = cursor->holdCount;
        cursor->locks.targetTalk = 0;
        cursor->holdCount = holds - 1;
      }
    }
    const int32_t count = targets->kindCount;
    const int32_t before = targets->mode;
    targets->mode = kCursorTargetModeClamp;
    targets->previousMode = before;
    targets->kinds[count] = kKindPlantingSpot;
    ++targets->kindCount;
  }
  cursorMarkerSyncTarget(marker, avatar);
}
DETIP_NATIVE(sub_822CCBE0, cursorMarkerCratePickUpUnpackedAvatar);

// cursorMarkerCrateDropCarried(marker, fallback, stay) (name proposed): the marker lets go of what it carries. While it
// shows an accessory, the accessory is added for good first; then the target info is cleared and the crate the first
// token carries is cashed in (by the host, or opened in the garden and sent). Anything else (the picked up avatar, else
// `fallback`) is dropped where the cursor holds it, sent as a drop, owned by the garden again and its kept axis given
// back; then, unless `stay`, the next item is unpacked. The original returns 0 or the unpack's result; no caller reads
// it.
void cursorMarkerCrateDropCarried(cursorMarker_s* marker, avatarInst_s* fallback, uint32_t stay) {
  if (marker->accessory.shown != 0) {
    // The original sets no r4 here: it is still fallback, this function's own second argument.
    if (meAddAccessoryPermanently(marker, fallback) == 0) {
      return;
    }
    meFillTargetInfoStructureEx(marker->cursor->target, nullptr, nullptr, 1u, 0u);
    avatarInst_s* crate = TokenPickedUp(marker);
    CashIn(crate, marker->tokens[kMarkerTokenFirst]);
    return;
  }
  avatarInst_s* avatar = cursorMarkerGetPickedUp(marker);
  if (avatar == nullptr) {
    avatar = fallback;
  }
  cursorMarkerCrateDropUnpackedAvatar(marker, avatar);
  cursorInst_s* cursor = marker->cursor;
  cursorInstSetPosAndRot(cursor, &avatar->position, &cursor->rotation, 0u);
  cursorMarkerNetSyncSendDrop(marker->cursor, avatar, 1u);
  support::supportPinataMsg_Send_SetOwner(avatar, kOwnerGarden);
  // The original reads the juice without checking it.
  if (pinatajuice::JuiceOf(avatar)->rotate.flags != 0) {
    marker->axisKept = 0;
    pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
    juice->rotate.flags = 0;
    juice->rotate.axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
  }
  if (marker->carrySurface != 0) {
    marker->carrySurface = 0;
  }
  if (marker->carryAligned != 0) {
    marker->carryAligned = 0;
  }
  if (stay != 0) {
    return;
  }
  cursorMarkerCrateUnpackNext(marker);
}
DETIP_NATIVE(sub_822CCE08, cursorMarkerCrateDropCarried);

// cursorMarkerCrateGiveUnpackedItemsToGarden(marker, a, count): the host puts down what the marker carries (undoing its
// unpack) and hands every unpacked item to the garden, the last first: each affects the A* unless its juice does
// already, is told it is placed, may be interacted with again (sent unless the host unpacks for this box), and is
// welcomed by its kind (a resident, a plant off the budget, a seed's event and journal entry) before it leaves the
// crate; then the crate's count is sent. A client only takes the count it was given. An emptied crate of this box's
// cursor is cashed in, else the marker recoils. `a` is not read. The original returns what its last call left in r3;
// no caller reads it.
void cursorMarkerCrateGiveUnpackedItemsToGarden(cursorMarker_s* marker, [[maybe_unused]] uint32_t a, uint32_t count) {
  avatarInst_s* crate = CursorCrate(marker);
  if (crate == nullptr) {
    cursorMarkerRecoil(marker, 1u, 0u);
    return;
  }
  entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  if (live::liveSessionInstIsHosting(0u) != 0) {
    const uint32_t total = part->storage.numOfObj;
    avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
    if (carried != nullptr) {
      support::supportPinataPickUpPutMeDownBoth(carried, 0u);
      if (live::liveSessionInstIsHosting(0u) != 0) {
        entity::entityAvatarPinataCrateStorageUndo(crate, total - marker->shopCount - 1u);
      } else {
        scene::sceneAvatarRemoveInstX(carried);
      }
    }
    while (marker->shopCount != 0) {
      const uint32_t unpacked = marker->shopCount - 1u;
      marker->shopCount = unpacked;
      const uint32_t index = part->storage.numOfObj - unpacked - 1u;
      avatarInst_s* avatar = part->storage.units[index].target;
      const pinatajuiceInst_s* object = pinatajuice::JuiceOf(avatar);
      const int32_t tag = avatar->_pinata.tag;
      if (object == nullptr || object->isAffectingAStar == 0) {
        pinataobj::pinataobjAffectAStar(avatar, 1u);
      }
      SendWord(avatar, kMsgPlaced, 0u);
      pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
      if (juice != nullptr) {
        juice->interactionPossible = 1;
        if (!HostUnpacks()) {
          pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1u, juice->floaticons.pulseActive);
        }
      }
      const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
      if (kind == kKindResident) {
        WelcomeResident(avatar, crate, tag);
      } else if (kind == kKindPlant) {
        RemoveFromBudget(tag);
      } else if (kind == kKindSeed) {
        const int32_t itemTag = avatar->_pinata.tag;
        support::supportPinataGameEvent_s event{};
        event.type = kGameEventResident;
        event.alert[0] = static_cast<uint32_t>(itemTag);
        support::supportPinataMsg_Send_GameEvent(&event);
        support::supportPinataMsg_Send_JournalEntryUnlock(itemTag);
      }
      entity::entityAvatarPinataCrateStorageRemove(crate, avatar, 1u);
    }
    entity::entityAvatarPinataCrateNetSyncSendNumItems(crate);
  } else {
    part->storage.numOfObj = count;
    marker->shopCount = 0;
  }
  if (part->storage.numOfObj != 0) {
    cursorMarkerRecoil(marker, 1u, 0u);
    return;
  }
  if (!util::IsLocal(marker->cursor)) {
    return;
  }
  CashIn(crate, marker->tokens[kMarkerTokenFirst]);
}
DETIP_NATIVE(sub_822CD060, cursorMarkerCrateGiveUnpackedItemsToGarden);

void cursorMarkerCrateStartUnpacking(cursorMarker_s* marker, avatarInst_s* crate) {
  const uint32_t key = static_cast<uint8_t>(marker->cursor->sessionKey);
  if (entity::entityAvatarPinataCrateStorageTryUnpack(crate, marker->tokens[kMarkerTokenFirst], 1u, nullptr, key) != 0) {
    _cursorMarkerSelectTarget(marker);
  }
}

bool cursorMarkerCrateOpenInHand(cursorMarker_s* marker, avatarInst_s* crate) {
  cursorTarget_s* const target = marker->cursor->target;
  meFillTargetInfoStructureEx(target, crate, nullptr, 1u, 0u);
  cursorMarkerSyncTarget(marker, crate);
  cursorMarkerCrateStartUnpacking(marker, crate);
  if (marker->mode == kMarkerModeUnpackCrate) {
    cursorMarkerCrateShowTargetInfo(marker, crate);
    return true;
  }
  meFillTargetInfoStructureEx(target, nullptr, nullptr, 1u, 0u);
  cursorMarkerSyncTarget(marker, nullptr);
  return false;
}

// cursorMarkerCrateShowTargetInfo(marker, target): the crate the marker's first token carries and what it points at
// (not the crate or the carrier) shown. The target gets the store action (137 when its juice has property 0x4) and
// ability, and both show the value and crate abilities unless the crate is a cash crate; the ui is told (message 661).
// The crate's display box shows the value, quantity, icon and name of the target (or of the crate's own items, a cash
// crate's text); for a target matching a non empty crate the cursor's targeter looks for its base tag and is told when
// the crate is full. Otherwise the targeter goes back to any tag. Returns whether the crate can take the target.
uint32_t cursorMarkerCrateShowTargetInfo(cursorMarker_s* marker, avatarInst_s* target) {
  avatarInst_s* crate = TokenPickedUp(marker);
  bool resetTargeter = true;
  uint32_t canStore = 0;
  bool crateEmpty = true;
  if (target == nullptr || target == crate || target == marker->tokens[kMarkerTokenCarrier]) {
    target = nullptr;
  }
  if (crate != nullptr) {
    const uint32_t notCash = crate->_pinata.tag != kTagCashCrate ? 1u : 0u;
    avatarInst_s* shown;
    if (target != nullptr) {
      uint32_t action[kInterfaceActionWords] = {};
      support::supportPinataMsg_Send_ActionQuery(target, kInterfaceGroupStore, kInterfaceSlotStore, action);
      const uint32_t store = ((pinatajuice::JuiceOf(target)->props >> 2) & 1u) | kActionStore;
      if (static_cast<int32_t>(store) != static_cast<int32_t>(action[kInterfaceActionValue])) {
        action[kInterfaceActionValue] = store;
        action[kInterfaceActionSet] = 1;
        support::supportPinataMsg_Send_ActionModify(target, kInterfaceGroupStore, kInterfaceSlotStore, action);
      }
      // Stage 1 asks the crate's storage when the action is 122, which it never is (136 or 137); the original sets
      // the ability with 1 straight away.
      canStore = 1;
      support::supportPinataMsg_Send_AbilityModify(target, store, canStore);
      support::supportPinataMsg_Send_AbilityModify(target, kAbilityShowValue, notCash);
      shown = target;
    } else {
      support::supportPinataMsg_Send_AbilityModify(marker->tokens[kMarkerTokenCarrier], kAbilityShowValue, notCash);
      shown = marker->tokens[kMarkerTokenCarrier];
    }
    support::supportPinataMsg_Send_AbilityModify(shown, kAbilityShowCrate, crate->_pinata.tag != kTagCashCrate ? 1u : 0u);
    crateEmpty = entity::CrateOf(crate)->storage.numOfObj == 0;
    marker_util::NotifyUi();
  }

  // The crate's display box (a CrateDisplayBox, whose first part is a shop display box).
  auto* crateBox = reinterpret_cast<ui::uiCrateDisplayBox_s*>(marker->crateBox.get());
  if (crateBox != nullptr) {
    ui::uiShopDisplayBox_s* box = &crateBox->box;
    const uint8_t* icon = nullptr;
    const char16_t* name = nullptr;
    int32_t value = 0;
    int32_t quantity = 0;
    uint8_t iconAid[asset::kAidSize] = {};
    if (crate != nullptr) {
      const entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
      int32_t tag;
      int32_t kind;
      if (target != nullptr && !crateEmpty) {
        tag = target->_pinata.tag;
        kind = static_cast<int32_t>(target->_pinata.tagClass);
      } else if (crate->_pinata.tag == kTagCashCrate) {
        tag = kTagAny;
        kind = 0;
      } else {
        tag = marker->accessory.tag;
        if (tag == kTagAny) {
          tag = part->storage.storedTag;
          kind = part->storage.storedTagClass;
        } else {
          kind = kKindAnyItem;
        }
      }
      if (support::supportPinataTagIsUsable(tag) != 0) {
        stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
        const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
        name = pinataobj::pinataobjGetLocNameOfStats(stats);
        stats::statsCommonGetIconAid(stats, iconAid);
        icon = iconAid;
        // The original lets the stats' reference go without checking the unit.
        --unit->refCount;
        if (kind == kKindAnyItem) {
          value = 1;
          quantity = 1;
        } else {
          value = static_cast<int32_t>(part->storage.numOfObj);
          quantity = static_cast<int32_t>(part->storage.maxObj);
          if ((part->properties & kCratePropertyCountingDown) != 0) {
            value -= static_cast<int32_t>(marker->shopCount);
          } else if (!crateEmpty) {
            cursorTarget_s* targeter = marker->cursor->target;
            targeter->wantTag = support::supportPinataAnimalGetBaseTag(tag);
            targeter->wantExact = 0;
            if (!(value < quantity)) {
              canStore = 0;
              marker->cursor->target->wantExact = 1;
            }
            resetTargeter = false;
          }
        }
      } else if (kind != kTagClassNone) {
        if (crate->_pinata.tag == kTagCashCrate) {
          quantity = 1;
        } else {
          name = support::supportPinataTagClassifyGetLocName(kind);
        }
        // The class's name as the tag class tables keep it inline (32 bytes a class, 0x82BA3CE0).
        char aidName[kAidNameSize] = {};
        uint8_t classAid[asset::kAidSize] = {};
        asset::assetIdPrintf(aidName, kIconFormat, support::supportPinataTagClassGetTables()->inlineNames[kind]);
        asset::statsCommonGetStatsAidFromTag(aidName, classAid);
        if (asset::assetDbExists(classAid) != 0) {
          asset::statsCommonGetStatsAidFromTag(aidName, iconAid);
          icon = iconAid;
        }
      }
    }
    ui::ShopDisplayBox__SetItemValue(box, value);
    support::supportPinataXuiTextSetFormatted(box, quantity);
    // The original calls it through the box's table (+0xA0).
    ui::CrateDisplayBox__SetItemTexture(crateBox, icon);
    if (crate != nullptr && crate->_pinata.tag == kTagCashCrate) {
      char locId[kLocIdSize] = {};
      char tagName[kTagNameSize] = {};
      char16_t text[kNameSize] = {};
      ui::XuiClass_Scene_Pinata__GetStaticTextLoctextId(&box->scene, locId);
      const void* loctext = ui::XuiClass_Scene_Pinata__GetStaticTextLoctext(box->scene.scene.desc.package, reinterpret_cast<const uint8_t*>(locId));
      loc::meMangleTagName(kTextPrefix, kFactoryCrateText, tagName, kTagNameSize);
      loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(loctext), tagName, text, kNameSize, 0);
      ui::ShopDisplayBox__SetItemName(box, text);
    } else {
      ui::ShopDisplayBox__SetItemName(box, name);
    }
    if (!resetTargeter) {
      return canStore;
    }
  }
  cursorTarget_s* targeter = marker->cursor->target;
  targeter->wantTag = support::supportPinataAnimalGetBaseTag(kTagAny);
  targeter->wantExact = 0;
  return canStore;
}
DETIP_NATIVE(sub_822CD620, cursorMarkerCrateShowTargetInfo);

}  // namespace detip::native::cursor
