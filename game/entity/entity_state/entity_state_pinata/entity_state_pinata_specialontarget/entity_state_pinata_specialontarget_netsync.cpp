// entity_state_pinata_specialontarget_netsync, native: the special on target state's target, sent to the other boxes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_specialontarget/entity_state_pinata_specialontarget_netsync.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kMsgSpecialTarget = 140;  // the live message of a special's target

}  // namespace

// entityStatePinataSpecialOnTargetNetSyncSendTarget(actor, target): every session member told the actor's special
// targets the avatar (both game ids packed, 42 bits; message 140).
void entityStatePinataSpecialOnTargetNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  uint8_t* buffer = GetDataBuffer(0);
  PackGameId(buffer, actor);
  net::netPackCommonAvatarTo(buffer, GameIdOf(target), kGameIdBits, 1);
  SendToSessionMembers(kMsgSpecialTarget, buffer, kGameIdBits * 2);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8242DB90, entityStatePinataSpecialOnTargetNetSyncSendTarget);

}  // namespace detip::native::entity
