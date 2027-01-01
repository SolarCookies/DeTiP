#pragma once

// entity state pinata drink netsync, native: the drink state's target, sent to and read from the other boxes (stage 1
// entity_state_pinata_drink/entity_state_pinata_drink_netsync.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::live

namespace detip::native::entity {

void entityStatePinataDrinkNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
void entityStatePinataDrinkNetSyncHandleTarget(entityStatePinataDrinkInst_s* state, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
