#pragma once

// entity_scenecontrol_pinata_play, native: the pinata play and profile shop load scene controllers' functions (each
// marked with its guest symbol where it is defined).

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_play_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

// The play class's getSize, which the leaderboards write class's table shares.
void entitySceneControlPinataPlay_meGetSize(obj::objSizeInfo_s* sizeInfo);

obj::objFunc_s* entitySceneControlPinataPlayClassFuncGet();
void entitySceneControlPinataProfileShopLoad_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entitySceneControlPinataProfileShopLoadClassFuncGet();

// The classes' getters handed to the class table (native only, unmarked). Neither class has a serialiser of its own.
void entitySceneControlPinataPlayInstall();

}  // namespace detip::native::entity::scenecontrol
