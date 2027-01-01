#pragma once

// entity scenecontrol pinata ruffians, native: what the ruffians, the ruffians appear table (with the profile shop load
// controller's functions that share its source file) and the pest start fights controllers call that has no native
// version yet, beyond entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for.
//
// Fields the original reads inline from structures with no stable native layout yet are accessors with the offset it
// uses: the garden's, the entity pinata body's past the pinata actor body (the entity body agent's
// entityBodyPinataInst_s), the entity pinata mind's past the actor mind, the fight controller's (another part of this
// module) and a stats record's. The entity strategy functions come from the native entity strategy headers.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor)
struct actorMindInst_s;  // an actor's mind (game/actor)

}  // namespace detip::native::actor

namespace detip::native::astar {

struct aStarData_s;  // a scene's A* data (game/astar)

}  // namespace detip::native::astar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

struct entitySceneControlPinataRuffianLists_s;  // the garden's ruffians (entity_scenecontrol_pinata_ruffians_types.h)
struct entityBodyPinataPath_s;                  // a path block of an entity pinata body (game/entity/entity_body_types.h)
struct entityStrategyPinataAnimalInst_s;        // an animal's strategy (game/entity/entity_strategy)

}  // namespace detip::native::entity

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state (stage 1 game/pinata)

}  // namespace detip::native::pinata

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePinataTargetWorkspace_s;  // the pinata workspace's target groups (game/scene/scene_pinata_target_types.h)

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiLocTextArgList_s;  // a localised text's arguments (stage 1 game/ui)

}  // namespace detip::native::ui

namespace detip::native::action {

// actionNetSyncSendOverrideInterfaceAction(inst, unused1, unused2, ability) (sub_822AF4C8): an interface action's
// override sent to the other boxes. (As in action_netsync.h.)
void actionNetSyncSendOverrideInterfaceAction(avatar::avatarInst_s* inst, uint32_t unused1, uint32_t unused2, uint32_t ability);

}  // namespace detip::native::action

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in asset_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene's A* data (+212). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGetDistanceToPointSqr(inst, point) (sub_821EBD00), native in avatar.h; that header clashes with the actor
// pending headers the shared helpers bring in, so it is declared here again.
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// entityMindPinataAnimal_meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior)
// (sub_823966A0): the animal's A* surface costs. (Native in entity_mind_pinata_animal_inst.h.)
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488). (As in
// entity_scenecontrol_pinata_mate_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t willCross);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFight2Inst_s;

// entitySceneControlPinataFight2SetMode(inst, mode) (sub_823CC420) (native in this module: entity_scenecontrol_pinata_fight2.cpp).
void entitySceneControlPinataFight2SetMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenShopBorder_s;

// gardenMainGetGarden() (sub_824E10D8): the garden of the game scene. (As in generator2_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0). (As in bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's ruffians (+19368). Reached inline. (As in actor_mind_pending.h.)
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

// The garden's clock state (+19204). (As in generator2_pending.h.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// gardenShopGetShopBorder(garden) (sub_824E8AB0): the shop's border, nonzero while it is up.
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden);

// gardenShopOpenShop(garden, cursor, a, b, c, d) (sub_824E8370): the garden's shop opened for the cursor.
uint32_t gardenShopOpenShop(gardenMain_s* garden, cursor::cursorInst_s* cursor, int32_t kind, int32_t withTool, uint32_t sceneId, avatar::avatarInst_s* item);

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): a budget exception for a tag (1, 46 clears it). (As in
// generator2_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0): the entry point asset of a tag. (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, a, tag, b) (sub_824E94D0): an unused spawn point of
// the hubs allowed (256 bytes, one per hub), its position and hub; 0 when there is none. The last argument is where
// the spawn point's target handle goes. (As in entity_scenecontrol_pinata_dastardos_pending.h, its last argument
// a handle field.)
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t a, int32_t tag, Ptr<ds::dsHandleUnit_s>* handle);

}  // namespace detip::native::garden

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player.
playerInst_s* playerMainGetHost();

// A player's garden value (+7796). Read inline. (As in scene_pinata_pending.h.)
uint32_t playerInstGetGardenValue(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// The pinata workspace's target groups (+2004), defined in scene_pinata_access.cpp (scene_pinata.h declares it, but
// that header brings in scene_types.h).
scenePinataTargetWorkspace_s* scenePinataGetTargetGroups(sceneMainPinataWorkspace_s* pinata);

// A cursor of the ui game block (+2280), defined in scene_pinata_access.cpp: slot 0 the one at its +20.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTagGetRuffianMinionTypeNumber(tag) (sub_825A2110): a ruffian tag's minion number (1 to 4).
int32_t supportPinataTagGetRuffianMinionTypeNumber(int32_t tag);

// supportPinataTagIsUsable(tag) (sub_825A2168).
int32_t supportPinataTagIsUsable(int32_t tag);

// supportPinataTagClassify(tag) (sub_825A0818): the tag's class.
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTagIsGardenFamilyHelper(tag) (sub_825A1EE8). (As in entity_strategy_pending_eat.h.)
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);

// supportPinataObjIsDecoy(avatar) (sub_8258D258).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataScriptGetNothingHappens() (sub_825931A0): the script wants nothing to happen.
int32_t supportPinataScriptGetNothingHappens();

// supportPinataSceneGetFightController() (sub_825929E0): the scene's fight controller, null for none.
scene::sceneControlObjInst_s* supportPinataSceneGetFightController();

// supportPinataTimeGetJustPassedTime(clock, hour) (sub_825A4818): nonzero on the tick the clock passes the hour.
int32_t supportPinataTimeGetJustPassedTime(const pinata::pinataClockState_s* clock, float hour);

// The messages to an animal (supportPinataMsg_Send_*).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);                         // sub_82588BF8
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player);  // sub_82588B98
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* avatar, uint32_t group, uint32_t slot, const uint32_t* action);  // sub_82589018
int32_t supportPinataMsg_Send_IsActorFighting(avatar::avatarInst_s* avatar);                                                       // sub_8258BE70
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);                                              // sub_8258AB30
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);                                                                        // sub_8258B240
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* actor, const ml::mlVec* pos, avatar::avatarInst_s* scarer, uint32_t a, float seconds);  // sub_82589818
int32_t supportPinataMsg_Send_CanHunterFetchDragon(avatar::avatarInst_s* avatar);                                                  // sub_82589DA8

// supportPinataRewardPlayerForAction(action, key, cursor, avatar, a) (sub_82591160). (As in
// entity_avatar_pinata_bifplant_pending.h.)
void supportPinataRewardPlayerForAction(uint32_t action, uint32_t key, cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// The actor tests and goals of the support module.
int32_t supportPinataActorInteractionCanBeGivenCash(avatar::avatarInst_s* actor);                                 // sub_8254FC68
uint32_t supportPinataActorIsAvailableToFight(avatar::avatarInst_s* actor);                                         // sub_825588D0
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference);             // rex_supportPinataActorIsOnSurfaceWithPreference_82558D28
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);  // sub_825507D8 (as in entity_strategy_pending_id01.h)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);       // sub_82550720 (as in entity_strategy_pending_id01.h)
actor::actorMindGoal_s* supportActorMindGoalAdd_WaitForFlagX(actor::actorMindInst_s* mind, uint32_t unused, uint32_t set);  // sub_82285ED0

// supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, pos, a, target, b, distance, c, d) (sub_825569F8).
// (As in entity_scenecontrol_pinata_hunt_pending.h.)
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);

// supportPinataAStarHasPathingFailedLots(actor) (sub_825604D0) and supportPinataAStarReachCanPathFromActorToPosition(out,
// actor, from, to, flags) (sub_8255F4E8; as in entity_scenecontrol_pinata_hunt_pending.h).
int32_t supportPinataAStarHasPathingFailedLots(avatar::avatarInst_s* actor);
uint32_t supportPinataAStarReachCanPathFromActorToPosition(ds::dsList_s** result, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, uint32_t recalculate);

// supportPinataAnimalTryToFight(avatar, other, strategyId) (sub_8255D210): nonzero when the fight starts. (As in
// entity_scenecontrol_pinata_mate_pending.h.)
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t reason);

// supportPinataFightGetFightAbility(scene, avatar) (sub_82578288).
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been viewed.
int32_t uiGameAlertCheckViewed(uint32_t alert);

}  // namespace detip::native::ui
