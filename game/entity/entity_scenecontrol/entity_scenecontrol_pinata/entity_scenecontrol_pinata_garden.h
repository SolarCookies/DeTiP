#pragma once

// entity_scenecontrol_pinata_garden, native: the pinata garden scene controller's functions (each marked with its
// guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataGardenClassFuncGet();
int32_t entitySceneControlPinataGardenInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataGardenInst_s* inst);
void entitySceneControlPinataGarden_meInstMessage(entitySceneControlPinataGardenInst_s* inst, obj::objMsg_s* msg);
void entitySceneControlPinataGarden_meInstTick(entitySceneControlPinataGardenInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataGardenInstall();

}  // namespace detip::native::entity::scenecontrol
