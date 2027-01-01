// support_pinata_avatar_netsync, native: the live messages that keep an avatar in step between the boxes of a session:
// a forced position (and landing), a callout, a model switch state and a request to the host, and the new position a
// received update gives an avatar.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kMsgForcePositionAndLand = 213;
constexpr uint32_t kMsgCalloutExec = 234;
constexpr uint32_t kMsgSwitchState = 242;
constexpr uint32_t kMsgToHost = 243;

constexpr uint32_t kObjMsgForcePosition = 364;  // the avatar placed at the position and landed
constexpr uint32_t kSwitchSent = 38;            // the only switch the switch state message sends

// The force position message (364): the position it lands at.
struct MsgForcePosition_s {
  obj::objMsg_s head;
  Ptr<const ml::mlVec> pos;
};

// An avatar in a scene and not being removed takes received messages.
bool TakesMessages(const avatar::avatarInst_s* avatar) {
  return avatar->scene != nullptr && avatar->deleteListNode.prevPtr == nullptr;
}

}  // namespace

// supportPinataAvatarNetSyncSendForcePositionAndLand(avatar, pos, land): the avatar's game id, its new XZ position and
// whether it lands there sent to every connected member of the session.
void supportPinataAvatarNetSyncSendForcePositionAndLand(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t land) {
  uint8_t* buffer = GetSendBuffer();
  PackGameId(buffer, avatar);
  const uint32_t posBits = ml::mlNetPosXZCompressTo(buffer, pos, kGameIdBits, avatar->scene, 0);
  const uint32_t offset = posBits + kGameIdBits;
  platform::online::netPackInst_s* boolPack = PinataPack(kPackBool);
  PackWord(boolPack, buffer, land != 0 ? 1u : 0u, offset);
  SendToSessionMembers(kMsgForcePositionAndLand, buffer, FirstEntryBits(boolPack) + offset);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564870, supportPinataAvatarNetSyncSendForcePositionAndLand);

// supportPinataAvatarNetSyncHandleForcePositionAndLand(avatar, msg, offset): a received forced position: the avatar told
// to land there (message 364), or dropped by any cursor carrying it and moved to the XZ position at its own height.
void supportPinataAvatarNetSyncHandleForcePositionAndLand(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  if (!TakesMessages(avatar)) {
    return;
  }
  ml::mlVec pos;
  uint32_t land = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  const uint32_t posBits = ml::mlNetPosXZCompressFrom(buffer, &pos, kGameIdBits, avatar->scene, 0);
  net::netPackPinataCompressBoolFrom(buffer, &land, posBits + kGameIdBits);
  if (land != 0) {
    MsgStorage storage;
    MsgForcePosition_s* message = NewMsg<MsgForcePosition_s>(storage, kObjMsgForcePosition);
    message->pos = &pos;
    SendMsg(avatar, &message->head);
  } else {
    cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorCarryingAvatar(avatar);
    if (cursor != nullptr) {
      cursor::cursorMarkerDrop(cursor::cursorInstGetMarker(cursor), 1);
    }
    ml::mlVec current;
    avatar::avatarPosGet(avatar, &current);
    pos.y = current.y;
    avatar::avatarPosSet(avatar, &pos);
    avatar::avatarMtxBuild(avatar);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564A18, supportPinataAvatarNetSyncHandleForcePositionAndLand);

// supportPinataAvatarNetSyncCalloutExec(avatar, callout): the avatar's game id and the callout to run sent to every
// connected member of the session.
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout) {
  uint8_t* buffer = GetSendBuffer();
  PackGameId(buffer, avatar);
  platform::online::netPackInst_s* calloutPack = PinataPack(kPackCallout);
  PackWord(calloutPack, buffer, callout, kGameIdBits);
  SendToSessionMembers(kMsgCalloutExec, buffer, PackBits(calloutPack) + kGameIdBits, kChannelUnreliable);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564B58, supportPinataAvatarNetSyncCalloutExec);

// supportPinataAvatarNetSyncHandleCalloutExec(avatar, msg, offset): a received callout run on the avatar.
void supportPinataAvatarNetSyncHandleCalloutExec(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  if (!TakesMessages(avatar)) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  const uint32_t callout = UnpackWord(PinataPack(kPackCallout), buffer, kGameIdBits);
  avatar::avatarCalloutExec(&avatar->_callout, static_cast<int32_t>(callout), nullptr, nullptr, avatar, avatar);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564CD0, supportPinataAvatarNetSyncHandleCalloutExec);

// meSendSwitchState(avatar, switchId, on): the avatar's game id, switch 38 (whatever switchId is) and whether it is on
// sent to every connected member of the session.
void meSendSwitchState(avatar::avatarInst_s* avatar, [[maybe_unused]] uint32_t switchId, uint32_t on) {
  uint8_t* buffer = GetSendBuffer();
  PackGameId(buffer, avatar);
  platform::online::netPackInst_s* switchPack = PinataPack(kPackSwitch);
  PackWord(switchPack, buffer, kSwitchSent, kGameIdBits);
  const uint32_t offset = PackBits(switchPack) + kGameIdBits;
  platform::online::netPackInst_s* boolPack = PinataPack(kPackBool);
  PackWord(boolPack, buffer, on != 0 ? 1u : 0u, offset);
  SendToSessionMembers(kMsgSwitchState, buffer, FirstEntryBits(boolPack) + offset, kChannelUnreliable);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564DA8, meSendSwitchState);

// meHandleSwitchState(avatar, msg, offset): a received switch state set on the avatar's model.
void meHandleSwitchState(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  if (!TakesMessages(avatar)) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  platform::online::netPackInst_s* switchPack = PinataPack(kPackSwitch);
  const uint32_t switchId = UnpackWord(switchPack, buffer, kGameIdBits);
  uint32_t on = 0;
  net::netPackPinataCompressBoolFrom(buffer, &on, PackBits(switchPack) + kGameIdBits);
  avatar::avatarModelSetSwitchState(avatar, switchId & 0xFFu, on & 0xFFu);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82564F58, meHandleSwitchState);

// meSendAvatarToHost(avatar): the avatar's game id sent to the session's host box alone (message 243).
void meSendAvatarToHost(avatar::avatarInst_s* avatar) {
  uint8_t* buffer = GetSendBuffer();
  PackGameId(buffer, avatar);
  SendToHost(kMsgToHost, buffer, kGameIdBits, kChannelReliable);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82565040, meSendAvatarToHost);

// supportPinataAvatarNetSyncCalcNewPos(avatar, pos, onSurface): the avatar moved to the XZ of pos at its own height, its
// launch velocity's X and Z cleared (the original also writes the Y back as it is), its matrix built, and set back on
// the diggable surface unless it is on a surface already.
void supportPinataAvatarNetSyncCalcNewPos(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t onSurface) {
  ml::mlVec& velocity = entity::avatar_support::PinataAvatarOf(avatar)->velocity;
  velocity.x = 0.0f;
  velocity.z = 0.0f;
  ml::mlVec current;
  avatar::avatarPosGet(avatar, &current);
  current.x = pos->x;
  current.z = pos->z;
  avatar::avatarPosSet(avatar, &current);
  avatar::avatarMtxBuild(avatar);
  if (onSurface == 0) {
    supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, nullptr, nullptr);
  }
}
DETIP_NATIVE(sub_82565798, supportPinataAvatarNetSyncCalcNewPos);

}  // namespace detip::native::support
