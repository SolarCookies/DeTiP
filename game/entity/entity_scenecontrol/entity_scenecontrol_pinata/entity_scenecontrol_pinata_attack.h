#pragma once

// entity_scenecontrol_pinata_attack, native: the pinata attack scene controller's functions other files call (each
// marked with its guest symbol where it is defined). The rest of the class is file local.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_attack_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataAttackClassFuncGet();
int32_t entitySceneControlPinataAttackFighter_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAttackFighter_s* fighter);
int32_t entitySceneControlPinataAttackInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAttackInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataAttackInstall();

}  // namespace detip::native::entity::scenecontrol
