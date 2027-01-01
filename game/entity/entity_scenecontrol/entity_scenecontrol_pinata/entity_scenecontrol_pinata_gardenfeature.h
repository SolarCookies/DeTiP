#pragma once

// entity_scenecontrol_pinata_gardenfeature, native: the pinata garden feature scene controller's functions (each marked
// with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenfeature_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataGardenFeatureClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The garden feature has no serialiser of its
// own.
void entitySceneControlPinataGardenFeatureInstall();

}  // namespace detip::native::entity::scenecontrol
