#pragma once

// entity state pinata fly, native: the fly state's functions (stage 1 entity_state_pinata_fly.cpp), each marked with
// its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_types.h"

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorMovementFlightModel_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

void entityStatePinataFly_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataFlyClassFuncGet();
void entityStatePinataFly_meSetMode(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, uint32_t mode);
int32_t entityStatePinataFly_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityStatePinataFly_meInstDestruct(obj::objInst_s* inst);
uint32_t entityStatePinataFly_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataFly_meProcessTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
void entityStatePinataFly_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad);
uint32_t entityStatePinataFly_meGetAnimationDataIndex(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, const stats::statsActorMovementFlightModel_s* flightModel, float currentSpeed, float wantedSpeed);
void entityStatePinataFly_meLoadAnim(entityBodyPinataInst_s* body, entityStatePinataFlyAnimData_s* animData);
uint32_t entityStatePinataFly_meGetStateFromTransition(entityStatePinataFlyInst_s* state, uint32_t transition);
void entityStatePinataFly_meAdjustVelocityForPhysics(entityStatePinataFlyInst_s* state, const stats::statsActorMovementFlightModel_s* physics, ml::mlVec* velocity);
void entityStatePinataFly_meUpdateCurrentAnimation(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, const stats::statsActorMovementFlightModel_s* flightModel, ml::mlVec* velocity);
void entityStatePinataFly_meGenerateVelocity(entityStatePinataFlyInst_s* state, pad::padInfo_s* pad, const stats::statsActorMovementFlightModel_s* physics, ml::mlVec* velocity);
int32_t entityStatePinataFlyAnimData_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyAnimData_s* animData);
int32_t entityStatePinataFlyInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyInst_s* state);
void entityStatePinataFlySerialiseInstall();  // native only

}  // namespace detip::native::entity
