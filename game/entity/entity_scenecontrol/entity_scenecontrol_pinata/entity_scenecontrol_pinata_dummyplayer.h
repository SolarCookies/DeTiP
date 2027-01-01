#pragma once

// entity_scenecontrol_pinata_dummyplayer, native: the pinata dummy player scene controller's functions (each marked
// with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dummyplayer_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataDummyPlayerClassFuncGet();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataDummyPlayerInstall();

}  // namespace detip::native::entity::scenecontrol
