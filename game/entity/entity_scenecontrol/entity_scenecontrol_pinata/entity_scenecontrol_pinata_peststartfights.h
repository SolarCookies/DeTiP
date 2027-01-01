#pragma once

// entity_scenecontrol_pinata_peststartfights, native: the pinata pest start fights scene controller's functions (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_peststartfights_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataPestStartFightsClassFuncGet();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataPestStartFightsInstall();

}  // namespace detip::native::entity::scenecontrol
