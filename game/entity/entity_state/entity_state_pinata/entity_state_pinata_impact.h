#pragma once

// entity state pinata impact, native: the impact state's functions (stage 1 entity_state_pinata_impact.cpp), each
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataImpact_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataImpactClassFuncGet();
int32_t entityStatePinataImpact_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataImpact_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataImpact_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataImpact_meUpdateImpactEffect(entityStatePinataImpactInst_s* state);
void entityStatePinataImpact_meImpactEffectApply(entityStatePinataImpactInst_s* state);
uint32_t entityStatePinataImpactNetSyncGetUpdateSize(const obj::objInst_s* inst);
void entityStatePinataImpactNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityStatePinataImpactNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityStatePinataImpactNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t entityStatePinataImpactNetSyncGetUpdateParamsSize(const obj::objNetSyncCreateParams_s* params);  // native only
int32_t entityStatePinataImpactInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataImpactInst_s* state);
int32_t entityStatePinataImpactParamsOwn_Serialise(serialise::serialiseStream_s* stream, entityStatePinataImpactParamsOwn_s* paramsOwn);
void meEntityStatePinataImpactSetMode(entityStatePinataImpactInst_s* state, entityBodyPinataInst_s* body, uint32_t mode);
void entityStatePinataImpact_meCreateDustFx(entityStatePinataImpactInst_s* state, avatar::avatarInst_s* actor);
void entityStatePinataImpactSerialiseInstall();  // native only

}  // namespace detip::native::entity
