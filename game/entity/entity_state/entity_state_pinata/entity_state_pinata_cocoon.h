#pragma once

// entity state pinata cocoon, native: the cocoon state (class 104), in which the pinata grows a cocoon accessory,
// scaled along a spline, until it breaks out or is broken out, synced to the other boxes (stage 1
// entity_state_pinata_cocoon.cpp and entity_state_pinata_cocoon_netsync.cpp).

#include <cstdint>

#include "game/actor/actor_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_state_pinata_cocoon.cpp
void entityStatePinataCocoon_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataCocoonClassFuncGet();
void entityStatePinataCocoon_meInstDestruct(obj::objInst_s* inst);
uint32_t entityStatePinataCocoon_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataCocoon_meAddCocoon(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor);
void entityStatePinataCocoon_meExplodeCocoon(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor);
uint32_t entityStatePinataCocoon_meScaleTick(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor, float instant);
int32_t entityStatePinataCocoonInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataCocoonInst_s* state);
int32_t entityStatePinataCocoon_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataCocoon_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t _entityStatePinataCocoonSetMode(entityStatePinataCocoonInst_s* state, int32_t mode);

// entity_state_pinata_cocoon_netsync.cpp
void entityStatePinataCocoonNetSyncSendMode(entityStatePinataCocoonInst_s* state, int32_t mode);

}  // namespace detip::native::entity
