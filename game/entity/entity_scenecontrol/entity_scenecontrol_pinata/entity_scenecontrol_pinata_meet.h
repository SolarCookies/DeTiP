#pragma once

// entity_scenecontrol_pinata_meet, native: the pinata meet scene controller's functions (each marked with its guest
// symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_meet_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataMeetClassFuncGet();
void meClearMeetPending(void* data);
void entitySceneControlPinataMeet_meEndMeeting(entitySceneControlPinataMeetInst_s* inst, uint32_t index);
void entitySceneControlPinataMeet_meTurnToFaceActor(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target);
void meEntitySceneControlPinataMeetYoinkAvatar(entitySceneControlPinataMeetInst_s* inst, avatar::avatarInst_s* avatar);
void entitySceneControlPinataMeet_meTickAnimal(entitySceneControlPinataMeetInst_s* inst, uint32_t index, uint32_t* finished);
int32_t entitySceneControlPinataMeetInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataMeetInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataMeetInstall();

}  // namespace detip::native::entity::scenecontrol
