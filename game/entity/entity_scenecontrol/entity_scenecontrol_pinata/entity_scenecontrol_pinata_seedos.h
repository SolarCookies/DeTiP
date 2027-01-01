#pragma once

// entity_scenecontrol_pinata_seedos, native: the pinata Seedos scene controller's functions other files call (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataSeedosClassFuncGet();
int32_t entitySceneControlPinataSeedosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosInstRuntime_s* runtime);
int32_t entitySceneControlPinataSeedosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosWorkspace_s* workspace);
uint32_t entitySceneControlPinataSeedosGetInsideGardenStrategy(const garden::gardenMain_s* garden);
void entitySceneControlPinataSeedosHasGotHome(avatar::avatarInst_s* avatar);
void entitySceneControlPinataSeedos_meWarpSeedosToSpawnPoint(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataSeedosGetSeedsThisHit(const garden::gardenMain_s* garden, int32_t hitType);
int32_t entitySceneControlPinataSeedosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataSeedosInstall();

}  // namespace detip::native::entity::scenecontrol
