#pragma once

// pinataactor body, native: the functions of a pinata actor's body that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined.
//
// The pinata body class plugs into the native obj module: pinataactorBodyClassFuncGet fills its function table, the
// actor body's with the pinata body's slots over it, on its first call (the getter is handed to the class table with
// the other pinata actor classes').
//
// Not native: nothing of the stage 1 pinata body files is left out. pinataactorBodyNetSyncSetWantedStateTransition
// only keeps the transition for the next update and marks the actor dirty, so it is native; the update that sends it
// packs network bits elsewhere. The table's post anim update slot is _pinataactorBodyPostAnimUpdate (8238D7A0), which
// lies among the entity pinata body's functions and is pending.

#include <cstdint>

#include "game/pinataactor/pinataactor_body_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::pinataactor {

// pinataactor_body/pinataactor_body_anim_event.cpp
uint32_t pinataactorBodyAnimEventHandler(pinataactorBodyInst_s* body, obj::objMsg_s* msg);

// pinataactor_body/pinataactor_body_class.cpp
void pinataactorBody_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* pinataactorBodyClassFuncGet();
void pinataactorBodyClassFuncInit(pinataactorBodyFunc_s* funcs);
uint32_t pinataactorBodyNullGetMovePosRot(actor::actorBodyInst_s* body, void* a, void* b, void* c, void* d, void* e);  // native only: rex_Null (825CE718)

// pinataactor_body/pinataactor_body_flag.cpp
int32_t pinataactorBodyFlag_Serialise(serialise::serialiseStream_s* stream, uint8_t* flag);
uint8_t& pinataactorBodyFlag(pinataactorBodyInst_s* body, uint32_t flag);  // native only: a flag's byte by its id (the table at 0x82BF7DE8)

// pinataactor_body/pinataactor_body_inst.cpp
int32_t _pinataactorBodyInstConstruct(pinataactorBodyInst_s* body, const pinataactorBodyParams_s* params, int32_t fromStream);
void _pinataactorBodyInstDestruct(pinataactorBodyInst_s* body);
void pinataactorBodyUpdateActorBodyRadius(pinataactorBodyInst_s* body);
void pinataactorBody_meSendResidencyMessage(avatar::avatarInst_s* actor, uint32_t isResident);
void pinataactorBodyUpdateResidency(pinataactorBodyInst_s* body);
int32_t pinataactorBodyInst_Serialise(serialise::serialiseStream_s* stream, pinataactorBodyInst_s* body);

// pinataactor_body/pinataactor_body_message.cpp
uint32_t _pinataactorBodyMessageHandler(pinataactorBodyInst_s* body, obj::objMsg_s* msg);

// pinataactor_body/pinataactor_body_netsync.cpp
void pinataactorBodyNetSyncSetWantedStateTransition(pinataactorBodyInst_s* body, uint32_t transition);

// pinataactor_body/pinataactor_body_postanim.cpp
void _pinataactorBodyPostAnimBuild(actor::actorBodyInst_s* body);

// pinataactor_body/pinataactor_body_preanim.cpp
void _pinataactorBodyPreAnimUpdate(actor::actorBodyInst_s* body, pad::padInfo_s* pad);
void pinataactorBody_meUpdateTurnCounter(pinataactorBodyInst_s* body, const ml::mlMtx44* oldMtxInv);

// pinataactor_body/pinataactor_body_resolvehits.cpp
void pinataactorBodyResolveHitsConstruct(pinataactorBodyInst_s* body, const pinataactorBodyParams_s* params);
void pinataactorBodyResolveHitsSceneInsertionPushOut(pinataactorBodyInst_s* body);
void pinataactorBody_meInitialiseCylinders(pinataactorBodyInst_s* body);
void pinataactorBody_meDestroyCylinders(pinataactorBodyInst_s* body);
uint32_t pinataactorBody_mePushOutSphere(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor);
uint32_t _pinataactorBodyResolveHits(actor::actorBodyInst_s* body);
uint32_t pinataactorBody_meCylinderPushOut(avatar::avatarInst_s* actor, pinataactorBodyInst_s* body, ml::mlVec* pos, uint32_t* outHits);
uint32_t pinataactorBody_meAdjustForFloorNew(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor, const ml::mlVec* current, ml::mlVec* wanted, float radius, scene::sceneObjHitWorkspace_s* hit, ml::mlRot_s* rot, uint32_t forceUpdate);
uint32_t pinataactorBody_meAdjustForFloor(pinataactorBodyInst_s* body, avatar::avatarInst_s* actor, const ml::mlVec* current, ml::mlVec* wanted, float radius, float yOffset, scene::sceneObjHitWorkspace_s* hit);
uint32_t meAcceleratedVerticalHitTest(pinataactorBodyInst_s* body, app::appScene_s* scene, scene::sceneObjHitWorkspace_s* hit, ml::mlVec* from, ml::mlVec* to, float radius, uint32_t ignoreMask, uint32_t forceUpdate);
uint32_t pinataactorBody_meLoadBalancedFloorTest(pinataactorBodyInst_s* body, ml::mlVec* centre, float radius, float yOffset, app::appScene_s* scene, scene::sceneObjHitWorkspace_s* hit, uint32_t ignoreMask, uint32_t airborne, float* lastGoodHeight, uint32_t* lastGoodHeightIsValid, uint32_t forceUpdate);

// pinataactor_body/pinataactor_body_timeline.cpp
void pinataactorBodyTimeLineConstruct(pinataactorBodyInst_s* body, app::appScene_s* scene);

}  // namespace detip::native::pinataactor
