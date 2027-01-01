#pragma once

// entity_scenecontrol_pinata_builder, native: the pinata builder scene controller's functions (each marked with its
// guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataBuilderClassFuncGet();
void entitySceneControlPinataBuilderArrivedAtGreasySpoon(avatar::avatarInst_s* avatar);
void entitySceneControlPinataBuilderLeftBuildingSite(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar);
void entitySceneControlPinataBuilder_meSetSubState(entitySceneControlPinataBuilderInst_s* inst, int32_t subState);
int32_t entitySceneControlPinataBuilderInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataBuilderInst_s* inst);
int32_t entitySceneControlPinataBuilderWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataBuilderWorkspace_s* workspace);

// The builder called back to a house he no longer knows of (native only, unmarked): a mod's building site that waited for
// its mod while the garden was played without it (docs/native_tags.md 3.6).
void entitySceneControlPinataBuilderCallBack(garden::gardenMain_s* garden, avatar::avatarInst_s* house);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataBuilderInstall();

}  // namespace detip::native::entity::scenecontrol
