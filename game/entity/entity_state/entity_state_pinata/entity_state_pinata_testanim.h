#pragma once

// entity state pinata test anim, native: the test anim state's functions (entity_state_pinata_testanim.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_testanim_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataTestAnim_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataTestAnimClassFuncGet();
void entityStatePinataTestAnim_meSetMode(entityStatePinataTestAnimInst_s* state, actor::actorBodyInst_s* body, uint32_t mode);
int32_t entityStatePinataTestAnim_meInstConstruct(entityStatePinataTestAnimInst_s* state, const entityStatePinataTestAnimParams_s* params, int32_t fromStream);
void entityStatePinataTestAnim_meInstDestruct(entityStatePinataTestAnimInst_s* state);
void entityStatePinataTestAnim_meInstPreAnim(entityStatePinataTestAnimInst_s* state, pad::padInfo_s* pad);
void entityStatePinataTestAnim_meInstMessage(entityStatePinataTestAnimInst_s* state, obj::objMsg_s* msg);
void entityStatePinataTestAnim_meGenerateWantedRotation(entityStatePinataTestAnimInst_s* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad);
void entityStatePinataTestAnim_meProcessTransitionMsg(entityStatePinataTestAnimInst_s* state, entityMsgStateTransition_s* msg);
int32_t entityStatePinataTestAnimInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTestAnimInst_s* state);
void entityStatePinataTestAnim_meUpdateSettings(entityStatePinataTestAnimInst_s* state);
int32_t entityStatePinataTestAnimSettings_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTestAnimSettings_s* settings);

}  // namespace detip::native::entity
