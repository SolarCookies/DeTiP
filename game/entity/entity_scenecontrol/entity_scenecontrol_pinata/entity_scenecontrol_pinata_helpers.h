#pragma once

// entity_scenecontrol_pinata_helpers, native: the pinata helpers scene controller's functions other files call (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataHelpersClassFuncGet();
void entitySceneControlPinataHelperArrivedAtVillage(entitySceneControlPinataHelpersInst_s* inst, entitySceneControlPinataHelpersHelperTypeData_s* type, avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataHelpersIndividualData_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersIndividualData_s* data);
int32_t entitySceneControlPinataHelpersWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersWorkspace_s* workspace);
int32_t entitySceneControlPinataHelpersHelperTypeList_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersHelperTypeList_s* lists);
int32_t entitySceneControlPinataHelpersInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersInst_s* inst);
int32_t entitySceneControlPinataHelpersHelperTypeData_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersHelperTypeData_s* data);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataHelpersInstall();

}  // namespace detip::native::entity::scenecontrol
