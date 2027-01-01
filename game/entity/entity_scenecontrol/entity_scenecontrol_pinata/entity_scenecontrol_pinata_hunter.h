#pragma once

// entity_scenecontrol_pinata_hunter, native: the pinata hunter scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataHunterClassFuncGet();
int32_t entitySceneControlPinataHunterInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHunterInst_s* inst);
int32_t entitySceneControlPinataHunterWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHunterWorkspace_s* workspace);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataHunterInstall();

}  // namespace detip::native::entity::scenecontrol
