// support_pinata_avatar_eat_netsync, native: the live message that tells the other boxes an avatar has started eating
// a food.

#include <cstdint>

#include "core/native.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kMsgEat = 204;
constexpr uint32_t kEatBits = 2 * kGameIdBits;  // two game ids

constexpr uint32_t kMsgStopBeingFood = 286;  // the food is taken: the eater after the id

// A fruit's food source (type 2 in its top four bits): its avatar's body is marked eaten (the body flag at +1052).
constexpr uint32_t kSourceTypeFruit = 0x20000000u;
constexpr uint32_t kBodyFlagEaten = 12;

}  // namespace

// supportPinataAvatarEatNetSyncSendEat(eater, food): the eater's and the food's game ids sent to every connected member
// of the running session.
void supportPinataAvatarEatNetSyncSendEat(avatar::avatarInst_s* eater, avatar::avatarInst_s* food) {
  uint8_t* buffer = GetSendBuffer();
  net::netPackCommonAvatarTo(buffer, &eater->objectInstance._id.complete, 0, 1);
  net::netPackCommonAvatarTo(buffer, &food->objectInstance._id.complete, kGameIdBits, 1);
  SendToSessionMembers(kMsgEat, buffer, kEatBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82560E20, supportPinataAvatarEatNetSyncSendEat);

// supportPinataAvatarEatNetSyncHandleEat(eater, msg, offset): a received eat message: the food it names, while it is in
// a scene and not being removed, is dropped from any slot, given to the eater (a fruit's body marked eaten, the food's
// avatar told with message 286) unless it already has an eater, and the eating starts.
void supportPinataAvatarEatNetSyncHandleEat(avatar::avatarInst_s* eater, const live::liveMsg_s* msg, uint32_t offset) {
  if (eater->scene == nullptr) {
    return;
  }
  obj::gameIdComplete_s gameId;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &gameId, kGameIdBits, 1);
  avatar::avatarInst_s* food = game::gameIdFindOwner(&gameId, 1, 1);
  ReleaseDataBuffer(buffer);
  if (food == nullptr || food->scene == nullptr || food->deleteListNode.prevPtr != nullptr) {
    return;
  }
  scene::scenePinataFoodSource_s* source = supportPinataMsg_Send_GetFoodSource(food);
  if (source == nullptr) {
    return;
  }
  supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(food);
  if (source->claimedBy == nullptr) {
    avatar::avatarInst_s* avatar = source->avatar.get();
    if ((source->flags & scene::kFoodSourceType) == kSourceTypeFruit) {
      BodyFlags(BodyOf(avatar))[kBodyFlagEaten] = 1;
    }
    source->claimedBy = eater;
    MsgStorage storage;
    MsgAvatar_s* message = NewMsg<MsgAvatar_s>(storage, kMsgStopBeingFood);
    message->avatar = eater;
    SendMsg(avatar, &message->head);
  }
  scene::scenePinataFoodSourceStartEating(source, eater);
}
DETIP_NATIVE(sub_82560F80, supportPinataAvatarEatNetSyncHandleEat);

}  // namespace detip::native::support
