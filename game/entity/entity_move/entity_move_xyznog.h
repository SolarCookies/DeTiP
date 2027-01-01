#pragma once

// entity move xyznog, native: the move controller without gravity (class 15): the body's velocity steered towards its
// wanted velocity on all three axes (stage 1 game/entity/entity_move/entity_move_xyznog.cpp).

#include <cstdint>

#include "game/entity/entity_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::entity {

// The size getter the linker shares between the move classes (0x8220DAB0): a move controller and its parameters.
void actorMove_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityMoveXYZnoGClassFuncGet();
void entityMoveXYZnoG_meInstPreAnim(actor::actorMoveInst_s* move, pad::padInfo_s* pad);
void entityMoveXYZnoG_meInstPostAnim(actor::actorMoveInst_s* move);

}  // namespace detip::native::entity
