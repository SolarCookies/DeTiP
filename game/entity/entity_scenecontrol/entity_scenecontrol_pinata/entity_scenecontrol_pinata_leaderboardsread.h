#pragma once

// entity_scenecontrol_pinata_leaderboardsread, native: the pinata leaderboards read scene controller's functions
// (each marked with its guest symbol where it is defined). Its instance is the scene controller's own.

#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataLeaderboardsReadClassFuncGet();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataLeaderboardsReadInstall();

}  // namespace detip::native::entity::scenecontrol
