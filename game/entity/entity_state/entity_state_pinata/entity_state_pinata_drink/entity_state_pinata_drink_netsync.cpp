// entity_state_pinata_drink_netsync, native: the drink state's target, sent to and read from the other boxes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_drink/entity_state_pinata_drink_netsync.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kLiveMsgDrinkTarget = 138;
constexpr uint32_t kDrinkTargetBits = 2 * kGameIdBits;  // the actor's and the target's game ids

}  // namespace

// entityStatePinataDrinkNetSyncSendTarget(actor, target): the actor's and its drink target's game ids sent to every
// connected box of the session.
void entityStatePinataDrinkNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  uint8_t* buffer = GetDataBuffer(0);
  PackGameId(buffer, actor);
  net::netPackCommonAvatarTo(buffer, GameIdOf(target), kGameIdBits, 1);
  SendToSessionMembers(kLiveMsgDrinkTarget, buffer, kDrinkTargetBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82419EC0, entityStatePinataDrinkNetSyncSendTarget);

// entityStatePinataDrinkNetSyncHandleTarget(state, msg, offset): a remote pinata's drink target, unless that avatar is
// being deleted.
void entityStatePinataDrinkNetSyncHandleTarget(entityStatePinataDrinkInst_s* state, live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s actorId;
  obj::gameIdComplete_s targetId;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &actorId, 0, 1);
  net::netPackCommonAvatarFrom(buffer, &targetId, kGameIdBits, 1);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&targetId, 1, 1);
  if (owner != nullptr && owner->deleteListNode.prevPtr == nullptr) {
    state->remoteLookAt = owner;
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8241A020, entityStatePinataDrinkNetSyncHandleTarget);

}  // namespace detip::native::entity
