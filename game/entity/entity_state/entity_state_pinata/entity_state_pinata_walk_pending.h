#pragma once

// entity pinata walk, turn, stand, strafe and tiptoe states, native: what they call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated here word for word. Fields the original reads inline
// from structures with no native layout yet are accessors with the offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;  // a pose of an animation (game/anim/anim_types.h)

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::scene {

// The scene module is native (game/scene), but its headers clash with the scene names the actor and pinata actor
// pending headers declare, so its functions and the scene's fields are reached the way those modules reach them.
struct scenePinataTrigger_s;            // a garden trigger
struct sceneSfxUnit_s;                  // a sound an object plays (game/avatar/avatar_types.h)
struct sceneObjHitWorkspaceMain_s;      // the scene's object hits (+1816 of the scene)
struct sceneObjHitWorkspace_s;          // a locked object hit workspace
struct sceneLookAtWorkspace_s;          // the scene's look at points (+436 of the scene)
struct sceneLookAt_s;                   // a look at point

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's sound units at +3504, its object hits at +1816 and its look at system at +436. Read inline. (As in
// avatar_pending.h.)
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);
scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene);

// The scene's pinata workspace at +18944. Read inline. (As in avatar_pending.h.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The tick counter (+3128) of the scene at +28 of the scene's pinata workspace (+18944). Read inline. (As in
// avatar_pending.h.)
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's tick counters (from +8: the mate check's at +3, the tick slot's at +11, the walk's load
// balance at +8). Read and written inline. (As in pinataactor_pending.h.)
uint8_t* scenePinataGetTickCounters(scenePinata_s* pinata);

// sceneSfxUnitRelease(sfx, unit) (sub_8226D228). (As in pinataactor_accessory_pending.h.)
void sceneSfxUnitRelease(sceneSfx_s* sfx, sceneSfxUnit_s* unit);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked; sceneObjHitUnlock(hits),
// inlined: its ignore list emptied and its lock slot given back. (As in pinataactor_body_pending.h.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// A locked workspace's ignore list (+268). Read and grown inline. (As in pinataactor_body_pending.h.)
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);

// sceneObjHitTestMovingPointVol(hits, from, to, mask) (sub_82266198): nonzero when a point moved from from to to hits
// a volume of the mask. (As game/scene/scene_obj.h declares it.)
int32_t sceneObjHitTestMovingPointVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask);

// sceneLookAtInsertOffset(lookAts, avatar, jointId, localOffset) (sub_8225FB60), sceneLookAtInsertBlank(lookAts)
// (sub_8225FBE8) and sceneLookAt_Serialise(stream, lookAt) (sub_8225FED0), as game/scene/scene_control.h declares
// them, as are sceneLookAtRemove(lookAt, scene) (sub_8225FC38) and sceneLookAtChangeOffset(lookAt, jointId,
// localOffset) (sub_8225FD00).
sceneLookAt_s* sceneLookAtInsertOffset(sceneLookAtWorkspace_s* lookAtWorkspace, avatar::avatarInst_s* avatar, int32_t jointId, const ml::mlVec* localOffset);
sceneLookAt_s* sceneLookAtInsertBlank(sceneLookAtWorkspace_s* lookAtWorkspace);
int32_t sceneLookAt_Serialise(serialise::serialiseStream_s* stream, sceneLookAt_s* toBeSerialised);
void sceneLookAtRemove(sceneLookAt_s* lookAt, app::appScene_s* scene);
void sceneLookAtChangeOffset(sceneLookAt_s* lookAt, int32_t jointId, const ml::mlVec* localOffset);

// An offset look at's joint (+16, -1 for none) and offset (+20, an mlVec). Written inline.
int32_t* sceneLookAtGetOffsetJoint(sceneLookAt_s* lookAt);
ml::mlVec* sceneLookAtGetLocalOffset(sceneLookAt_s* lookAt);

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar functions these states call that are native (game/avatar/avatar.h, whose header clashes with the actor
// pending headers' avatar declarations), declared as avatar.h declares them: avatarAnimIsStreamAtEnd(inst, stream)
// (sub_821DEAD0), avatarAnimGetStreamDefaultCycleTime(inst) (stream 0), avatarAnimTableGetAnimCount(inst, label)
// (sub_821DD9A0), avatarAnimTableGetLabel(label, number, suffix, out) (sub_821DDAA0) and
// avatarSkeletonBodyTurnSetPosition(inst, pos).
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst);
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label);
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out);
void avatarSkeletonBodyTurnSetPosition(avatarInst_s* inst, const ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model (game/db/db_types.h)

// dbLocatorGetPosition(unit, mtx, pose, position) (sub_821FB040): a locator placed on a posed model. (As in
// avatar_pending.h; native in game/db/db.h.)
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* position);

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340), strncat_s(dst, size, src, count) (sub_82ADE8C8) and
// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's. (As in asset_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// _snprintf_s(buffer, size, count, format, ...) (sub_82ADE5E0): the guest CRT's printf of at most count characters into
// size bytes.
int32_t _snprintf_s(char* buffer, uint32_t size, uint32_t count, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::pad {

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline. (As in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::scene {


}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataActorStateGetWorkspace(body, pad, workspace) (sub_82553C60): the pad's buttons, sticks and the actor's
// speed for the state checks. (As in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* pad, entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateCheckForTurn(state, workspace) (sub_82555980): nonzero when the workspace asks for a turn. (As
// in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStateCheckForTurn(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateCheckForStand(state, workspace, stand) (sub_82555878) and
// supportPinataActorStateCheckForTiptoe(state, workspace, tiptoe) (sub_82555908): nonzero when the workspace meets the
// state's stand or tiptoe transition.
uint32_t supportPinataActorStateCheckForStand(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace, const entity::supportPinataActorStateStand_s* stand);
uint32_t supportPinataActorStateCheckForTiptoe(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace, const entity::supportPinataActorStateTiptoe_s* tiptoe);

// supportPinataActorStateProcessStandStateTransitionMsg(state, msg) (sub_82553D10): a stand state's transition message.
uint32_t supportPinataActorStateProcessStandStateTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);

// supportPinataActorStateStandGetStateFromTransition(state, transition) (sub_82554CE8): the state a stand state's exit
// transition leads to.
uint32_t supportPinataActorStateStandGetStateFromTransition(actor::actorStateInst_s* state, uint32_t transition);

// supportPinataActorStatePathGetStateId(body, transition) (sub_82553688): the path state a transition from the body's
// path leads to, 0 for none. (As in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t transition);

// supportPinataActorStateAnimRandomGetNew(count, cursor, zeroBased) (sub_82552B68): the next of count anims, at random
// or in turn through cursor.
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased);

// supportPinataActorStateMovementGetAnimationFromUrgency(body, actor, mode, fallbackGait, choose, gait, rate, speed,
// urgency, value) (sub_82553058): the movement gait for an urgency into gait, the anim rate for value into rate and the
// speed into speed.
void supportPinataActorStateMovementGetAnimationFromUrgency(actor::actorBodyInst_s* body, avatar::avatarInst_s* actor, uint32_t mode, uint32_t fallbackGait, uint32_t choose, uint32_t* gait, float* rate, float* speed, float urgency, float value);

// supportPinataActorStateWalkConstruct(actor, body, movementType, fromStream) (sub_82553A58): the body's move
// acceleration and rotation blend pushed for a walking state.
void supportPinataActorStateWalkConstruct(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t urgency, uint32_t keep);

// supportPinataActorStateWalkGenerateVelocity(body, pad, angle, magnitude, scale) (sub_82553B38): the body's wanted
// velocity from the pad's main stick; the stick's angle and push into angle and magnitude, nonzero while it moves.
uint32_t supportPinataActorStateWalkGenerateVelocity(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude, float scale);

// supportPinataActorStateSfxStartLoopingSound(actor, name, playing) (sub_82553980): the actor's looping sound of a state
// started, playing set.
int32_t supportPinataActorStateSfxStartLoopingSound(avatar::avatarInst_s* actor, const char* name, int32_t* handle);

// supportPinataActorMoveSetMoveDataScale(body, scale) (sub_82551000): the scale of the anim's move data.
void supportPinataActorMoveSetMoveDataScale(actor::actorBodyInst_s* body, float scale);

// supportPinataActorMoveSetOptionalGravity(body, enabled) (sub_82550F78). (As in pinataactor_body_pending.h.)
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);

// supportActorBodyInputGetStickMainPolar(body, pad, angle, magnitude) (sub_82285AB8) and
// supportActorBodyInputGetStickSubPolar(body, pad, angle, magnitude) (sub_82285B98): a stick of the pad in the body's
// frame, as an angle and a push.
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude);
void supportActorBodyInputGetStickSubPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude);

// The state transitions' serialisers: supportPinataActorStateButtonTransition_Serialise (sub_82555E68, as in
// entity_state_pinata_path_pending.h), supportPinataActorStateStand_Serialise (sub_82555B60),
// supportPinataActorStateWalk_Serialise (sub_82555A70) and supportPinataActorStateTiptoe_Serialise (sub_82555CA0).
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateButtonTransition_s* transition);
int32_t supportPinataActorStateStand_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateStand_s* stand);
int32_t supportPinataActorStateWalk_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateWalk_s* walk);
int32_t supportPinataActorStateTiptoe_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateTiptoe_s* tiptoe);

}  // namespace detip::native::support

namespace detip::native::frame_rate {

// The frame rate fixes of stage 1 (stage 1 support/frame_rate.h, DeTiP's own code with no guest symbol): whether the
// per frame logic steps by time, the frame's seconds, how many 30 Hz console frames they are, and a factor kept once
// per console frame as the factor kept over seconds.
bool Enabled();
float FrameSeconds();
float ConsoleFrames(float seconds);
float KeepOver(float keep, float seconds);

}  // namespace detip::native::frame_rate

namespace detip::native::entity {

// Entity functions converted alongside (game/entity/entity_body, the pinata body and its path part).

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60): the pinata takes up or gives up its place on
// its newest path. (As in entity_state_pinata_path_pending.h.)
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);

// entityBodyPinataSetDefaultTurningCircleRadius(body) (sub_8238BF98): the turning circle radii back to the model's size.
void entityBodyPinataSetDefaultTurningCircleRadius(entityBodyPinataInst_s* body);

// entityBodyPinataUpdateTurningCircleRadius(body, movementType, style, slowestStyle, animSpeed) (sub_8238BFF0): the
// turning circle radii for a gait at an anim speed.
void entityBodyPinataUpdateTurningCircleRadius(entityBodyPinataInst_s* body, uint32_t movementType, uint32_t style, uint32_t slowestStyle, float animSpeed);

}  // namespace detip::native::entity
