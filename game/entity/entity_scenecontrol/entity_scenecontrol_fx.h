#pragma once

// entity_scenecontrol_fx, native: the fx scene controller's functions (each marked with its guest symbol where it is
// defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_fx_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlFxClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlFxInstall();

}  // namespace detip::native::entity::scenecontrol
