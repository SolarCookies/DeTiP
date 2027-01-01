#pragma once

// entity pinata stand state, native (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand.cpp):
// a pinata stands, idles with its stand anims and picks its next state from the pad.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataStand_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataStandClassFuncGet();
int32_t entityStatePinataStand_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataStand_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataStand_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataStand_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataStand_meSetMode(entityStatePinataStandInst_s* state, actor::actorBodyInst_s* body, int32_t mode);
void meEntityStatePinataStandUpdateState(entityStatePinataStandInst_s* state, pad::padInfo_s* pad);
int32_t entityStatePinataStandInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataStandInst_s* state);

// Native only: the stand state's instance serialiser handed to the serialise module under its class node type (10000
// and the class id).
void entityStatePinataStandSerialiseInstall();

}  // namespace detip::native::entity
