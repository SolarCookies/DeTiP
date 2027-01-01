#pragma once

// entity_scenecontrol_pinata_leaderboardswrite, native: the pinata leaderboards write scene controller's functions
// (each marked with its guest symbol where it is defined). Its instance is the scene controller's own.

#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataLeaderboardsWriteClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataLeaderboardsWriteInstall();

}  // namespace detip::native::entity::scenecontrol
