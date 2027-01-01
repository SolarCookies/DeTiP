#pragma once

// pinataactor, native: what the native pinata actor files (the class, instance, messages, tick, fighting stats and
// strategy; the body, accessory, speech and net sync files have pending headers of their own) call that has no native
// version yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules go
// native.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, an
// entity pinata body and mind, a fence gate, the scene's pinata workspace, the stats assets, the garden, the cursors,
// a model) and guest globals other modules own are declared as accessors with the offset or address the original
// uses. The actor's and the pinata body's pending headers are included for what this module shares with them;
// declarations other pending headers already have are repeated here word for word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_pending.h"  // avatarPosGet, avatarRotSetPYR, avatarMtxBuild, avatarInstGetScene, avatarInstGetTag, avatarInstGetJuice, avatarInstGetModel, avatarInstGetDbModel, avatarInstGetAnimTable, avatarInstGetPathObject, avatarCalloutExec, avatarGetFxRunTime
#include "game/ds/ds_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"  // entityBodyPinataAnimalSetVariantColour
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_accessory.h"  // the accessory, speech bank and net sync functions
#include "game/pinataactor/pinataactor_body_pending.h"  // appSceneGetPinata, appSceneGetFirstBackground, scenePinataGetGardenMain, gardenMainGetScene, playerInstGetCurrentPlayer, playerInstGetHistory, uiTutorialGetFrozen, supportPinataObjIsDecoy, supportPinataMsg_Send_AbilityModify, avatarInstGetType, objIdIsLocal
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animTable_s;  // an avatar's animation table (game/anim)

}  // namespace detip::native::anim

namespace detip::native::cursor {

struct cursorInst_s;     // a player's cursor
struct cursorDisplay_s;  // the avatar display a cursor opens

}  // namespace detip::native::cursor

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message as platform::online names it (the home's and the crate's modules)

}  // namespace detip::native::platform::online

namespace detip::native::db {

struct dbModel_s;        // a model asset

}  // namespace detip::native::db

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body, which a pinata actor's body is in the game
struct entityBodyPinataAnimalInst_s;      // an entity pinata animal body (which starts with the pinata body)
struct entityBodyPinataAnimalFeelings_s;  // an animal body's feelings (+2592)
struct entityMind_s;      // an entity pinata mind, which a pinata actor's mind is in the game
struct entityFeelings_s;  // a pinata body's feelings (+2592)

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;  // a garden

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;  // a garden's visitor generator (game/generator2)

}  // namespace detip::native::generator2

namespace detip::native::live {

struct netPackInst_s;  // a net pack table of the pinata net workspace

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;     // a player
struct playerHistory_s;  // a player's history of events

}  // namespace detip::native::player

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::scene {

struct sceneObjDrawParams_s;          // what a draw is given
struct scenePathObject_s;             // what an actor occupies the A* grid with
struct scenePinataTriggerWorkspace_s;  // a garden's triggers

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::avatar {

struct avatarAnim_s;           // an avatar's animation (+264)
struct avatarModelMembrane_s;  // a model's membranes

// The avatar's juice pointer (+120), set to the pinata actor's own juice when it is made. Written inline.
void avatarInstSetJuice(avatarInst_s* avatar, pinatajuice::pinatajuiceInst_s* juice);

// The avatar's maturity (+144; the pinata actor files read it as being in the garden), model scale (+592) and the
// frame its model was last drawn in (+628). Read inline. (The first two also in obj_pending.h.)
uint32_t avatarInstGetIsMature(const avatarInst_s* avatar);
float avatarInstGetModelScale(const avatarInst_s* avatar);
uint32_t avatarInstGetDrawFrame(const avatarInst_s* avatar);

// The avatar's animation (+264), its table (+264, its first word) written and whether the avatar owns the table as an
// asset (+268). Read and written inline.
avatarAnim_s* avatarInstGetAnim(avatarInst_s* avatar);
void avatarInstSetAnimTable(avatarInst_s* avatar, anim::animTable_s* table);
uint32_t* avatarInstGetAnimTableIsAsset(avatarInst_s* avatar);

// avatarAnim_Serialise(stream, anim) (sub_821DDD20).
int32_t avatarAnim_Serialise(serialise::serialiseStream_s* stream, avatarAnim_s* anim);

// The objects the avatar owns, told when it is killed (a dsList_s of instances at +384). Read inline.
ds::dsList_s* avatarInstGetChildren(avatarInst_s* avatar);

// The avatar's step this tick (+124, _timer.secs) and the scale of its time (+128, _timer.scalar). Written inline.
float* avatarInstGetTimerSecsSlot(avatarInst_s* avatar);
float* avatarInstGetTimerScalar(avatarInst_s* avatar);

// avatarModelClearColourDisplacement(avatar) (sub_821E9FE0), avatarModelSetColourDisplacementForVariant(avatar,
// variant, blend) (sub_821EA088) and avatarModelMembraneConstruct(model, membranes, scale) (sub_821E7DC8). (As in
// avatar.h.)
void avatarModelClearColourDisplacement(avatarInst_s* inst);
void avatarModelSetColourDisplacementForVariant(avatarInst_s* inst, int32_t variant, float blend);
void avatarModelMembraneConstruct(const db::dbModel_s* model, avatarModelMembrane_s* membranes, const ml::mlVec* scale);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The cutscenes allocated (the guest word at 0x83D28CE4) and their flags (0x83D28CE8; 0x80 keeps the avatars running
// through a cutscene). (The first also in pinatajuice_pending.h.)
uint32_t appGetAllocatedCutscenes();
uint32_t appGetCutsceneFlags();

// The scene workspace's units (0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) and its scene type
// (appSceneId_e, +16). Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene workspace's current unit (its +0xC64, 0x83D27BD4) and that unit's scene (+4): null when either is. Read
// inline.
appScene_s* appSceneWorkspaceGetCurrentScene();

}  // namespace detip::native::app

namespace detip::native::cursor {

// The cursor's avatar display (+220) and the avatar a display shows (+12). Read inline.
cursorDisplay_s* cursorInstGetDisplay(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorDisplayGetAvatar(const cursorDisplay_s* display);

}  // namespace detip::native::cursor

namespace detip::native::db {

// A model's extent (dbModelGetExtent, its bounding sphere radius the clearance a move keeps) is native in
// game/db/db.h.

}  // namespace detip::native::db

namespace detip::native::entity {

// The animal body's feelings (+2592; entity_body_pinata_fields.h), the pinata body's variant colours (+2936 and +2940) and variant (+2948), the game ids live
// messages give it (+2498, +2492 and +2504), its hit points (+2788) and their timer (+2784), the icon a remote pinata
// shows (its tag at +2900, whether it has one at +2904) and the trick a live message asks for (+4128). Read and written
// inline.
entityBodyPinataAnimalFeelings_s* entityBodyGetFeelings(entityBodyPinataAnimalInst_s* body);
uint32_t entityBodyGetVariantColourA(const entityBodyPinataInst_s* body);
uint32_t entityBodyGetVariantColourB(const entityBodyPinataInst_s* body);
int32_t entityBodyGetVariant(const entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdA(entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdB(entityBodyPinataInst_s* body);
obj::gameIdComplete_s* entityBodyGetLiveAvatarIdC(entityBodyPinataInst_s* body);
int32_t* entityBodyGetHitPoints(entityBodyPinataInst_s* body);
float* entityBodyGetHitPointsTimer(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetIconTag(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetHasIcon(entityBodyPinataInst_s* body);
uint32_t* entityBodyGetTrickWanted(entityBodyPinataInst_s* body);

// entityBodyPinataAnimalFeelingsClear(body, feelings, feeling, endHalo) (sub_8237E820) and
// entityBodyPinataAnimalFeelingsSet(body, feelings, feeling, time, scene) (sub_8237E668), on the animal body (native in
// entity_body_pinata_animal_feelings.h).
void entityBodyPinataAnimalFeelingsClear(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, uint32_t endHalo);
void entityBodyPinataAnimalFeelingsSet(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalFeelings_s* feelings, uint32_t feeling, float time, app::appScene_s* scene);

// entityBodyPinataHappyMeterGetMode(body) (sub_82387130) and entityBodyPinataHappyMeterGetValue(body) (sub_82387248).
int32_t entityBodyPinataHappyMeterGetMode(entityBodyPinataInst_s* body);
int32_t entityBodyPinataHappyMeterGetValue(entityBodyPinataInst_s* body);

// entityBodyPinataAnimalTricksLearnTrick(body, learner, trick) (sub_823823D0) and
// entityBodyPinataAnimalTricksSetLearningWindow(body, active) (sub_82382670), on the animal body (native in
// entity_body_pinata_animal_tricks.cpp).
void entityBodyPinataAnimalTricksLearnTrick(entityBodyPinataAnimalInst_s* body, uint32_t learner, int32_t trick);
void entityBodyPinataAnimalTricksSetLearningWindow(entityBodyPinataAnimalInst_s* body, uint32_t active);

// The entity modules' handlers of a live message of the actor's copy (the message and the bit its data starts at):
// entityBodyPinataFeelingsNetSyncHandleFeelingAndTime (sub_8237E0C0), entityStatePinataAnim2StandNetSyncHandleAnim
// (sub_824163A0, on the body), entitySceneControlPinataNetCorrectHandleActorMsg (sub_823F53B0),
// entityAvatarPinataHomeNetSyncHandleAnimalLeft (sub_823454C0), entityAvatarPinataCrateNetSyncHandleAvatarPacked
// (sub_823297E0) and entityAvatarPinataCrateNetSyncHandleUnmarked (sub_82329B28).
void entityBodyPinataFeelingsNetSyncHandleFeelingAndTime(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
// The anim to stand handler takes the entity body; the home's and the crate's handlers name the message with
// platform::online's record, as their modules do.
void entityStatePinataAnim2StandNetSyncHandleAnim(entityBodyPinataInst_s* body, live::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataHomeNetSyncHandleAnimalLeft(avatar::avatarInst_s* animal, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncHandleAvatarPacked(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncHandleUnmarked(avatar::avatarInst_s* avatar, platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataNetCorrectHandleActorMsg(actor, msg, size) (sub_823F53B0).
void entitySceneControlPinataNetCorrectHandleActorMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t size);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// meCreateSplash(actor, inWater) (sub_82438F68): the splash of a pinata going into the water, or out of it.
uint32_t meCreateSplash(avatar::avatarInst_s* actor, uint32_t inWater);


}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden's triggers (+19200). (Also in scene_pinata_pending.h.)
scene::scenePinataTriggerWorkspace_s* gardenMainGetTriggers(const gardenMain_s* garden);

// Whether the garden scales the pinatas' aggression (+0x4AC4) and by how much (+0x4AC8). Read inline.
int32_t gardenMainGetAggressionScaled(const gardenMain_s* garden);
float gardenMainGetAggressionScale(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (game/gl)

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (Also in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

// A model's model asset (+8), light scalar (+648), tint colour (+584, a packed colour word) and whether it is tinted
// (+588). Read and written inline.
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
float* glModelGetLightScalar(model::modelInst_s* model);
uint32_t* glModelGetTintColour(model::modelInst_s* model);
uint32_t* glModelGetTintOn(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (the CRT's). (Also in actor_mind_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (Also in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// Whether the user group's slot of a user holds a user (the word at 0x82C4AC80 + user * 72), and
// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (Also in asset_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the buffer let go (inlined), and
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (Also in
// asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// A rename's live string check: liveSupportStringVerifyReleaseData(verify) (sub_8223E230) and
// liveSupportStringVerifyHasFinishedProcessing(verify, done) (sub_8223E348); the result of the service's answer for the
// first string (read inline through the address at +2 of the reply; natively live_support_string.cpp reads the native
// reply) and the string checked (the address at +2 of the list's first block). Read inline.
void liveSupportStringVerifyReleaseData(liveSupportStringVerify_s* verify);
uint32_t liveSupportStringVerifyHasFinishedProcessing(liveSupportStringVerify_s* verify, uint32_t* done);
int32_t liveSupportStringVerifyReplyGetResult(const void* reply);
const char16_t* liveSupportStringVerifyGetString(const liveSupportStringVerify_s* verify);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressFrom(pack, buffer, data, a, bitOffset) (sub_8224EAE0). (Also in asset_pending.h.)
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78): a flag read; the bits read.
// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8): a session key; the bits read.
// netPackCommonAvatarFrom(buffer, id, bit, a) (sub_822228D0): a game id read; the bits read. (The first two also in
// avatar_pending.h, under platform::online.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// The pinata net workspace's pack tables the live messages unpack with: the feelings (0x83DBDB88), the variant colour
// (0x83DBEB20 + 48), the tag (0x83DBE370 + 272) and the requirements (0x83DBE370 + 464).
live::netPackInst_s* netPackGetPinataFeelingsPack();
live::netPackInst_s* netPackGetPinataColourPack();
live::netPackInst_s* netPackGetPinataTagPack();
live::netPackInst_s* netPackGetPinataRequirementsPack();

}  // namespace detip::native::net

namespace detip::native::pinataavatar {

// pinataavatarAdjustOccupancyFromParams(avatar, visible) (sub_82513460): the juice's insert callback, and
// _pinataavatarNetSyncCanSync(inst) (sub_82515210): the pinata classes' should sync call.
void pinataavatarAdjustOccupancyFromParams(avatar::avatarInst_s* avatar, uint32_t visible);
uint32_t _pinataavatarNetSyncCanSync(const obj::objInst_s* inst);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// What the juice calls to move its actor (+436) and to read its happy meter (+448), and the second insert callback
// (+440, the same function as onInsert at +444). The native pinatajuiceInst_s has no field of these types there (its
// onSetXZ takes words, and +440 and +448 are unnamed), so they are written through accessors.
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* xyz, const ml::mlRot_s* pyr);
using pinatajuiceGetMeterValueFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc function);
void pinatajuiceInstSetOnInsertFirst(pinatajuiceInst_s* juice, pinatajuiceOnInsertFunc function);
void pinatajuiceInstSetGetMeterValue(pinatajuiceInst_s* juice, pinatajuiceGetMeterValueFunc function);

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588), pinatajuiceNetSyncSendRenamed(avatar, name)
// (sub_82521238) and pinatajuiceNetSyncHandleExtraValues(juice, msg, offset) (sub_82521CE0): they pack or unpack
// guest network bits. (The first also in pinatajuice_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);
void pinatajuiceNetSyncSendRenamed(avatar::avatarInst_s* avatar, const char16_t* name);
uint32_t pinatajuiceNetSyncHandleExtraValues(pinatajuiceInst_s* juice, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

// playerHistoryGetEventCount(history, event, tag) (sub_8252BC00). (Also in generator2_pending.h.)
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);

}  // namespace detip::native::player

namespace detip::native::requirements {

// requirementsMemoryHandleEventMsg(actor, msg, offset) (sub_82536130): it unpacks guest network bits.
uint32_t requirementsMemoryHandleEventMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::requirements

namespace detip::native::scene {

// A draw's frame count (the word at +14792 of the block at +16 of the draw params). Read inline.
uint32_t sceneObjDrawParamsGetFrame(const sceneObjDrawParams_s* params);

// The pinata workspace's tick counters (from +8: the mate check's at +3, the tick slot's at +11), its visitor
// generator (+2488) and its two cursors (+2280 +20, the local one, and +2280 +24). Read and written inline.
uint8_t* scenePinataGetTickCounters(scenePinata_s* pinata);
generator2::generator2Generator_s* scenePinataGetGenerator2(scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetLocalCursor(scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetSecondCursor(scenePinata_s* pinata);

// The garden triggers (scenePinataTriggerInit, RegisterAvatar, Free, UnregisterAvatar and their serialisers) are native
// in game/scene/scene_pinata_astar.h, scenePinataFencePanelsGetNodesForPathingThroughGate in
// game/scene/scene_pinata_target.h and scenePathPassesThrough in game/scene/scene_region.h.

}  // namespace detip::native::scene

namespace detip::native::support {

// The pinata animation tables: supportPinataAnimTableGetReference(tag) (sub_8255E2E8) and
// supportPinataAnimTableDiscardReference(tag, table) (sub_8255E5A8).
anim::animTable_s* supportPinataAnimTableGetReference(int32_t tag);
void supportPinataAnimTableDiscardReference(int32_t tag);

// supportPinataCutsceneAvatarShouldBeHidden(avatar) (sub_82576970). (Also in pinatajuice_pending.h.)
int32_t supportPinataCutsceneAvatarShouldBeHidden(avatar::avatarInst_s* avatar);

// The label: supportPinataLabelGetCurrentTexture(actor) (sub_825807B8), supportPinataLabelClearTextureOverrides(juice)
// (sub_82580898; also in pinatajuice_pending.h) and supportPinataLabelCreateTextureOverride(actor, texture)
// (sub_82580428).
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst);
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture);

// supportPinataCallout_meRegisterActorCalloutAsset(actor) (sub_82573658), supportPinataCallout_meRegisterAvatarCallout
// Asset(actor) (sub_82573560) and supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(actor) (sub_82560890).
uint32_t supportPinataCallout_meRegisterActorCalloutAsset(avatar::avatarInst_s* actor);
uint32_t supportPinataCallout_meRegisterAvatarCalloutAsset(avatar::avatarInst_s* actor);
uint32_t supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar::avatarInst_s* actor);

// The object type of a tag class: the word for tagClass in the guest table at 0x820D36F0, 1 for an actor. (Also in
// pinatajuice_pending.h.)
int32_t supportPinataTagClassObjType(uint32_t tagClass);

// supportPinataTagClassify(tag) (sub_825A0818), supportPinataTagIsHiredHelp(tag) (sub_825A1CF8) and
// supportPinataTagGetIconAid(tag, aid) (sub_8255B988). (The first also in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
void supportPinataTagGetIconAid(int32_t tag, uint8_t* aid);

// The pinata messages the actor sends: supportPinataMsg_Send_SetResident (sub_82588800), _TalkToPlayerStop
// (sub_8258AA38), _ValueChanged (sub_8258C040), _JournalEntryUnlock (sub_8258B240), _SetClearPlayerStatForPlayer
// (sub_8258AC58), _IsAvailableForCursorInteraction (sub_8258AB90) and _GetLogicalSize (sub_8258A330). (Most also in
// other pending headers.)
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);
uint32_t supportPinataMsg_Send_TalkToPlayerStop(avatar::avatarInst_s* target, obj::objInst_s* other);
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* target, const ml::mlVec* pos, avatar::avatarInst_s* source, uint32_t kind, float amount);
void supportPinataMsg_Send_ValueChanged(avatar::avatarInst_s* avatar);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
uint32_t supportPinataMsg_Send_IsAvailableForCursorInteraction(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);

// supportAnimGetTotalMoveData(move, aid) (sub_82286728): nonzero with how far the animation an aid text names moves.
// (pinatajuice_pending.h declares it returning nothing; the fly timings test its answer.)
int32_t supportAnimGetTotalMoveData(ml::mlVec4* move, const char* aid);

// The actor's talk to the player: supportPinataActorTalkToPlayerIsWaitingToTalk (sub_82557C70), _IsTalking
// (sub_82557D38), _Start (sub_825577A0), _Stop (sub_82557B50) and _Tick (sub_825578B0).
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor);
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor);
void supportPinataActorTalkToPlayerStart(avatar::avatarInst_s* actor, const char* speech, uint32_t mustListen, int32_t standState, int32_t phraseType, const uint8_t* settings);
void supportPinataActorTalkToPlayerStop(avatar::avatarInst_s* actor);
void supportPinataActorTalkToPlayerTick(avatar::avatarInst_s* actor);

// supportPinataActorInteractionCanBeGivenCash(actor) (sub_8254FC68) and supportPinataHelperGiveMoneyStart(actor,
// amount) (sub_8257C798).
int32_t supportPinataActorInteractionCanBeGivenCash(avatar::avatarInst_s* actor);
uint32_t supportPinataHelperGiveMoneyStart(avatar::avatarInst_s* actor, uint32_t amount);

// supportPinataAnimalMateIsPossible(actor, partner, full) (sub_8255B0B8), supportPinataAnimalIsVariant(actor)
// (sub_8255D5A8) and supportPinataAnimalSetReadyToProduce(actor, ready) (sub_8255D3E8).
uint32_t supportPinataAnimalMateIsPossible(avatar::avatarInst_s* actor, avatar::avatarInst_s* partner, uint32_t* full);
uint32_t supportPinataAnimalIsVariant(avatar::avatarInst_s* actor);
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);

// supportPinataActorExplodeReformWaitForEnd(actor) (sub_8254E790),
// supportPinataActorExplodeAndReconstruct(actor) (sub_82558368) and supportPinataActorBodyTestForInWater(actor, body)
// (sub_8254E620).
void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor);
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor);
void supportPinataActorBodyTestForInWater(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);

// The support modules' handlers of a live message of the actor's copy (the message and the bit its data starts at):
// supportPinataImpactNetSyncHandleExplode (sub_8257E6B8), _HandleHitPoints (sub_8257E940, the hit points left) and
// _HandleImpactSfx (sub_8257ECE0), supportPinataAvatarHarvestNetSyncHandleHarvest (sub_82563870),
// supportPinataAvatarEatNetSyncHandleEat (sub_82560F80), supportPinataFightCreateProjectileRemote (sub_825777F8),
// supportPinataAvatarHideHandleMessage (sub_825646B0) and supportPinataActorInteractionNetSyncHandleRecvMsg
// (sub_8254F468, with the message id and a third word).
void supportPinataImpactNetSyncHandleExplode(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t supportPinataImpactNetSyncHandleHitPoints(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
void supportPinataImpactNetSyncHandleImpactSfx(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
void supportPinataAvatarHarvestNetSyncHandleHarvest(avatar::avatarInst_s* harvester, const live::liveMsg_s* msg, uint32_t offset);
void supportPinataAvatarEatNetSyncHandleEat(avatar::avatarInst_s* eater, const live::liveMsg_s* msg, uint32_t offset);
avatar::avatarInst_s* supportPinataFightCreateProjectileRemote(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
void supportPinataAvatarHideHandleMessage(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
uint32_t supportPinataActorInteractionNetSyncHandleRecvMsg(avatar::avatarInst_s* actor, uint32_t id, live::liveMsg_s* msg, uint32_t offset);

// supportPinataTalkToPlayerData_Serialise(stream, data) (sub_82557F78) and
// supportPinataActorAccessoryWorkspace_Serialise(stream, workspace) (sub_8254E240).
int32_t supportPinataTalkToPlayerData_Serialise(serialise::serialiseStream_s* stream, supportPinataTalkToPlayerData_s* data);
int32_t supportPinataActorAccessoryWorkspace_Serialise(serialise::serialiseStream_s* stream, pinataactor::pinataactorAccessories_s* workspace);

}  // namespace detip::native::support

namespace detip::native::ui {

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0), and the signed in user of
// MeUiSystemInst (0x83DBD4C0 +0x2C; also in asset_pending.h).
uint32_t uiTutorialGetReleased();
uint32_t uiSystemInstGetUserIndex();

// uiGameAvatarShowDisplay(cursor, avatar) (sub_825ADA88) and uiGameAvatarCloseDisplay(cursor, avatar, a)
// (sub_825ADF50). (Also in pinatajuice_pending.h.)
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

}  // namespace detip::native::ui

// This module's own functions left out of the native version (fork F's files: they unpack guest network bits),
// declared for the native code that calls them: the accessories' live message handlers
// pinataactorAccessoryHandleLiveMsgNew (sub_82500850) and pinataactorAccessoryHandleLiveMsgRemove (sub_82500BD8), and
// the net sync live message handlers pinataactorNetSyncHandleDirectedTowards (sub_8250E330),
// _HandleDirectedTowardsPos (sub_8250E490), _HandleHealth (sub_8250E740), _HandleTinkerFX (sub_8250EF60),
// _HandleEvolveStuff (sub_8250F530), _HandleTrailFx (sub_8250F738) and _HandleTwoFlags (sub_825100C8). The rest of the
// accessory, speech bank and net sync functions this module's files call are native (pinataactor_accessory.h).

namespace detip::native::pinataactor {

uint32_t pinataactorAccessoryHandleLiveMsgNew(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorAccessoryHandleLiveMsgRemove(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleDirectedTowards(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset, uint32_t extra);
uint32_t pinataactorNetSyncHandleDirectedTowardsPos(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleHealth(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleTinkerFX(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleEvolveStuff(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleTrailFx(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);
uint32_t pinataactorNetSyncHandleTwoFlags(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::pinataactor
