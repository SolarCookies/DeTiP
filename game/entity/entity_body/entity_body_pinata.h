#pragma once

// entity body pinata, native: the pinata body class (stage 1 game/entity/entity_body/entity_body_pinata.cpp): its
// table, construction, messages, movement speeds, turning circle, land target and save. Each function is marked with its
// guest symbol where it is defined.
//
// The class plugs into the native obj module: entityBodyPinataClassFuncGet fills its function table (the actor body's
// with the pinata's slots over it) on its first call.

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_pinata_target.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::obj {

struct objFunc_s;
struct objMsg_s;
struct objSizeInfo_s;

}  // namespace detip::native::obj

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::scene {

struct scenePinataTargetWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorMovementAnimSpeeds_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

// entity_body_pinata.cpp
void entityBodyPinata_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityBodyPinataClassFuncGet();
void entityBodyPinataClassFuncInit(entityBodyPinataFunc_s* funcs);
int32_t entityBodyPinata_meInstConstruct(entityBodyPinataInst_s* body, const entityBodyPinataParams_s* params);
uint32_t _entityBodyPinataMessageHandler(entityBodyPinataInst_s* body, obj::objMsg_s* msg);
void entityBodyPinata_meInstDestruct(entityBodyPinataInst_s* body);
void entityBodyPinata_meSceneRemove(app::appScene_s* scene, avatar::avatarInst_s* actor);
void _entityBodyPinataPreAnimUpdate(actor::actorBodyInst_s* actorBody, pad::padInfo_s* pad);
void _entityBodyPinataPostAnimBuild(actor::actorBodyInst_s* actorBody);
float _entityBodyPinataGetOccupancyRadius(actor::actorBodyInst_s* actorBody, ml::mlVec* position);
float entityBodyPinataGetStandSpaceForFreespace(entityBodyPinataInst_s* body);
float entityBodyPinataGetSlowestSpeed(entityBodyPinataInst_s* body);
float entityBodyPinataGetSpeedModifier(entityBodyPinataInst_s* body);
void entityBodyPinataSetDefaultTurningCircleRadius(entityBodyPinataInst_s* body);
void entityBodyPinataUpdateTurningCircleRadius(entityBodyPinataInst_s* body, uint32_t movementType, uint32_t style, uint32_t slowestStyle, float animSpeed);
void entityBodyPinataGetMovementAnimSpeeds(entityBodyPinataInst_s* body, uint32_t movementType, int32_t style, uint32_t isPlayerControlled, float* minAnimSpeed, float* maxAnimSpeed);
void entityBodyPinata_meOnSceneInsert(entityBodyPinataInst_s* body, app::appScene_s* scene);
float entityBodyPinataGetMaxFlySpeed(entityBodyPinataInst_s* body);
uint32_t entityBodyPinataIsUnhappyEnoughToLeave(entityBodyPinataInst_s* body);
void entityBodyPinata_meSetMovementAnimSpeeds(stats::statsActorMovementAnimSpeeds_s* speeds, int32_t movementType, uint32_t style, float minAnimSpeed, float maxAnimSpeed);
void entityBodyPinata_meGetMovementAnimSpeeds(const stats::statsActorMovementAnimSpeeds_s* speeds, int32_t style, float* minAnimSpeed, float* maxAnimSpeed, uint32_t movementType);
void entityBodyPinataSetLandTarget(entityBodyPinataInst_s* body, const scene::scenePinataTargetHandle_s* target);
void entityBodyPinataNoFlyPeriodBegin(entityBodyPinataInst_s* body);
uint32_t scenePinataTargetGroupHandleValidate(scene::scenePinataTargetWorkspace_s* workspace, scene::scenePinataTargetHandle_s* handle);
int32_t entityBodyPinataInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataInst_s* body);
int32_t statsActorMovementAnimSpeeds_Serialise(serialise::serialiseStream_s* stream, stats::statsActorMovementAnimSpeeds_s* speeds);

}  // namespace detip::native::entity
