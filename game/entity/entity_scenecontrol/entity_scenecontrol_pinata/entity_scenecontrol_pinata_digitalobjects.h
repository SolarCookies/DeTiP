#pragma once

// entity_scenecontrol_pinata_digitalobjects, native: the pinata digital objects scene controller's functions (each
// marked with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataDigitalObjectsClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataDigitalObjectsInstall();

}  // namespace detip::native::entity::scenecontrol
