// support_pinata_avatar_harvest_netsync, native: the live message that tells the other boxes an avatar has started
// harvesting.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kMsgHarvest = 203;
constexpr uint32_t kHarvestBits = 2 * kGameIdBits;  // two game ids

}  // namespace

// supportPinataAvatarHarvestNetSyncSendHarvest(harvester, avatar): the harvester's and the harvested avatar's game ids
// sent to every connected member of the running session.
void supportPinataAvatarHarvestNetSyncSendHarvest(avatar::avatarInst_s* harvester, avatar::avatarInst_s* avatar) {
  uint8_t* buffer = GetSendBuffer();
  net::netPackCommonAvatarTo(buffer, &harvester->objectInstance._id.complete, 0, 1);
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, kGameIdBits, 1);
  SendToSessionMembers(kMsgHarvest, buffer, kHarvestBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82563710, supportPinataAvatarHarvestNetSyncSendHarvest);

// supportPinataAvatarHarvestNetSyncHandleHarvest(harvester, msg, offset): a received harvest message: the avatar it
// names, while it is in a scene and not being removed, is dropped from any slot and told the harvester has started.
void supportPinataAvatarHarvestNetSyncHandleHarvest(avatar::avatarInst_s* harvester, const live::liveMsg_s* msg, uint32_t offset) {
  if (harvester->scene == nullptr) {
    return;
  }
  obj::gameIdComplete_s gameId;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &gameId, kGameIdBits, 1);
  avatar::avatarInst_s* avatar = game::gameIdFindOwner(&gameId, 1, 1);
  ReleaseDataBuffer(buffer);
  if (avatar == nullptr || avatar->scene == nullptr || avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(avatar);
  supportPinataMsg_Send_StartHarvesting(avatar, harvester);
}
DETIP_NATIVE(sub_82563870, supportPinataAvatarHarvestNetSyncHandleHarvest);

}  // namespace detip::native::support
