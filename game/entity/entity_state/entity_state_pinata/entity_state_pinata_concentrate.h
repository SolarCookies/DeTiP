#pragma once

// entity state pinata concentrate, native: the concentrate state's functions (entity_state_pinata_concentrate.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_concentrate_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataConcentrate_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataConcentrateClassFuncGet();
void entityStatePinataConcentrate_meSetMode(entityStatePinataConcentrateInst_s* state, uint32_t mode);
int32_t entityStatePinataConcentrate_meInstConstruct(entityStatePinataConcentrateInst_s* state, const entityStatePinataConcentrateParams_s* params, int32_t fromStream);
void entityStatePinataConcentrate_meInstDestruct(entityStatePinataConcentrateInst_s* state);
void entityStatePinataConcentrate_meInstPreAnim(entityStatePinataConcentrateInst_s* state, pad::padInfo_s* pad);
void entityStatePinataConcentrate_meUpdateAnimation(entityStatePinataConcentrateInst_s* state, entityBodyPinataInst_s* body);
uint32_t entityStatePinataConcentrate_meInstMessage(entityStatePinataConcentrateInst_s* state, obj::objMsg_s* msg);
uint32_t entityStatePinataConcentrate_meAnimIsAtEnd(avatar::avatarInst_s* avatar);
int32_t entityStatePinataConcentrateInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataConcentrateInst_s* state);

}  // namespace detip::native::entity
