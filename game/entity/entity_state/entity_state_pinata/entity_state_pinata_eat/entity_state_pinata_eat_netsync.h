#pragma once

// entity state pinata eat netsync, native: the eat state's target, sent to and read from the other boxes (stage 1
// entity_state_pinata_eat/entity_state_pinata_eat_netsync.cpp). The special on target state reads its target messages
// with the eat state's handler.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::live

namespace detip::native::entity {

void entityStatePinataEatNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
void entityStatePinataEatNetSyncHandleTarget(entityStatePinataEatInst_s* state, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
