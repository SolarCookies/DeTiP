#pragma once

// pinataactor body, native: what the native pinata body files call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// scene and its pinata workspace, the garden, the stats records, the entity pinata body that extends this one, the hit
// workspace) and guest globals other modules own are declared as accessors with the offset or address the original
// uses. Declarations other pending headers already have are repeated here word for word; the avatar functions the
// actor's pending headers declare (avatarPosGet, avatarPosSet, avatarRotGetPYR, avatarRotSetPYR, avatarMtxBuild, the
// scale, timer, juice, model, callout and matrix accessors) come from there.

#include <cstdint>

#include "game/actor/actor_pending.h"  // actor_body_pending.h too: the avatar functions and accessors both use
#include "game/anim/anim_pending.h"    // asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/generator2/generator2_types.h"  // support::supportPinataTimeCtrl_s
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animPose_s;  // a model's pose

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarAttach_s;      // how an avatar hangs on its parent
struct avatarVolumeUnit_s;  // a volume record of an avatar's model (the same record as db::dbModelVolume_s)

}  // namespace detip::native::avatar

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body, which extends the pinata body
struct entityHappyMeter_s;  // a pinata body's meter

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::player {

struct playerInst_s;     // a player
struct playerHistory_s;  // a player's history

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;       // a locked hit workspace
struct sceneObjHitWorkspaceMain_s;   // a scene's hit workspaces (+1816 of the scene)
struct sceneObjDeflectWorkspace_s;   // a scene's deflection workspace (+1680 of the scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::avatar {

// avatarInst_s fields read inline: the type (+136, its supportPinataTagClass_e; also in other pending headers), its
// attach (+116, _attach, null for none) and the attach's basis (+16 of it), and its matrix (+656; also in
// pinatajuice_pending.h).
uint32_t avatarInstGetType(const avatarInst_s* avatar);
avatarAttach_s* avatarInstGetAttach(const avatarInst_s* avatar);
const ml::mlMtx44* avatarAttachGetBasis(const avatarAttach_s* attach);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// avatarVolumeGetFirstVolumeUnitMatching(avatar, mask, unused, switchId, checkSwitch) (sub_821EEA50): the avatar's first
// volume of the surfaces in mask (as game/avatar/avatar.h has it; the next one is in avatar_volume_support.h).
const avatarVolumeUnit_s* avatarVolumeGetFirstVolumeUnitMatching(avatarInst_s* inst, uint32_t mask, uint32_t unused, uint32_t switchId, uint32_t checkSwitch);

// avatarModelGetDbModelAid(avatar) (sub_821E9C78): the name of the model asset the avatar was made with.
const char* avatarModelGetDbModelAid(avatarInst_s* inst);

// avatarHit_meInitialiseHits(avatar) (sub_821E4F08) and avatarExtentReset(avatar) (sub_821E2E08): the hits and the
// extent made again for a new model.
void avatarHit_meInitialiseHits(avatarInst_s* inst);
void avatarExtentReset(avatarInst_s* inst);

// avatarMtx_meConstructBasisMatrices(avatar, mtx, inverse, pos) (sub_821EA478) and avatarAttachBuildBasisMtx(avatar)
// (sub_821DF3F8).
void avatarMtx_meConstructBasisMatrices(avatarInst_s* inst, ml::mlMtx44* mtx, ml::mlMtx44* inverse, const ml::mlVec* pos);
void avatarAttachBuildBasisMtx(avatarInst_s* inst);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's hit workspaces (+1816; also in other pending headers), its deflection workspace (+1680), its pinata
// workspace (+18944; also in other pending headers), its first background (pinatabgInst_s: its node at +1644 is 2400
// into it; null when there is none; also in other pending headers) and the game clock state (its +18944, that one's
// +2276, that one's +19204; also in other pending headers). Read inline.
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);
scene::sceneObjDeflectWorkspace_s* appSceneGetObjDeflect(appScene_s* scene);
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);

// The tick counter (+3128) of the scene at +28 of the scene's pinata workspace (+18944). Read inline. (Also in
// avatar_pending.h.)
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (render_D3DXMatrixMultiply, sub_827113F0). (Also in cam_pending.h and db_pending.h.)
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::d3dx

namespace detip::native::entity {

// The entity pinata body's happy meter (+1976; also in pinatajuice_pending.h) and sweet and sour meter (+2108): each a
// dsList2_s of 12 byte events, the id first, as the pinata body's messages walk them.
entityHappyMeter_s* entityBodyGetHappyMeter(entityBodyPinataInst_s* body);
entityHappyMeter_s* entityBodyGetSweetNSourMeter(entityBodyPinataInst_s* body);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0) and meRecalcHappyMeterValue(stats,
// meter) (sub_82387310; the pinata body passes its actor as the first argument). (Also in pinatajuice_pending.h.)
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityHappyMeter_s* meter, uint32_t event, uint32_t amount);
void meRecalcHappyMeterValue(const void* stats, entityHappyMeter_s* meter);

// meRecalcSweetNSourMeterValue(stats, meter) (sub_8238A7A0) and entityBodyPinata_meFixupEventList(actor, meter, event,
// value) (sub_8238A800): the sweet and sour meter worked out again, and an event added to it.
void meRecalcSweetNSourMeterValue(const void* stats, entityHappyMeter_s* meter);
void entityBodyPinata_meFixupEventList(avatar::avatarInst_s* actor, entityHappyMeter_s* meter, uint32_t event, int32_t value);

}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden's clock state (the pointer at +19204; also in other pending headers) and the word at +19116, above 0 when
// a new resident's happy meter gets a boost. Read inline.
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);
int32_t gardenMainGetResidentHappyBoost(const gardenMain_s* garden);

// The garden's scene (+0). Read inline. (Also in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose the model is drawn in. (Also in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in other pending
// headers.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in other
// pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::model {

// A drawn model's mask of the surfaces a volume of an id stands for (the word at +0x20 + 4 * id of the glModel_s). Read
// inline. (Also in scene_astar_pending.h.)
uint32_t modelInstGetVolumeTypeMask(const modelInst_s* model, int32_t id);

}  // namespace detip::native::model

namespace detip::native::net {

}  // namespace detip::native::net

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinata {

// The clock state's +4: the seconds of the day. Read inline. (Also in other pending headers.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::pinataactor {

// _pinataactorBodyPostAnimUpdate(body) (sub_8238D7A0): the pinata body's post anim update, which the stage 1 pinata
// body files do not hold (it lies among the entity pinata body's functions).
void _pinataactorBodyPostAnimUpdate(actor::actorBodyInst_s* body);

}  // namespace detip::native::pinataactor

namespace detip::native::player {

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
// (Also in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

// The player's history (+64). (Also in other pending headers.)
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

// playerInstSendMessage(player, msg) (sub_8252C6B8). (Also in award_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// playerHistoryAddEventEx(history, event, tag, count) (sub_8252BB50): an event of the history added.
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count);

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked. (Also in other pending
// headers.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's ignore list emptied and its partition lock slot given back. (Also in
// other pending headers.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// The locked workspace's ignore list (+268), which the actor is added to; and the hit results of the last test (the
// dsList_s at +12, its results from its base). Read inline.
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);
ds::dsList_s* sceneObjHitWorkspaceGetHitResults(sceneObjHitWorkspace_s* hits);

// sceneObjHitTestStaticSphere(hits, wp, radius, mask, ignoreMask) (sub_822660F8), sceneObjHitTestMovingSphere(hits,
// from, to, radius, mask, ignoreMask) (sub_82265FD8) and sceneObjHitAllocMergedHitResultLists(hits) (sub_82265D90), as
// game/scene's scene_obj.h has them.
int32_t sceneObjHitTestStaticSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask, uint32_t ignoreMask);
int32_t sceneObjHitTestMovingSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask, uint32_t ignoreMask);
ds::dsList_s* sceneObjHitAllocMergedHitResultLists(sceneObjHitWorkspace_s* hitWorkspace);

// sceneObjDeflectCylinderPush(workspace, avatar, base, cylinders, initialBase, count, delta, restart) (sub_82263D80), as
// game/scene's scene_obj.h has it.
int32_t sceneObjDeflectCylinderPush(sceneObjDeflectWorkspace_s* workspace, avatar::avatarInst_s* avatarDeflecting, ml::mlVec* basePosition, prim::PrimCylinder_s* cylinders, const ml::mlVec* cylinderInitialBase, int32_t numberOfCylinders, ml::mlVec* deflectionDelta, int32_t* restartDeflectionTest);

// The pinata workspace's garden main (+2276; also in other pending headers) and the counter the bodies take their scene
// ids from (the byte at +17). Read and written inline.
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
uint8_t* scenePinataGetBodyIdCounter(scenePinata_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::support {

// The name of a class: ClassNames[tagClass] (the guest table at 0x82BA3C20). (Also in other pending headers.)
const char* supportPinataTagClassName(int32_t tagClass);

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8): the base tag of an animal's variant tag. (Also in
// actor_body_pending.h.)
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// supportPinataTimeCtrlInit(ctrl, aid, owner) (sub_825A5178): a time control set up from its time line asset for its
// owner. supportPinataTimeCtrlAlloc(ctrl, time) (sub_825A52B0) and supportPinataTimeCtrlTick(ctrl, time)
// (sub_825A51D8): the time control caught up to, or ticked at, a time of day (a share of the day); also in
// generator2_pending.h. supportPinataTimeCtrl_Serialise(stream, ctrl) (sub_825A53A8).
void supportPinataTimeCtrlInit(supportPinataTimeCtrl_s* ctrl, const char* aid, void* owner);
void supportPinataTimeCtrlAlloc(supportPinataTimeCtrl_s* ctrl, float time);
void supportPinataTimeCtrlTick(supportPinataTimeCtrl_s* ctrl, float time);
int32_t supportPinataTimeCtrl_Serialise(serialise::serialiseStream_s* stream, supportPinataTimeCtrl_s* ctrl);

// supportPinataActorStateAnim_Serialise(stream, anim) (sub_82552E90).
int32_t supportPinataActorStateAnim_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateAnim_s* anim);

// supportAvatarTrailRelease(actor, trail) (sub_8228A1F8): the trail's effect let go.
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);

// supportPinataActorMoveSetOptionalGravity(body, enabled) (sub_82550F78).
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8; also in other pending headers) and
// supportPinataMsg_Send_SetOwner(avatar, owner) (sub_825885B0).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
uint32_t supportPinataMsg_Send_SetOwner(avatar::avatarInst_s* avatar, int32_t owner);

// supportPinataSweetNSourMeterGetEventValue(tag, event) (sub_825A0588): what an event moves a pinata's sweet and sour
// meter by.
int32_t supportPinataSweetNSourMeterGetEventValue(int32_t tag, uint32_t event);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (Also in other pending headers.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC); no history events are added while it is. (Also in
// pinatajuice_pending.h.)
uint32_t uiTutorialGetFrozen();

}  // namespace detip::native::ui
