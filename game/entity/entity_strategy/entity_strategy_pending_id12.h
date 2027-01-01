#pragma once

// entity strategy, native: what the id12 part's strategy files (entity_strategy_pinata_animal_id, visit to wretched)
// call that is not native yet, or that is native in a header that cannot be included beside actor_support.h yet (one
// part of the module's pending declarations, gathered into entity_strategy_pending.h when the module is done). Each is
// declared with its stage 1 symbol.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarData_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::db {

struct dbLocatorUnit_s;

}  // namespace detip::native::db

namespace detip::native::ds {

struct dsTreeNode_s;
struct dsHandleWorkspace_s;
struct dsHandleUnit_s;

}  // namespace detip::native::ds

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace (gardenMainWorkspace_s)

}  // namespace detip::native::garden

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneRegion_s;           // a region of the scene's regions (64 bytes)
struct sceneRegionWorkspace_s;  // the scene's regions (scene +2824)
struct scenePathObject_s;       // what an actor occupies the A* grid with (avatar +908)

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;
struct statsActorCommon_s;
struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body
struct entityMindPinataAnimalInst_s;

}  // namespace detip::native::entity

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarModelLocatorGetFirst(avatar, id) (native in avatar.h, which cannot be included beside actor_support.h yet).
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* avatar, uint32_t id);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// meRemoveInst(avatar) and meRecursiveRemove(node, parent) (native in scene_obj.h, which cannot be included beside
// actor_support.h yet).
void meRemoveInst(avatar::avatarInst_s* avatar);
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);

// sceneObjMsgSendToAllInScene(scene, msg) (native in scene_obj.h). (Also in actor_pending.h.)
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

// The A* workspace's graph (its first word), read inline.
astar::aStarData_s* sceneAStarGetData(sceneAStar_s* aStarWorkspace);

// The scene's region list walked as the strategies inline it: the first region whose regionId is kind, null when it
// has none; and kind 3's exclusion flag (4) set in a region and in its workspace's flags of all units. (Native in
// scene_access.h.)
sceneRegion_s* sceneRegionWorkspaceFindFirstOfKind(sceneRegionWorkspace_s* regions, uint32_t kind);
void sceneRegionSetFlags(sceneRegion_s* region, uint32_t flags);

// A path object's surface table (its +32's +52). (Native in scene_access.h.)
const astar::aStarSurfaceTable_s* scenePathObjectGetSurfaceTable(scenePathObject_s* pathObject);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's pinata workspace (+18944), its regions (+2824) and its A* workspace (+212). (As in avatar_pending.h and
// actor_pending.h.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::garden {

// The scene of a garden (its +0). (As in other pending headers.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's A* grid half size (+28), read inline.
int32_t gardenMainGetAStarHalfSize(const gardenMain_s* garden);

// The garden's clock state (+19204). (As in generator2_pending.h.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270). (As in entity_body_pinata_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionSetExclusionRegion(garden, id, exclude) (stage 1 guest gardenRegionSetExclusionRegion): the garden
// region's exclusion set or cleared. (As garden.h has it.)
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude);

// gardenRegionClipOffset(garden, kind, pos, inset) (stage 1 guest gardenRegionClipOffset): pos clipped into the region
// by inset.
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);

// gardenPerimeterBoxGetNearest(garden, pos) and gardenPerimeterBoxGetAStarPosWithinClose(garden, box, out, space)
// (stage 1 guests of the same names): the perimeter box nearest pos, and a free A* position close to it for a stand
// space (the space passed in f1 as the original leaves it).
const ml::mlVec* gardenPerimeterBoxGetNearest(gardenMain_s* garden, const ml::mlVec* pos);
int32_t gardenPerimeterBoxGetAStarPosWithinClose(gardenMain_s* garden, const ml::mlVec* box, ml::mlVec* out, float space);

// gardenWayPointsFinishedWithHub(garden, hub) (stage 1 guest gardenWayPointsFinishedWithHub).
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t hub);

// The garden's way points (+196 the count, +200 the 32 byte entries): an entry's marker id (its way point's +44, a half
// word), read inline.
int32_t gardenWayPointsGetCount(const gardenMain_s* garden);
int32_t gardenWayPointsGetMarker(const gardenMain_s* garden, int32_t index);

// gardenEntryPointGetPeekWalkthroughMarkers(tag, a, b, marker) (stage 1 guest). (As in generator2_pending.h.)
int32_t gardenEntryPointGetPeekWalkthroughMarkers(int32_t tag, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker);

}  // namespace detip::native::garden

namespace detip::native::pinata {

// The clock's game hours per real second (+16), read inline.
float pinataClockStateGetGameHoursPerSecond(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::player {

// playerInstGetCurrentPlayer(): the player the pinata code talks to (stage 1 pinataactor::CurrentPlayer, the
// tutorial's player in the tutorial or just for fun mode when it has one, else the local player). (As in
// entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// The player workspace's just for fun mode (0x83DBED4C +52), read inline.
int32_t playerWorkspaceGetJustForFun();

}  // namespace detip::native::player

namespace detip::native::live {

// The signed in user (0x83DBD4EC), whether a user is in a session (0x82C4AC80, 72 bytes a user) and
// liveUserGroupGetSessionKey(user, key). Read inline but the last.
uint32_t liveGetLocalUser();
int32_t liveUserIsInSession(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::entity {

// meAdjustSurfaceCosts(mind, willCrossReluctant, crossBoundary, avoidReluctant) (sub_823966A0). (As in
// entity_strategy_pending_id02.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// A pinata avatar's stats (its juice's stats unit at +2468, the unit's +0), null without; and a plant's mode (+3820,
// 13 to 15 while it dies), read inline.
stats::statsCommon_s* entityAvatarPinataGetStats(avatar::avatarInst_s* avatar);
int32_t entityAvatarPinataBifPlantGetMode(avatar::avatarInst_s* plant);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTable and gameEventNetSyncSendCharacterEvent (as in entity_scenecontrol_pending.h).
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableEx (stage 1 guest): as in bif_pending.h, with the two avatars it is given (its fourth
// and fifth arguments) as avatars.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::ui {

// uiLocTextArgListInit, uiLocTextArgListAddTextArg and uiLocTextArgListRelease (as in bif_pending.h);
// uiLocTextArgListAddTagNameArg(list, tag) (stage 1 guest): a tag's name added.
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);

}  // namespace detip::native::ui

namespace detip::native::pinataactor {

// pinataactorStatsGetAggressionLevel(actor) (native in pinataactor.h, which cannot be included beside the module's
// declarations yet: its pending header declares meCreateSplash differently).
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::support {

// The pinata message senders (stage 1 guests of the same names, in game/support).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);  // (as in entity_state_pinata_perch_pending.h)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);       // (as in generator2_pending.h)
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);  // (as in generator2_pending.h)
uint32_t supportPinataMsg_Send_SetCheered(avatar::avatarInst_s* avatar, float time, avatar::avatarInst_s* cheerer);  // pinatajuice_pending.h has the cheerer as a word
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* avatar, const ml::mlVec* from, avatar::avatarInst_s* scarer, uint32_t a, float time);
float supportPinataMsg_Send_GetAge(avatar::avatarInst_s* avatar);                                         // (as in scene_pinata_foodsource_pending.h)
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* avatar, float health, uint32_t reason, uint32_t a);
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* avatar, uint32_t a, float delay);
bif::bifWatermeter_s* supportPinataMsg_Send_GetWaterMeter(avatar::avatarInst_s* avatar);                     // (as in entity_avatar_pinata_bifplant_pending.h)
uint32_t supportPinataMsg_Send_Water(avatar::avatarInst_s* target, const ml::mlVec* pos, uint32_t unused, uint32_t kind, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_DirectedTowardsAvatar(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t sessionKey);
int32_t supportPinataMsg_Send_GetHeartbroken(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* avatar, uint32_t unavailable);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);       // (as in entity_scenecontrol_pending.h)

// The tags and the script.
uint32_t supportPinataTagIsHiredHelp(int32_t tag);  // (as in pinataactor_pending.h)
int32_t supportPinataTagClassify(int32_t tag);      // (as in entity_strategy_pending_eat.h)
int32_t supportPinataScriptGetNothingHappens();     // (as in generator2_pending.h)
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);  // (as in generator2_pending.h)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);  // (as in diggablesurface_pending.h)

// The pinata actor supports (stage 1 guests of the same names).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);  // (as in entity_strategy_pending_id01.h)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);  // (as in entity_strategy_pending_id01.h)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* target);
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);
uint32_t supportPinataActorPanicSelfDestruct(avatar::avatarInst_s* actor);
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived);
void supportPinataAvatarFrontGetPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, ml::mlVec* out, uint32_t a, uint32_t b);

// The animal and target helpers.
uint32_t supportPinataAnimalIsPositionInTrap(avatar::avatarInst_s* actor, const ml::mlVec* pos);
avatar::avatarInst_s* supportPinataAnimalFindClosestHomeMeetingRequirements(avatar::avatarInst_s* actor);

}  // namespace detip::native::support
