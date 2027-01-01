#pragma once

// entity_scenecontrol_pinata_fightaudience, native: the pinata fight audience scene controller's functions other files
// call (each marked with its guest symbol where it is defined); the rest are its own.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataFightAudienceClassFuncGet();
int32_t fightAudienceUnit_Serialise(serialise::serialiseStream_s* stream, fightAudienceUnit_s* unit);
int32_t entitySceneControlPinataFightAudienceInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFightAudienceInst_s* inst);

// meSetMode (sub_823CEBC0) and meCleanUp (sub_823D0068), which the fight calls, by their class's name.
void entitySceneControlPinataFightAudience_meSetMode(entitySceneControlPinataFightAudienceInst_s* inst, int32_t mode);
void entitySceneControlPinataFightAudience_meCleanUp(entitySceneControlPinataFightAudienceInst_s* inst);

// meAcceptInvite(inst, actor) (sub_823CFCB8): a member that accepted the audience's invite taken over and sent to its
// place; the protect baby strategy calls it.
uint32_t meAcceptInvite(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor);

// meRegisterAudienceMember(inst, actor) (sub_823CEFC8): the actor joins the side it picks, when the stage has a place
// for it; the protect baby strategy calls it.
void meRegisterAudienceMember(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor);

// The audience's getter handed to the class table and its serialiser to the serialise tree (native only, unmarked).
void entitySceneControlPinataFightAudienceInstall();

}  // namespace detip::native::entity::scenecontrol
