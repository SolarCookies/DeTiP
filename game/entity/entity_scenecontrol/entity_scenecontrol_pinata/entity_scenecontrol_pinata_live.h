#pragma once

// entity_scenecontrol_pinata_live, native: the pinata live scene controller's functions (each marked with its guest
// symbol where it is defined). Its instance and parameters are the scene controller's own (160 and 208 bytes on the
// guest).

#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataLiveClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataLiveInstall();

}  // namespace detip::native::entity::scenecontrol
