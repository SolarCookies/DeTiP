#pragma once

// entity state pinata squash, native: the squash state's functions (entity_state_pinata_squash.cpp).

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_squash_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataSquash_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataSquashClassFuncGet();
int32_t entityStatePinataSquash_meInstConstruct(entityStatePinataSquashInst_s* state, const entityStatePinataSquashParams_s* params, int32_t fromStream);
void entityStatePinataSquash_meInstDestruct(entityStatePinataSquashInst_s* state);
void entityStatePinataSquash_meInstPreAnim(entityStatePinataSquashInst_s* state, pad::padInfo_s* pad);
void entityStatePinataSquash_meInstMessage(entityStatePinataSquashInst_s* state, obj::objMsg_s* msg);
void entityStatePinataSquash_meSetMode(entityStatePinataSquashInst_s* state, actor::actorBodyInst_s* body, uint32_t mode);
void entityStatePinataSquash_meUpdateSquashEffect(entityStatePinataSquashInst_s* state);
void entityStatePinataSquash_meUpdateState(entityStatePinataSquashInst_s* state, pad::padInfo_s* pad);
void entityStatePinataSquash_meSquashEffectApply(entityStatePinataSquashInst_s* state, const entityStatePinataSquashScaleEffect_s* effect, actor::actorBodyInst_s* body);
uint32_t entityStatePinataSquash_meSquashEffectGet(entityStatePinataSquashInst_s* state, uint32_t mode, entityStatePinataSquashScaleEffect_s* effect);
void entityStatePinataSquash_meCreateDustFx(entityStatePinataSquashInst_s* state);
int32_t entityStatePinataSquashInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashInst_s* state);
int32_t entityStatePinataSquashScaleEffectCore_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashScaleEffectCore_s* scaleEffectCore);
int32_t entityStatePinataSquashScaleEffect_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashScaleEffect_s* scaleEffect);
int32_t entityStatePinataSquashOwnParams_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashOwnParams_s* params);

}  // namespace detip::native::entity
