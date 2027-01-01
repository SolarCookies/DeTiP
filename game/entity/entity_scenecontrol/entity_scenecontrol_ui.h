#pragma once

// entity_scenecontrol_ui, native: the ui scene controller's functions (each marked with its guest symbol where it is
// defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_ui_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlUIClassFuncGet();
int32_t entitySceneControlUIInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlUIInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlUIInstall();

}  // namespace detip::native::entity::scenecontrol
