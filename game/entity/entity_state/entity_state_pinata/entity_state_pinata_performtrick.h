#pragma once

// entity state pinata perform trick, native: the perform trick state's functions
// (entity_state_pinata_performtrick.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataPerformTrick_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataPerformTrickClassFuncGet();
int32_t entityStatePinataPerformTrick_meInstConstruct(entityStatePinataPerformTrickInst_s* state, const entityStatePinataPerformTrickParams_s* params, int32_t fromStream);
void entityStatePinataPerformTrick_meInstDestruct(entityStatePinataPerformTrickInst_s* state);
void entityStatePinataPerformTrick_meInstMessage(entityStatePinataPerformTrickInst_s* state, obj::objMsg_s* msg);
void entityStatePinataPerformTrick_meProcessTransitionMsg(entityStatePinataPerformTrickInst_s* state, entityMsgStateTransition_s* msg);
void entityStatePinataPerformTrick_meTickCutscene(entityStatePinataPerformTrickInst_s* state);
void entityStatePinataPerformTrick_meCleanupCutscene(entityStatePinataPerformTrickInst_s* state);
void entityStatePinataPerformTrickInstSendTrickId(avatar::avatarInst_s* actor, uint32_t trick);
int32_t entityStatePinataPerformTrickInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPerformTrickInst_s* state);
void entityStatePinataPerformTrick_meInstPreAnim(entityStatePinataPerformTrickInst_s* state);

}  // namespace detip::native::entity
