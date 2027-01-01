#pragma once

// entity state pinata walk path, native: the walk path state's class table (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_walkpath.cpp). Its instance and parameters are the
// path state's (entity_state_pinata_path_types.h).

#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataWalkPathClassFuncGet();

}  // namespace detip::native::entity
