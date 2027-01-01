#pragma once

// entity_scenecontrol_pinata_tinker, native: the pinata tinker scene controller's functions, and the two sub garden
// leave functions the source map puts in the same file (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataTinkerClassFuncGet();
avatar::avatarInst_s* entitySceneControlPinataTinkerGetNextAvatarToTinker(garden::gardenMain_s* garden, uint32_t* job, uint32_t* wasCurrent);
void entitySceneControlTinkerAddToHeadOfTinkerList(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar, uint32_t job, uint32_t current);
int32_t entitySceneControlTinkerTrappedHandler(garden::gardenMain_s* garden);
void entitySceneControlPinataTinker_meSetSubState(entitySceneControlPinataTinkerInst_s* inst, int32_t subState);
void entitySceneControlPinataTinker_meRemoveFromTinkerList(entitySceneControlPinataTinkerInst_s* inst, avatar::avatarInst_s* avatar);
void entitySceneControlPinataTinker_meShowTinker(entitySceneControlPinataTinkerInst_s* inst);
void entitySceneControlPinataTinker_meHandleInterrupts(entitySceneControlPinataTinkerInst_s* inst);
void entitySceneControlPinataTinker_meInitTinkerSpeechbank(avatar::avatarInst_s* avatar);
void entitySceneControlPinataTinker_meCreateTinker(entitySceneControlPinataTinkerInst_s* inst);
int32_t entitySceneControlPinataTinkerInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataTinkerInst_s* inst);
int32_t entitySceneControlPinataTinkerWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataTinkerWorkspace_s* workspace);

// The sub garden's leave (names proposed; a sub garden controller's).
void entitySceneControlPinataSubGarden_meLeaveCallback(scene::sceneControlObjInst_s* inst, uint32_t unused, uint32_t cancelled);
void entitySceneControlPinataSubGarden_meLeave(scene::sceneControlObjInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataTinkerInstall();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity::scenecontrol {

// The fields the animals' strategies and the crates read in place (their pending headers declare them by these names):
// his actor, the avatar he works on, the jobs queued and the tag a crate went home with.
avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(const entitySceneControlPinataTinkerInst_s* inst);
avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(scene::sceneControlObjInst_s* tinker);
avatar::avatarInst_s* entitySceneControlPinataTinkerGetTarget(scene::sceneControlObjInst_s* tinker);
uint16_t entitySceneControlPinataTinkerGetQueued(scene::sceneControlObjInst_s* tinker);
int32_t* entitySceneControlPinataTinkerGetSentTag(entitySceneControlPinataTinkerInst_s* tinker);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The same fields under the other strategies' names: his actor, the marked avatars' count, whether a job is under way,
// the kind of tinkering the player chose, whether he is busy, his work time and the last upgrade he handed out.
avatar::avatarInst_s* entitySceneControlPinataTinkerGetHelper(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
uint16_t entitySceneControlPinataTinkerGetMarkedCount(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
uint32_t entitySceneControlPinataTinkerGetJob(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
uint32_t entitySceneControlPinataTinkerGetKind(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
uint32_t* entitySceneControlPinataTinkerGetBusy(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
float entitySceneControlPinataTinkerGetWorkTime(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker);
int32_t entitySceneControlPinataTinkerGetLastDinoBoneTinkered(const scene::sceneControlObjInst_s* tinker);

}  // namespace detip::native::entity
