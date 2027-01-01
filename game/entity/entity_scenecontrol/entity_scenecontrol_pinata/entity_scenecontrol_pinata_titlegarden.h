#pragma once

// entity_scenecontrol_pinata_titlegarden, native: the title garden scene controller's functions (each marked with its
// guest symbol where it is defined; the ones only its class table reaches are file local).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_titlegarden_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataTitleGardenClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The title garden saves nothing of its own.
void entitySceneControlPinataTitleGardenInstall();

}  // namespace detip::native::entity::scenecontrol
