#pragma once

// entity state pinata groom, native (stage 2): the groom state (class 101), an anim to stand state with an anim label
// of its own for a body under water. Its instance is the anim to stand state's; its parameters add the label
// (entityStatePinataGroom meGetSize, 82420A20: 232 and 368 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::entity {

// entityStatePinataGroomParams_s: what a groom state is made from (368 bytes on the guest).
struct entityStatePinataGroomParams_s {
  entityStatePinataAnim2StandParams_s anim2Stand;  // +0x000 (336 bytes)
  char altAnimLabel[kAnim2StandLabelSize];         // +0x150 the label used while the body is under water
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataGroomParams_s) == 368);
#endif

}  // namespace detip::native::entity
