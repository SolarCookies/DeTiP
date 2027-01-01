// support_pinata_actor_interaction_netsync, native: the live messages that keep a pinata's interactions (talking to a
// player, being given money) in step between the boxes of a session: the owner of the pinata grants or refuses, the
// other boxes ask.
//
// A juice keeps two interaction entries: entry 0 for being given money, entry 1 for talking. Each holds the session
// key of the user taking part (-1 for none) and a word: the entry is busy (on the box that asked), and for the talk
// entry the owner's mark that an interaction was asked for.

#include <cstdint>

#include "core/native.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "game/support/support_pinata_actor_types.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr uint32_t kMsgRequestControl = 126;
constexpr uint32_t kMsgBeginResponse = 127;
constexpr uint32_t kMsgGiveCashRequest = 128;
constexpr uint32_t kMsgGiveCashResponse = 129;
constexpr uint32_t kMsgTurnToTalkStarted = 130;
constexpr uint32_t kMsgTurnToTalkFinished = 131;
constexpr uint32_t kMsgSetTalkNextStrategy = 132;
constexpr uint32_t kMsgForceStopTalking = 133;
constexpr uint32_t kMsgReleaseControl = 134;

constexpr uint32_t kObjMsgStartTalking = 522;
constexpr uint32_t kObjMsgInteractionBegin = 582;

// The interaction entries: being given money, and talking.
constexpr uint32_t kSlotCash = 0;
constexpr uint32_t kSlotTalk = 1;
constexpr uint8_t kNoUser = 0xFF;

// The user taken for the talk entry of an actor without a juice (the byte the original reads at guest address 4+4).
constexpr uint8_t kUserWithoutJuice = 4;

constexpr int32_t kToolTypeSpade = 2;
constexpr uint32_t kRegionGarden = 3;

// The ruffians that can be bribed: tags 390 to 393 and 403.
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagRuffianBoss = 403;

// The live message group the requests go to the owner's box in.
constexpr uint32_t kGroupOwner = 1;

bool IsRuffian(int32_t tag) {
  return (tag >= kTagRuffianFirst && tag <= kTagRuffianLast) || tag == kTagRuffianBoss;
}

// The interaction entries of an actor's juice, null without a juice.
pinatajuice::pinatajuiceInteractionEntry_s* Slots(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  return juice != nullptr ? juice->interactionCtrl.entries : nullptr;
}

bool SlotFree(const pinatajuice::pinatajuiceInteractionEntry_s& entry) {
  return static_cast<int8_t>(entry.key) == -1;
}

// An entry's busy word cleared, when the actor has a juice.
void ClearSlotBusy(avatar::avatarInst_s* actor, uint32_t slot) {
  pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots != nullptr) {
    slots[slot].value = 0;
  }
}

// The talk data an actor keeps.
supportPinataTalkToPlayerDataLayout_s* TalkOf(avatar::avatarInst_s* actor) {
  return AsTalkToPlayerDataLayout(&PinataActor(actor)->talkToPlayerData);
}

// Player one's ui game cursor of a scene, null without a scene.
cursor::cursorInst_s* GardenPlayer(app::appScene_s* scene) {
  return scene != nullptr ? scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0) : nullptr;
}

// The bits a value of a pack table takes, packed after `bit`; the bits up to its end.
uint32_t PackSlot(uint8_t* buffer, uint32_t slot, uint32_t bit) {
  return PackValue(net::netPackPinataGetInteractionSlotPack(), buffer, slot, bit);
}

// meHandleInteractionBeginResponse(actor, slot, granted): the owner's answer to this box's request arrived: player
// one's marker no longer waits and its interaction count drops. Granted, the entry is freed for this box; then the
// talk entry starts the talk with player one's cursor (message 522), unless the entry is not busy and the cursor holds
// no spade, when control is handed back at once. Refused, the actor stops talking and the entry is no longer busy.
// Retail quirk: with no garden player the marker and the tool are read near guest address 0; natively the accessors
// are handed the null cursor.
void meHandleInteractionBeginResponse(avatar::avatarInst_s* actor, uint32_t slot, uint32_t granted) {
  cursor::cursorInst_s* player = GardenPlayer(garden::gardenMainGetTopMostGardenScene());
  cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(player), 0, 0);
  if (*cursor::cursorInstGetInteracting(player) != 0) {
    const uint32_t count = *cursor::cursorInstGetInteractionCount(player);
    *cursor::cursorInstGetInteracting(player) = 0;
    *cursor::cursorInstGetInteractionCount(player) = count - 1;
  }
  if (granted == 0) {
    TalkOf(actor)->state = kTalkIdle;
    ClearSlotBusy(actor, slot);
    return;
  }
  pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots != nullptr) {
    slots[slot].key = kNoUser;
  }
  const pinatajuice::pinatajuiceInteractionEntry_s* again = Slots(actor);
  bool start = again != nullptr && again[slot].value != 0;
  if (!start) {
    cursor::cursorInst_s* cursor = GardenPlayer(actor->scene);
    start = cursor::cursorInstGetToolType(cursor) == kToolTypeSpade;
    if (!start) {
      supportPinataActorInteractionNetSyncSendReleaseControl(actor, slot);
      return;
    }
  }
  if (slot != kSlotTalk) {
    return;
  }
  supportPinataMsgTalkToPlayerStart_s msg{};
  obj::objMsgInit(&msg.head, kObjMsgStartTalking);
  msg.target = actor;
  msg.wanted = 1;
  msg.marker = reinterpret_cast<obj::objInst_s*>(player);
  SendMsg(reinterpret_cast<obj::objInst_s*>(player), &msg.head);
}
DETIP_NATIVE(sub_8254EDE8, meHandleInteractionBeginResponse);

// meHandleGiveCashRequest(actor, amount, user): the owner gives the actor the money (when the actor would not take it
// itself and stands in the garden, it is handled as cash given, and a ruffian's pip closes for its owner), then
// answers the user whether it was taken (message 129, the amount as its header).
void meHandleGiveCashRequest(avatar::avatarInst_s* actor, uint32_t amount, uint8_t user) {
  uint32_t taken = supportPinataMsg_Send_GiveMoney(actor, amount);
  if (taken == 0 && supportPinataAvatarGetGardenRegionAtPosition(actor) == kRegionGarden) {
    taken = supportPinataActorInteractionHandleCashGiven(actor, static_cast<int32_t>(amount));
    if (IsRuffian(actor->_pinata.tag)) {
      ui::Pip__CloseForOwner(actor);
    }
  }
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  const uint32_t data = amount;
  net::netPackCommonAvatarTo(buffer, &AsObj(actor)->_id.complete, 0, 1);
  const uint32_t bits = PackValue(net::netPackPinataGetBoolPack(), buffer, taken != 0 ? 1u : 0u, kGameIdBits);
  SendToMember(user, kMsgGiveCashResponse, buffer, bits, &data, kPinataChannel);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254F2A0, meHandleGiveCashRequest);

}  // namespace

// supportPinataActorInteractionNetSyncRequestControl(actor): the talk with the actor asked for. On the owner's box a
// free talk entry just marks the request. Another box sends the owner (the actor's user) message 126 with the talk
// slot, player one's cursor position and the box's session key, and marks the request; player one counts one more
// interaction when it starts one. Retail quirk: without a scene the player is read near guest address 0; natively the
// accessors are handed the null cursor.
void supportPinataActorInteractionNetSyncRequestControl(avatar::avatarInst_s* actor) {
  const bool local = IsLocal(actor);
  const uint8_t user = IdUser(actor);
  pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots != nullptr && SlotFree(slots[kSlotTalk])) {
    if (local) {
      slots[kSlotTalk].value = 1;
    }
    return;
  }
  if (local) {
    return;
  }
  cursor::cursorInst_s* player = GardenPlayer(actor->scene);
  cursor::cursorInst_s* pointer = cursor::cursorInstGetHasPartner(player) != 0 ? cursor::cursorInstGetPartnerCursor(player) : player;
  ml::mlVec pos;
  avatar::avatarPosGet(cursor::cursorInstGetPointerAvatar(pointer), &pos);
  if (*cursor::cursorInstGetInteracting(player) == 0) {
    const uint32_t count = *cursor::cursorInstGetInteractionCount(player);
    *cursor::cursorInstGetInteracting(player) = 1;
    *cursor::cursorInstGetInteractionCount(player) = count + 1;
  }
  uint8_t* buffer = NewMessage(actor);
  uint32_t bits = PackSlot(buffer, kSlotTalk, kGameIdBits);
  bits += ml::mlNetPosCompressTo(buffer, &pos, bits, actor->scene, 0);
  bits += net::netPackCommonCompressLocalSessionKeyTo(buffer, bits);
  live::liveSessionSendMessage(0, kGroupOwner, user, 1, kMsgRequestControl, kPinataChannel, 0, buffer, bits);
  pinatajuice::pinatajuiceInteractionEntry_s* after = Slots(actor);
  if (after != nullptr) {
    after[kSlotTalk].value = 1;
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254E938, supportPinataActorInteractionNetSyncRequestControl);

// supportPinataActorInteractionNetSyncHandleBeginRequest(actor, slot, user): the owner's answer to a request for slot.
// A pinata that cannot take money refuses the cash slot (a ruffian that can is told it is being given money);
// otherwise the actor is asked (message 582), talking also needs the actor able to talk, and the entry must be free
// and not busy. Granted, the entry takes the user (also kept as the talk's session key) and talking makes other
// interactions impossible. The answer (message 127: slot, granted) goes to the user's box.
void supportPinataActorInteractionNetSyncHandleBeginRequest(avatar::avatarInst_s* actor, uint32_t slot, uint8_t user) {
  uint32_t granted = 0;
  bool ask = true;
  if (static_cast<int32_t>(slot) == kSlotCash) {
    granted = static_cast<uint32_t>(supportPinataActorInteractionCanBeGivenCash(actor));
    if (granted == 0) {
      ask = false;
    } else if (IsRuffian(actor->_pinata.tag)) {
      supportPinataMsg_Send_HelperBeingGivenMoney(actor);
    }
  }
  if (ask) {
    supportPinataActorMsgInteractionBegin_s msg;
    obj::objMsgInit(&msg.msg, kObjMsgInteractionBegin);
    msg.slot = slot;
    msg.answer = 1;
    SendMsg(actor, &msg.msg);
    granted = msg.answer;
    if (static_cast<int32_t>(slot) == kSlotTalk) {
      granted &= supportPinataActorTalkToPlayerCheckCanTalk(actor);
    }
    if (granted != 0) {
      pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
      if (slots == nullptr || !SlotFree(slots[slot]) || slots[slot].value != 0) {
        granted = 0;
      } else {
        TalkOf(actor)->sessionKey = user;
        slots[slot].key = user;
        if (slot != 0) {
          pinataobj::pinataobjSetInteractionPossible(actor, 0);
        }
      }
    }
  }
  uint8_t* buffer = NewMessage(actor);
  uint32_t bits = PackSlot(buffer, slot, kGameIdBits);
  bits = PackValue(net::netPackPinataGetBoolPack(), buffer, granted != 0 ? 1u : 0u, bits);
  SendToMember(user, kMsgBeginResponse, buffer, bits, nullptr, kPinataChannel);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254EB40, supportPinataActorInteractionNetSyncHandleBeginRequest);

// supportPinataActorInteractionNetSyncSetTalkToPlayerNextStrategy(actor, strategy): a box that does not own the actor
// sends the owner (the actor's user) the strategy to follow after talking (message 132), when the talk entry is free.
void supportPinataActorInteractionNetSyncSetTalkToPlayerNextStrategy(avatar::avatarInst_s* actor, int32_t strategy) {
  if (IsLocal(actor)) {
    return;
  }
  const pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots == nullptr || !SlotFree(slots[kSlotTalk])) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  const uint32_t bits = PackValue(net::liveMsgsGetStrategyPack(), buffer, static_cast<uint32_t>(strategy), kGameIdBits);
  live::liveSessionSendMessage(0, kGroupOwner, IdUser(actor), 1, kMsgSetTalkNextStrategy, kPinataChannel, 0, buffer, bits);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254F9F0, supportPinataActorInteractionNetSyncSetTalkToPlayerNextStrategy);

// supportPinataActorInteractionNetSyncForceStopTalking(actor): the user the actor talks to told to stop (message 133)
// and the talk entry freed. Retail quirk: without a juice the user is taken as 4, so member 4 is sent the message.
void supportPinataActorInteractionNetSyncForceStopTalking(avatar::avatarInst_s* actor) {
  uint8_t user = kUserWithoutJuice;
  const pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots != nullptr) {
    user = slots[kSlotTalk].key;
  }
  if (static_cast<int8_t>(user) <= -1) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  SendToMember(user, kMsgForceStopTalking, buffer, kGameIdBits, nullptr, kPinataChannel);
  live::ReleaseDataBuffer(buffer);
  pinatajuice::pinatajuiceInteractionEntry_s* after = Slots(actor);
  if (after != nullptr) {
    after[kSlotTalk].key = kNoUser;
  }
}
DETIP_NATIVE(sub_8254FB08, supportPinataActorInteractionNetSyncForceStopTalking);

// supportPinataActorInteractionNetSyncSendReleaseControl(actor, slot): a box that does not own the actor and holds no
// user in the entry tells the owner it is done with it (message 134) and gives the entry to the actor's user; the
// entry is no longer busy either way (when it was free, or when it was busy).
void supportPinataActorInteractionNetSyncSendReleaseControl(avatar::avatarInst_s* actor, uint32_t slot) {
  const bool local = IsLocal(actor);
  const uint8_t user = IdUser(actor);
  const pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  const bool free = slots != nullptr && SlotFree(slots[slot]);
  if (!free) {
    const uint32_t busy = slots != nullptr ? slots[slot].value : 0u;
    if (busy != 0) {
      ClearSlotBusy(actor, slot);
    }
    return;
  }
  if (local) {
    ClearSlotBusy(actor, slot);
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  uint32_t bits = PackSlot(buffer, slot, kGameIdBits);
  bits += net::netPackCommonCompressLocalSessionKeyTo(buffer, bits);
  live::liveSessionSendMessage(0, kGroupOwner, user, 1, kMsgReleaseControl, kPinataChannel, 0, buffer, bits);
  ClearSlotBusy(actor, slot);
  pinatajuice::pinatajuiceInteractionEntry_s* after = Slots(actor);
  if (after != nullptr) {
    after[slot].key = user;
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254EF78, supportPinataActorInteractionNetSyncSendReleaseControl);

// supportPinataActorInteractionNetSyncSendGiveCashRequest(actor, amount): a box that does not own the actor asks the
// owner (the actor's user) to give it the amount (message 128, the amount as its header, the box's session key
// packed).
void supportPinataActorInteractionNetSyncSendGiveCashRequest(avatar::avatarInst_s* actor, uint32_t amount) {
  if (IsLocal(actor)) {
    return;
  }
  const uint32_t data = amount;
  uint8_t* buffer = NewMessage(actor);
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, kGameIdBits) + kGameIdBits;
  SendToMember(IdUser(actor), kMsgGiveCashRequest, buffer, bits, &data, kPinataChannel);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254F148, supportPinataActorInteractionNetSyncSendGiveCashRequest);

// supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(actor): the user the actor talks to told the actor
// has turned to talk (message 131). Retail quirk: without a juice the user is taken as 4, as in ForceStopTalking.
void supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(avatar::avatarInst_s* actor) {
  uint8_t user = kUserWithoutJuice;
  const pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
  if (slots != nullptr) {
    user = slots[kSlotTalk].key;
  }
  if (static_cast<int8_t>(user) <= -1) {
    return;
  }
  uint8_t* buffer = NewMessage(actor);
  SendToMember(user, kMsgTurnToTalkFinished, buffer, kGameIdBits, nullptr, kPinataChannel);
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8254F8A8, supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse);

// supportPinataActorInteractionNetSyncHandleRecvMsg(actor, id, msg, offset): an interaction message (126 to 134) from
// another box unpacked and handled:
//   126  a request for an entry from a user at a cursor position: answered; a talk granted to that user turns at once.
//   127  the answer to this box's request.
//   128  a user asks to give the actor the amount in the message's header.
//   129  the answer to this box's cash: the amount debited from the local player when taken.
//   130  the actor turned to talk to the cursor position.
//   131  the actor finished turning: the speech bubble shown and the talk begun.
//   132  the strategy to follow after talking.
//   133  stop talking: the request mark dropped and the talk entry given back to the owner.
//   134  a user is done with an entry: freed, and the actor offered for interaction again (unless the running session
//        holds the message back).
// The original returns what the last call of the path taken left in r3 and its caller passes it on; natively the
// unpack's answer, or the answer of the last call that gives one.
uint32_t supportPinataActorInteractionNetSyncHandleRecvMsg(avatar::avatarInst_s* actor, uint32_t id, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t first = 0;
  uint32_t second = 0;
  ml::mlVec pos{};
  uint32_t* header = nullptr;
  if (id == kMsgGiveCashRequest) {
    header = &first;
  } else if (id == kMsgGiveCashResponse) {
    header = &second;
  }
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint32_t result = live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, reinterpret_cast<uint8_t*>(header), buffer, 0, offset);

  // The entry's user (4 without a juice).
  const auto slotUser = [&](uint32_t slot) -> int8_t {
    const pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
    return static_cast<int8_t>(slots != nullptr ? slots[slot].key : kUserWithoutJuice);
  };

  switch (id) {
    case kMsgRequestControl: {
      const uint32_t bits = net::netPackPinataCompressInteractionTypeFrom(buffer, &second, kGameIdBits) + kGameIdBits;
      const uint32_t posBits = ml::mlNetPosCompressFrom(buffer, &pos, bits, actor->scene, 0);
      net::netPackCommonCompressSessionKeyFrom(buffer, &key, posBits + bits);
      const uint32_t slot = second;
      const int8_t user = static_cast<int8_t>(key);
      supportPinataActorInteractionNetSyncHandleBeginRequest(actor, slot, key);
      if (slotUser(slot) == user && static_cast<int32_t>(slot) == static_cast<int32_t>(kSlotTalk)) {
        TalkOf(actor)->state = kTalkTurning;
        supportPinataActorTalkToPlayerTurnFinishedResponse(actor, &pos);
      }
      break;
    }
    case kMsgBeginResponse: {
      const uint32_t bits = net::netPackPinataCompressInteractionTypeFrom(buffer, &first, kGameIdBits) + kGameIdBits;
      net::netPackPinataCompressBoolFrom(buffer, &second, bits);
      meHandleInteractionBeginResponse(actor, first, second);
      break;
    }
    case kMsgReleaseControl: {
      const uint32_t bits = net::netPackPinataCompressInteractionTypeFrom(buffer, &second, kGameIdBits) + kGameIdBits;
      result = net::netPackCommonCompressSessionKeyFrom(buffer, &key, bits);
      const uint32_t slot = second;
      pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
      if (slotUser(slot) != static_cast<int8_t>(key)) {
        break;
      }
      if (slots != nullptr) {
        slots[slot].key = kNoUser;
      }
      pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
      if (juice == nullptr) {
        break;
      }
      juice->interactionPossible = 1;
      if (SessionHoldsInteraction()) {
        break;
      }
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
      break;
    }
    case kMsgGiveCashRequest:
      net::netPackCommonCompressSessionKeyFrom(buffer, &key, kGameIdBits);
      meHandleGiveCashRequest(actor, first, key);
      break;
    case kMsgGiveCashResponse: {
      result = net::netPackPinataCompressBoolFrom(buffer, &first, kGameIdBits);
      if (first == 0) {
        break;
      }
      const uint32_t amount = second;
      if (amount == 0) {
        break;
      }
      // Retail quirk: with no local user group, -1 itself is looked up as the player's key.
      const uint32_t group = live::liveUserGroupGetLocalGroup();
      const uint32_t playerKey = static_cast<int32_t>(group) == -1 ? group : live::liveUserGroupGetSessionKey(group, 0);
      player::playerCreditsDebit(player::playerInstGetFromKey(playerKey), amount);
      break;
    }
    case kMsgTurnToTalkStarted:
      ml::mlNetPosCompressFrom(buffer, &pos, kGameIdBits, actor->scene, 0);
      supportPinataActorTalkToPlayerTurnFinishedResponse(actor, &pos);
      break;
    case kMsgTurnToTalkFinished: {
      supportPinataTalkToPlayerDataLayout_s* talk = TalkOf(actor);
      if (talk->state != kTalkRemote) {
        break;
      }
      const ui::uiXuiClassSpeechBubbleParams_s* extra = talk->hasOptionalParams != 0 ? &talk->optionalParams : nullptr;
      app::appScene_s* scene = actor->scene;
      cursor::cursorMain_s* cursors = scene != nullptr ? scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)) : nullptr;
      cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, talk->sessionKey);
      result = supportPinataActorInteractionShowSpeechBubbleForActor(actor, talk->speechAsset, talk->playerMustListen, extra, talk->saveSpeech, talk->phraseType, cursor);
      talk->state = kTalkTalking;
      break;
    }
    case kMsgSetTalkNextStrategy:
      net::netPackInstCompressFrom(net::liveMsgsGetStrategyPack(), buffer, &second, 0, kGameIdBits);
      supportPinataActorInteractionSetTalkToPlayerNextStrategy(actor, static_cast<int32_t>(second));
      break;
    case kMsgForceStopTalking: {
      pinatajuice::pinatajuiceInteractionEntry_s* slots = Slots(actor);
      if (slots != nullptr) {
        slots[kSlotTalk].value = 0;
      }
      const uint8_t owner = IdUser(actor);
      pinatajuice::pinatajuiceInteractionEntry_s* again = Slots(actor);
      if (again != nullptr) {
        again[kSlotTalk].key = owner;
      }
      result = supportPinataMsg_Send_TalkToPlayerStop(actor, nullptr);
      break;
    }
    default:
      break;
  }
  live::ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_8254F468, supportPinataActorInteractionNetSyncHandleRecvMsg);

}  // namespace detip::native::support
