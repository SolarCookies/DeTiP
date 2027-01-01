#pragma once

// entity state pinata fly, native: what the fly, fly into, fight, impact and explode states call that has no native
// version yet, declared with the stage 1 symbol each stands for. The fields other modules have not named yet are
// accessors with the guest offset they stand for, and the support module's structures these states hold in place are
// laid out here until that module goes native.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene (game/scene/scene_types.h)

}  // namespace detip::native::app

namespace detip::native::db {

struct dbModel_s;  // a model asset (game/db)

}  // namespace detip::native::db

namespace detip::native::fx {

struct fxNextGenEmitter_s;  // a scene emitter of the particle system (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::scene {

struct scenePinataTrigger_s;  // a garden trigger (stage 1 game/scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;       // a stats asset's data (game/stats/stats_types.h)
struct statsActorCommon_s;  // an actor's stats
struct statsManagerUnit_s;  // a loaded stats asset

}  // namespace detip::native::stats

namespace detip::native::anim {

struct animMixer_s;  // an avatar's anim mixer (game/anim/anim_types.h)

}  // namespace detip::native::anim

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The stats unit of a pinata that is no actor (+2468, its own juice's). (As in avatar.h.)
stats::statsManagerUnit_s* avatarInstGetObjectStatsUnit(const avatarInst_s* object);

// Native in game/avatar, declared here as avatar.h has them: these states include the actor body's pending header,
// whose own avatar declarations clash with avatar.h. animMixerSetStreamCycleTime (sub_821C2D48),
// avatarAnimGetStreamDefaultCycleTime (sub_821DE8F0), avatarAnimGetStreamPlayMode (sub_821DE7D8),
// avatarAnimGetTotalMoveDeltaForStream (sub_821DE640), avatarAnimIsStreamAtEnd (sub_821DEAD0),
// avatarAnimTableGetAnimCount (sub_821DD9A0), avatarAnimTableGetLabel (sub_821DDAA0),
// avatarExtentGetAnimatedCylinderRadiusAndPosition (sub_821E3578), avatarMtxBuild (sub_821EA3D8) and
// avatarScaleSetVec (sub_821EC398).
void animMixerSetStreamCycleTime(anim::animMixer_s* mixer, uint32_t stream, float duration);
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst);
uint32_t avatarAnimGetStreamPlayMode(avatarInst_s* inst);
int32_t avatarAnimGetTotalMoveDeltaForStream(avatarInst_s* inst, uint32_t stream, ml::mlVec* delta);
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label);
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out);
void avatarExtentGetAnimatedCylinderRadiusAndPosition(avatarInst_s* inst, float* radius, ml::mlVec* pos);
void avatarMtxBuild(avatarInst_s* avatar);
void avatarScaleSetVec(avatarInst_s* inst, const ml::mlVec* scale);

}  // namespace detip::native::avatar

namespace detip::native::model {

// The pieces an exploding model breaks into (the word at +0x264 of the avatar's drawn model, _model.draw). Read inline.
uint32_t modelInstGetExplodePieceCount(const modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest
// CRT's own. (As in asset_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveSessionInst_s;  // a live session
struct netPackInst_s;      // a net pack table

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0, the word at 0x82C4A4EC, holds
// the box's own), a session's state (+12) and whether this box hosts it (+484). Read inline. (As in
// entity_state_pinata_perch_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0), and a pack's size in bits (its word at +8). (As in
// entity_state_pinata_anim2stand_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The impact state's update pack (0x83DBE198: its mode), set up by its net sync InitDataTable (not decompiled in
// stage 1). (As in entity_state_pinata_anim2stand_pending.h.)
live::netPackInst_s* netPackGetEntityStateImpactModePack();

}  // namespace detip::native::net

namespace detip::native::pad {

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Read inline. (As in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::scene {

// Native in game/scene, declared here as scene_obj.h has them: these states include pending headers whose scene names
// clash with the scene's own types. meRemoveInst(avatar) (sub_8225D8D0, sceneAvatar_meRemoveInst) and
// meRecursiveRemove(node, parent) (sub_8225D9A8): an avatar taken out of its scene, with what hangs under it in the tick
// tree.
void meRemoveInst(avatar::avatarInst_s* avatar);
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportAvatarExplode_s and supportPinataAvatarExplodeReform_s are support's (support_pinata_avatar_types.h).

// supportAvatarExplodeInit(explode, scene, owner, pauseLifetime, fadetime, lifetime, effectScale, minSpeed, maxSpeed)
// (sub_822882A0) and supportAvatarExplodeRelease(explode) (sub_82288670): the pieces made from the avatar's model, and
// let go.
void supportAvatarExplodeInit(supportAvatarExplode_s* explode, app::appScene_s* scene, avatar::avatarInst_s* owner, uint32_t pauseLifetime, float fadetime, float lifetime, float effectScale, float minSpeed, float maxSpeed);
void supportAvatarExplodeRelease(supportAvatarExplode_s* explode);

// supportPinataAvatarExplodeReformTick(reform) (sub_82562010): the pieces moved on; nonzero once they have reformed the
// pinata. supportPinataAvatarExplodeReform_Serialise(stream, reform) (sub_82562F80).
int32_t supportPinataAvatarExplodeReformTick(supportPinataAvatarExplodeReform_s* reform);
int32_t supportPinataAvatarExplodeReform_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarExplodeReform_s* reform);

// supportPinataActorStateGetWorkspace(body, pad, workspace) (sub_82553C60): the pad's buttons, sticks and the actor's
// speed as the state's button tests read them. (As in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* pad, entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateCheckForTurn(state, workspace) (sub_82555980): nonzero when the workspace asks for a turn. (As
// in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStateCheckForTurn(actor::actorStateInst_s* state, const entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStateButtonTransition_Serialise(stream, transition) (sub_82555E68) and
// supportPinataActorStateStand_Serialise(stream, stand) (sub_82555B60). (As in entity_state_pinata_walk_pending.h.)
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateButtonTransition_s* transition);
int32_t supportPinataActorStateStand_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateStand_s* stand);

// supportPinataActorStatePathGetStateId(body, transition) (sub_82553688): the path state a transition from the body's
// current path node leads to, 0 for none. (As in entity_state_pinata_path_pending.h.)
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t transition);

// supportPinataActorStateAnimRandomGetNew(count, cursor, zeroBased) (sub_82552B68): one of count anims chosen at random,
// the cursor keeping the last; supportPinataActorStateAnimRandomGetTime(min, max) (sub_82552D00): a time between the
// two. (The first as in entity_state_pinata_walk_pending.h.)
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased);
float supportPinataActorStateAnimRandomGetTime(float min, float max);

// supportPinataActorStateMovementGetFlyRadius(actor) (sub_825532B8): the radius the actor flies about in.
float supportPinataActorStateMovementGetFlyRadius(avatar::avatarInst_s* actor);

// supportPinataActorMoveSetAddVelocityToPosition(body, x, y, z) (sub_82551078), supportPinataActorMoveSetMoveDataScale
// (body, scale) (sub_82551000) and supportPinataActorMoveSetOptionalGravity(body, enabled) (sub_82550F78): the body's
// move controller told which axes of the velocity it adds to the position, the scale of the anim's move data and
// whether gravity pulls. (As in entity_state_pinata_walk_pending.h.)
void supportPinataActorMoveSetAddVelocityToPosition(actor::actorBodyInst_s* body, uint32_t x, uint32_t y, uint32_t z);
void supportPinataActorMoveSetMoveDataScale(actor::actorBodyInst_s* body, float scale);
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);

// supportActorBodyInputGetStickMainPolar(body, pad, angle, magnitude) (sub_82285AB8): the main stick as an angle and a
// push. (As in entity_state_pinata_walk_pending.h.)
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* magnitude);

// supportPinataActorGetNearestSafeInRegion(actor, out, region, a, b) (sub_82558510): the nearest safe spot of a garden
// region; supportPinataActorPosWarp(avatar, pos) (sub_82558B28): the actor moved there at once.
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace);
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// supportPinataFightAbilityPercentage(first, second) (sub_82577E50): the chance the first fighter beats the second;
// supportPinataFightGetFightAbility(scene, avatar) (sub_82578288, as in scene_pinata_foodsource_pending.h);
// supportPinataFightSetAnim(actor, fightState) (sub_82578730): the fight state's anim set, 0 when it cannot be;
// supportPinataFightCreateProjectile(thrower, last, target) (sub_82577638): a projectile thrown, null for none.
float supportPinataFightAbilityPercentage(avatar::avatarInst_s* first, avatar::avatarInst_s* second);
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);
uint32_t supportPinataFightSetAnim(avatar::avatarInst_s* avatar, uint32_t anim);
avatar::avatarInst_s* supportPinataFightCreateProjectile(avatar::avatarInst_s* thrower, uint32_t last, avatar::avatarInst_s* target);

// supportFxNextGenQuickPos(scene, aid, pos) (sub_8228C2D8): an effect asset played once at pos. (As in fx_pending.h.)
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::entity {

// Whether a pinata projectile was given an electricity effect (+3852, the projectile's own field). Read and written
// inline; native in entity_avatar_pinata_projectile.cpp. (Its stats unit, +2468, is avatar::avatarInstGetObjectStatsUnit.)
uint32_t* entityAvatarPinataProjectileGetHasEffect(avatar::avatarInst_s* projectile);

// entityStatePinataFight_meSetEmitterParams(emitter, pos, dir) (sub_8241D260): the fight's hit effect aimed at the hit
// (stage 1 keeps it with the pinata projectile, game/entity/entity_avatar; a fifth argument, 5, is passed and unread).
void entityStatePinataFight_meSetEmitterParams(fx::fxNextGenEmitter_s* emitter, const ml::mlVec* pos, const ml::mlVec* dir);

// Entity functions converted alongside (game/entity/entity_state and entity_body).

// entityStatePinataGroom_meInstDestruct(state) (sub_82420B80, stage 1 entity_state_pinata_groom.cpp): the body's own
// looking about allowed again; the impact state's table shares it.
void entityStatePinataGroom_meInstDestruct(obj::objInst_s* inst);

// entityBodyPinataGetMaxFlySpeed(body) (sub_8238C2A8): the body's top flying speed.
float entityBodyPinataGetMaxFlySpeed(entityBodyPinataInst_s* body);

// entityBodyPinataNoFlyPeriodBegin(body) (sub_8238C618): the body may not fly for a while.
void entityBodyPinataNoFlyPeriodBegin(entityBodyPinataInst_s* body);

// entityBodyPinataSetDefaultTurningCircleRadius(body) (sub_8238BF98): the body's turning circle back at its default.
void entityBodyPinataSetDefaultTurningCircleRadius(entityBodyPinataInst_s* body);

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60): the pinata takes up or gives up its place on
// its current path's branch; 0 when it cannot.
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);

// entityBodyPinataDeflectSetPriorityFromLogicalSize(body) (sub_823859F0): the body's deflect priority from its logical
// size.
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);

// entityBodyPinataHaloDestruct(halo, scene) (sub_823867C8): the halo's effects let go.
void entityBodyPinataHaloDestruct(entityBodyPinataHalo_s* halo, app::appScene_s* scene);

}  // namespace detip::native::entity
