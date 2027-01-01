#pragma once

// entity body pinata, native: what the native pinata body files (entity_body_pinata.cpp and entity_body_pinata/, the
// animal body aside) call that has no native version yet, and the fields they reach in structures not laid out
// natively, as accessors with the guest offset they stand for. Each function is declared with its stage 1 symbol;
// where another pending header already declares one, the signature is the same.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorStrategyInst_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;
struct dbVertexPath_s;


}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneRegionWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsActorMovement_s;

struct statsCommon_s;

// statsActorMovementGetRuntimeSpeed(movement, style, none, kind, unused) (sub_8254B2E8): the speed of a movement style the
// speed table of kind (3 for flying) picks; the float after the kind is a leftover the original passes on.
float statsActorMovementGetRuntimeSpeed(const statsActorMovement_s* movement, int32_t style, uint32_t none, uint32_t kind, float unused);

}  // namespace detip::native::stats

namespace detip::native::support {

using supportPinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;  // as support_pinata_world.h
struct supportPinataAvatarSweet_s;

struct supportAvatarTrail_s;

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::app {

// The scene's first background (the avatar whose list node, +2400 of it, is the first after the scene's background
// list sentinel, +1644 of the scene), null for none. (Also in pinataactor_body_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The app's scene units (five, from g_appSceneWorkspace + 144, 0x83D27000; 504 bytes each): a unit's scene (+4) and
// its state (+16). (Also in avatar_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdPrintf(cue, format, ...) (sub_821D9C38), audioCueIdGetToken(name) (sub_821D9CD8) and audioCueExists(token)
// (sub_82A4A020; nonzero in the low byte when the cue exists). (Also in actor_body_pending.h.)
int32_t audioCueIdPrintf(char* cue, const char* format, ...);
uint32_t audioCueIdGetToken(const char* name);
uint32_t audioCueExists(uint32_t token);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's world position. (Also in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in pinataactor_body_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// entityAvatarPinataPavingSetLit(slab, lit, a) (sub_82351B68): a paving slab lit by a pinata standing on it.
void entityAvatarPinataPavingSetLit(avatar::avatarInst_s* slab, uint32_t lit, uint32_t a);

// A paving slab's lit count (+3780 of the slab), the disco colour index it shows when it goes out (+3788) and whether
// it lights at all (+3784). Read and written inline.
uint32_t* entityAvatarPinataPavingGetLitCount(avatar::avatarInst_s* slab);
uint32_t entityAvatarPinataPavingGetColourIndex(const avatar::avatarInst_s* slab);
uint32_t entityAvatarPinataPavingGetLights(const avatar::avatarInst_s* slab);

// The paving slabs' disco colours (g_entityAvatarPinataPavingDiscoColours, 0x82BD6798, constant data of the paving
// module): a packed colour per index, the index counted from tag 1441.
uint32_t entityAvatarPinataPavingGetDiscoColour(uint32_t index);

// entityAvatarPinataToyCanBePlayedWith(toy, actor, toyData) (sub_823742C0), and the toy's first toy record (the word
// at +0 of the block at +2468 of the toy avatar), null for none.
int32_t entityAvatarPinataToyCanBePlayedWith(avatar::avatarInst_s* toy, avatar::avatarInst_s* actor, void* toyData);
void* entityAvatarPinataToyGetFirstToy(const avatar::avatarInst_s* toy);

// A sweet's data (+3776 of the sweet avatar), which a spawned sweet's initial action is set on. (As in
// entity_avatar_pinata_sweet.h, native there.)
support::supportPinataAvatarSweet_s* entityAvatarPinataSweetGetSweetData(avatar::avatarInst_s* sweet);

}  // namespace detip::native::entity

namespace detip::native::fx {

// The scene's fx workspace (+3072 of the scene). (Also in avatar_pending.h as app::appSceneGetFxNextGen.)

}  // namespace detip::native::fx

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the asset id a game asset label names. (Also in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the avatar a game id names, null for none. (Also in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said. bif_pending.h declares it with the fourth argument a word; the accessory achievement passes the actor.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* actor, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

// gardenMainGetGarden() (sub_824E10D8): the current garden. (Also in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The scene a garden belongs to (the word at +0 of the garden). (Also in pinataactor_body_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (Also in
// scene_pinata_foodsource_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionGetClosestRegionId(garden, pos) (sub_824E80D0): the garden region nearest pos.
int32_t gardenRegionGetClosestRegionId(gardenMain_s* garden, const ml::mlVec* pos);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero while the garden's budget has room for one more.
// (Also in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// The garden's paving grid (32 by 32 cells of 16 bytes from +2472 of the garden): the slab of a cell, null for none.
// Read inline.
avatar::avatarInst_s* gardenMainGetPavingSlab(const gardenMain_s* garden, uint32_t x, uint32_t z);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (Also in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelGetDbVertexPath(model) (sub_822258E8). (Also in avatar_pending.h.)
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

// glModelBlendShapeGetWeightNameFromAbsoluteIndex(model, index) (sub_822240B8): the name of a blend shape weight, null
// past the last.
const char* glModelBlendShapeGetWeightNameFromAbsoluteIndex(model::modelInst_s* model, uint32_t index);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (Also in other
// pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::model {

// The drawn model's blend shape weights (the floats from +340 of the model), by absolute index. Written inline.
float* modelInstGetBlendShapeWeights(modelInst_s* model);

// The two words at +588 and +592 of a drawn model a lit paving slab sets, cleared when it goes out. Written inline.
void modelInstClearPavingLight(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when this box owns the object. (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataactor {

// pinataactorNetSyncSendTwoFlags(actor, a, b) (sub_8250FF08): two flags sent to the other boxes.
void pinataactorNetSyncSendTwoFlags(avatar::avatarInst_s* actor, uint32_t a, uint32_t b);

}  // namespace detip::native::pinataactor

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588). (Also in pinataactor_accessory_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (Also in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, creator) (rex_spawn_supportPinataCreateGeneral,
// 82575AB8). bif_pending.h declares the last argument as flags; the sweets launched pass the actor that made them.
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, avatar::avatarInst_s* creator);

}  // namespace detip::native::spawn

namespace detip::native::support {

// The one message the pinata body sends that is not native yet (the rest are in support_pinata_msg.h).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);  // sub_8258ABE8

// The meters' event values by tag (sub_825799D0, sub_825A0588).
int32_t supportPinataHappyMeterGetEventValue(int32_t tag, uint32_t event);
int32_t supportPinataSweetNSourMeterGetEventValue(int32_t tag, uint32_t event);

// supportPinataAvatarNetSyncCalloutExec(avatar, callout) (sub_82564B58): a callout sent to the other boxes.
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout);

// The label textures (sub_825807B8, sub_82580898, sub_82580428).
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst);
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture);

// The targets an avatar registers in its scene (sub_825A2D90, sub_82547AD8, sub_82547DF8), each held through a handle
// field.
void supportPinataTargetAddAll(app::appScene_s* scene, avatar::avatarInst_s* avatar, int32_t groupType, supportPinataTargetHandle_s* group);
void supportPinataTargetRemoveAll(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group);
void supportPinataTargetUpdateGroup(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group, uint32_t force);

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248): the garden region the avatar stands in, 0 for
// none.
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportPinataActorIsOnSurfaceWithPreference(actor, preference) (rex_supportPinataActorIsOnSurfaceWithPreference,
// 82558D28) and supportPinataAStarIsWpSafeForActorX(actor, wp, a) (sub_8255FC70).
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference);
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* wp, uint32_t a);

// supportPinataAvatarSweetSetInitialActionRestOnFloor(sweet, action, velocity, a, b) (sub_8256DBA0).
void supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t flag, uint32_t value);

// supportAvatarTrailRelease(actor, trail) (sub_8228A1F8). (Also in pinataactor_body_pending.h.)
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);

// meCreateEmittersCalloutCallback (0x8228A250): the callout step that makes a trail's emitters; the trail rides in the
// callout's "other avatar" argument.
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

}  // namespace detip::native::support

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC: no meter event runs down) and released (0x83DC25F0:
// while set no happy meter event is taken). (Also in pinataactor_body_pending.h and pinataactor_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// uiSystemMessageHandler(msg) (sub_8228E258). (Also in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataAchievementsFindEarned(actor, sound, bonus, index) (sub_823A1A60): the accessory achievement
// the actor has earned, nonzero when it has one: its sound's token, the bonus and its index. (As
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements.h has it.)
int32_t entitySceneControlPinataAchievementsFindEarned(avatar::avatarInst_s* actor, uint32_t* sound, int32_t* bonus, uint32_t* index);

}  // namespace detip::native::entity::scenecontrol
