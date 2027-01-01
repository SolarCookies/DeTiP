#pragma once

// entity strategy, native: what the id05 part's strategy files (entity_strategy_pinata_animal_id, goproducing to
// helperentergarden) call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::actor {

struct actorMindInst_s;
struct actorBodyInst_s;
struct actorMindGoal_s;

}  // namespace detip::native::actor

namespace detip::native::stats {

struct statsCommon_s;
struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::scene {

struct scenePathObject_s;  // what an actor occupies the A* grid with (avatarInst_s _pathObject)

// A path object's path search (+0x20). Read inline. (Also in other pending headers.)
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);

// The A* graph of a scene's A* (+0). Read inline. (Also in avatar_pending.h.)
astar::aStarData_s* sceneAStarGetData(const sceneAStar_s* aStar);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's A* at +212. (Also in actor_body_pending.h.)
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::player {

struct playerInst_s;

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C). Inlined by the original. (Also in other pending
// headers.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258): a message told to the ui. (Also in other pending headers.)
uint32_t uiSystemMessageHandler(void* msg);

struct uiLocTextArgList_s;  // a localised text's arguments (stage 1 game/ui)

// uiLocTextArgListInit() (the glMemAlloc and dsList2ConstructX(list, 4, 3, 0) the callers inline), the tag's name added
// as an argument (uiLocTextArgListAddTagNameArg) and the list released (uiLocTextArgListRelease).
uiLocTextArgList_s* uiLocTextArgListInit();
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c), gameEventSendCharacterFromTableEx and
// gameEventNetSyncSendCharacterEvent(player, character, line, a, b, c): a game event character says one of its lines.
// (Also in other pending headers.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t c, avatar::avatarInst_s* allsObj, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::player {

// playerCreditsCredit(player, amount, a) (stage 1 game/player): the player paid amount.
void playerCreditsCredit(playerInst_s* player, uint32_t amount);

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;
struct sceneObjHitWorkspaceMain_s;
struct sceneRegionWorkspace_s;
struct sceneControlWorkspace_s;

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene. (Also in other pending headers.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// sceneSearchFindClosestScaryAvatar(scene, avatar, radius) (sub_8226C680) and sceneObjMsgSendToAllInScene(scene, msg):
// native in game/scene/scene_misc.h and scene_obj.h, which cannot be included beside the actor pending headers yet.
avatar::avatarInst_s* sceneSearchFindClosestScaryAvatar(app::appScene_s* scene, avatar::avatarInst_s* avatar, float radius);
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked; its ignore list (+268,
// read and grown inline); sceneObjHitTestMovingPointVol(hits, from, to, mask) (sub_82266C68): whether the move from
// from to to hits the volumes of the surfaces in mask, to pulled back to the hit; sceneObjHitUnlock(hits), inlined by
// the original. Native in game/scene/scene_obj.h. (Also in other pending headers.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);
int32_t sceneObjHitTestMovingPointVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask);
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's object hits (+1816) and its region workspace (+2824). (Also in other pending headers.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarDeflectAddIgnoreAvatar(inst, other) and avatarDeflectRemoveIgnoreAvatar(inst, other): native in
// game/avatar/avatar.h, which cannot be included beside the actor pending headers yet.
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
void avatarDeflectRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);

// avatarDrawAddToLists(avatar, scene) and avatarDrawRemoveFromLists(avatar, view): native in game/avatar/avatar.h.
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene);
int32_t avatarDrawRemoveFromLists(avatarInst_s* inst, uint32_t view);

}  // namespace detip::native::avatar

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in other
// pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::garden {

struct gardenMain_s;

// gardenWayPointsFinishedWithHub(garden, hub) and gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70): a
// way point hub given up, and the garden region a position lies in. (Also in other pending headers.)
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t hub);
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);

// gardenBudgetIsInSubGardenOrLangston() (sub_824DC1B0): nonzero while the main scene is Pinarctic, Dessert Desert or Langston's shop. (Also in bif_pending.h.)
int32_t gardenBudgetIsInSubGardenOrLangston();

// gardenMainGetTopMostGardenScene() (sub_824E1158). (Also in pinataactor_accessory_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();


}  // namespace detip::native::garden

namespace detip::native::app {

// appSceneGetActiveSceneId() (sub_821C9FA0): the active scene's app scene id. (Also in other pending headers.)
uint32_t appSceneGetActiveSceneId();

// The scene's controllers (+0xEC; their list nodes 112 bytes into each). Read inline. (Also in other pending headers.)
scene::sceneControlWorkspace_s* appSceneGetControllers(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::stats {

// statsAvatarHomeGetType(stats): native in game/stats/stats.h.
uint32_t statsAvatarHomeGetType(const statsCommon_s* stats);

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataActorIsOnSurfaceWithPreference(actor, a): nonzero while the actor stands on a surface it prefers.
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t a);

// The pinata messages sent to an avatar (supportPinataMsg_Send_X): its age set (sub_82588470), a player stat asked
// of or set for the current player (sub_8258ABE8, sub_8258AC58), its fight opponent. (Also in other pending headers.)
uint32_t supportPinataMsg_Send_SetAge(avatar::avatarInst_s* actor, float age);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_SetScared(avatar::avatarInst_s* actor, const ml::mlVec* pos, avatar::avatarInst_s* scarer, uint32_t a, float seconds);

// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, atHead) (sub_82550720): a turn to face point added to
// the mind. (Also in other pending headers.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t atHead);

// supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(strategy, target, face, turn, run, arrived, flag, speed,
// radius, distance) (sub_82557270): a move to a safe spot distance in front of target, then a turn to face it when turn
// is set; *arrived (when given) whether a move was started. Zero when there is no safe spot. The original's unused
// registers (r5 to r8, a stack slot, f1) are left out.
uint32_t supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived, uint32_t flag, float speed, float radius, float distance);

// The harvester's calls: meCanHarvestAvatar(harvester, avatar) (0x82563EC0), whether avatar can be picked up
// (supportPinataPickUpCanBePickedUp), the harvest started on the produce (supportPinataMsg_Send_StartHarvesting) and
// sent over the network (supportPinataAvatarHarvestNetSyncSendHarvest). The out of work alert a helper with nothing
// to do sends (supportPinataHelperSendOutOfWorkAlert) is native: support_pinata_world.h.
uint32_t meCanHarvestAvatar(avatar::avatarInst_s* harvester, avatar::avatarInst_s* avatar);
uint32_t supportPinataPickUpCanBePickedUp(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_StartHarvesting(avatar::avatarInst_s* target, avatar::avatarInst_s* harvester);
void supportPinataAvatarHarvestNetSyncSendHarvest(avatar::avatarInst_s* harvester, avatar::avatarInst_s* produce);

// The interaction messages: whether an avatar is available for interaction (sub_8258AB30), it made unavailable (or
// available again) on top of what it is (sub_8258BE38), a talk finished with it (its answer), a ruffian scared from a
// position. (Also in other pending headers.)
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* actor, uint32_t unavailable);
uint32_t supportPinataMsg_Send_TryScareRuffian(avatar::avatarInst_s* ruffian, const ml::mlVec* pos, uint32_t a);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0) and supportPinataAnimalSetReadyToProduce(actor, ready)
// (sub_8255D3E8). (Also in other pending headers.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);

// The helper's calls: an ability turned on or off (supportPinataMsg_Send_AbilityModify, sub_82588BF8), an avatar made
// to die (supportPinataMsg_Send_Die), the workplace abilities set, a path checked (supportPinataAStarReachCanPath
// FromActorToPosition, sub_8255F4E8), an auto player stat counted and asked (sub_8258ACE8), the player's label put on
// an actor and a label's texture overrides cleared (sub_82580898), the arrivals at home and in the garden (sub_8257C630),
// the contract kind of a helper (supportPinataContractGetContractForHelper, sub_825749D8) and a resident set.
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
uint32_t supportPinataMsg_Send_Die(avatar::avatarInst_s* target, uint32_t cause, float delay);
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t delta);
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);
void supportPinataLabelApplyPlayersLabel(avatar::avatarInst_s* actor);
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);
int32_t supportPinataContractGetContractForHelper(int32_t tag);
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);

// supportPinataAnimalTryToFight(avatar, other, strategyId): nonzero when avatar takes the fight strategy against other.
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, int32_t strategyId);

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityBodyPinataInst_s;
struct entityBodyPinataHappyMeter_s;
struct entityMindPinataAnimalInst_s;

// entityBodyPinataHappyMeterGetMode(body) (sub_82387130) and meRecalcHappyMeterValue(actor, meter) (sub_82387310; the
// body's actor first). (Also in other pending headers, on the opaque body types.)
int32_t entityBodyPinataHappyMeterGetMode(entityBodyPinataInst_s* body);
void meRecalcHappyMeterValue(const avatar::avatarInst_s* actor, entityBodyPinataHappyMeter_s* meter);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will), entityMindPinataAnimalInstGetWillCrossBoundary
// Surface(mind) and meAdjustSurfaceCosts(mind, willCrossReluctant, crossBoundary, notTired): the animal mind's surface
// costs. (Also in other pending headers.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);
uint32_t entityMindPinataAnimalInstGetWillCrossBoundarySurface(entityMindPinataAnimalInst_s* mind);
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// The home (entityAvatarPinataHome): its stats unit (+2468) and residents (+3856, five), a bed reserved for an actor
// (entityAvatarPinataHomeReserveBed) and an actor checked out (entityAvatarPinataHomeCheckOut). (The first two also in
// other pending headers.)
stats::statsManagerUnit_s* entityAvatarPinataHomeGetStatsUnit(const avatar::avatarInst_s* home);
avatar::avatarInst_s* entityAvatarPinataHomeGetResident(const avatar::avatarInst_s* home, uint32_t index);
void entityAvatarPinataHomeReserveBed(avatar::avatarInst_s* home, avatar::avatarInst_s* actor);
uint32_t entityAvatarPinataHomeCheckOut(avatar::avatarInst_s* home, avatar::avatarInst_s* actor, uint32_t a);

}  // namespace detip::native::entity
