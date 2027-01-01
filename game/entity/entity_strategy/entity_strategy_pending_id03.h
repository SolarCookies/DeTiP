#pragma once

// entity strategy, native: what the Enter, Escape, Evolve, ExcludedSurfacePanic, Exercise and Exit strategies (part
// id03 of the module) call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol; the fields of other
// modules' structures that are still padding there are reached through accessors, with their guest offsets.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/game_event/game_event_types.h"
#include "game/player/player.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarVertexPathBranch_s;
struct dbOpCodeRunTime_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;

}  // namespace detip::native::db

namespace detip::native::avatar {

// Native in game/avatar (avatar.h), repeated word for word: avatar.h clashes with actor_body_pending.h, which the actor
// headers bring in.
dbOpCodeRunTime_s* avatarGetFxRunTime();
uint32_t avatarEmitterInsertFromAidVolumes(avatarInst_s* inst, const uint8_t* aid, uint32_t volume, uint32_t flags, const dbOpCodeRunTime_s* runTime);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
int32_t meRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
avatarVertexPathBranch_s* avatarVertexPathGetCurrentBranchForActor(avatarInst_s* actor);

}  // namespace detip::native::avatar

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarInst_s;
struct aStarNodeList_s;

}  // namespace detip::native::astar

namespace detip::native::garden {

struct gardenMain_s;     // a garden's way points and main workspace (gardenMainWorkspace_s); its scene at +0

// gardenWayPointsHub_s (name proposed): a way point hub of a garden (its position at +8, its kind at +52).
struct gardenWayPointsHub_s;

// gardenWayPointsFinishedWithHub(garden, user) (sub_824E93E0): the user's hub is free again.
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t user);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, kind, tag, spawn) (sub_824E94D0): an unused spawn point
// among the allowed entry points (a byte each): its hub index and its path target. Nonzero when there is one.
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t kind, int32_t tag, Ptr<ds::dsHandleUnit_s>* spawn);

// gardenWayPointsSetHubInUse(garden, hub, user, inUse) (sub_824E9378).
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t user, uint32_t inUse);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270).
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// gardenBudgetSetException(tag, tagClass) (sub_824DC068).
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// The garden budget (0x83A5A8A8): its +27996 is set while an evolved animal is made, so its accessories are not
// counted. Not native yet.
uint32_t* gardenBudgetGetIgnoreAccessories();

// The garden's fields these strategies read (gardenMainWorkspace_s, not native yet).
app::appScene_s* gardenMainGetScene(gardenMain_s* garden);                    // garden +0
uint32_t* gardenMainGetWayPointsBusy(gardenMain_s* garden);                   // garden +64: the way points are busy
gardenWayPointsHub_s* gardenMainGetHub(gardenMain_s* garden, int32_t index);  // garden +200: 32 byte entries, +0 the hub
int32_t gardenMainGetSpeciesTag(gardenMain_s* garden, int32_t evolveType);    // garden +19428: 16 byte entries from type 5, their +8
const ml::mlVec* gardenWayPointsHubGetPosition(const gardenWayPointsHub_s* hub);  // hub +8
int32_t gardenWayPointsHubGetKind(const gardenWayPointsHub_s* hub);               // hub +52

}  // namespace detip::native::garden

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body (the shared signatures' name)
struct entityHappyMeter_s;  // a pinata body's happy meter

// meAdjustSurfaceCosts(mind, willCrossReluctant, crossBoundary, avoidReluctant) (sub_823966A0).
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

struct entitySceneControlPinataRuffianLists_s;
struct entitySceneControlPinataRuffianNode_s;
struct entityBodyPinataAnimalInst_s;


}  // namespace detip::native::entity

namespace detip::native::pinataactor {

// pinataactorNetSyncSendBurning(actor, burning) (sub_8250EC10).
void pinataactorNetSyncSendBurning(avatar::avatarInst_s* actor, uint32_t burning);

// pinataactorNetSyncSendTargetTag(actor, target, a) (sub_825103D8).
void pinataactorNetSyncSendTargetTag(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t a);

// pinataactorNetSyncSendEvolveStuff(actor, isEvolving, name, blurScreen) (sub_8250F368): the evolve's anim name, or
// whether to blur the screen, sent on the net. (As in pinataactor_netsync.cpp.)
void pinataactorNetSyncSendEvolveStuff(avatar::avatarInst_s* actor, uint32_t isEvolving, const char* name, uint32_t blurScreen);

}  // namespace detip::native::pinataactor

namespace detip::native::requirements {

// requirementsMetResetMemory(obj, index) (sub_82538268): the memories requirement index counts forgotten; a frog whose
// evolve failed forgets those of requirement 10. (As in requirements.h.)
void requirementsMetResetMemory(avatar::avatarInst_s* obj, uint32_t index);

}  // namespace detip::native::requirements

namespace detip::native::stats {

struct statsActorAnimal_s;

// statsActorMovementGetAnimAid4(stats, aid) (sub_8254AD90): the check the exit gives meSendAlert
// (support_pinata_world.h). It copies 8 bytes from the stats into aid; stats_actor_movement_runtime_speeds.cpp says why
// it has no native version yet.
int32_t statsActorMovementGetAnimAid4(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataGameEvent_s;  // a game event (its layout differs between the senders' modules)
struct supportAvatarTrail_s;      // an avatar's trail

void supportPinataAnimalSetWildAbilities(avatar::avatarInst_s* avatar);                    // sub_8255DB38
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);                   // sub_8228D0F0
uint32_t supportPinataActorStrategyDestinationSelectOutsideTrap(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);  // sub_82555F00

void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor);           // sub_8254E790
uint32_t supportPinataActorPanicSelfDestruct(avatar::avatarInst_s* actor);                 // sub_82558BC0
void supportPinataActorSelfDestruct(avatar::avatarInst_s* actor);                          // sub_82558C30
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float radius, uint32_t a);  // sub_82552428

actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);  // sub_82550720
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_ReformAtPositionX(actor::actorMindInst_s* mind, const ml::mlVec* pos);  // sub_825501B8
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float time);  // sub_82550260
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyToDestinationX(actor::actorMindInst_s* mind, float height);  // sub_825503E0
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* handle);  // sub_82550A88

uint32_t supportPinataAnimalEvolveGetTypePossible(avatar::avatarInst_s* actor);  // sub_82559F98
void supportPinataAnimalDinosaurReleaseTextures(avatar::avatarInst_s* actor);     // sub_825597C0
void supportPinataAnimalDinosaurSetColour(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t colour);  // sub_82559350
void supportPinataLabelApplyPlayersLabel(avatar::avatarInst_s* actor);           // sub_825804A0
uint32_t supportPinataSceneCanLaunchMateCutscene();                              // sub_82592B88
int32_t supportPinataScriptGetNothingHappens();                                  // sub_825931A0
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);  // sub_82593B90
int32_t supportPinataScript_meIsStatSet();                                       // sub_82593B28
int32_t supportPinataTagClassify(int32_t tag);                                   // sub_825A0818
void supportPinataTagGetIconAid(int32_t tag, uint8_t* aid);                      // sub_8255B988
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);                      // sub_825A1EE8
uint32_t supportPinataTagIsHiredHelp(int32_t tag);                               // sub_825A1CF8
int32_t supportPinataTagIsPest(int32_t tag);                                     // sub_825A1CA8

// meCreateEmittersCalloutCallback (0x8228A250): the callout step that makes a trail's emitters; the trail rides in the
// other avatar's place.
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

// meIsCurrentPathNodeClear(actor, a) (sub_825522B8).
uint32_t meIsCurrentPathNodeClear(avatar::avatarInst_s* actor);

// The pinata messages these strategies send.
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* actor);  // sub_8258A4A8
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* actor, float health, uint32_t reason, uint32_t a);  // sub_82588798
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);  // sub_82588800
uint32_t supportPinataMsg_Send_SetVisited(avatar::avatarInst_s* target);  // sub_82588880
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* actor, uint32_t unavailable);  // sub_82589E00
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);  // sub_82588BF8
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);   // sub_8258A558
uint32_t supportPinataMsg_Send_HelperTrapped(avatar::avatarInst_s* actor);         // sub_8258B9E0
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* actor);        // sub_82587870
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);  // sub_8258AC58
void supportPinataMsg_Send_IncDecAutoPlayerStat(uint32_t stat, int32_t tag, int32_t amount);  // sub_8258AD48

}  // namespace detip::native::support

namespace detip::native::player {

struct playerInst_s;

// The player workspace (0x83DBED4C): the player whose stats the story reads (the guest's while a guest plays, else the
// local one): +4 the player, +24 the guest, +48 and +52 a guest plays. Not native yet.
playerInst_s* playerWorkspaceGetStoryPlayer();
int32_t playerWorkspaceGetJustForFun();  // +52 (native in player_access.h)
int32_t playerWorkspaceGetTutorial();    // +48 (native in player_access.h)
playerInst_s* playerWorkspaceGetLocalPlayer();  // +4
playerInst_s* playerWorkspaceGetGuest();        // +24

}  // namespace detip::native::player

namespace detip::native::support {

uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);  // sub_8258ACE8
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);  // sub_8258ABE8

}  // namespace detip::native::support

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440) and
// gameEventNetSyncSendCharacterEvent(player, character, line, avatar, allsObj, subject) (sub_824C9B38): the Enter passes
// avatars in the words bif_pending.h and entity_scenecontrol_pending.h declare as integers (r7, and r6 and r8).
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);  // sub_822215D8

// gameEventSendEvolve(actor, a, tag, alert) (sub_824CB008): the alert record ({0, 1, 1, 1, 0, reply}, 32 bytes) gets
// the reply's address.
uint32_t gameEventSendEvolve(avatar::avatarInst_s* actor, uint32_t a, int32_t tag, gameEventAlert_s* alert);

}  // namespace detip::native::game

namespace detip::native::action {

void actionNetSyncSendAbility(avatar::avatarInst_s* actor, uint32_t ability, uint32_t state);  // sub_822AF288

}  // namespace detip::native::action

namespace detip::native::live {

uint32_t liveSessionInstIsHosting(uint32_t session);        // sub_821C2158
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);  // sub_8223A0D0

}  // namespace detip::native::live

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, age, creator) (rex_spawn_supportPinataCreateGeneral_82575AB8):
// the Evolve passes the evolving actor where bif_pending.h declares an integer (r8).
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float age, avatar::avatarInst_s* creator);

}  // namespace detip::native::spawn

namespace detip::native::ml {

bool mlRndInstFloat(uint32_t* seed, float chance);  // sub_82249C98

}  // namespace detip::native::ml

namespace detip::native::scene {

void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject);

}  // namespace detip::native::scene

namespace detip::native::astar {

struct aStarData_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::scene {

struct sceneExtentWorkspace_s;      // the scene's extent (+276 of the scene)
struct scenePinataFoodSourceWorkspace_s;

// The scene headers (scene_types.h, scene_astar.h, scene_misc.h) clash with actor_pending.h's forward declarations, so
// the scene's fields and these native scene functions are reached through declarations of their own, word for word.
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneExtentGetSafeFloorPositionFromXZ(const sceneExtentWorkspace_s* extentWorkspace, ml::mlVec* position);
void meRegisterListUnit(const astar::aStarData_s* data, const uint16_t* unit, int32_t representation);

// A path object's A* instance (+32; scene_access.cpp).
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);
int32_t sceneVisibilityAStarCheckFromAvatar(avatar::avatarInst_s* avatarFrom, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);

}  // namespace detip::native::scene

namespace detip::native::app {

void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg);

// The scene's parts these strategies reach (sceneMainWorkspace_s and its pinata workspace at +0x4A00).
ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene);                     // +0xEC8, also the pinata targets' (+2004 +96)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);          // the garden avatar
scene::sceneRegionWorkspace_s* appSceneGetGardenRegions(const appScene_s* scene);  // +2824, the region workspace
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);                               // +0xDB0
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);         // +0xD4
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);                  // +0xD4, its graph
scene::scenePinataFoodSourceWorkspace_s* appSceneGetPinataFoodSources(appScene_s* scene);  // game +0x87C
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);                  // the tick counter (+3128) of the scene at +28 of the pinata workspace
generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene);   // game +2488
scene::sceneExtentWorkspace_s* appSceneGetExtent(appScene_s* scene);               // +0x114
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);   // game +2004

}  // namespace detip::native::app

namespace detip::native::ui {

void uiGameAvatarNewVisit(avatar::avatarInst_s* actor);        // sub_825AE618
void uiGameAvatarNewVisitTest(avatar::avatarInst_s* actor);    // sub_825AE810
void uiGameAvatarNewResident(avatar::avatarInst_s* actor, uint32_t kind);  // sub_825AE360
int32_t uiGameAlertCheckOpened(uint32_t alert);               // sub_825AD868

}  // namespace detip::native::ui

namespace detip::native::garden {

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0): the entry point asset of the position the buffer starts with and
// the tag, its asset id built in place over the position.
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

}  // namespace detip::native::garden

namespace detip::native::garden {

// The ruffian lists of a garden (+19368), the entity scene control's (native in garden_access.cpp).
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

}  // namespace detip::native::garden
