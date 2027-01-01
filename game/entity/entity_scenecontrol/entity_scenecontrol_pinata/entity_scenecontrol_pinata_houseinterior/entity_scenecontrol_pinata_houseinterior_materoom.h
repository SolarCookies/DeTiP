#pragma once

// entity_scenecontrol_pinata_houseinterior_materoom, native: the pinata house interior mate room scene controller's
// functions (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_materoom_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataHouseInteriorMateRoomClassFuncGet();
int32_t entitySceneControlPinataHouseInteriorMateRoomInstMate_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHouseInteriorMateRoomInstMate_s* mate);
int32_t entitySceneControlPinataHouseInteriorMateRoomInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHouseInteriorMateRoomInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataHouseInteriorMateRoomInstall();

}  // namespace detip::native::entity::scenecontrol
