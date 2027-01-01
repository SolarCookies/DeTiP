#pragma once

// entity_scenecontrol_pinata_challenges, native: the pinata challenges scene controller's functions other modules
// call (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataChallengesClassFuncGet();
int32_t entitySceneControlPinataChallengesWorkspace_Serialise(serialise::serialiseStream_s* stream, Ptr<entitySceneControlPinataChallengesRuntime_s>* workspace);
int32_t entitySceneControlPinataChallengesInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesInst_s* inst);
uint32_t entitySceneControlPinataChallengesPinataReturnedFromParty(entitySceneControlPinataChallengesRuntime_s* context, avatar::avatarInst_s* pinata);
void entitySceneControlPinataChallengesShowMap(entitySceneControlPinataChallengesRuntime_s* context, void* parent);
void entitySceneControlPinataChallengesCrateCreated(avatar::avatarInst_s* crate);
int32_t challengeDestination_Serialise(serialise::serialiseStream_s* stream, challengeDestination_s* destination);
void entitySceneControlPinataChallengesSendFactoryCrate(entitySceneControlPinataChallengesRuntime_s* context);
void meShowCrateResult(entitySceneControlPinataChallengesRuntime_s* context, void* owner, uint32_t user);
int32_t entitySceneControlPinataChallengesRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesRuntime_s* runtime);

// The challenges controller (the guest word at 0x83DBDBE4), null when there is none (native only, unmarked).
entitySceneControlPinataChallengesInst_s* entitySceneControlPinataChallengesGetController();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataChallengesInstall();

}  // namespace detip::native::entity::scenecontrol
