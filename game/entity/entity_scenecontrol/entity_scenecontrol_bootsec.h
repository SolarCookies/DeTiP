#pragma once

// entity_scenecontrol_bootsec, native: the boot sector scene controller's functions (each marked with its guest symbol
// where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_bootsec_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlBootSecClassFuncGet();
int32_t entitySceneControlBootSecInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlBootSecInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlBootSecInstall();

}  // namespace detip::native::entity::scenecontrol
