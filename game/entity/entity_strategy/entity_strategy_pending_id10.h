#pragma once

// entity strategy, native: what the strategy files entity_strategy_pinata_animal_id_ruffianvandalise.cpp to
// _storkdeliveregg.cpp call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol; where another pending
// header has the same function, the signature is the same.

#include <cstdint>

#include "game/actor/actor_body_pending.h"  // avatarPosGet
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_netsync.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/scene/scene_control_types.h"  // sceneControl_s
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_rnd.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::astar {

struct aStarData_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

// aStarNodeListSortedRelativeTo(list, position, closerFirst) (native in game/astar/astar.h).
void aStarNodeListSortedRelativeTo(aStarNodeList_s* list, const ml::mlVec* position, int32_t closerFirst);

}  // namespace detip::native::astar

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneMainPinataWorkspace_s;
struct scenePartitionCubeWorkspace_s;
struct sceneRegion_s;
struct scenePinataTargetWorkspace_s;

// sceneAStarGetUnoccupiedCylinderWithinRadiusSource (sub_8225C6E8, native in game/scene/scene_astar.h): declared here
// with its native signature because scene_astar.h cannot be included beside the actor pending headers (their
// forward declared scene::sceneAStar_s is an alias in scene_astar_types.h).
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);

// sceneAStarListGrabNodesLine and sceneAvatarRemoveInstX (native in game/scene/scene_astar.h and scene_obj.h, which
// cannot be included beside the actor pending headers): declared with their native signatures.
astar::aStarNodeList_s* sceneAStarListGrabNodesLine(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* from, const ml::mlVec* to);
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// meRecursiveRemove(node, parent) and meRemoveInst(avatar) (native in game/scene/scene_obj.h, which cannot be included
// beside the actor pending headers): declared with their native signatures.
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);
void meRemoveInst(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;  // the garden's ruffian lists (+19368 of the garden)
struct entityStatePinataSpecialParams_s;        // a special ability's asset data (entity_state_pinata_specialontarget_types.h)

}  // namespace detip::native::entity

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFactoryInst_s;  // the scene's pinata factory controller

// entitySceneControlDoctorRemoveFromHealList(avatar) and entitySceneControlPinataFight2IsActorFighting(actor) (native
// in the entity_scenecontrol doctor and fight2 headers, which cannot be included beside the pinataactor pending
// headers: their appSceneGetPinata declarations differ): declared with their native signatures.
void entitySceneControlDoctorRemoveFromHealList(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataFight2IsActorFighting(avatar::avatarInst_s* actor);

// The doctor scene control's actor (entitySceneControlPinataDoctorInst_s.doctorActor, +0xA4), read inline: behind
// this accessor because the doctor's types header cannot be included beside the pinataactor pending headers.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(scene::sceneControl_s* doctor);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::player {

struct playerInst_s;

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24), the tutorial flag (+48) and
// the just for fun flag (+52). (As in the id11 part.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// A player's points block (+8, its points at +16). Read inline. (As in requirements_pending.h.)
uint32_t playerInstGetPointsBlock(const playerInst_s* player);
uint32_t playerInstGetPoints(const playerInst_s* player);

// The helpers talking to the player or hit, one bit each (the word at 0x83DBEDA8). Written inline. (As in the id11
// part.)
uint32_t* playerGetHelpersTalkingFlags();

}  // namespace detip::native::player

namespace detip::native::avatar {

// avatarModelSetSwitchState(inst, index, state) (native in game/avatar/avatar.h): declared here with its native
// signature because avatar.h cannot be included beside the actor pending headers (their avatarAnimTable declarations
// differ).
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state);

// The surfaces of the A* instance of an avatar's path object (avatar +908, its +32, +52), read inline. (As in
// entity_strategy_pending_id08.h.)
const astar::aStarSurfaceTable_s* avatarGetPathObjectSurfaces(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataStorkInst_s;  // entity_scenecontrol_pinata_stork_types.h

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

struct gardenMain_s;

// The garden's stork controller (+19220), where it registers. Read inline. (As in
// entity_scenecontrol_pinata_helperchars_pending.h.)
Ptr<entity::scenecontrol::entitySceneControlPinataStorkInst_s>* gardenMainGetStorkController(gardenMain_s* garden);

// gardenMainGetScene(garden): the garden's scene (its +0). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's Seedos controller (+19224), null when it has none. Read inline. (As in the id09 part.)
scene::sceneControl_s* gardenMainGetSeedosController(const gardenMain_s* garden);

// The garden's half size in world units (+8). Read inline. (As in diggablesurface_pending.h.)
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);

// gardenRegionSetExclusionRegion(garden, id, exclude): the garden region's exclusion set or cleared. (As garden.h has
// it.)
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, type, tag, handle): a free spawn point of the entry
// type among the allowed entry points. 1 when one was found. (As in the other parts.)
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t a, int32_t tag, Ptr<ds::dsHandleUnit_s>* handle);

// The garden's doctor controller (+19408), null when it has none. Read inline. (As in the id09 part.)
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);

// The garden's ruffian lists (+19368). Reached inline. (As in actor_mind_pending.h.)
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::app {

struct appScene_s;

// The scene's parts, reached inline: the garden (the pinata workspace's +0x8E4; as in award_pending.h), the A* (+212),
// the pinata workspace's targets (+0x7D4) and generator (+0x9B8) (as in the animal and id11 parts).
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);
generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene);
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);  // +0xA58 (as in scene_access.h)
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);                     // +0xD4, its graph (as in scene_access.h)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);             // +1644, 2400 into it (as in bif_pending.h)

// The first of the scene's regions (sceneRegionWorkspace_s.regionList at +0xB0C, 64 byte sceneRegion_s blocks) whose
// regionId is the one given, or null: a loop stage 1 inlines, behind this accessor because scene_region_types.h
// cannot be included beside the actor pending headers.
scene::sceneRegion_s* appSceneFindRegionById(appScene_s* scene, uint32_t regionId);

}  // namespace detip::native::app

namespace detip::native::entity {

// The surfaces of an avatar's path object, under the name the entity strategies call it by.
using avatar::avatarGetPathObjectSurfaces;


// _seedosinspectplants.cpp and _seedoslookforseeds.cpp
// A bif plant's catalysts added (entityAvatarPinataBifPlantInst_s.numCatalystsAdded, the plant's +4244), read inline
// (entity_avatar_pinata_class_fields.cpp): behind this accessor because the bif plant's header cannot be included
// beside the actor pending headers.
int32_t entityAvatarPinataBifPlantGetNumCatalystsAdded(const avatar::avatarInst_s* plant);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments; the avatar the line is about in r6. (bif_pending.h has r6 as a word.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::entity

// _sleep.cpp, _specialability.cpp, _specialabilityauto.cpp and _storkdeliveregg.cpp

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);


}  // namespace detip::native::avatar

namespace detip::native::pinataavatar {

// The home's target group (a pinata avatar's +0x960): the handle of the group its entrance targets are in, null for
// none. Read inline. (As in entity_strategy_pending_eat.h.)
Ptr<ds::dsHandleUnit_s> pinataavatarGetTargetGroup(avatar::avatarInst_s* home);

}  // namespace detip::native::pinataavatar

namespace detip::native::app {

// appSceneGetPinata(scene) (+0x4A00): native in scene_access.h, which clashes with actor_body_pending.h for now. (As in
// entity_strategy_pending_id08.h.)
scene::sceneMainPinataWorkspace_s* appSceneGetPinata(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::game {

// gameEventSendEggDeliveryAlert(egg) (sub_824CB0B0 in stage 1 game/game_event): the stork's egg delivery line, and the
// delivery sent to the session.
void gameEventSendEggDeliveryAlert(avatar::avatarInst_s* egg);

}  // namespace detip::native::game

namespace detip::native::support {

// Native in game/support/support_pinata_actor.h, not defined yet (in progress beside this part): declared with the
// signatures that header gives them.
// supportPinataActorStrategyStandQuick(strategy) (sub_82557028): the actor's goals replaced by a quick stand.
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy);
// supportPinataActorMindGoalAdd_LandAtTargetX(mind, mode, target, hover, region, minTime, maxTime, approach)
// (sub_82550458): land on the target the handle holds after a random time.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);
// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) (sub_825507D8): turn to face the avatar.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);

// Native in game/support/support_pinata_msg.h, which cannot be included beside the pinataactor pending headers (their
// supportPinataMsg_Send_SetOwner and _AbilityModify return void): declared with their native signatures.
int32_t supportPinataMsg_Send_IsPestSour(avatar::avatarInst_s* target);
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* target);
uint32_t supportPinataMsg_Send_SetSubjectOfSpecialAbility(avatar::avatarInst_s* target, uint32_t subject);
uint32_t supportPinataMsg_Send_DirectedTowardsAvatar(avatar::avatarInst_s* target, avatar::avatarInst_s* avatar, uint32_t flag);

// Native in game/support/support_pinata_animal.h, which cannot be included beside the actor pending headers (their
// supportPinataAnimalSetReadyToProduce and supportPinataAnimalIsVariant return other types): declared with their native
// signatures.
uint32_t supportPinataSpecialAbilityConditionsValid(avatar::avatarInst_s* actor);
int32_t supportPinataSpecialAbilityIsTargetSuitable(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
int32_t supportPinataSpecialAbilityGetAbilityId(avatar::avatarInst_s* actor);
avatar::avatarInst_s* supportPinataSpecialAbilitySelectSuitableTarget(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor);
uint32_t supportPinataSpecialAbilityDoAbility(avatar::avatarInst_s* actor);

}  // namespace detip::native::support

// Native in their own modules, which cannot be included beside the actor pending headers: declared with their native
// signatures, in their own namespaces.
namespace detip::native::scene {

// A region's flags (sceneRegion_s.flags, +4), written inline (scene_access.cpp), and the flags of all its workspace's
// regions (its regionWorkspace's allUnitsFlags). (As game/scene/scene_access.h declares them.)
struct sceneRegionWorkspace_s;
uint32_t* sceneRegionGetFlags(sceneRegion_s* region);
sceneRegionWorkspace_s* sceneRegionGetWorkspace(const sceneRegion_s* region);
uint32_t* sceneRegionWorkspaceGetAllUnitsFlags(sceneRegionWorkspace_s* regions);

// The pinata workspace's factory (+4: the scene controller that made the scene's fights). (As in scene_access.h.)
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::pinataactor {

// pinataactorNetSyncSendTargetTag(actor, target, flag) (name proposed): a flag and the target's tag sent (158).
void pinataactorNetSyncSendTargetTag(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t flag);

}  // namespace detip::native::pinataactor

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties).
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::garden {

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind, and meFindEntryPointAsset(aid,
// tag): the species' entry point asset id.
int32_t SpaceCheck2(uint32_t kind);
void meFindEntryPointAsset(uint8_t* entryAsset, int32_t tag);

}  // namespace detip::native::garden

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258) and uiGameShopCalloutGetCost(avatar): the doctor's fee for the avatar.
uint32_t uiSystemMessageHandler(void* msg);
uint32_t uiGameShopCalloutGetCost(avatar::avatarInst_s* avatar);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). The original inlines the list's construction (a 20 byte dsList2 of 4
// byte blocks growing by 3); natively the list comes from uiLocTextArgListInit.
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support
