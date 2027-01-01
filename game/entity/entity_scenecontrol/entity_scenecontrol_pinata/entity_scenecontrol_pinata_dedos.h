#pragma once

// entity_scenecontrol_pinata_dedos, native: the pinata Dedos scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataDedosClassFuncGet();
void entitySceneControlPinataDedosArrivedHome(avatar::avatarInst_s* avatar);
void entitySceneControlPinataDedosSetAbilities(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataDedosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosInstRuntime_s* runtime);
int32_t entitySceneControlPinataDedosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosInst_s* inst);
int32_t entitySceneControlPinataDedosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosWorkspace_s* workspace);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataDedosInstall();

}  // namespace detip::native::entity::scenecontrol
