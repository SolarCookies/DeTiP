#pragma once

// entity state pinata drink, native: the drink state (class 78), an anim to stand state that keeps the pinata looking
// at what it drinks (stage 1 entity_state_pinata_drink.cpp), on the eat state's instance. The eat state's look at
// step sits in its file, as on the guest.

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_drink/entity_state_pinata_drink_netsync.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityStatePinataDrinkClassFuncGet();
int32_t entityStatePinataDrink_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataDrink_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataDrink_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void meEntityStatePinataDrinkUpdateTarget(entityStatePinataDrinkInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body);
void entityStatePinataEatSetLookAtFromTarget(entityStatePinataEatInst_s* state, avatar::avatarInst_s* target);

}  // namespace detip::native::entity
