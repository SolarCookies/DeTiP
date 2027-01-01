#pragma once

// entity state pinata anim2stand netsync, native: the anim to stand state's live message, the weighted anim the owning
// box picked (stage 1 entity_state_pinata_anim2stand/entity_state_pinata_anim2stand_netsync.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::live

namespace detip::native::entity {

void entityStatePinataAnim2StandNetSyncSendAnim(entityStatePinataAnim2StandInst_s* state);
void entityStatePinataAnim2StandNetSyncHandleAnim(entityBodyPinataInst_s* body, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
