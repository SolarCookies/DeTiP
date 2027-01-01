#pragma once

// entity_scenecontrol_pinata_mate, native: the pinata mate scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataMateClassFuncGet();
uint32_t entitySceneControlPinataMateStartMinigame();
void entitySceneControlPinataMateCleanUp(entitySceneControlPinataMateInst_s* inst);
int32_t meIsMateFree(entitySceneControlPinataMateInst_s* inst, avatar::avatarInst_s* animal);
void meResetFlirtDelayTimer(float* timer);
int32_t entitySceneControlPinataMateInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataMateInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataMateInstall();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

void entitySceneControlPinataMateParamsSet(obj::objParams_s* params, avatar::avatarInst_s* animal, avatar::avatarInst_s* mate, uint8_t flag);

}  // namespace detip::native::entity

namespace detip::native::support {

avatar::avatarInst_s* supportPinataSceneMateControllerGetActor(const scene::sceneControlObjInst_s* controller, uint32_t which);

}  // namespace detip::native::support
