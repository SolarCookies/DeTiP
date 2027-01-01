#pragma once

// actor body, native: what the native body, move controller, body state and actor anim event files call that has no
// native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// scene, an entity body's perch, the pinata move controller) and guest globals other modules own are declared as
// accessors, with the offset or address the original uses. Declarations other pending headers already have are
// repeated here word for word; where the module being converted alongside (game/avatar) has already declared a
// function in its own header, its signature is the one used.

#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/actor/actor.h"              // actorPosSet
#include "game/actor/actor_mind.h"         // actorBodyFlagIdDb_Serialise
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/pinataactor/pinataactor.h"  // pinataactorInstSetAnimTable
#include "game/obj/obj_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_fwd.h"
#include "game/table/table_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;  // a callout record of a model
struct dbLocatorUnit_s;            // a locator of a model
struct dbModel_s;                  // a model asset

}  // namespace detip::native::db

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // a scene's particle emitters (game/fx)

}  // namespace detip::native::fx

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene, linked to its avatar at its +4

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMoveInst_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarCallout_s;    // an avatar's callouts (+344)
struct dbOpCodeRunTime_s;  // what an effect's op codes are run with

// What avatarCalloutExec runs for each callout record (game/avatar's avatarCalloutExecFunc); the body passes
// none.
using avatarCalloutExecFunc = void (*)(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other);

// avatarInst_s fields read inline. (The first nine also in other pending headers.)
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);         // +248, scene
float avatarInstGetTimerSecs(const avatarInst_s* avatar);               // +124, _timer.secs: the step of this tick
int32_t avatarInstGetTag(const avatarInst_s* avatar);                   // +132, _pinata.tag
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);                    // +176, scale
anim::animMixer_s* avatarInstGetAnimMixer(const avatarInst_s* avatar);  // +272, _anim.mixer
avatarCallout_s* avatarInstGetCallouts(avatarInst_s* avatar);           // +344, _callout
uint32_t* avatarInstGetDeflectMask(avatarInst_s* avatar);               // +368, _deflect.surfaceMask
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);     // +596, _model.draw
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);        // +600, _model.model: nonzero while the avatar occupies space

// More avatarInst_s fields read inline: its velocity (+212), anim table (+264, _anim.table), deflect priority (+380)
// and remote flag (+388, _deflect.remoteAvatarSoIgnoreHits, which the body clears), its extent's animated cylinder
// base (+496), cached base (+532) and whether that is set (+544), its look at list's sentinel (+572, _lookat), its model
// scale (+584, _model.scale), its inverse matrix (+720, _mtx.invBasis) and its expression count (+2288, _expression).
const ml::mlVec* avatarInstGetVelocity(const avatarInst_s* avatar);
anim::animTable_s* avatarInstGetAnimTable(const avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectPriority(avatarInst_s* avatar);
int32_t* avatarInstGetDeflectRemoteAvatarSoIgnoreHits(avatarInst_s* avatar);
const ml::mlVec* avatarInstGetExtentCylinderBase(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetExtentCachedBase(avatarInst_s* avatar);
uint32_t* avatarInstGetExtentCachedIsValid(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetLookAtList(avatarInst_s* avatar);
const ml::mlVec* avatarInstGetModelScaleVec(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetInvMtx(const avatarInst_s* avatar);
int32_t avatarInstGetExpressionCount(const avatarInst_s* avatar);

// avatarPosGet(avatar, pos) (sub_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and avatarRotSetPYR(avatar,
// rot) (sub_821EC198).
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotSetPYR(avatarInst_s* avatar, const ml::mlRot_s* rot);

// avatarVelocitySet(avatar, velocity) (sub_821ED1E8).
void avatarVelocitySet(avatarInst_s* avatar, const ml::mlVec* velocity);

// avatarAnimTableGetAnimTableEntry(avatar, name, postfix) (sub_821DDB10), avatarAnimTableSetAnim(avatar, name,
// postfix) (sub_821DD6D0), avatarAnimTableSetAnimSafe(avatar, name, postfix) (sub_821DD760) and
// avatarAnimTableSetAnimFromExternTableEntry(avatar, table, entry) (sub_821DD800). A postfix of null is none. Native in
// game/avatar/avatar.h; the signatures are copied from there (the entry set is returned, null for none).
const anim::animTableEntry_s* avatarAnimTableGetAnimTableEntry(avatarInst_s* inst, const char* label, const char* variant);
const anim::animTableEntry_s* avatarAnimTableSetAnim(avatarInst_s* inst, const char* label, const char* variant);
const anim::animTableEntry_s* avatarAnimTableSetAnimSafe(avatarInst_s* inst, const char* label, const char* variant);
uint32_t avatarAnimTableSetAnimFromExternTableEntry(avatarInst_s* inst, anim::animTable_s* table, const anim::animTableEntry_s* entry);

// avatarAnimGetStreamCycle(avatar) (sub_821DE830, the first stream's), avatarAnimGetStreamCycleTime(avatar, stream)
// (sub_821DE888) and avatarAnimGetMoveDelta(avatar, delta) (sub_821DE528, nonzero with a delta). Native in
// game/avatar/avatar.h.
float avatarAnimGetStreamCycle(avatarInst_s* inst);
float avatarAnimGetStreamCycleTime(avatarInst_s* inst, uint32_t stream);
int32_t avatarAnimGetMoveDelta(avatarInst_s* inst, ml::mlVec* delta);

// avatarAnimJointGetPositionFromRef(avatar, ref, pos, a) (sub_821DD038): nonzero with the joint's position.
int32_t avatarAnimJointGetPositionFromRef(avatarInst_s* avatar, uint32_t ref, ml::mlVec* pos, uint32_t a);

// avatarModelLocatorGetFirst(avatar, id) (sub_821E7BC0), avatarModelLocatorGetPosition(avatar, locator, pos)
// (sub_821E7D10) and avatarModelLocatorGetRotation(avatar, locator, rot) (sub_821E7D60).
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* avatar, uint32_t id);
void avatarModelLocatorGetPosition(avatarInst_s* avatar, const db::dbLocatorUnit_s* locator, ml::mlVec* pos);
void avatarModelLocatorGetRotation(avatarInst_s* avatar, const db::dbLocatorUnit_s* locator, ml::mlRot_s* rot);

// avatarCalloutIdGetId(name) (sub_821DFE90) and avatarCalloutExec(callout, id, exec, runTime, inst, other)
// (sub_821DFF48).
int32_t avatarCalloutIdGetId(const char* name);
int32_t avatarCalloutExec(avatarCallout_s* callout, int32_t id, avatarCalloutExecFunc exec, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other);

// avatarSfxRequestExecDefault(avatar, channel, cue, a, b, c, volume) (sub_821EC590) and
// avatarEmitterInsertFromAidLocator(avatar, aid, locator, flags, runTime, scale) (sub_821E1728).
int32_t avatarSfxRequestExecDefault(avatarInst_s* inst, uint32_t channel, const char* cue, uint32_t a, uint32_t b, uint32_t c, float volume);
uint32_t avatarEmitterInsertFromAidLocator(avatarInst_s* inst, const uint8_t* aid, int32_t locator, uint32_t flags, const dbOpCodeRunTime_s* runTime, float scale);

// avatarExpressionPostAnimUpdate(avatar) (sub_821E2A10) and avatarExpressionPostAnimBuild(avatar) (sub_821E2B70).
void avatarExpressionPostAnimUpdate(avatarInst_s* avatar);
void avatarExpressionPostAnimBuild(avatarInst_s* avatar);

// avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(avatar) (sub_821E2F00),
// avatarExtentUpdateAnimatedCylinder(avatar, base, above, below, radius) (sub_821E3028),
// avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, mask) (sub_821E30F0),
// avatarVolumeCalculateBoundingCylinderX(avatar, out, mask, average, checkSwitch) (sub_821EF100) and
// avatarPartitionUpdateOccupancy(avatar, force) (sub_821EB6B8).
int32_t avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(avatarInst_s* inst);
void avatarExtentUpdateAnimatedCylinder(avatarInst_s* inst, const ml::mlVec* base, float above, float below, float radius);
void avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatarInst_s* inst, uint32_t mask);
uint32_t avatarVolumeCalculateBoundingCylinderX(avatarInst_s* inst, prim::PrimCylinder_s* out, uint32_t mask, int32_t average, int32_t checkSwitch);
void avatarPartitionUpdateOccupancy(avatarInst_s* inst, int32_t force);

// The op code runtime the effects are started with (the global at 0x83EA04C0, IDA's runTime). (Also in avatar.h.)
dbOpCodeRunTime_s* avatarGetFxRunTime();

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's particle emitters at +3072 (768 words in). Read inline. (Also in bif_pending.h.)
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

// The scene's A* at +212. (Also in diggablesurface_pending.h.)
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);

// The scene's water: whether it has any (the byte at +281) and its surface's height (+408); its effect flags (+432, bit
// 0: breath shows everywhere); and its animation perch table (the table workspace at +0x4A00, its +0x7BC). Read inline.
uint8_t appSceneGetHasWater(const appScene_s* scene);
float appSceneGetWaterHeight(const appScene_s* scene);
uint32_t appSceneGetEffectFlags(const appScene_s* scene);
const table::tableAnimPerches_s* appSceneGetAnimPerches(const appScene_s* scene);

// The game's asset prefix (g_appMainWorkspace +8, the word at 0x83D26F6C). Read inline.
const char* appMainGetAssetPrefix();

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdPrintf(cue, format, ...) (sub_821D9C38): a cue's name printed. audioCueIdGetToken(name) (sub_821D9CD8):
// the token of a cue's name (also in fx_pending.h). audioCueExists(token) (sub_82A4A020): nonzero in the low byte when
// the cue exists.
int32_t audioCueIdPrintf(char* cueId, const char* format, ...);
uint32_t audioCueIdGetToken(const char* name);
uint32_t audioCueExists(uint32_t token);

}  // namespace detip::native::audio

namespace detip::native::entity {

// The pinata move controller's (entityMovePinata, class 68) own fields from +0x70: its gravity mode, three words and
// two floats, which the body resets when a state names the move parameters it handles itself. Written inline.
struct entityMovePinataModes_s {
  uint32_t mode;  // 1 gravity on, 0 off
  uint32_t unknown_74;
  uint32_t unknown_78;
  uint32_t unknown_7C;
  float unknown_80;
  float unknown_84;
};

entityMovePinataModes_s* entityMovePinataGetModes(actor::actorMoveInst_s* move);

}  // namespace detip::native::entity

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. glStringCompareI(a, b) (sub_822271E0): 0 when they
// match in any case. (Also in marker_pending.h and cam_pending.h.)
int32_t glStringCompare(const char* a, const char* b);
int32_t glStringCompareI(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::model {

// The byte at +214 of a model; bits 4 and 5 are the player pinata's variant. Read inline.
uint8_t modelInstGetVariantByte(const modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::player {

// The player pinata's variant (g_player_pinata_variant, the byte at 0x83DBECB5). Written inline.
uint8_t* playerGetPlayerPinataVariant();

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneAStarGetSurfaceTypeAtPosition(astar, pos) (sub_8225CEB0): the surface type under a position. (Native in
// game/scene/scene_astar.h.)
uint8_t sceneAStarGetSurfaceTypeAtPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);

// sceneLookAtChangeOffset(lookAt, jointId, localOffset) (sub_8225FD00; native in game/scene/scene_control.h, where the
// retail build reads neither jointId nor localOffset), and the look at a node of an avatar's look at list belongs to
// (the node is the look at's +4).
void sceneLookAtChangeOffset(sceneLookAt_s* lookAt, int32_t jointId, const ml::mlVec* localOffset);
sceneLookAt_s* sceneLookAtFromAvatarLink(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8): the base tag of an animal's variant tag. (Also in stats_pending.h.)
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// supportFootStepGetBestMatch(cue, tag, suffix, surface) (sub_8228B8B8): the footstep cue of a tag on a surface. (Also
// in fx_pending.h.)
void supportFootStepGetBestMatch(char* cue, const char* tag, const char* suffix, uint32_t surface);

// supportFxNextGenIfMadeThenSetEmitterQuick(scene, time) (sub_8228C448): the emitter last made, if one was, made quick.
int32_t supportFxNextGenIfMadeThenSetEmitterQuick(app::appScene_s* scene, float time);

// supportActorMoveAdjustDeltaForSlopeSimple(move, body, delta) (sub_82286358): a move delta adjusted for the slope
// under the body.
void supportActorMoveAdjustDeltaForSlopeSimple(actor::actorMoveInst_s* move, actor::actorBodyInst_s* body, ml::mlVec* delta);

}  // namespace detip::native::support
