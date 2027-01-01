#pragma once

// entity_scenecontrol_pinata_stork, native: the pinata stork scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataStorkClassFuncGet();
int32_t entitySceneControlPinataStorkRequestEggDelivery(garden::gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* parent, const obj::gameIdComplete_s* parentId, const obj::gameIdComplete_s* otherParentId, uint32_t variantFlag, int32_t variant, uint32_t flag, int32_t babyTag);
uint32_t entitySceneControlPinataStorkGetNextDelivery(garden::gardenMain_s* garden);
void entitySceneControlPinataStork_meCreateEgg(entitySceneControlPinataStorkInst_s* inst);
void entitySceneControlPinataStorkAtHomeInit(avatar::avatarInst_s* avatar);
void entitySceneControlPinataStork_meCheckForEggsHatching(entitySceneControlPinataStorkInst_s* inst, avatar::avatarInst_s* avatar);
void entitySceneControlPinataStork_meCheckDeliveriesForRemovedAvatar(entitySceneControlPinataStorkInst_s* inst, avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataStorkInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkInst_s* inst);
int32_t entitySceneControlPinataStorkDelivery_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkDelivery_s* delivery);
int32_t entitySceneControlPinataStorkWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStorkWorkspace_s* workspace);

// The stork controller while there is one (the guest word at 0x83DBE09C, which the fence reads too): set by the
// controller's constructor, cleared by its destructor. Native only, unmarked.
entitySceneControlPinataStorkInst_s*& entitySceneControlPinataStorkController();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataStorkInstall();

}  // namespace detip::native::entity::scenecontrol
