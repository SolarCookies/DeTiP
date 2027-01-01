// cursor_marker_message, native: what the marker does for its messages (stage 1 game/cursor/cursor_marker/
// cursor_marker_message.cpp, its first part): an accessory added to a pinata for good, the reaction to an accessory
// change, the cursor set up for talking to a pinata and given back afterwards, and the marker's message handler. The
// two action handlers are in cursor_marker_message_pre.cpp and cursor_marker_message_exec.cpp.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_message.h"
#include "game/cursor/cursor_marker/cursor_marker_message_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_message_types.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/player/player.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_game.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using namespace message_util;

// The reaction a pinata shows to an accessory (message 517: the reaction and its priority).
constexpr uint32_t kMsgReact = 517;
constexpr uint32_t kReactionAccessory = 15;
constexpr uint32_t kReactionPriority = 32000;

// The accessory added for good: from no fade, at full scale, neither animated nor temporary.

// The action group the marker shows while talking, the ability the talked to avatar loses, the stat of a player who has
// talked before, and the tag class of a pinata (an actor).
constexpr int32_t kActionTalk = 7;
constexpr uint32_t kAbilityTalking = 20;
constexpr uint32_t kStatTalkedBefore = 9032;
constexpr int32_t kKindPinata = 0;

// The camera's talking set up: the degrees of a radian (0x8216170C), the distance (0x82161D84) and height (0x821613EC)
// it is given.
constexpr float kTalkDistance = std::bit_cast<float>(0xC0600000u);      // -3.5
constexpr float kTalkHeight = std::bit_cast<float>(0x425C0000u);        // 55

// The marker's modes the avatar gone handler reads, and the one in which it must not drop.
constexpr int32_t kModeDropForbidden = kMarkerModeBuyFromShop;

// The abilities a new target gets: food may be fed (12), the store actions of the target before (136 and 137), on sale
// (187) and a home's border (26); the kinds of food (10) and of a home (18).
constexpr uint32_t kAbilityFeedable = 12;
constexpr uint32_t kAbilityStoreAction = 136;
constexpr uint32_t kAbilityStoreActionAlt = 137;
constexpr uint32_t kAbilityOnSale = 187;
constexpr uint32_t kAbilityHome = 26;
constexpr int32_t kKindFood = 10;
constexpr int32_t kKindHome = 18;
constexpr int32_t kNoFoodJuice = 7;  // what a target without juice counts as

// The key a shop service slot is given back with (none).
constexpr uint32_t kServiceKeyFree = 0xFFFFFFFEu;

// The pinata body's flag byte that lets it react (+1120 of the body, guest offset less 0x410).
constexpr uint32_t kBodyFlagMayReact = pinataactor::kFlagWantResident;

// The camera angles a talked to pinata keeps while it talks: two floats of its talk data (the pinata actor's +3852 and
// +3856, bytes 164 and 168 of the talk data's unnamed run).
constexpr uint32_t kTalkKeptDistance = 0;
constexpr uint32_t kTalkKeptHeight = 1;

// A message of two words.
void SendWords(avatarInst_s* avatar, uint32_t id, uint32_t first, uint32_t second) {
  support::supportPinataMsgWords2_s msg;
  obj::objMsgInit(&msg.head, id);
  msg.first = first;
  msg.second = second;
  obj::objInstSendMsg(&avatar->objectInstance, &msg.head);
}

// The camera a talked to pinata keeps in its talk data: the cursor keeps its distance in the word the talk data's
// serialiser calls oldCamPitch (+0xA8) and its height in oldCamDist (+0xAC).
float& TalkKept(avatarInst_s* avatar, uint32_t which) {
  support::supportPinataTalkToPlayerData_s& talk = pinataactor::PinataActorOf(avatar)->talkToPlayerData;
  return which == kTalkKeptDistance ? talk.oldCamPitch : talk.oldCamDist;
}

void SetTalkKept(avatarInst_s* avatar, uint32_t which, float value) {
  TalkKept(avatar, which) = value;
}

// The word at the avatar's +0x974, the tag the store and the accessory reaction read: a pinata avatar's own juice's
// tag; for an actor (a pinata, kind 0) the actor's unnamed word there.
int32_t StoreTag(avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kKindPinata) {
    int32_t word;
    std::memcpy(&word, actor::ActorOf(avatar)->unknown_974, sizeof(word));
    return word;
  }
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.tag;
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

// cursorInstHijack, or one more hijack of a cursor already hijacked (inlined by the original).
void Hijack(cursorInst_s* cursor, uint32_t watching) {
  const uint32_t hijacks = cursor->busyCount;
  if (hijacks == 0) {
    cursorInstHijack(cursor, watching, 0u, 1u, 0u);
  } else {
    cursor->busyCount = hijacks + 1u;
  }
}

// The cursor whose camera the marker's cursor uses: its partner's for a couch cursor.
cursorInst_s* CameraCursor(cursorMarker_s* marker) {
  cursorInst_s* cursor = marker->cursor;
  return cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor) : cursor;
}

// The camera avatar's pincam body.
entity::entityBodyPincamInst_s* CameraBody(const cursorCamera_s* camera) {
  return entity::EntityPincamBodyOf(actor::ActorOf(camera->avatar.get())->body);
}

// The stats data of an avatar's own juice (the pinata avatar part's, guest +0x9A4), null without a unit.
const stats::statsCommon_s* OwnStats(avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = entity::avatar_support::PinataAvatarOf(avatar)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// Messages 160 and 316: an avatar gone. The marker lets go of what it carried or waited on (160), the shop drops it from
// its list (when it is in the cursor's scene and this box hosts or owns the cursor), the targets forget it, and by the
// marker's mode the marker recoils when it held the avatar (Outer, PackCrate and UnpackCrate through its first token,
// HeadCam through the cursor), the store takes it off sale (Store), or the marker drops what it carries and recoils.
void AvatarGone(cursorMarker_s* marker, obj::objMsg_s* msg, uint32_t id, cursorTarget_s* targets) {
  int32_t listed = 0;
  const int32_t slot = GiftSlot(marker->cursor);
  avatarInst_s* avatar = reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar;
  if (id == kMsgAvatarRemoved) {
    if (cursorMarkerGetPickedUp(marker) == avatar) {
      scene::scenePathObject_s* path = marker->pathObject;
      if (path != nullptr) {
        path->avatar = nullptr;
      }
    }
    if (marker->directed == avatar) {
      marker->directed = nullptr;
      cursorMarkerRecoil(marker, 1u, 0u);
    }
  }
  if (slot != kNoSlot) {
    cursorInst_s* cursor = marker->cursor;
    if (avatar->scene == cursor->base.scene && (IsHosting() || util::IsLocal(cursor))) {
      if (support::supportPinataShopDeleteItemFromList(avatar, &listed, static_cast<uint32_t>(slot)) != 0) {
        cursorMarkerShopHandleItemOnListBeingRemoved(marker, listed, avatar, static_cast<uint32_t>(slot));
      }
    }
  }
  if (targets->info.avatar == avatar) {
    cursorTargetReset(targets);
  }
  if (marker->litPaving == avatar) {
    marker->litPaving = nullptr;
  }
  bool recoil = false;
  switch (marker->mode) {
    case kMarkerModeOuter:
    case kMarkerModePackCrate:
    case kMarkerModeUnpackCrate:
      recoil = TokenPickedUp(marker) == avatar;
      break;
    case kMarkerModeHeadCam:
      recoil = marker->cursor->attached == avatar;
      break;
    case kMarkerModeStore:
      entity::scenecontrol::entitySceneControlPinataStoreTakeOffSale(avatar);
      return;
    default:
      if (cursorMarkerGetPickedUp(marker) != avatar) {
        avatarInst_s* token = cursorMarkerGetActiveToken(marker);
        if (pinatajuice::pinatajuiceGetPickedUp(Juice(token)) != avatar) {
          return;
        }
      }
      if (marker->mode == kModeDropForbidden) {
        return;
      }
      cursorMarkerDrop(marker, 1u);
      recoil = true;
      break;
  }
  if (recoil) {
    cursorMarkerRecoil(marker, 1u, 0u);
  }
}

// Message 301: the cursor's target changed. By the marker's mode the shop's sell (SellToShop) or callout (CallOut) ui
// follows it, a food target gets its feedable ability while nothing is carried (DeliverCrate), the crate shows it
// (PackCrate, the target before told of both store actions), or the store shows whether it is on sale and whether it
// may be packed (Store, the ui told). Then a home being targeted gets its border ability by its stats' home type.
void NewTarget(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* targeted) {
  const auto* changed = reinterpret_cast<const support::supportPinataMsgCursorHasNewTarget_s*>(msg);
  switch (marker->mode) {
    case kMarkerModeSellToShop:
      cursorMarkerShopUpdateSellUIForNewCursorTarget(marker, changed->target);
      break;
    case kMarkerModeCallOut:
      cursorMarkerShopUpdateCalloutUIForNewCursorTarget(marker, changed->target);
      break;
    case kMarkerModeDeliverCrate: {
      if (cursorMarkerGetPickedUp(marker) != nullptr) {
        break;
      }
      avatarInst_s* target = changed->target;
      if (target == nullptr || static_cast<int32_t>(target->_pinata.tagClass) != kKindFood) {
        break;
      }
      const pinatajuice::pinatajuiceInst_s* juice = Juice(target);
      const int32_t food = juice != nullptr ? juice->owner : kNoFoodJuice;
      support::supportPinataMsg_Send_AbilityModify(target, kAbilityFeedable, food != 0 ? 1u : 0u);
      break;
    }
    case kMarkerModePackCrate: {
      marker->crateBlocked = cursorMarkerCrateShowTargetInfo(marker, changed->target) == 0 ? 1 : 0;
      if (changed->previous != nullptr) {
        support::supportPinataMsg_Send_AbilityModify(changed->previous, kAbilityStoreAction, 1u);
        support::supportPinataMsg_Send_AbilityModify(changed->previous, kAbilityStoreActionAlt, 1u);
      }
      break;
    }
    case kMarkerModeStore: {
      avatarInst_s* target = changed->target;
      if (target == nullptr || target == marker->tokens[kMarkerTokenCarrier]) {
        marker->crateBlocked = 0;
      } else if (TokenPickedUp(marker) != nullptr) {
        avatarInst_s* shown = changed->target;
        const int32_t onSale = entity::scenecontrol::entitySceneControlPinataStoreIsOnSale(shown);
        support::supportPinataMsg_Send_AbilityModify(shown, kAbilityOnSale, static_cast<uint32_t>(entity::scenecontrol::entitySceneControlPinataStoreHasAvatarsOnSale()));
        const bool packable = entity::scenecontrol::entitySceneControlPinataStoreCanPackTag(changed->target->_pinata.tag, 0u) != 0 && onSale == 0;
        marker->crateBlocked = (changed->target != nullptr && !packable) ? 1 : 0;
      }
      marker_util::NotifyUi();
      break;
    }
    default:
      break;
  }
  if (targeted == nullptr || support::supportPinataObjIsDecoy(targeted) != 0 || static_cast<int32_t>(targeted->_pinata.tagClass) != kKindHome) {
    return;
  }
  const uint32_t homeType = stats::statsAvatarHomeGetType(OwnStats(targeted));
  support::supportPinataMsg_Send_AbilityModify(targeted, kAbilityHome, homeType < 2 ? 1u : 0u);
}

// The cursor's target sent again once talking is undone, which the button menu shows its actions for. Different from the
// original on purpose: it always sent the tool's avatar, so the menu lost the character the cursor was still on, and its
// Talk action stayed away until the cursor had left the character and come back. The target only sends itself when it
// changes. Without a target the tool's avatar is sent, as the original does.
void AnnounceTargetAfterTalking(cursorMarker_s* marker) {
  cursorInst_s* cursor = marker->cursor;
  const cursorTarget_s* target = cursor->target;
  const cursorTool_s* tool = cursor->tool;
  avatarInst_s* avatar = tool != nullptr ? tool->avatar.get() : nullptr;
  int32_t interfaceId = marker->helpMode;
  if (target != nullptr && target->info.avatar != nullptr) {
    avatar = target->info.avatar;
    interfaceId = target->info.interfaceId;
  }
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, avatar, nullptr, static_cast<uint32_t>(interfaceId), static_cast<uint32_t>(util::AppSceneType(cursor->base.scene)));
}

// Message 135: a shop service ended on this box: the shop undone and left, and the service slot of the cursor's session
// key freed.
void ShopServiceEnded(cursorMarker_s* marker, obj::objMsg_s* msg, avatarInst_s* targeted) {
  cursorInst_s* cursor = marker->cursor;
  if (!util::IsLocal(cursor) || reinterpret_cast<const cursorMarkerMsgShopService_s*>(msg)->ended != 1) {
    return;
  }
  const int32_t slot = GiftSlot(cursor);
  if (slot == kNoSlot) {
    return;
  }
  cursorMarkerShopUndoAll(marker, targeted);
  cursorMarkerShopExit(marker, 1u);
  support::supportPinataServiceSetServiceInUse(static_cast<uint32_t>(slot), static_cast<uint32_t>(slot), kServiceKeyFree);
}

}  // namespace

// meAddAccessoryPermanently(marker, avatar): the marker's accessory taken off the pinata and added again for good (with
// the marker's colour), when the pinata has a free slot. Returns the marker's added word, which that add sets.
int32_t meAddAccessoryPermanently(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (pinataactor::pinataactorAccessoryHasFreeSlot(avatar) != 0) {
    const int32_t tag = marker->accessory.tag;
    // The original passes a third word, 1, which the remove does not read.
    pinataactor::pinataactorAccessoryRemove(avatar, tag);
    marker->accessory.worn = static_cast<int32_t>(pinataactor::pinataactorAccessoryAddEx(avatar, tag, 0.0f, 1.0f, 0u, 0u, marker->accessory.colour));
  }
  return marker->accessory.worn;
}
DETIP_NATIVE(sub_822E0F70, meAddAccessoryPermanently);

// cursorMarker_meReactToAccessory(avatar) (name proposed): a pinata whose body allows it (or that has none) reacts to
// the accessory (517 with reaction 15); anything else is changed to the tag linked to its store tag.
void cursorMarker_meReactToAccessory(avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kKindPinata) {
    actor::actorBodyInst_s* body = actor::ActorOf(avatar)->body;
    if (body == nullptr || pinataactor::PinataBodyOf(body)->flags[kBodyFlagMayReact] != 0) {
      SendWords(avatar, kMsgReact, kReactionAccessory, kReactionPriority);
      return;
    }
  }
  support::supportPinataTag_meChangeAvatarToTag(avatar, support::supportPinataTag_meGetLinkedTagOfTag(StoreTag(avatar)));
}
DETIP_NATIVE(sub_822E0FE0, cursorMarker_meReactToAccessory);

// cursorMarker_meSetUpTalking(marker, avatar): the marker's cursor set up to talk to the avatar (another box's avatar
// not targeted here is released to its box instead): attached to it, the partner cursor (when there is one) watching it
// with the yaw from the camera to the cursor and hijacked, the avatar's camera distance and height kept, the camera put
// in front of it, the cursor held and hijacked, the action group set to talk, the new target sent and the avatar's
// talking ability cleared. The original returns what that last call left in r3; no caller reads it.
void cursorMarker_meSetUpTalking(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (!util::IsLocal(&avatar->objectInstance) && avatar != marker->cursor->target->info.avatar) {
    support::supportPinataActorInteractionNetSyncSendReleaseControl(avatar, 1u);
    return;
  }
  cursorInstAttachToAvatar(marker->cursor, avatar);
  cursorCamera_s* camera = CameraCursor(marker)->camera;
  cursorInst_s* partner = cursorInstGetPartnerCursor(marker->cursor);
  float yaw = 0.0f;
  const float* wantedYaw = nullptr;
  if (partner != nullptr) {
    ml::mlVec pos;
    avatar::avatarPosGet(camera->avatar, &pos);
    const cursorInst_s* cursor = marker->cursor;
    ml::mlVec direction = pos - cursor->position;
    ml::mlVecGetYaw(&direction, &yaw);
    const float time = partner->toolOpenTime;
    yaw *= ml::kRadiansToDegrees;
    support::supportCameronWatchAvatar(&camera->avatar->objectInstance, avatar, 0u, time);
    if (marker->cursor->couch != 0) {
      // The original leaves the watch's answer in r3; the warning takes nothing.
      ui::uiGameAddSubjectLineWarning();
    }
    TakeHold(partner, &partner->locks.watch);
    Hijack(partner, 1u);
    wantedYaw = &yaw;
  }
  // The original tests the two fields' addresses, never null.
  SetTalkKept(avatar, kTalkKeptDistance, camera->distance);
  SetTalkKept(avatar, kTalkKeptHeight, camera->height);
  const float distance = kTalkDistance;
  const float height = kTalkHeight;
  cursorCameraSetTargetInfo(camera, nullptr, &distance, &height, wantedYaw, 0u);
  TakeHold(marker->cursor, &marker->cursor->locks.talk);
  Hijack(marker->cursor, 0u);
  const int32_t action = marker->helpMode;
  if (action != kActionTalk) {
    marker->previousInterface = action;
    marker->helpMode = kActionTalk;
  }
  cursorInst_s* cursor = marker->cursor;
  // The original passes a sixth word, 0, which the message does not take.
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, avatar, nullptr, static_cast<uint32_t>(marker->helpMode), static_cast<uint32_t>(util::AppSceneType(cursor->base.scene)));
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityTalking, 0u);
  marker->attached = 1;
}
DETIP_NATIVE(sub_822D1060, cursorMarker_meSetUpTalking);

// cursorMarker_meCleanUpTalking(marker, avatar): the talking set up undone while its hijack and talk hold are still
// there: the cursor detached, the action group before talking back, the cursor (and its partner) unhijacked and let go,
// the controls frozen for a tick, the camera reset and, unless a partner watched, the avatar's kept camera distance and
// height put back once the player has talked before or outside the tutorial; then the cursor's target sent again. The
// original returns what its last call left in r3; no caller reads it.
void cursorMarker_meCleanUpTalking(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (marker->attached == 0) {
    return;
  }
  cursorInst_s* talking = marker->cursor;
  if (talking->busyCount == 0 || talking->locks.talk == 0) {
    return;
  }
  cursorInst_s* partner = cursorInstGetPartnerCursor(talking);
  cursorInstAttachToAvatar(marker->cursor, nullptr);
  cursorCamera_s* camera = CameraCursor(marker)->camera;
  const uint32_t talkedBefore = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTalkedBefore, player::playerInstGetCurrentPlayer());
  const bool outsideTutorial = player::playerInstGetTutorialFlag() == 0;
  const int32_t action = marker->helpMode;
  const int32_t before = marker->previousInterface;
  if (before != action) {
    marker->previousInterface = action;
    marker->helpMode = before;
  }

  // The original inlines the end of a hijack: the last one is let go (cursorInstEndBusy, not forced), any other only
  // counted down.
  cursorInstEndBusy(marker->cursor, 0u);
  ReleaseHold(marker->cursor, &marker->cursor->locks.talk);
  if (partner != nullptr) {
    ReleaseHold(partner, &partner->locks.watch);
    cursorInstEndBusy(partner, 0u);
  }

  marker->cursor->controls->frozen = 1;
  cursorCameraResetDefaultCamera(camera, 0u, 1u);
  if ((talkedBefore != 0 || outsideTutorial) && partner == nullptr) {
    // The original tests the two fields' addresses, never null.
    const float distance = TalkKept(avatar, kTalkKeptDistance);
    camera->distance = distance;
    CameraBody(camera)->wantedPitch = distance;
    const float height = TalkKept(avatar, kTalkKeptHeight);
    camera->height = height;
    CameraBody(camera)->wantedDistance = height;
  }
  marker->attached = 0;
  AnnounceTargetAfterTalking(marker);
}
DETIP_NATIVE(sub_822D1308, cursorMarker_meCleanUpTalking);

// cursorMarkerMessage(marker, msg): the marker's message handler: detaching (308, the star menu forgotten), its shop
// service ending (135), avatars gone (160, 316), its actions (294 before, 295 executed, on the cursor's targeted
// avatar), the cursor's new target (301), talking (522 start, 523 stop), and a reply it waited for that will not come
// (698, it recoils).
void cursorMarkerMessage(cursorMarker_s* marker, obj::objMsg_s* msg) {
  cursorInst_s* cursor = marker->cursor;
  const uint32_t id = msg->id;
  cursorTarget_s* targets = cursor->target;
  avatarInst_s* targeted = targets->info.avatar;
  if (id == kMsgDetach) {
    cursorInstAttachToAvatar(cursor, nullptr);
    marker->starMenuScene = -1;
    return;
  }
  switch (id) {
    case kMsgShopService:
      ShopServiceEnded(marker, msg, targeted);
      return;
    case kMsgAvatarRemoved:
    case kMsgAvatarDestroyed:
      AvatarGone(marker, msg, id, targets);
      return;
    case kMsgActionPreExecute:
      cursorMarker_meHandleActionPreExecuteMessage(marker, msg, targeted);
      return;
    case kMsgActionExecute:
      cursorMarker_meHandleActionExecuteMessage(marker, msg, targeted);
      return;
    case kMsgNewTarget:
      NewTarget(marker, msg, targeted);
      return;
    case kMsgStartTalking:
      cursorMarker_meSetUpTalking(marker, reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar);
      return;
    case kMsgStopTalking:
      cursorMarker_meCleanUpTalking(marker, reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar);
      return;
    case kMsgReplyLost:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar == marker->directed) {
        cursorMarkerRecoil(marker, 1u, 0u);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822CDB48, cursorMarkerMessage);

}  // namespace detip::native::cursor
