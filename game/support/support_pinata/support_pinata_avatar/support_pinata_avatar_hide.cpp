// support_pinata_avatar_hide, native: an avatar taken out of play and brought back (hidden away, or removed to a party
// with the disintegrate effect), and the live message that does the same on the other boxes.
//
// The hide flags: 1 the avatar's abilities 2 to 5, 2 its visibility and hits (messages 39 and 46 to hide, 40 and 47 to
// show), 4 its owner (9 while hidden, 0 when back).

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/fx/fx.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kHideAbilities = 0x1;
constexpr uint32_t kHideVisibility = 0x2;
constexpr uint32_t kHideOwner = 0x4;
constexpr uint32_t kHideAll = 7;

constexpr uint32_t kObjMsgHide = 39;
constexpr uint32_t kObjMsgHideHits = 46;
constexpr uint32_t kObjMsgShow = 40;
constexpr uint32_t kObjMsgShowHits = 47;
constexpr uint32_t kObjMsgHidden = 530;  // told to a local pinata animal; its strategy's party time is kept across it

constexpr uint32_t kObjTagPinataAnimal = 42;

constexpr int32_t kOwnerHidden = 9;
constexpr int32_t kOwnerNone = 0;

constexpr uint32_t kMsgHide = 227;

// The show message (40): three words the hide code clears.
struct MsgShow_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t unknown_0C;
};

// The abilities 3, 4, 5 and 2, in that order, switched on or off.
void SetAbilities(avatar::avatarInst_s* avatar, uint32_t on) {
  supportPinataMsg_Send_AbilityModify(avatar, 3, on);
  supportPinataMsg_Send_AbilityModify(avatar, 4, on);
  supportPinataMsg_Send_AbilityModify(avatar, 5, on);
  supportPinataMsg_Send_AbilityModify(avatar, 2, on);
}

// A message with nothing but its id sent to the avatar.
void SendEmptyMsg(avatar::avatarInst_s* avatar, uint32_t id) {
  MsgStorage storage;
  SendMsg(avatar, &NewMsg<MsgEmpty_s>(storage, id)->head);
}

}  // namespace

// supportPinataAvatarHideRemove(avatar, flags): the avatar taken out of play for the parts the flags name. A local
// pinata animal is told it is hidden (message 530), its strategy's party time kept across the message.
void supportPinataAvatarHideRemove(avatar::avatarInst_s* avatar, uint32_t flags) {
  if ((flags & kHideAbilities) != 0) {
    SetAbilities(avatar, 0);
  }
  if ((flags & kHideVisibility) != 0) {
    SendEmptyMsg(avatar, kObjMsgHide);
    SendEmptyMsg(avatar, kObjMsgHideHits);
  }
  if ((flags & kHideOwner) == 0) {
    return;
  }
  if (IsLocal(avatar) && avatar->objectInstance.tag == kObjTagPinataAnimal) {
    float* partyTime = entity::entityStrategyPinataAnimalGetPartyTime(StrategyOf(avatar));
    const float kept = *partyTime;
    SendEmptyMsg(avatar, kObjMsgHidden);
    *partyTime = kept;
  }
  supportPinataMsg_Send_SetOwner(avatar, kOwnerHidden);
}
DETIP_NATIVE(sub_82564210, supportPinataAvatarHideRemove);

// supportPinataAvatarHideReturn(avatar, flags): the avatar brought back into play for the parts the flags name.
void supportPinataAvatarHideReturn(avatar::avatarInst_s* avatar, uint32_t flags) {
  if ((flags & kHideAbilities) != 0) {
    SetAbilities(avatar, 1);
  }
  if ((flags & kHideVisibility) != 0) {
    MsgStorage storage;
    MsgShow_s* show = NewMsg<MsgShow_s>(storage, kObjMsgShow);
    show->unknown_04 = 0;
    show->unknown_08 = 0;
    show->unknown_0C = 0;
    SendMsg(avatar, &show->head);
    SendEmptyMsg(avatar, kObjMsgShowHits);
  }
  if ((flags & kHideOwner) != 0) {
    supportPinataMsg_Send_SetOwner(avatar, kOwnerNone);
  }
}
DETIP_NATIVE(sub_82564358, supportPinataAvatarHideReturn);

// supportPinataAvatarHideRemoveToParty(avatar, other, effect, callback, callbackAvatar, callbackData): the avatar removed
// altogether and the other boxes told it went to the party of `other`; with an effect it disintegrates towards the
// other avatar, the callback run with callbackAvatar and callbackData once it lands.
void supportPinataAvatarHideRemoveToParty(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t effect, fx::effectDisintegrateCallback callback, avatar::avatarInst_s* callbackAvatar, void* callbackData) {
  if (other != nullptr && effect != 0) {
    ml::mlVec pos;
    avatar::avatarPosGet(other, &pos);
    app::appScene_s* scene = avatar->scene;
    void* memory = Allocate(sizeof(fx::effectDisintegrate));
    if (memory != nullptr) {
      fx::effectDisintegrate__effectDisintegrate(static_cast<fx::effectDisintegrate*>(memory), scene, avatar, &pos, callback, callbackAvatar, callbackData);
    }
  }
  supportPinataAvatarHideRemove(avatar, kHideAll);
  meSupportPinataAvatarHideSendMessage(avatar, other, 1, kHideAll);
}
DETIP_NATIVE(sub_82564450, supportPinataAvatarHideRemoveToParty);

// meSupportPinataAvatarHideSendMessage(avatar, other, toParty, flags): from the box that owns the avatar, its game id,
// whether it went to a party, the hide flags and the party's avatar sent to every connected member of the session.
void meSupportPinataAvatarHideSendMessage(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t toParty, uint32_t flags) {
  if (!IsLocal(avatar)) {
    return;
  }
  uint8_t* buffer = GetSendBuffer();
  PackGameId(buffer, avatar);
  const uint32_t boolBits = net::netPackPinataCompressBoolTo(buffer, toParty, kGameIdBits);
  platform::online::netPackInst_s* flagsPack = PinataPack(kPackValue);
  const uint32_t offset = boolBits + kGameIdBits;
  PackWord(flagsPack, buffer, flags, offset);
  uint32_t bits = PackBits(flagsPack) + offset;
  if (toParty != 0) {
    net::netPackCommonAvatarTo(buffer, &other->objectInstance._id.complete, bits, 1);
    bits += kGameIdBits;
  }
  SendToSessionMembers(kMsgHide, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825644E8, meSupportPinataAvatarHideSendMessage);

// supportPinataAvatarHideHandleMessage(avatar, msg, offset): a received hide message, for an avatar not being removed:
// the avatar goes to the named party (or is hidden by the flags when that avatar is not here), or comes back (its hits
// set up again when they were hidden). An avatar outside a scene is handled in the active one meanwhile.
void supportPinataAvatarHideHandleMessage(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  if (avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    avatar->scene = app::appSceneGetActiveScene();  // the original inlines the active scene's lookup
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  // The avatar's own game id is read first and never used (the original reads it over the flag that follows).
  obj::gameIdComplete_s ownId;
  net::netPackCommonAvatarFrom(buffer, &ownId, 0, 1);
  uint32_t toParty = 0;
  const uint32_t boolBits = net::netPackPinataCompressBoolFrom(buffer, &toParty, kGameIdBits);
  const uint32_t bits = boolBits + kGameIdBits;
  platform::online::netPackInst_s* flagsPack = PinataPack(kPackValue);
  const uint32_t flags = UnpackWord(flagsPack, buffer, bits);
  if (toParty != 0) {
    obj::gameIdComplete_s partyId;
    net::netPackCommonAvatarFrom(buffer, &partyId, PackBits(flagsPack) + bits, 1);
    avatar::avatarInst_s* other = game::gameIdFindOwner(&partyId, 1, 1);
    if (other != nullptr) {
      supportPinataAvatarHideRemoveToParty(avatar, other, 1, nullptr, nullptr, nullptr);
    } else {
      supportPinataAvatarHideRemove(avatar, flags);
    }
  } else {
    supportPinataAvatarHideReturn(avatar, flags);
    if ((flags & kHideVisibility) != 0) {
      avatar->_hit.hitMask = 0;
      avatar::avatarHit_meInitialiseHits(avatar);
    }
  }
  ReleaseDataBuffer(buffer);
  avatar->scene = scene;
}
DETIP_NATIVE(sub_825646B0, supportPinataAvatarHideHandleMessage);

}  // namespace detip::native::support
