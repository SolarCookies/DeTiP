#pragma once

// entity strategy, native: what the id01 part's strategy files (entity_strategy_pinata_animal_id, animalhit to
// dastardoscollectsickanimal) call that is not native yet (one part of the module's pending declarations, gathered
// into entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/db/db.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/game_event/game_event_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with (gameEventSendCharacter)

}  // namespace detip::native::ui

namespace detip::native::actor {

struct actorStrategyInst_s;
struct actorMindInst_s;
struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarInst_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::avatar {

struct dbOpCodeRunTime_s;

}  // namespace detip::native::avatar

namespace detip::native::pinataactor {

// pinataactorNetSyncSendBurning(actor, burning) (sub_8250EC10): the other boxes told the actor burns or no longer does.
void pinataactorNetSyncSendBurning(avatar::avatarInst_s* actor, uint32_t burning);

}  // namespace detip::native::pinataactor

namespace detip::native::app {

// appSceneGetSfx(scene): the scene's sound units (+3504). (As in avatar_pending.h.)
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's A* (+212) and regions (+2824), read inline. (Native in app_access.h and scene_access.h.)
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::ds {

struct dsHandleWorkspace_s;
struct dsLinkedListNode_s;
struct dsList2_s;
struct dsTreeNode_s;

}  // namespace detip::native::ds

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::obj {

struct gameIdComplete_s;
struct objInst_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerInst_s;

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (Also in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

// playerMainGetHost(): the host player. (Also in other pending headers.)
playerInst_s* playerMainGetHost();

// The player main workspace's fields read inline (0x83DBED4C): the player (+4), the guest (+24) and whether a guest's
// garden is played (+48 and +52).
playerInst_s* playerMainGetPlayer();
playerInst_s* playerMainGetGuest();
uint32_t playerMainGetGuestGardenPlayed(uint32_t which);

// The helpers busy with the player, a bit each (the word at 0x83DBEDA8, g_helpers_hit_flags). (As game/player/player.h
// declares it.)
uint32_t* playerGetHelpersTalkingFlags();

}  // namespace detip::native::player

namespace detip::native::stats {

struct statsActorCommon_s;
struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbLocator_s;
struct dbLocatorUnit_s;

// dbLocatorGetPosition(unit, mtx, pose, position) (sub_821FB040). (As in avatar_pending.h.) dbLocatorGetNextUnitWithId
// is native: db.h.
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* position);

}  // namespace detip::native::db

namespace detip::native::db {

struct dbModelVolume_s;

// A model volume record's +36 (the climbing size stage 1 reads from a model's first volume). Read inline.
float dbModelVolumeGetClimbSize(const dbModelVolume_s* volume);

}  // namespace detip::native::db

namespace detip::native::ml {

// mlRndInstFloat(seed, chance) (sub_82249C98): a random draw within chance. (Also in other pending headers.)
bool mlRndInstFloat(uint32_t* seed, float chance);

}  // namespace detip::native::ml

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;  // the ruffians' scene control lists (game/entity/entity_scenecontrol)
struct entitySceneControlPinataRuffianNode_s;

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;          // the garden (stage 1 game/garden)

// gardenMainGetGarden() and gardenMainGetScene(garden) (garden +0). (Also in other pending headers.)
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetScene(gardenMain_s* garden);

// The garden's reach and ruffian lists. Read inline.
int32_t gardenMainGetReach(gardenMain_s* garden);
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffianLists(gardenMain_s* garden);  // +19368  // +32, how far a burning animal may run at most

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneSfxUnit_s;
struct scenePartitionCubeWorkspace_s;
struct scenePartitionInst_s;
struct scenePathObject_s;

}  // namespace detip::native::scene

namespace detip::native::scene {

// The scene's pinata workspace fields the strategies read inline (scene->game, sceneMainPinataWorkspace_s in
// scene_types.h, which cannot be included beside actor_support.h yet: actor_body_pending.h and actor_pending.h forward
// declare sceneAStar_s and scenePathObjectSystem_s as structs where scene_types.h has aliases).
const float* scenePinataGetTauntTable(app::appScene_s* scene);                   // game +32 tables, +1940 tauntTable: the chance of a hit back by aggression level from 1
cursor::cursorInst_s* scenePinataGetCursorShown(app::appScene_s* scene);         // game +2280 cursorTargets, +0x14 cursorShown
garden::gardenMain_s* scenePinataGetGarden(app::appScene_s* scene);              // game +2276 garden
scenePartitionCubeWorkspace_s* appSceneGetPartition(app::appScene_s* scene);       // +2648 partition

// A path object's flags (+0x08) and extra cost radius (+0x34), in scene_region_types.h, which cannot be included beside
// actor_support.h yet either (scenePathObjectSystem_s).
uint32_t* scenePathObjectGetFlags(scenePathObject_s* pathObject);
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);  // +0x20
float* scenePathObjectGetExtraCostRadius(scenePathObject_s* pathObject);

// _scenePartitionCubeUpdateOccupancy(partition, entry) (sub_822673C0): the partition's cubes told where the entry is.
// (Also in other pending headers, with scenePartitionCube_s, scene_types.h's name of the workspace.)
void _scenePartitionCubeUpdateOccupancy(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* entry);

}  // namespace detip::native::scene

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box. (Also in other pending
// headers.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// A cursor's camera's avatar (the camera at +216, its avatar at +0) and whether it is driven remotely (+1280). Read
// inline. (Also in other pending headers.)
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneRegionWorkspace_s;
struct scenePinataTargetWorkspace_s;
struct sceneRegion_s;

// The listeners of a scene (+240, the scene controls; each one's node at +112, its next at +4) and the listener a node
// belongs to. Read inline.
ds::dsLinkedListNode_s* sceneGetFirstListenerNode(app::appScene_s* scene);
obj::objInst_s* sceneListenerFromNode(ds::dsLinkedListNode_s* node);

// meFindClose (sub_82547110) and meMatchPinataClass (sub_825472B8) are native: game/scene/scene_pinata_foodsource.h.

// More of the scene's fields read inline (scene_types.h, see above): the pinata workspace's generator (game +2488) and
// the scene's mode (+132).
generator2::generator2Generator_s* scenePinataGetGenerator(app::appScene_s* scene);
int32_t sceneGetMode(app::appScene_s* scene);

// sceneAStarGetNodeFromPosition(aStar, pos): the A* node at pos, -1 for none. Native in scene_astar.h, which cannot be
// included beside actor_support.h yet (sceneAStar_s); the same declaration.
int32_t sceneAStarGetNodeFromPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);
uint8_t sceneAStarGetSurfaceTypeAtPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);

// The scene's region workspace (+0xB08), the first of its regions with an id (3 for the garden's perimeter), and a
// region's id (+0). (As game/scene/scene_access.h declares them.)
struct sceneRegionWorkspace_s;
sceneRegionWorkspace_s* appSceneGetRegionWorkspace(app::appScene_s* scene);
sceneRegion_s* sceneRegionWorkspaceFindFirstOfKind(sceneRegionWorkspace_s* regions, uint32_t kind);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);

// sceneAvatarRemoveInstX(avatar): the avatar taken out of its scene. (Also in other pending headers.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// meRecursiveRemove(child, avatar) (sub_8225D9A8) and meRemoveInst(avatar) (sub_8225D8D0). (As in avatar_pending.h.)
void meRecursiveRemove(ds::dsTreeNode_s* child, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarDrawRemoveFromLists(avatar, view) and avatarDrawAddToLists(avatar, scene): native in avatar.h, which cannot be
// included beside actor_support.h yet (the actor pending headers declare other avatar functions differently); the
// same declarations.
int32_t avatarDrawRemoveFromLists(avatarInst_s* inst, uint32_t view);
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene);
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other);

// avatarEmitterInsertFromAidVolumes(avatar, aid, volume, flags, runTime) and avatarEmitterReleaseFromRef(avatar, id):
// native in avatar.h (see above); the same declarations.
uint32_t avatarEmitterInsertFromAidVolumes(avatarInst_s* inst, const uint8_t* aid, uint32_t volume, uint32_t flags, const dbOpCodeRunTime_s* runTime);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);

// avatarPosSet(avatar, pos) and avatarMtxBuild(avatar). (Also in other pending headers.)
void avatarPosSet(avatarInst_s* avatar, const ml::mlVec* pos);
void avatarMtxBuild(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::garden {

// gardenWayPointsFinishedWithHub(garden, user) (sub_824E93E0): the user's hub is free again.
// gardenObstacleRemoveForAvatar(garden, avatar) (sub_824E37F8, garden_paving.cpp): the avatar's garden obstacle gone.
// gardenRegionGetClosestBoundaryPoint(regions, type, pos, out, a): the closest point of a region boundary of type.
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t user);
void gardenObstacleRemoveForAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar);
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a);

}  // namespace detip::native::garden

namespace detip::native::ui {

// uiSystemMessageHandler(msg), uiGameAlertCheckOpened(alert) (sub_825AD868) and uiGameAlertCheckViewed(alert)
// (sub_825AD8E0). (Also in other pending headers.)
uint32_t uiSystemMessageHandler(void* msg);
int32_t uiGameAlertCheckOpened(uint32_t alert);
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiGameAvatarNewResident(avatar, a) (sub_825AE360): the new resident shown on screen.
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t a);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8): the set in use and a set's count by its byte offset (+244
// the set's total). (As game/ui/ui_game.h declares them; its types header cannot be included beside this one's.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g): a character's line about an avatar.
// gameEventSendNewResident(actor, a, params, b): the new resident game event.
uint32_t gameEventSendNewResident(avatar::avatarInst_s* actor, uint32_t a, gameEventCharacterParams_s* params, uint32_t b);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440) and
// gameEventNetSyncSendCharacterEvent(player, character, line, avatar, a, b). (Also in other pending headers.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);

}  // namespace detip::native::game

namespace detip::native::live {

struct liveSessionInst_s;

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and meLiveMsgsInstReleaseDataBuffer(buffer). (As in
// avatar_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// The current session (g_liveSessions +20, 0x82C4A4EC; read inline) and liveSessionGroupSendMessage(session, a, b, c,
// msgId, channel, d, data, bits, e): a message to the session's members.
liveSessionInst_s* liveSessionsGetCurrent();
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written. (As in
// avatar_pending.h.) netPackPinataCompressXUIDTo(buffer, xuid, bit): a xuid packed at bit; the bits written.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::support {

struct supportPinataAvatarSweet_s;  // a sweet's part (support_pinata_sweet_types.h)

// supportPinataAnimalSetBlendShapesForFrown(actor) (stage 1 guest supportPinataAnimalSetBlendShapesForFrown).
void supportPinataAnimalSetBlendShapesForFrown(avatar::avatarInst_s* actor);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) and
// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, flag): a turn goal added to the mind.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

// supportPinataTagIsGardenFamilyHelper(tag): nonzero for a garden family helper's tag.
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);

// supportPinataActorPosWarp(avatar, pos) (sub_82558B28), supportPinataPermissions_meIsInstClassUnlocked(avatar) and
// supportPinataTagClassify(tag) (sub_825A0818). (Also in other pending headers.)
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
uint32_t supportPinataPermissions_meIsInstClassUnlocked(avatar::avatarInst_s* avatar);
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, radius, a) (sub_82552428) and supportPinataAnimalTryToFight
// (avatar, other, strategyId). (Also in other pending headers.)
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float radius, uint32_t a);
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, int32_t strategyId);

struct supportPinataGameEvent_s;  // a game event (its layout differs by event; each caller lays out its own)

// supportSceneIsThisTheMainGardenScene(scene), supportPinataScriptTutorialPreventsResidency() (it reads no argument),
// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8), supportPinataMsg_Send_GameEvent(event)
// (sub_8258A558), supportPinataMsg_Send_SetResident(avatar, resident, a) (sub_82588800),
// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8) and
// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player) (sub_8258ACE8). (Also in other pending headers.)
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene);
uint32_t supportPinataScriptTutorialPreventsResidency();
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);

// supportPinataActorTalkToPlayerIsWaitingToTalk(actor) (sub_82557C70), supportPinataActorTalkToPlayerIsTalking(actor)
// (sub_82557D38), supportPinataMsg_Send_QueryPlayerActivity() and supportPinataMsg_Send_AbilityQuery(avatar, ability,
// a, player) (sub_82588B98). (Also in other pending headers.)
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor);
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor);
int32_t supportPinataMsg_Send_QueryPlayerActivity();
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player);

// supportPinataMsg_Send_TurnOn(avatar) and supportPinataMsg_Send_BuilderHBUnreachable() (sub_8258C360). (Also in other
// pending headers.)
uint32_t supportPinataMsg_Send_TurnOn(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_BuilderHBUnreachable();

// supportPinataMsg_Send_SetHeartbroken(actor, seconds), supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind) and
// supportPinataActorMindGoalAdd_FlyAroundX(mind, time) (sub_82550260). (Also in other pending headers.)
uint32_t supportPinataMsg_Send_SetHeartbroken(avatar::avatarInst_s* actor, float seconds);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float time);

// supportPinataStrategyHandlePathInterrupts(strategy), supportActorSearchGetUnoccupiedPosInFront(avatar, out, angle)
// and supportPinataActorMindGoalAdd_SetPathTarget(mind, target) (sub_82550A88). (Also in other pending headers.)
int32_t supportPinataStrategyHandlePathInterrupts(entity::entityStrategyPinataAnimalInst_s* strategy);
uint32_t supportActorSearchGetUnoccupiedPosInFront(avatar::avatarInst_s* avatar, ml::mlVec* out, float angle);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* target);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8; also in other pending headers).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityBodyPinataInst_s;
struct entityBodyPinataHappyMeter_s;

// meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior) (sub_823966A0): the entity mind
// part's.
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// entityAvatarPinataMoneySetMode(coin, mode) (sub_8234E4B8): a coin's mode (kMoneyMode*, in
// entity_avatar_pinata_money_types.h, whose MoneyOf gives the fields the strategies set).
void entityAvatarPinataMoneySetMode(avatar::avatarInst_s* coin, uint32_t mode);

// The animals burning now (the burning strategy's count, 0x83DBE1B8), defined natively with the strategy for the water
// flower, which reads it inline (entity_avatar_pinata_bifplant_pending.h).
uint32_t entityStrategyPinataAnimalGetBurningCount();

}  // namespace detip::native::entity

// What confirmfightaudience, coughupsweet, dastardosapproachsickanimal and dastardoscollectsickanimal call besides the
// above (the last of the id01 part's files to be converted).

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero while the garden's budget has room for one more
// of the tag. (As in entity_strategy_pending_id07.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::support {

// supportPinataTagGetShortestName(tag) (sub_825A1B58): the shortest name of tag. (As in bif_pending.h.)
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataAvatarNetSyncCalloutExec(avatar, callout) (sub_82564B58): a callout sent to the other boxes. (As in
// entity_body_pinata_pending.h.)
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout);

}  // namespace detip::native::support

namespace detip::native::entity {

// entityBodyPinataFeelingsNetSyncSendFeelingAndTime(actor, feeling, time) (sub_8237DF48): the other boxes told the
// actor feels it for that time. (As in entity_body_pinata_animal_pending.h.)
void entityBodyPinataFeelingsNetSyncSendFeelingAndTime(avatar::avatarInst_s* actor, uint32_t feeling, float time);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace (the scene control module's)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

// The garden's Dastardos workspace (+19228, 140 bytes in place: the controller, then its runtime). (As in
// entity_strategy_pending_id02.h.)
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags) (rex_spawn_supportPinataCreateGeneral,
// 82575AB8): a new pinata avatar, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::entity {

// A sweet's data (+3776 of the sweet avatar, its supportPinataAvatarSweet_s). (As in entity_avatar_pinata_sweet.h, native
// there.)
support::supportPinataAvatarSweet_s* entityAvatarPinataSweetGetSweetData(avatar::avatarInst_s* sweet);

}  // namespace detip::native::entity

namespace detip::native::scene {

// sceneAStarListGrabUnoccupiedNodes(...) (sub_8225A290): native in scene_astar.h, which cannot be included beside
// actor_support.h yet; the same declaration.
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodes(sceneAStarWorkspace_s* aStarWorkspace, Ptr<astar::aStarNodeList_s>* nodeList, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);

}  // namespace detip::native::scene

namespace detip::native::cursor {

struct cursorMain_s;    // a scene's cursors
struct cursorMarker_s;  // a cursor's marker

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors. (As in support_pinata_shop_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// entity_strategy_pending_id02.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// A cursor's session key byte of its player (+172) and its marker (+224). Read inline. (As in
// support_pinata_shop_pending.h.)
uint8_t cursorInstGetBox(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// cursorMarkerShopHandleItemOnListBeingRemoved(marker, data, avatar, service): the marker told a shop list item goes.
// (As in cursor_marker_shop.h.)
void cursorMarkerShopHandleItemOnListBeingRemoved(cursorMarker_s* marker, int32_t data, avatar::avatarInst_s* avatar, uint32_t service);

}  // namespace detip::native::cursor

namespace detip::native::live {

// The current session (g_liveSessions +20): whether it runs (+12) without a host yet (+484 clear), the case in which
// the juice's interaction possible message is not sent. Read inline. (As in entity_strategy_pending_id02.h.)
uint32_t liveSessionsCurrentWaitsForHost();

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in other pending headers.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68). (As in
// entity_strategy_pending_id02.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);

}  // namespace detip::native::pinatajuice

namespace detip::native::ui {

struct uiLocTextArgList_s;

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line about an avatar with its text arguments. (As in entity_body_pinata_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t c, avatar::avatarInst_s* allsObj, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataObjIsDecoy(avatar) (sub_8258D258) and supportPinataTagIsPest(tag) (sub_825A1CA8). (As in other pending
// headers.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);
int32_t supportPinataTagIsPest(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::avatar {

// avatarPosGetDistanceToPointSqr(inst, point): native in avatar.h, which cannot be included beside actor_support.h yet;
// the same declaration. (As in entity_strategy_pending_id02.h.)
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar
