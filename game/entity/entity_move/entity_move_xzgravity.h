#pragma once

// entity move xzgravity, native: the move controller that steers the body on the ground plane and lets gravity pull it
// down (class 14; stage 1 game/entity/entity_move/entity_move_xzgravity.cpp).

#include <cstdint>

#include "game/entity/entity_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::entity {

obj::objFunc_s* entityMoveXZGravityClassFuncGet();
void entityMoveXZGravity_meInstPreAnim(actor::actorMoveInst_s* move, pad::padInfo_s* pad);
void entityMoveXZGravity_meInstPostAnim(actor::actorMoveInst_s* move);

}  // namespace detip::native::entity
