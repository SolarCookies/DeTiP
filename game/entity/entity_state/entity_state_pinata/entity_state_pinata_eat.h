#pragma once

// entity state pinata eat, native: the eat state (class 77), an anim to stand state that keeps the pinata looking at
// what it eats (stage 1 entity_state_pinata_eat.cpp). The drink state shares its size and destructor.

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat/entity_state_pinata_eat_netsync.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityStatePinataEat_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataEatClassFuncGet();
int32_t entityStatePinataEat_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataEat_meInstDestruct(obj::objInst_s* inst);
void entityStatePinataEat_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataEat_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void meEntityStatePinataEatUpdateTarget(entityStatePinataEatInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);
int32_t entityStatePinataEatInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataEatInst_s* state);

}  // namespace detip::native::entity
