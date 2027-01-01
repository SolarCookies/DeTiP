#pragma once

// entity_scenecontrol_pinata_camerasystem, native: the pinata camera system scene controller's functions (each marked
// with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_camerasystem_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataCameraSystemClassFuncGet();
int32_t entitySceneControlPinataCameraSystemInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataCameraSystemInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataCameraSystemInstall();

}  // namespace detip::native::entity::scenecontrol
