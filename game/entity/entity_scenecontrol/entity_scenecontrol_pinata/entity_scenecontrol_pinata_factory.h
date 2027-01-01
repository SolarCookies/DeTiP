#pragma once

// entity_scenecontrol_pinata_factory, native: the pinata factory scene controller's functions (each marked with its
// guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataFactoryClassFuncGet();
obj::objParams_s* entitySceneControlPinataFactoryGetParams(entitySceneControlPinataFactoryInst_s* inst, uint32_t id);
obj::objInst_s* entitySceneControlPinataFactoryAddNewObject(entitySceneControlPinataFactoryInst_s* factory, obj::objParams_s* params, uint32_t id);
int32_t entitySceneControlPinataFactoryInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFactoryInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataFactoryInstall();

}  // namespace detip::native::entity::scenecontrol
