#pragma once

// entity state pinata fly path, native: the fly path state's class table (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_flypath.cpp). Its instance and parameters are the
// path state's (entity_state_pinata_path_types.h).

#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataFlyPathClassFuncGet();

}  // namespace detip::native::entity
