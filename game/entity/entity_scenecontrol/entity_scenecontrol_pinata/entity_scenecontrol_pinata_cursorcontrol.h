#pragma once

// entity_scenecontrol_pinata_cursorcontrol, native: the pinata cursor control scene controller's functions (each
// marked with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_cursorcontrol_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

// The class's getSize, which the leaderboards read class's table shares.
void entitySceneControlPinataCursorControl_meGetSize(obj::objSizeInfo_s* sizeInfo);

obj::objFunc_s* entitySceneControlPinataCursorControlClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataCursorControlInstall();

}  // namespace detip::native::entity::scenecontrol
