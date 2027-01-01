#pragma once

// entity_scenecontrol_test_pinata_actorpadcontrol, native: the test pad control scene controller's functions (each
// marked with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_test/entity_scenecontrol_test_pinata/entity_scenecontrol_test_pinata_actorpadcontrol_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlTestPinataActorPadControlClassFuncGet();
scene::sceneControlObjInst_s* entitySceneControlTestPinataActorPadControl_meGetController();

// The pad control's debug settings (the guest's block at 0x83A58F24), this module's global (native only, unmarked).
entitySceneControlTestPinataActorPadControlSettings_s* entitySceneControlTestPinataActorPadControlGetSettings();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlTestPinataActorPadControlInstall();

}  // namespace detip::native::entity::scenecontrol
