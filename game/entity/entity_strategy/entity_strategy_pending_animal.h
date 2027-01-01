#pragma once

// entity strategy, native: what the pinata animal strategy class, the selectors and the controller, herd, resident,
// response, proximity, parent, move request and talk to player files call that is not native yet (one part of the
// module's pending declarations, gathered into entity_strategy_pending.h when the module is done). Each is declared
// with its stage 1 symbol; reused signatures are identical to the other pending headers' that already have them.

#include <cstdint>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/scene/scene_fwd.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;  // the scene's cursors (+2280 of the pinata workspace)

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;     // a garden's main workspace (gardenMainWorkspace_s)

}  // namespace detip::native::garden

namespace detip::native::obj {

struct objInst_s;
struct objParams_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjWorkspace_s;
struct scenePinataCursorTargets_s;
struct scenePinataFoodSourceWorkspace_s;
struct scenePinataTargetWorkspace_s;
struct sceneTimerWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::table {

struct tableStrategyWeights_s;

}  // namespace detip::native::table

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

namespace detip::native::app {

// The regions of a garden scene, its region workspace at +2824.
scene::sceneRegionWorkspace_s* appSceneGetGardenRegions(const appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// The scene's object workspace (+0x620). (As in avatar_pending.h.)
scene::sceneObjWorkspace_s* appSceneGetObj(appScene_s* scene);

// The tick counter (+3128) of the scene at +28 of the scene's pinata workspace (+18944). Read inline. (As in
// avatar_pending.h.)
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);

// The scene's fields the strategy class reads inline, through accessors: sceneMainWorkspace_s (app::appScene_s) and
// its pinata workspace are laid out in scene_types.h, which cannot be included beside actor_pending.h (its forward
// declarations of scene::sceneAStar_s and scene::scenePathObjectSystem_s clash with scene_types.h's aliases). Native
// only: the pinata workspace's strategy weights table id (+0x20 tables, +4 strategyWeights), its target groups (+0x7D4),
// cursors (+0x8E8) and food sources (+0x87C), and the scene's timer (+0xC20).
const table::tableStrategyWeights_s* appSceneGetStrategyWeights(const appScene_s* scene, uint32_t id);
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);
scene::scenePinataCursorTargets_s* appSceneGetPinataCursors(appScene_s* scene);
scene::sceneTimerWorkspace_s* appSceneGetTimer(appScene_s* scene);
scene::scenePinataFoodSourceWorkspace_s* appSceneGetPinataFoodSources(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarPosGetDistanceToAvatar(inst, other) and avatarPosGetDistanceToAvatarSqr(inst, other): native in avatar.h,
// declared again here (identical) as avatar.h cannot be included beside actor_body_pending.h, whose avatarAnimTable
// declarations differ from avatar.h's in their return types.
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other);
float avatarPosGetDistanceToAvatarSqr(avatarInst_s* inst, avatarInst_s* other);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMainGetCursorDirectingActor(actor) (sub_822C3A18 area; as in entity_scenecontrol_pending.h): the cursor
// directing the actor, or null.
cursorInst_s* cursorMainGetCursorDirectingActor(avatar::avatarInst_s* actor);

// cursorMainGetCursor(cursors, key): the cursor of the player box key. (As in pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box.
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// The cursor's fields the talk reads (cursorInst_s is not native yet): +1280 nonzero when its partner cursor stands
// for it, and the avatar of the camera it looks through (its +216 record's +0).
int32_t* cursorInstGetUsesPartner(cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCameraAvatar(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body (its happy meter at +1976)
struct entityHappyMeter_s;  // a pinata body's meter

// meRecalcHappyMeterValue(stats, meter) (sub_82387310; the body's actor is passed as the first argument). (As in
// actor_pending.h.)
void meRecalcHappyMeterValue(const void* stats, entityHappyMeter_s* meter);

// The mating scene control's parameters (objDefId 136): +256 the animal, +260 its mate, +264 the flag. Native in
// entity_scenecontrol_pinata_mate.cpp.
void entitySceneControlPinataMateParamsSet(obj::objParams_s* params, avatar::avatarInst_s* animal, avatar::avatarInst_s* mate, uint8_t flag);

// Whether the interrupt priority order table is built (the strategies' file static at 0x83DBE1BC, whose first word is
// 0 until entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable runs). Native only, owned by the interrupt
// part (entity_strategy_pinata_animal_interrupt.cpp keeps it as gPriorityTableInitialised).
int32_t entityStrategyPinataAnimalInterruptPriorityOrderTableInitialised();

}  // namespace detip::native::entity

namespace detip::native::game {

struct gameIdComplete_s;  // laid out in pinatajuice_types.h until the game module is native

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in
// pinatajuice_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region.
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionContainsPositionMutuallyExclusive(garden, region, pos). (As in scene_pinata_foodsource_pending.h.)
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

// The scene a garden belongs to (its +0). (As in generator2_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::player {

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). (As in
// entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// The player workspace's just for fun flag (+52). (As in entity_scenecontrol_pending.h.)
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataAnimalMateCanParticipate(actor, other) (sub_8255A000 area): nonzero when the two can take part in a
// mating.
uint32_t supportPinataAnimalMateCanParticipate(avatar::avatarInst_s* actor, avatar::avatarInst_s* other);

// supportPinataAnimalMateIsPossible(actor, other, feeling): nonzero when the actor can mate with other. The stage 1
// call passes the other animal where pinataactor_pending.h types its second argument as a word.
uint32_t supportPinataAnimalMateIsPossible(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t* feeling);

// supportPinataMsg_Send_IsAvailableForInteraction(avatar). (As in scene_pinata_foodsource_pending.h.)
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (As in actor_mind_pending.h.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataScriptStoryPreventsTag(tag, scene). (As in generator2_pending.h.)
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);

// supportPinataTagIsPest(tag). (As in actor_pending.h.)
int32_t supportPinataTagIsPest(int32_t tag);

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag. (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player). (As in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state). (As in pinataactor_accessory_pending.h.)
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

// supportPinataMsg_Send_GetBabyCount(avatar): how many babies the avatar has.
int32_t supportPinataMsg_Send_GetBabyCount(avatar::avatarInst_s* avatar);

// supportPinataActorIsOnSurfaceWithPreference(actor, likes): nonzero when the actor stands on a surface it dislikes
// (likes 0) or likes (likes 1).
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t likes);

// supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(actor): the other box told the turn to talk ended.
void supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(avatar::avatarInst_s* actor);

// supportPinataActorInteractionShowSpeechBubbleForActor(actor, speech, playerMustListen, params, saveSpeech,
// phraseType, cursor): the actor's speech bubble shown to the cursor's player.
uint32_t supportPinataActorInteractionShowSpeechBubbleForActor(avatar::avatarInst_s* actor, const char* speech, uint32_t playerMustListen, const ui::uiXuiClassSpeechBubbleParams_s* params, uint32_t saveSpeech, int32_t phraseType, cursor::cursorInst_s* cursor);

}  // namespace detip::native::support

namespace detip::native::support {

// The state transitions' names (supportPinataActorStateTransition_e, 128 bytes apart from 0x820D6048), by transition.
// Native only: pinataactor_tick.cpp keeps the table file local.
const char* supportPinataActorStateTransitionGetName(uint32_t transition);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiXuiClassSpeechBubbleParams_Serialise(stream, params) (sub_822948E8, ui_xui_class_controls.h): a speech bubble's
// params (16 bytes), which this module keeps as bytes (uiXuiClassSpeechBubbleParams_s, entity_strategy_types.h).
struct uiXuiSpeechBubbleParams_s;
int32_t uiXuiClassSpeechBubbleParams_Serialise(serialise::serialiseStream_s* stream, uiXuiSpeechBubbleParams_s* params);

}  // namespace detip::native::ui

namespace detip::native::audio {

// assetIdText_Serialise(stream, text) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written. Native in
// audio_cue.cpp; audio.h cannot be included beside actor_body_pending.h yet (audioCueIdPrintf's return type differs).
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* text);

}  // namespace detip::native::audio
