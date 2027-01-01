#pragma once

// entity_scenecontrol_pinata_introvideo, native: the pinata intro video scene controller's functions (each marked with
// its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_introvideo_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataIntroVideoClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataIntroVideoInstall();

}  // namespace detip::native::entity::scenecontrol
