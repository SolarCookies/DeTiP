#pragma once

// entity state pinata path, native: what the path, walk path, fly path and climb states call that has no native
// version yet, declared with the stage 1 symbol each stands for. The fields other modules have not named yet are
// accessors with the guest offset they stand for.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::scene {

struct sceneLookAtWorkspace_s;  // a scene's look at points (game/scene/scene_control_types.h)
struct scenePinataTrigger_s;    // a garden trigger, or a trigger avatar (game/scene/scene_pinata_astar_types.h)

}  // namespace detip::native::scene

namespace detip::native::app {

struct appScene_s;  // a scene (game/scene/scene_types.h)

// The scene's look at system at +436. Read inline. (As in avatar_pending.h.)
scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::anim {

struct animPose_s;   // a pose of an animation (game/anim/anim_types.h)
struct animMixer_s;  // an animation mixer

}  // namespace detip::native::anim

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarVolumeUnit_s;  // one of an avatar's collision volumes

struct avatarVertexPathNode_s;  // the world state of a node of the vertex path (game/avatar/avatar_types.h)

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// Native in game/avatar, declared here as avatar.h has them: avatar.h and the actor helpers' pending headers
// (actor_body_pending.h) declare some avatar functions differently, so they cannot be included together yet.
// avatarRotGetPYR (sub_821EBFB0), avatarRotSetPYR (sub_821EC198), avatarRotGetDirectionVector (sub_821EC048),
// avatarAnimIsStreamAtEnd (sub_821DEAD0), avatarAnimGetStreamDefaultCycleTime, animMixerSetStreamCycleTime,
// avatarVolumeGetFirstVolumeUnitMatching, avatarSkeletonBodyTurnSetPosition and avatarVertexPathGetNodePosPtr
// (sub_821EDE28).
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotSetPYR(avatarInst_s* avatar, const ml::mlRot_s* rot);
void avatarRotGetDirectionVector(const avatarInst_s* avatar, ml::mlVec* dir);
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst);
void animMixerSetStreamCycleTime(anim::animMixer_s* mixer, uint32_t stream, float duration);
const avatarVolumeUnit_s* avatarVolumeGetFirstVolumeUnitMatching(avatarInst_s* inst, uint32_t mask, uint32_t unused, uint32_t switchId, uint32_t checkSwitch);
void avatarSkeletonBodyTurnSetPosition(avatarInst_s* inst, const ml::mlVec* pos);
avatarVertexPathNode_s* avatarVertexPathGetNodePosPtr(avatarInst_s* avatar, int32_t node);

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbVertexPath_s;      // a vertex path asset (game/db/db_types.h)
struct dbVertexPathNode_s;  // one of its nodes

struct dbModel_s;  // a model asset (game/db/db_types.h)

// A model's path width (its runtime at +16, the runtime's hit record at +28, the width at +36 of that), null when the
// model has no hit record. Read inline.
const float* dbModelGetPathWidth(const dbModel_s* model);

// meSphereTransform(unit, mtx, pose, centre) (sub_82200210): the volume's sphere placed in the world by the matrix and
// its joint's pose: its centre into centre, its radius returned. (As in avatar_pending.h.)
float meSphereTransform(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* centre);

}  // namespace detip::native::db

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelGetDbVertexPath(model) (sub_822258E8): the vertex path asset of the model, null for none. (As in
// avatar_pending.h.)
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorCommon_s;  // an actor's stats (game/stats/stats_types.h)

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataActorStateGetWorkspace(body, pad, workspace) (sub_82553C60): the pad's buttons, sticks and the actor's
// speed as the state's button tests read them.
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* pad, entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateCheckForTurn(state, workspace) (sub_82555980): nonzero when the workspace asks for a turn.
uint32_t supportPinataActorStateCheckForTurn(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateButtonTransition_Serialise(stream, transition) (sub_82555E68): a button transition's state.
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateButtonTransition_s* transition);

// supportPinataActorStatePathGetStateId(body, transition) (sub_82553688): the path state a transition from the body's
// current path node leads to, 0 for none.
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t transition);

// supportPinataActorStatePathGetStateIdFromNode(node, actor) (sub_825537B8): the path state a node of a path puts the
// actor in.
uint32_t supportPinataActorStatePathGetStateIdFromNode(const db::dbVertexPathNode_s* node);

// supportPinataActorStateMovementGetUrgencyBasedOnModifier(body, urgency, modifier) (sub_82553370): the body's urgency
// scaled by its speed modifier.
float supportPinataActorStateMovementGetUrgencyBasedOnModifier(actor::actorBodyInst_s* body, float urgency, float modifier);

// supportPinataActorMoveSetAddVelocityToPosition(body, x, y, z) (sub_82551078): which axes of the velocity the body's
// move controller adds to the position.
void supportPinataActorMoveSetAddVelocityToPosition(actor::actorBodyInst_s* body, uint32_t x, uint32_t y, uint32_t z);

// supportActorMoveCalculateRequiredTurningCircle(actor, target, radius, flag) (sub_82286450): the radius of the turning circle
// the actor needs to reach the target from where it faces.
float supportActorMoveCalculateRequiredTurningCircle(avatar::avatarInst_s* actor, const ml::mlVec* target, float radius, uint32_t flag);

// supportHitGetFloorHeight(scene, position, reach, found) (sub_8228C928): the floor's height under position within
// reach; found is set nonzero when there is one.
float supportHitGetFloorHeight(app::appScene_s* scene, const ml::mlVec* position, float reach, uint32_t* found);

// supportPinataObjHasReactionTo(avatar, other, mask) (sub_8258D2E0). (As in pinatajuice_pending.h.)
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t mask);

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag. (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTargetGetTypeFromVertexPathType(type) (sub_825A3D40): the target type of a vertex path type. (As in
// scene_pinata_target_pending.h.)
uint32_t supportPinataTargetGetTypeFromVertexPathType(uint32_t type);

// supportPinataMsg_Send_Close(avatar) (sub_82588A30) and supportPinataMsg_Send_Open(avatar, open) (sub_825889D0): an
// openable avatar (a gate, a path avatar) told to close or open.
uint32_t supportPinataMsg_Send_Close(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* avatar, uint32_t open);

}  // namespace detip::native::support

namespace detip::native::entity {

// Entity functions converted alongside (game/entity/entity_body, the pinata body and its path parts).

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60): the pinata takes up or gives up its place on
// its current path's branch; 0 when it cannot.
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);

// entityBodyPinataPathMovementAddAvoidNode(body, node) (sub_82388FB0): a node the path movement avoids.
void entityBodyPinataPathMovementAddAvoidNode(entityBodyPinataInst_s* body, int32_t node);

// entityBodyPinataPathUpdateSize(body) (sub_823893A0): the body's size on its path brought up to date.
void entityBodyPinataPathUpdateSize(entityBodyPinataInst_s* body);

// entityBodyPinataGetSpeedModifier(body) (sub_8238BEF8): the body's speed modifier.
float entityBodyPinataGetSpeedModifier(entityBodyPinataInst_s* body);

// entityBodyPinataGetMovementAnimSpeeds(body, movementType, style, isPlayerControlled, minAnimSpeed, maxAnimSpeed)
// (sub_8238C070): the anim speed range of a movement type and style.
void entityBodyPinataGetMovementAnimSpeeds(entityBodyPinataInst_s* body, uint32_t movementType, int32_t style, uint32_t isPlayerControlled, float* minAnimSpeed, float* maxAnimSpeed);

// entityBodyPinataNoFlyPeriodBegin(body) (sub_8238C618): the body may not fly for a while.
void entityBodyPinataNoFlyPeriodBegin(entityBodyPinataInst_s* body);

}  // namespace detip::native::entity
