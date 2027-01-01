// support_msg_send, native: the small message senders: an avatar attached to an instance, and an instance told an
// avatar was inserted.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_core.h"
#include "game/support/support_core_support.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kMsgAvatarAttach = 13;
constexpr uint32_t kMsgNotifyOfAvatarInserted = 253;

// A message of one word after its id: the avatar.
struct MsgAvatar_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
};

// The message built and sent to inst; the handler's answer.
uint32_t SendAvatarMsg(avatar::avatarInst_s* inst, uint32_t id, avatar::avatarInst_s* avatar) {
  core::MsgStorage_s storage;
  MsgAvatar_s* msg = core::MsgInit<MsgAvatar_s>(storage, id);
  msg->avatar = avatar;
  return core::SendMsg(actor::AsObj(inst), &msg->msg);
}

}  // namespace

// supportMsg_Send_AvatarAttach(inst, avatar): message 13 with the avatar to attach; the handler's answer.
uint32_t supportMsg_Send_AvatarAttach(avatar::avatarInst_s* inst, avatar::avatarInst_s* avatar) {
  return SendAvatarMsg(inst, kMsgAvatarAttach, avatar);
}
DETIP_NATIVE(sub_8228CE28, supportMsg_Send_AvatarAttach);

// supportMsg_Send_NotifyOfAvatarInserted(inst, avatar): message 253 with the avatar inserted; the handler's answer.
// The listener is any object: a scene controller (the totem's, the pets', the helpers') or an avatar.
uint32_t supportMsg_Send_NotifyOfAvatarInserted(obj::objInst_s* inst, avatar::avatarInst_s* avatar) {
  core::MsgStorage_s storage;
  MsgAvatar_s* msg = core::MsgInit<MsgAvatar_s>(storage, kMsgNotifyOfAvatarInserted);
  msg->avatar = avatar;
  return core::SendMsg(inst, &msg->msg);
}
DETIP_NATIVE(sub_8228CE88, supportMsg_Send_NotifyOfAvatarInserted);

}  // namespace detip::native::support
