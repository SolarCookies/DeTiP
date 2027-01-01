// entity_state_pinata_eat_netsync, native: the eat state's target, sent to and read from the other boxes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat/entity_state_pinata_eat_netsync.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kLiveMsgEatTarget = 139;
constexpr uint32_t kEatTargetBits = 2 * kGameIdBits;  // the actor's and the target's game ids

}  // namespace

// entityStatePinataEatNetSyncSendTarget(actor, target): the actor's and its eat target's game ids sent to every
// connected box of the session.
void entityStatePinataEatNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  uint8_t* buffer = GetDataBuffer(0);
  PackGameId(buffer, actor);
  net::netPackCommonAvatarTo(buffer, GameIdOf(target), kGameIdBits, 1);
  SendToSessionMembers(kLiveMsgEatTarget, buffer, kEatTargetBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8241A438, entityStatePinataEatNetSyncSendTarget);

// entityStatePinataEatNetSyncHandleTarget(state, msg, offset): a remote pinata's eat target, forgotten when that avatar
// is being deleted.
void entityStatePinataEatNetSyncHandleTarget(entityStatePinataEatInst_s* state, live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s actorId;
  obj::gameIdComplete_s targetId;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &actorId, 0, 1);
  net::netPackCommonAvatarFrom(buffer, &targetId, kGameIdBits, 1);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&targetId, 1, 1);
  state->remoteLookAt = owner;
  if (owner != nullptr && owner->deleteListNode.prevPtr != nullptr) {
    state->remoteLookAt = nullptr;
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8241A598, entityStatePinataEatNetSyncHandleTarget);

}  // namespace detip::native::entity
