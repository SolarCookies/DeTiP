#pragma once

// entity_scenecontrol_pinata_subgarden, native: the pinata sub garden scene controller's functions (each marked with
// its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataSubGardenClassFuncGet();
void entitySceneControlPinataSubGarden_meAlterCursorAStarAffect(entitySceneControlPinataSubGardenInst_s* inst);
void entitySceneControlPinataSubGarden_meSetSubGardenCursorInitialState(entitySceneControlPinataSubGardenInst_s* inst);
void entitySceneControlPinataSubGarden_meSetMainGardenCursorReturnState(entitySceneControlPinataSubGardenInst_s* inst);
void entitySceneControlPinataSubGarden_meYoinkAvatar(avatar::avatarInst_s* avatar);
void entitySceneControlPinataSubGarden_meRestoreMainGardenCursor(entitySceneControlPinataSubGardenInst_s* inst);

// The class's getter handed to the class table (native only, unmarked). The sub garden has no serialiser of its own.
void entitySceneControlPinataSubGardenInstall();

}  // namespace detip::native::entity::scenecontrol
