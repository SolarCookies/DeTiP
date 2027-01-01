#pragma once

// avatar, native: the functions of the avatar code that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::game {

struct gameIdComplete_s;  // an object's id across boxes (pinatajuice_types.h until the game module is native)

}  // namespace detip::native::game

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (pinatajuice_types.h)

}  // namespace detip::native::pinatajuice

namespace detip::native::avatar {

using serialise::serialiseStream_s;

// [part anim: avatar_anim.cpp, avatar_anim/, avatar_expression.cpp, avatar_skeleton.cpp, avatar_lookat.cpp]
// avatar_anim.cpp
uint32_t* avatarAnimRemoteMoveDataOff();  // native only: the switch that keeps other boxes' avatars from taking move data (0x83D28C64)
void animMixerSetStreamCycle(anim::animMixer_s* mixer, uint32_t stream, float cycle);
void animMixerSetStreamCycleTime(anim::animMixer_s* mixer, uint32_t stream, float duration);
int32_t avatarAnim_Serialise(serialiseStream_s* stream, avatarAnim_s* anim);
void avatarAnimFreeAll(avatarInst_s* inst);
anim::animMixer_s* avatarAnimAllocMixer(avatarInst_s* inst, uint32_t numStreams);
uint32_t avatarAnimSetAnim(avatarInst_s* inst, uint32_t stream, anim::animMixerStreamParams_s* params, const uint8_t* aid);
uint32_t avatarAnimSetAnimDefault(avatarInst_s* inst, const uint8_t* aid, const uint8_t* eventsAid);
void avatarAnimUpdateAnimation(avatarInst_s* inst);
void avatarAnimBuildAnimation(avatarInst_s* inst);
void avatarAnimPostAttachUpdate(avatarInst_s* inst);
int32_t avatarAnimGetMoveDelta(avatarInst_s* inst, mlVec* delta);
int32_t avatarAnimGetMoveDeltaForStream(avatarInst_s* inst, uint32_t stream, mlVec* delta, int32_t scaled);
int32_t avatarAnimGetTotalMoveDeltaForStream(avatarInst_s* inst, uint32_t stream, mlVec* delta);
int32_t avatarAnimGetMoveDataDeltaTranslationBase(avatarInst_s* inst, uint32_t stream, mlVec* delta);
const char* avatarAnimGetStreamAnimationName(avatarInst_s* inst, uint32_t stream);
uint32_t avatarAnimGetStreamPlayMode(avatarInst_s* inst);
float avatarAnimGetStreamCycle(avatarInst_s* inst);
float avatarAnimGetStreamCycleTime(avatarInst_s* inst, uint32_t stream);
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst);
int32_t avatarAnimHasStreamJustPassedCycle(avatarInst_s* inst, uint32_t stream, float cycle);
int32_t avatarAnimIsMoveDataPresentInStream(avatarInst_s* inst, uint32_t stream);
const char* avatarAnimGetAnimationNameForStream(avatarInst_s* inst, uint32_t stream);
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
void avatarAnimSetStreamPlayMode(avatarInst_s* inst, uint32_t stream, uint32_t mode);
int32_t avatarAnimIsStreamPaused(avatarInst_s* inst);
int32_t avatarAnimGetStreamNumberOfLoops(avatarInst_s* inst);
void meHandleAnimationEvent(const anim::animEvent_Common_Structure_s* event, uint32_t id, float cycle, void* inst, uint32_t flush);
void meHandleAnimationEventKillAnim(const anim::animEvent_Common_Structure_s* event, uint32_t id, float cycle, void* inst);
int32_t meUpdateAnim(avatarInst_s* inst, float secs);

// avatar_anim/avatar_anim_event.cpp
void avatarAnimEventHandler(avatarInst_s* avatar, const avatarAnimEventMsg_s* msg);
void meHandleSoundEffect(avatarInst_s* inst, const avatarAnimEventSound_s* event);
dbOpCodeRunTime_s* meGetOpCodeRuntime(avatarInst_s* inst, void* userData, int32_t adjustForModelScale, int32_t passOnRotation, float scale);

// avatar_anim/avatar_anim_joint.cpp
void avatarAnimJointGetSkeletonJointPosition(avatarInst_s* inst, uint32_t joint, mlVec* pos, uint32_t unused, uint32_t stream);
int32_t avatarAnimJointGetPositionFromRef(avatarInst_s* inst, uint32_t ref, mlVec* pos, uint32_t stream);
void avatarAnimJointGetPositionOffset(avatarInst_s* inst, uint32_t joint, const mlVec* offset, mlVec* pos, uint32_t stream);
void avatarAnimJointGetRotation(avatarInst_s* inst, uint32_t joint, mlRot_s* rot, uint32_t unused);
int32_t avatarAnimJointGetRotationFromRef(avatarInst_s* inst, uint32_t ref, mlRot_s* rot);
const skeleton::skeletonJoint* avatarAnimJointGetJointAtIndex(avatarInst_s* inst, uint32_t joint);

// avatar_anim/avatar_anim_manager.cpp
void avatarAnimManagerRegister(avatarInst_s* inst);
void avatarAnimManagerUnRegister(avatarInst_s* inst);
void meTickAnim(avatarAnimManagerWorkspace_s* ws);

// avatar_anim/avatar_anim_table.cpp
const anim::animTableEntry_s* avatarAnimTableSetAnim(avatarInst_s* inst, const char* label, const char* variant);
const anim::animTableEntry_s* avatarAnimTableSetAnimSafe(avatarInst_s* inst, const char* label, const char* variant);
uint32_t avatarAnimTableSetAnimFromExternTableEntry(avatarInst_s* inst, anim::animTable_s* table, const anim::animTableEntry_s* entry);
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label);
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out);
const anim::animTableEntry_s* avatarAnimTableGetAnimTableEntry(avatarInst_s* inst, const char* label, const char* variant);

// avatar_expression.cpp
bool* avatarExpressionDebugResetSpeeds();  // native only: the debug switch that resets the blend speeds (0x83E9CD10)
void avatarExpressionConstruct(avatarInst_s* inst, const avatarParams_s* params);
void avatarExpressionPostAnimUpdate(avatarInst_s* inst);
void avatarExpressionPostAnimBuild(avatarInst_s* inst);
void avatarExpressionStop(avatarInst_s* inst, uint32_t index);
int32_t avatarExpression_Serialise(serialiseStream_s* stream, avatarExpression_s* expression);

// avatar_skeleton.cpp
void avatarSkeletonSceneInsert(avatarInst_s* inst);
void avatarSkeletonBodyTurnSetPosition(avatarInst_s* inst, const mlVec* pos);
int32_t avatarSkeletonLookAtCanSee(avatarInst_s* inst, uint32_t index, const mlVec* target, int32_t notify);
void avatarSkeletonTick(avatarInst_s* inst);
int32_t avatarSkeletonLookAtPriorityEnumHostStruct_Serialise(serialiseStream_s* stream, uint32_t* priority);

// avatar_lookat.cpp
void avatarLookAtSceneInsert(avatarInst_s* inst);
void avatarLookAtRemoveAll(avatarInst_s* inst);
int32_t avatarLookAt_Serialise(serialiseStream_s* stream, avatarLookAt_s* lookAt);

// [end part anim]

// [part model: avatar_model.cpp, avatar_model/, avatar_draw.cpp]
}  // namespace detip::native::avatar

namespace detip::native::scene {

struct sceneObjDrawView_s;   // a view an object is drawn for (avatar_pending.h)
struct sceneObjDrawLight_s;  // the light of a shadow or reflection pass (avatar_pending.h)

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatar_model.cpp
const char* avatarModelGetDbModelAid(avatarInst_s* inst);
anim::animPose_s* avatarModelGetPose(avatarInst_s* inst);
void avatarModelCopyPoseFromAvatar(avatarInst_s* inst, avatarInst_s* other);
int32_t avatarModelSetDbModel(avatarInst_s* inst, const uint8_t* aid);
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state);
uint32_t avatarModelGetSwitchState(avatarInst_s* inst, uint32_t index);
void meSendModelSetMsg(avatarInst_s* inst);
void avatarModelClearColourDisplacement(avatarInst_s* inst);
void avatarModelSetColourDisplacementByIndex(avatarInst_s* inst, uint32_t index, float blend);
void avatarModelCopyColourDisplacements(avatarInst_s* inst, avatarInst_s* other);
void avatarModelSetAreAssociatedSceneLightsEnabled(avatarInst_s* inst, uint32_t enabled);
int32_t meConstructModel(avatarInst_s* inst);
int32_t avatarModelIsSwitchPresent(model::modelInst_s* model, uint32_t index);
void glModelDumpAllNow();
int32_t avatarModel_Serialise(serialiseStream_s* stream, avatarModel_s* model);
void avatarModelTick(avatarInst_s* inst);
void avatarModelSetColourDisplacementForVariant(avatarInst_s* inst, int32_t variant, float blend);

// avatar_model/avatar_model_locator.cpp
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* inst, uint32_t id);
uint32_t avatarModelLocatorGetNumUnitsWithId(avatarInst_s* inst, uint32_t id);
const db::dbLocatorUnit_s* avatarModelLocatorGetNthUnitWithId(avatarInst_s* inst, uint32_t id, uint32_t n);
void avatarModelLocatorGetPosition(avatarInst_s* inst, const db::dbLocatorUnit_s* locator, mlVec* pos);
void avatarModelLocatorGetRotation(avatarInst_s* inst, const db::dbLocatorUnit_s* locator, mlRot_s* rot);
void avatarModelMembraneConstruct(const db::dbModel_s* model, avatarModelMembrane_s* membranes, const mlVec* scale);

// avatar_model/avatar_model_membrane.cpp
void meGetWorldspaceMembraneAABB(const avatarModelMembraneUnit_s* unit, const mlMtx44* mtx, mlVec* outMin, mlVec* outMax);
int32_t avatarModelMembraneUnit_Serialise(serialiseStream_s* stream, avatarModelMembraneUnit_s* unit);
void avatarModelMembraneDestruct(avatarModelMembrane_s* membranes);
void avatarModelMembraneSceneInsert(avatarInst_s* avatar);
void avatarModelMembraneTickFromGraphicsThread(avatarInst_s* avatar, model::modelInst_s* model, avatarModelMembrane_s* membranes, const scene::sceneObjDrawLight_s* light, const scene::sceneObjDrawView_s* view);
void avatarModelMembraneSetUnitForces(avatarModelMembrane_s* membranes, const mlVec* force);
int32_t avatarModelMembrane_Serialise(serialiseStream_s* stream, avatarModelMembrane_s* membranes);
void avatarModelMembraneTickWithComponents(model::modelInst_s* drawModel, const anim::animPose_s* pose, avatarModelMembrane_s* membranes, const mlMtx44* basisMtx, const mlMtx44* inverseBasisMtx, const mlVec* modelScale, float elapsedTime, uint32_t isAvatarViewer);
void meBuildNormals(avatarModelMembraneUnit_s* unit, uint32_t index, const db::dbModel_s* model);

// avatar_draw.cpp
int32_t avatarIsVisible(avatarInst_s* inst, const scene::sceneObjDrawView_s* view);
int32_t meDrawInst(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params);
int32_t _avatarDrawInst(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params);
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene);
int32_t avatarDrawRemoveFromLists(avatarInst_s* inst, uint32_t view);
int32_t avatarDrawIsInDrawListAndNotHidden(avatarInst_s* inst);
int32_t avatarDraw_Serialise(serialiseStream_s* stream, avatarDraw_s* draw);
int32_t avatarDrawCamera_Serialise(serialiseStream_s* stream, avatarDrawCamera_s* camera);

// [end part model]

// [part volume: avatar_volume.cpp, avatar_hit.cpp, avatar_hit/, avatar_deflect.cpp, avatar_deflect/, avatar_extent.cpp, avatar_partition.cpp, avatar_pathobject.cpp]
}  // namespace detip::native::avatar

namespace detip::native::astar {

struct aStarNodeList_s;

}  // namespace detip::native::astar

namespace detip::native::db {

struct dbTriHit_s;  // a model asset's hit units (avatar_pending.h)

}  // namespace detip::native::db

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // a pinata actor's body (entity_body_types.h)
struct entityMind_s;            // and its mind

}  // namespace detip::native::entity

namespace detip::native::stats {

struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::hit {

struct HitResult_s;  // game/hit/hit_types.h

}  // namespace detip::native::hit

namespace detip::native::ml {

struct mlFrustum_s;  // ml/ml_isect.h

}  // namespace detip::native::ml

namespace detip::native::scene {

struct scenePathObject_s;           // avatar_pending.h
struct sceneObjDeflectWorkspace_s;  // what the scene's deflect pass tests an avatar with

// The callbacks a path object runs as it registers and unregisters its nodes: (scene, its node list, representation).
// (The same alias is in avatar_pending.h.)
using scenePathObjectCallback = void (*)(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatar_volume.cpp
void avatarVolumeConstruct(avatarInst_s* inst);
void avatarVolumeDestruct(avatarInst_s* inst);
const avatarVolumeUnit_s* avatarVolumeGetFirstVolumeUnitMatching(avatarInst_s* inst, uint32_t mask, uint32_t unused, uint32_t switchId, uint32_t checkSwitch);
uint32_t avatarVolumeGetNumberOfVolumesWithMask(avatarInst_s* inst, uint32_t mask);
void avatarVolumeUpdate(avatarInst_s* inst);
uint32_t avatarVolumeCalculateBoundingCylinderX(avatarInst_s* inst, prim::PrimCylinder_s* out, uint32_t mask, int32_t average, int32_t checkSwitch);
int32_t mlIntersectMovingPointWithCapsule(const mlVec* start, const mlVec* dir, const mlVec* centre, const float* axes, const mlVec* extents, float* time);

// avatar_hit.cpp
const db::dbTriHit_s* avatarHitGetTriHits(avatarInst_s* inst);
void avatarHit_meInitialiseHits(avatarInst_s* inst);
int32_t avatarHit_Serialise(serialiseStream_s* stream, avatarHit_s* hit);

// avatar_hit/avatar_hit_test.cpp
int32_t avatarHitTestCullStaticSphere(avatarInst_s* inst, const mlVec* pos, float radius);
int32_t avatarHitTestCullMovingSphere(avatarInst_s* inst, const mlVec* start, const mlVec* dir, float radius);
int32_t avatarHitTestCullMovingPoint(avatarInst_s* inst, const mlVec* start, const mlVec* end);
void meMakeHitResult(hit::HitResult_s* result, const mlVec* position, float push, const mlVec* centre, const avatarVolumeListUnit_s* volume, float radius);
int32_t _avatarHitTestStaticSphereVol(avatarInst_s* inst, const mlVec* pos, float radius, uint32_t mask, Ptr<ds::dsList_s>* hits);
int32_t avatarHitTestFrustumVol(avatarInst_s* inst, const ml::mlFrustum_s* frustum, uint32_t mask, uint32_t excludeMask, Ptr<ds::dsList_s>* hits);
int32_t avatarHitTestMovingSphereVolGrab(avatarInst_s* inst, const mlVec* start, const mlVec* end, float radius, uint32_t mask, Ptr<ds::dsList_s>* hits);
int32_t _avatarHitTestMovingPointVolGrab(avatarInst_s* inst, const mlVec* start, const mlVec* end, uint32_t mask, Ptr<ds::dsList_s>* hits);
int32_t _avatarHitTestMovingPoint(avatarInst_s* inst, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* out);
int32_t _avatarHitTestMovingSphere(avatarInst_s* inst, const mlVec* start, mlVec* dir, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* out);
int32_t _avatarHitTestStaticSphere(avatarInst_s* inst, const mlVec* pos, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* results);
int32_t _avatarHitTestMovingPointVol(avatarInst_s* inst, const mlVec* start, mlVec* end, uint32_t mask, hit::HitResult_s* result);
int32_t _avatarHitTestMovingSphereVol(avatarInst_s* inst, const mlVec* start, mlVec* end, float radius, uint32_t mask, hit::HitResult_s* result);

// avatar_deflect.cpp
void avatarDeflectConstruct(avatarInst_s* inst, int32_t fromStream);
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
void avatarDeflectRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
int32_t meRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
int32_t avatarDeflect_Serialise(serialiseStream_s* stream, avatarDeflect_s* deflect);

// avatar_deflect/avatar_deflect_test.cpp
int32_t _avatarDeflectTest(avatarInst_s* avatar, avatarInst_s* other, scene::sceneObjDeflectWorkspace_s* hit, uint32_t unused, const mlVec* vecs, const prim::PrimCylinder_s* pole, const prim::PrimCylinder_s* prims, int32_t count, mlVec* push, uint32_t* boxHit);

// avatar_extent.cpp
void avatarExtentReset(avatarInst_s* inst);
int32_t avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(avatarInst_s* inst);
void avatarExtentUpdateAnimatedCylinder(avatarInst_s* inst, const mlVec* base, float above, float below, float radius);
void avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatarInst_s* inst, uint32_t mask);
void avatarExtentUpdateProximitySphereScale(avatarInst_s* inst);
void avatarExtentGetApproxCentre(avatarInst_s* inst, mlVec* centre);
void avatarExtentGetBoundingSphereRadius(avatarInst_s* inst, mlVec* radius);
int32_t avatarExtentGetBoundingSphereTransformed(avatarInst_s* inst, mlVec* centre, float* radius);
float avatarExtentGetBoundingCylinderRadius(avatarInst_s* inst);
void avatarExtentGetAnimatedCylinderRadiusAndPosition(avatarInst_s* inst, float* radius, mlVec* pos);
int32_t avatarExtent_Serialise(serialiseStream_s* stream, avatarExtent_s* extent);

// avatar_partition.cpp
void avatarPartitionUpdateOccupancy(avatarInst_s* inst, int32_t force);
int32_t avatarPartition_Serialise(serialiseStream_s* stream, avatarPartition_s* partition);
int32_t meUpdateCylinder(avatarInst_s* inst, int32_t force);

// avatar_pathobject.cpp
void avatarPathObjectTick(avatarInst_s* inst);
int32_t avatarPathObject_Serialise(serialiseStream_s* stream, avatarPathObject_s* pathObject);
void avatarPathObjectTickEx(scene::scenePathObject_s* pathObject, const mlVec* pos, float radius, float height);
scene::scenePathObject_s* avatarPathObjectRegister(avatarInst_s* inst, uint32_t flags, uint32_t unused5, uint32_t unused6, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, scene::scenePathObjectCallback onUnregister, scene::scenePathObjectCallback onRegister);

// [end part volume]

// [part netsync: avatar_netsync.cpp, avatar_netsync/, avatar_attach.cpp]
}  // namespace detip::native::avatar

namespace detip::native::platform::online {

struct liveMsg_s;         // a received live message
struct liveMsgAddress_s;  // where a live message came from

}  // namespace detip::native::platform::online

namespace detip::native::avatar {

namespace netsync {

struct avatarNetSyncScene_s;  // a box joining the session (avatar_netsync/avatar_netsync_support.h)

}  // namespace netsync

// avatar_attach.cpp
int32_t avatarAttach_Serialise(serialiseStream_s* stream, avatarAttach_s* attach);
void avatarAttachDetachFromParent(avatarInst_s* inst);
void avatarAttachDetachLocatorFromParent(avatarInst_s* inst);
void avatarAttachBuildBasisMtx(avatarInst_s* inst);
void avatarAttachSetWantedAvatarLocatorToParentLocator(avatarInst_s* inst, avatarInst_s* parent, const db::dbLocatorUnit_s* avatarUnit, const db::dbLocatorUnit_s* parentUnit);
void avatarAttachSceneInsert(avatarInst_s* inst);
avatarAttach_s* meAllocAttachStructure(avatarInst_s* inst);
void meBuildBasisMtxForJoint(avatarInst_s* inst, mlMtx44* mtx, uint32_t joint);
void meBuildBasisMtxForWpToLocator(avatarInst_s* inst, mlMtx44* mtx, const db::dbLocatorUnit_s* parentUnit);
void meBuildBasisMtxForLocatorToLocator(avatarInst_s* inst, mlMtx44* mtx, const db::dbLocatorUnit_s* avatarUnit, const db::dbLocatorUnit_s* parentUnit);
void avatarAttach_meUpdateAvatar(avatarInst_s* inst, const mlVec* pos, const mlRot_s* pyr, float scale);
void avatarAttach_meMatureAvatarBasedOnStatus(avatarInst_s* inst, avatarInst_s* parent, avatarAttach_s* attach);

// avatar_netsync.cpp: the net sync scenes, the sync slots and the garden join messages the host answers. The message
// handlers take the received message, its offset and the sender's address.
void avatarNetSyncInit();
netsync::avatarNetSyncScene_s* avatarNetSyncGetSceneFromParams(uint32_t key);
void avatarNetSyncRemoveScene(uint32_t key);
void avatarNetSyncInitDataTable();
uint32_t avatarNetSyncSceneFlushIds(netsync::avatarNetSyncScene_s* record);
uint32_t avatarNetSyncSceneFlushIdsToGarden(netsync::avatarNetSyncScene_s* record);
uint32_t avatarNetSyncRecordMembersConnected(const netsync::avatarNetSyncScene_s* record);
void avatarNetSyncTickSyncSlots();
void avatarNetSyncReplyKey(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendStartupPackets(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendRequestedStartupPackets(uint32_t slot, const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendUnlockables(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendPlayerPackets(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendHiddenItems(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendGardenTime(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendGardenSettings(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncTick();
void avatarNetSyncAddScene(uint32_t key);
void avatarNetSyncSendSceneAvatars(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendSceneControls(const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);
void avatarNetSyncSendDiggableSurface(uint32_t slot, const platform::online::liveMsg_s* msg, uint32_t offset, const platform::online::liveMsgAddress_s* address);

// avatar_netsync/: the class's net sync slots, with the obj module's slot types (avatarFunc_s.objFunctions.netsync).
void _avatarNetSyncCreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _avatarNetSyncCreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _avatarNetSyncCreateGetInitialSizeInBits(const obj::objInst_s* inst);
void _avatarNetSyncDestroyPack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _avatarNetSyncDestroyUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _avatarNetSyncDestroyExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _avatarNetSyncDestroyGetInitialSizeInBits(const obj::objInst_s* inst);
void _avatarNetSyncDOV1CreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _avatarNetSyncDOV1CreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _avatarNetSyncDOV1CreateGetInitialSizeInBits(const obj::objInst_s* inst);
void _avatarNetSyncDOV2CreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _avatarNetSyncDOV2CreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _avatarNetSyncDOV2CreateGetInitialSizeInBits(const obj::objInst_s* inst);
uint32_t _avatarNetSyncDOV2CreateGetParamsSize(const obj::objNetSyncCreateParams_s* params);
void avatarNetSyncUpdateInitDataTable();
void _avatarNetSyncUpdatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _avatarNetSyncUpdateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _avatarNetSyncUpdateGetInitialSizeInBits(const obj::objInst_s* inst);
void meAvatarNetSyncUpdateTestAndSetNewPos(avatarInst_s* inst, const mlVec* pos);
void avatar_meAvatarNetSyncUpdatePackGeneralDetails(avatarInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void avatar_meAvatarNetSyncUpdateUnpackGeneralDetails(avatarInst_s* inst, const uint8_t* buffer, uint32_t* bitOffset);

// [end part netsync]

// [part emitter: avatar_emitter.cpp, avatar_callout/, avatar_sfx.cpp, avatar_vertexpath.cpp, avatar_vertexpath/]
// avatar_emitter.cpp
void avatarEmitterTick(avatarInst_s* inst);
uint32_t avatarEmitterInsertFromAidLocator(avatarInst_s* inst, const uint8_t* aid, int32_t locator, uint32_t flags, const dbOpCodeRunTime_s* runTime, float scale);
uint32_t avatarEmitterInsertFromAidVolumes(avatarInst_s* inst, const uint8_t* aid, uint32_t volume, uint32_t flags, const dbOpCodeRunTime_s* runTime);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);
void avatarEmitterReleaseAll(avatarInst_s* inst);
avatarEmitterUnit_s* avatarEmitter_meInsertUnitJoint(avatarInst_s* inst, avatarEmitter_s* emitter, const uint8_t* aid, uint32_t type, uint32_t flags, float scale);
avatarEmitterUnit_s* meInsertUnitLocator(avatarInst_s* inst, avatarEmitter_s* emitter, const uint8_t* aid, int32_t locator, uint32_t flags, const dbOpCodeRunTime_s* runTime, float scale);
void meGetEmitterPositionAndRotation(avatarInst_s* avatar, const avatarEmitterUnit_s* unit, mlVec* pos, mlRot_s* pyr);
uint32_t meActuallyCreateEmitter(avatarInst_s* avatar, avatarEmitterUnit_s* unit);
int32_t avatarEmitterUnit_Serialise(serialiseStream_s* stream, avatarEmitterUnit_s* unit);
dbOpCodeRunTime_s* avatarGetFxRunTime();  // native only: the op code runtime effects are started with (0x83EA04C0)

// avatar_callout/
using avatarCalloutExecFunc = void (*)(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other);
void avatarCalloutExecOnce(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other);
int32_t avatarCalloutIdGetId(const char* name);
int32_t avatarCalloutExec(avatarCallout_s* callout, int32_t id, avatarCalloutExecFunc exec, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other);
void avatarCalloutInstSetCallout(avatarCallout_s* callout, const uint8_t* aid);
uint32_t avatarCalloutExecAttachedEmitter(avatarInst_s* inst, const uint8_t* aid, uint32_t locatorId, uint32_t flags, const dbOpCodeRunTime_s* runTime);
void avatarCalloutExecRumble(const db::dbCallout_CommonAndSize_s* record, const dbOpCodeRunTime_s* runTime, avatarInst_s* inst);
void meExecSfx(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, uint32_t* handle);

// avatar_sfx.cpp
void avatarSfxConstruct(avatarInst_s* inst);
void avatarSfxTransferSounds(avatarInst_s* to, avatarInst_s* from);
void avatarSfxReleaseAll(avatarInst_s* inst);
int32_t avatarSfxRequestExecDefault(avatarInst_s* inst, uint32_t channel, const char* cue, uint32_t a, uint32_t b, uint32_t c, float volume);
int32_t avatarSfxRequestExec(avatarInst_s* inst, uint32_t channel, const uint32_t* token, const mlVec* position, uint32_t b, uint32_t c, float volume);
void avatarSfxUpdatePosition(avatarInst_s* inst, scene::sceneSfxUnit_s* unit);

// avatar_vertexpath.cpp
void avatarVertexPathSetPerchDisabled(avatarInst_s* avatar, int32_t perch, uint32_t disabled);
int32_t avatarVertexPathPerch_Serialise(serialiseStream_s* stream, avatarVertexPathPerch_s* perch);
int32_t avatarVertexPath_Serialise(serialiseStream_s* stream, avatarVertexPath_s* path);
void avatarVertexPathProcessSceneExchangeAvatar(avatarInst_s* avatar, avatarInst_s* old, avatarInst_s* replacement);
void avatarVertexPath_meAddVertexPathBranch(avatarVertexPath_s* path, uint32_t index);
avatarVertexPathNode_s* avatarVertexPathGetNodePosPtr(avatarInst_s* avatar, int32_t node);
uint32_t avatarVertexPath_meAddPerches(avatarInst_s* avatar, avatarVertexPath_s* path, uint32_t locatorId, uint32_t kind, uint32_t value, int32_t findNode);
void avatarVertexPathConstruct(avatarInst_s* avatar);

// avatar_vertexpath.cpp: the fields of the avatar's vertex path, its branches, perches and node states, as the
// modules that cannot include avatar_types.h read them (the guest reads them inline; scene_pinata_target_pending.h
// declares them too).
const db::dbVertexPath_s* avatarInstGetVertexPathData(const avatarInst_s* avatar);
avatarVertexPathBranch_s* avatarInstGetVertexPathBranch(avatarInst_s* avatar, uint32_t index);
ds::dsList_s* avatarInstGetPerchList(const avatarInst_s* avatar);
int32_t avatarVertexPathBranchGetType(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetIsDisabled(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetMaxFreeCount(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetFreeCount(const avatarVertexPathBranch_s* branch);
ds::dsList_s* avatarVertexPathBranchGetOccupiedList(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetCurrentDirection(const avatarVertexPathBranch_s* branch);
const db::dbLocatorUnit_s* avatarVertexPathPerchGetLocator(const avatarVertexPathPerch_s* perch);
int32_t avatarVertexPathPerchGetNode(const avatarVertexPathPerch_s* perch);
uint32_t avatarVertexPathPerchGetKind(const avatarVertexPathPerch_s* perch);
uint32_t avatarVertexPathPerchGetValue(const avatarVertexPathPerch_s* perch);
int32_t avatarVertexPathPerchGetIsDisabled(const avatarVertexPathPerch_s* perch);
avatarInst_s* avatarVertexPathPerchGetOccupiedBy(const avatarVertexPathPerch_s* perch);
const ml::mlVec* avatarVertexPathNodeGetPosition(const avatarVertexPathNode_s* node);

// avatar_inst_fields.cpp: the fields other modules read and write inline on the guest.
int32_t avatarInstGetDefId(const avatarInst_s* avatar);
float avatarInstGetTimerSecs(const avatarInst_s* avatar);
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
void avatarInstSetTag(avatarInst_s* avatar, int32_t tag);
void avatarInstSetType(avatarInst_s* avatar, uint32_t type);
void avatarInstSetAge(avatarInst_s* avatar, float age);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);
const game::gameIdComplete_s* avatarInstGetGameId(const avatarInst_s* avatar);
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* avatar);
void avatarInstSetJuice(avatarInst_s* avatar, pinatajuice::pinatajuiceInst_s* juice);
pinatajuice::pinatajuiceInst_s* avatarInstGetOwnJuice(avatarInst_s* avatar);
uint32_t* avatarInstGetHitIgnore(avatarInst_s* avatar);
uint16_t avatarInstGetMarkerUniqueId(const avatarInst_s* avatar);
Ptr<scene::scenePathObject_s>* avatarInstGetPathObject(avatarInst_s* avatar);
float avatarInstGetExtentHeight(const avatarInst_s* avatar);
float avatarInstGetExtentBelow(const avatarInst_s* avatar);
int32_t avatarInstGetPrivateFlag(const avatarInst_s* avatar);
scene::scenePartitionInst_s* avatarInstGetPartitionInst(avatarInst_s* avatar);
int32_t avatarInstGetState(const avatarInst_s* avatar);
uint32_t avatarInstGetIsMature(const avatarInst_s* avatar);
float* avatarInstGetTimerScalar(avatarInst_s* avatar);
uint32_t* avatarInstGetMonitoredByGround(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetLookAtList(avatarInst_s* avatar);
int32_t avatarInstGetExpressionCount(const avatarInst_s* avatar);
float* avatarInstGetAge(avatarInst_s* avatar);
uint32_t* avatarInstGetTicks(avatarInst_s* avatar);
uint32_t* avatarInstGetNetSyncDirtyFlags(avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectMask(avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectPriority(avatarInst_s* avatar);
int32_t* avatarInstGetDeflectRemoteAvatarSoIgnoreHits(avatarInst_s* avatar);
uint32_t* avatarInstGetMtxIsValid(avatarInst_s* avatar);
const ml::mlVec* avatarInstGetVelocity(const avatarInst_s* avatar);
anim::animTable_s* avatarInstGetAnimTable(const avatarInst_s* avatar);
anim::animMixer_s* avatarInstGetAnimMixer(const avatarInst_s* avatar);
avatarCallout_s* avatarInstGetCallouts(avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);
void avatarInstSetScene(avatarInst_s* avatar, app::appScene_s* scene);
void avatarInstSetTimerSecs(avatarInst_s* avatar, float secs);
float* avatarInstGetTimerSecsSlot(avatarInst_s* avatar);
float avatarInstGetTimerScalar(const avatarInst_s* avatar);
uint32_t avatarInstGetThreadRef(const avatarInst_s* avatar);
int32_t avatarInstGetHaveProcessedRemoveMessage(const avatarInst_s* avatar);
uint32_t avatarInstGetUnknownF0(const avatarInst_s* avatar);
const ds::dsLinkedListNode_s* avatarInstGetDeleteListNode(const avatarInst_s* avatar);
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);
int32_t* avatarInstGetCreatedFromMarker(avatarInst_s* avatar);
int32_t* avatarInstGetNotAddedToTickTree(avatarInst_s* avatar);
void avatarInstCallTickX(avatarInst_s* avatar);
avatarAttach_s* avatarInstGetAttach(const avatarInst_s* avatar);
avatarInst_s* avatarInstGetAttachParent(const avatarInst_s* avatar);
void avatarInstSetIsMature(avatarInst_s* avatar, uint32_t mature);
uint32_t avatarInstGetClass(const avatarInst_s* avatar);
uint16_t avatarInstGetUniqueId(const avatarInst_s* avatar);
avatarAnim_s* avatarInstGetAnim(avatarInst_s* avatar);
void avatarInstSetAnimTable(avatarInst_s* avatar, anim::animTable_s* table);
uint32_t* avatarInstGetAnimTableIsAsset(avatarInst_s* avatar);
uint32_t* avatarInstGetAnimApplyMoveData(avatarInst_s* avatar);
int32_t* avatarInstGetDontAnimateWhenCulled(avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectBackupMask(avatarInst_s* avatar);
uint32_t* avatarInstGetBackupHitMask(avatarInst_s* avatar);
ds::dsList_s* avatarInstGetChildren(avatarInst_s* avatar);
avatarInst_s* avatarInstFromDrawCameraNode(ds::dsLinkedListNode_s* node, uint32_t view);
float* avatarDrawCameraNodeGetDistanceSqr(ds::dsLinkedListNode_s* node);
uint32_t* avatarInstGetDrawVisibilityFlags(avatarInst_s* avatar);
uint32_t* avatarInstGetDrawFlags(avatarInst_s* avatar);
ml::mlColour_s* avatarInstGetDrawColour(avatarInst_s* avatar);
uint8_t* avatarInstGetDrawAlpha(avatarInst_s* avatar);
uint8_t* avatarInstGetDrawTint(avatarInst_s* avatar);
uint32_t* avatarInstGetDrawTinted(avatarInst_s* avatar);
float avatarInstGetProximitySphereRadius(const avatarInst_s* avatar);
const ml::mlVec* avatarInstGetExtentBase(const avatarInst_s* avatar);
const ml::mlVec* avatarInstGetExtentCylinderBase(const avatarInst_s* avatar);
float avatarInstGetExtentRadius(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetExtentCachedBase(avatarInst_s* avatar);
uint32_t* avatarInstGetExtentCachedIsValid(avatarInst_s* avatar);
float avatarInstGetBoundingSphereRadius(const avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetLookAtSentinel(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetTargetSentinel(avatarInst_s* avatar);
const ml::mlVec* avatarInstGetModelScaleVec(const avatarInst_s* avatar);
float avatarInstGetModelScale(const avatarInst_s* avatar);
float avatarInstGetModelScaleZ(const avatarInst_s* avatar);
const uint8_t* avatarInstGetModelAid(const avatarInst_s* avatar);
db::dbLocator_s* avatarInstGetLocators(const avatarInst_s* avatar);
uint32_t avatarInstGetDrawFrame(const avatarInst_s* avatar);
uint32_t avatarInstGetModelJointSurfaceMask(const avatarInst_s* avatar, int32_t joint);
const ml::mlMtx44* avatarInstGetInvMtx(const avatarInst_s* avatar);
uint32_t* avatarInstGetPartitionListMask(avatarInst_s* avatar);
int32_t avatarInstGetPartitionStaticObject(const avatarInst_s* avatar);
scene::sceneSfxUnit_s* avatarInstGetSfxUnit(avatarInst_s* avatar);
uint32_t* avatarInstGetMouthAnim(avatarInst_s* avatar);
uint32_t* avatarInstGetExpressionAnim(avatarInst_s* avatar);
uint32_t* avatarInstGetTalking(avatarInst_s* avatar);
entity::entityMind_s* avatarInstGetMind(const avatarInst_s* avatar);
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);
uint32_t avatarInstGetActorType(const avatarInst_s* avatar);
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);
uint8_t avatarInstGetBodyByte(const avatarInst_s* avatar, uint32_t offset);
stats::statsManagerUnit_s* avatarInstGetObjectStatsUnit(const avatarInst_s* object);
stats::statsManagerUnit_s* avatarInstGetActorStatsUnit(const avatarInst_s* object);
uint32_t* avatarTeamDataGetBundleKnown(void* teamData);
int32_t avatarTeamDataGetState(const void* teamData);
ml::mlVec* avatarParamsGetPosition(avatarParams_s* params);
ml::mlRot_s* avatarParamsGetRotation(avatarParams_s* params);
float* avatarParamsGetScale(avatarParams_s* params);
const ml::mlVec* avatarVolumePoleGetCentre(const avatarVolumePole_s* pole);
float avatarVolumePoleGetRadius(const avatarVolumePole_s* pole);
const ml::mlVec* avatarVolumeBoxGetCentre(const avatarVolumeBox_s* box);
const ml::mlVec* avatarVolumeBoxGetExtents(const avatarVolumeBox_s* box);
const ml::mlVec* avatarVolumeBoxGetAxes(const avatarVolumeBox_s* box);
const ml::mlMtx44* avatarAttachGetBasis(const avatarAttach_s* attach);
app::appScene_s* avatarGetScene(const avatarInst_s* avatar);
float* avatarParamsGetModelScale(avatarParams_s* params);
uint8_t avatarVolumeUnitGetUnusable(const avatarVolumeUnit_s* unit);
uint8_t avatarVolumeUnitGetSize(const avatarVolumeUnit_s* unit);
int16_t avatarVolumeUnitGetType(const avatarVolumeUnit_s* unit);
uint16_t avatarVolumeUnitGetJoint(const avatarVolumeUnit_s* unit);
float avatarVolumeUnitGetRadius(const avatarVolumeUnit_s* unit);
int32_t pinataActorGetClassTag(const avatarInst_s* pinata);
stats::statsManagerUnit_s* pinataActorGetStatsUnit(const avatarInst_s* pinata);
avatarInst_s* avatarInstGetSceneParent(const avatarInst_s* avatar);
ml::mlVec avatarLocatorGetBindPosition(const db::dbLocatorUnit_s* locator);
void* avatarInstGetPinataTargetHandle(avatarInst_s* avatar);
ml::mlVec* avatarInstGetExclusionCentre(avatarInst_s* avatar);
float* avatarInstGetExclusionRadius(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetAvatarListNode(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetDynamicListNode(avatarInst_s* avatar);
ds::dsTreeNode_s* avatarInstGetTickTreeNode(avatarInst_s* avatar);
avatarInst_s* avatarInstFromAvatarListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromDeleteListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromDynamicListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromTickTreeNode(ds::dsTreeNode_s* node);
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstGetNextPinata(const avatarInst_s* avatar);

// avatar_vertexpath/avatar_vertexpath_branch.cpp
avatarVertexPathBranch_s* avatarVertexPathGetCurrentBranchForActor(avatarInst_s* actor);
int32_t avatarVertexPathBranchIsAvailable(const avatarVertexPathBranch_s* branch, int32_t direction);
void avatarVertexPathBranchIncreaseMaxOccupancy(avatarVertexPathBranch_s* branch, int32_t max);
void avatarVertexPathBranchOccupy(avatarVertexPathBranch_s* branch, avatarInst_s* actor, int32_t direction);
int32_t avatarVertexPathBranchUnOccupy(avatarVertexPathBranch_s* branch, avatarInst_s* actor);
int32_t avatarVertexPathBranchIsOccupantAheadOfActor(avatarVertexPathBranch_s* branch, avatarInst_s* actor, avatarInst_s* occupant);
int32_t avatarVertexPathBranch_Serialise(serialiseStream_s* stream, avatarVertexPathBranch_s* branch);
void avatarVertexPathBranchUpdateDirection(avatarVertexPathBranch_s* branch);
float avatarVertexPathBranchGetDistanceAlongPath(avatarVertexPathBranch_s* branch, avatarInst_s* actor);
void avatarVertexPathFindAndStoreInFrontAvatar(avatarInst_s* actor);

// [end part emitter]

// [part inst: avatar_inst.cpp, avatar_class.cpp, avatar_message.cpp, avatar_tick.cpp, avatar_params.cpp, avatar_threadstate.cpp, avatar_marker.cpp, avatar_fx.cpp, avatar_shadow.cpp, avatar_scale.cpp, avatar_velocity.cpp, avatar_pos.cpp, avatar_rot.cpp, avatar_mtx.cpp]
// avatar_inst.cpp
int32_t _avatarInstConstruct(avatarInst_s* inst, const avatarParams_s* params, int32_t fromStream);
void _avatarInstDestruct(avatarInst_s* inst);
// Native only: the order the avatar was made in, standing in for its guest heap address where the original compares two
// avatars' addresses (the game's thread).
uint64_t avatarInstCreationOrder(const avatarInst_s* inst);
void _avatarInstAddToDeleteList(avatarInst_s* inst);
avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromRemoteListNode(ds::dsLinkedListNode_s* node);
void avatarInstChangeTickTreeStatus(avatarInst_s* inst, int32_t add);
int32_t avatarInst_Serialise(serialiseStream_s* stream, avatarInst_s* inst);

// avatar_class.cpp
void avatar_meGetSize(obj::objSizeInfo_s* sizes);
obj::objFunc_s* avatarClassFuncGet();
void avatarClassFuncInit(avatarFunc_s* funcs);
void avatarClassFuncGetInstall();  // native only: the class's getter handed to the obj class table, once before the first avatar
uint32_t _avatarNetSyncCreateGetParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _avatarNetSyncDOV1CreateGetParamsSize(const obj::objNetSyncCreateParams_s* params);

// avatar_message.cpp
uint32_t _avatarMessageHandler(avatarInst_s* inst, obj::objMsg_s* msg);

// avatar_tick.cpp
void _avatarTickInst(avatarInst_s* inst);

// avatar_params.cpp
void avatarParamsInit(avatarParams_s* params);
void avatarParamsSetModelAid(avatarParams_s* params, const uint8_t* aid);

// avatar_threadstate.cpp
void _avatarThreadStateCapture(const avatarInst_s* inst, avatarThreadState_s* state);
int32_t _avatarThreadStateSize();

// avatar_marker.cpp, avatar_fx.cpp, avatar_shadow.cpp
int32_t avatarMarker_Serialise(serialiseStream_s* stream, avatarMarker_s* marker);
int32_t avatarFx_Serialise(serialiseStream_s* stream, avatarFx_s* fx);
int32_t avatarShadow_Serialise(serialiseStream_s* stream, avatarShadow_s* shadow);

// avatar_scale.cpp, avatar_velocity.cpp
void avatarScaleSetVec(avatarInst_s* inst, const mlVec* scale);
int32_t avatarTimerCountDown(avatarInst_s* inst, float* timer);
void avatarVelocitySet(avatarInst_s* inst, const mlVec* velocity);

// avatar_pos.cpp
float avatarPosGetDistanceToPoint(avatarInst_s* inst, const mlVec* point);
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const mlVec* point);
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other);
float avatarPosGetDistanceToAvatarSqr(avatarInst_s* inst, avatarInst_s* other);
void avatarPosSet(avatarInst_s* avatar, const mlVec* pos);
void avatarPosSetLocal(avatarInst_s* avatar, const mlVec* pos);

// avatar_rot.cpp
void avatarRotGetPYR(const avatarInst_s* avatar, mlRot_s* rot);
void avatarRotGetDirectionVector(const avatarInst_s* avatar, mlVec* dir);
void avatarRotGetDirectionVectorXZ(const avatarInst_s* avatar, mlVec* dir);
float avatarRotGetRelativeYawToAvatar(const avatarInst_s* inst, const avatarInst_s* other);
void avatarRotSetPYR(avatarInst_s* avatar, const mlRot_s* rot);
void meAvatarPosTestNewRotationForDirtyFlag(avatarInst_s* inst, const mlRot_s* old, const mlRot_s* now);

// avatar_mtx.cpp
void avatarMtxBuild(avatarInst_s* avatar);
void avatarMtx_meConstructBasisMatrices(avatarInst_s* inst, mlMtx44* mtx, mlMtx44* inverse, const mlVec* pos);
// [end part inst]

}  // namespace detip::native::avatar
