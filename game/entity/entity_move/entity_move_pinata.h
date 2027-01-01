#pragma once

// entity move pinata, native: the pinata's move controller (class 68): steering towards the wanted velocity, gravity
// and water, and the anim's move delta added to the body's position (stage 1 game/entity/entity_move/
// entity_move_pinata.cpp).

#include <cstdint>

#include "game/entity/entity_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityMovePinata_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityMovePinataClassFuncGet();
int32_t entityMovePinata_meInstConstruct(actor::actorMoveInst_s* move, const entityMovePinataParams_s* params, int32_t fromStream);
uint32_t entityMovePinata_meInstMessage(actor::actorMoveInst_s* move, obj::objMsg_s* msg);
void entityMovePinata_meInstPreAnim(actor::actorMoveInst_s* move, pad::padInfo_s* pad);
void entityMovePinata_meInstPostAnim(actor::actorMoveInst_s* move);
void entityMovePinata_meUpdateBodyMotion(entityMovePinataInst_s* move, actor::actorBodyInst_s* body);
int32_t entityMovePinataInst_Serialise(serialise::serialiseStream_s* stream, entityMovePinataInst_s* move);

// The pinata move controller's instance serialiser handed to the serialise module by its class node type (10068).
// Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityMoveSerialiseInstall();

}  // namespace detip::native::entity
