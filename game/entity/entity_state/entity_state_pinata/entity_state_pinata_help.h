#pragma once

// entity state pinata help, native: the help state's functions (entity_state_pinata_help.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_help_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataHelp_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataHelpClassFuncGet();
void entityStatePinataHelp_meSetMode(entityStatePinataHelpInst_s* state, uint32_t mode);
int32_t entityStatePinataHelp_meInstConstruct(entityStatePinataHelpInst_s* state, const entityStatePinataHelpParams_s* params, int32_t fromStream);
void entityStatePinataHelp_meInstPreAnim(entityStatePinataHelpInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataHelp_meInstMessage(entityStatePinataHelpInst_s* state, obj::objMsg_s* msg);
void entityStatePinataHelp_meUpdateAnimation(entityStatePinataHelpInst_s* state);
int32_t entityStatePinataHelpParamsMiddleAnimations_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHelpParamsMiddleAnimations_s* paramsMiddleAnimations);
int32_t entityStatePinataHelpInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHelpInst_s* state);

}  // namespace detip::native::entity
