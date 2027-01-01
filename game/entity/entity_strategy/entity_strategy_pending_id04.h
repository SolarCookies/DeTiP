#pragma once

// entity strategy, native: what the id04 part's strategy files (entity_strategy_pinata_animal_id, findplaymate to
// gomining) call that is not native yet (one part of the module's pending declarations, gathered into
// entity_strategy_pending.h when the module is done). Each is declared with its stage 1 symbol. A few native functions
// whose headers cannot be included beside actor_support.h (avatar.h, the scene types) are declared here again with
// their native signatures, as the other pending headers do.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::actor {

struct actorMindInst_s;
struct actorBodyInst_s;
struct actorMindGoal_s;

}  // namespace detip::native::actor

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::scene {

struct scenePinataFoodSourceWorkspace_s;
struct scenePinataTargetWorkspace_s;
struct scenePartitionCubeWorkspace_s;
struct sceneAStarWorkspace_s;
struct sceneRegion_s;

}  // namespace detip::native::scene

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::ds {

struct dsHandleWorkspace_s;

}  // namespace detip::native::ds

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;

}  // namespace detip::native::fx

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488): the surfaces the animal will
// cross. (As in entity_strategy_pending_id11.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

}  // namespace detip::native::entity

namespace detip::native::app {

// The scene's pinata workspace parts the strategies reach inline (scene +18944 game: +2004 the targets, +2172 the food
// sources, +2276 the garden), its partition (+2648) and its fx scene. scene_types.h cannot be included beside
// actor_support.h yet. (The garden, partition and fx ones as in award_pending.h and avatar_pending.h.)
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);
scene::scenePinataFoodSourceWorkspace_s* appSceneGetPinataFoodSources(appScene_s* scene);
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player. Inlined by the original. (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataObjGetMaturity(avatar) (sub_8258D1C0): 2 for a baby. (As in entity_body_pinata_pending.h.)
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);

// The object type of a tag class: the word for tagClass in the guest table at 0x820D36F0, 1 for an actor. (As in
// pinataactor_pending.h.)
int32_t supportPinataTagClassObjType(uint32_t tagClass);

// supportPinataAnimalIsStillPlaying(actor) (stage 1 guest supportPinataAnimalIsStillPlaying): nonzero while the animal
// still plays.
uint32_t supportPinataAnimalIsStillPlaying(avatar::avatarInst_s* actor);

// supportPinataMsg_Send_PlayMessage(target, event, sender) (stage 1 guest of that name): the play message (586) told to
// target; nonzero when it was taken.
int32_t supportPinataMsg_Send_PlayMessage(avatar::avatarInst_s* target, uint32_t event, avatar::avatarInst_s* sender);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) and
// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, flag): a turn goal added to the mind. (As in
// entity_strategy_pending_id01.h.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

}  // namespace detip::native::support

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in entity_strategy_pending_id01.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataActorMindGoalAdd_FlyAroundX(mind, time) (sub_82550260): a fly around goal of time seconds; the goal.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float time);

// supportPinataActorMindGoalAdd_LandAtPointX(mind, pos, hover, minTime, maxTime) (sub_825505C0): a land at point goal;
// the goal. (The original's third float, a heading, is not read.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtPointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t hover, float minTime, float maxTime);

// supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind, status) (sub_82285F30): a goal clearing the list once the last
// goal exits with status.
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);

// supportActorMindGoalAdd_TurnToFaceDestination(mind) (sub_82285E30): a turn to the mind's top destination.
actor::actorMindGoal_s* supportActorMindGoalAdd_TurnToFaceDestination(actor::actorMindInst_s* mind);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, a, region, b, c, minRadius, maxRadius)
// (sub_82556550): a safe destination near point in the region; nonzero when found.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t a, int32_t region, uint32_t b, uint32_t c, float minRadius, float maxRadius);

// supportPinataActorGetNearestSafeInRegion(actor, out, region, unused, clearSpace) (sub_82558510) and
// supportPinataActorPosWarp(actor, pos) (sub_82558B28).
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace);
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::avatar {

// avatarExtentGetBoundingSphereTransformed(avatar, centre, radius) (sub_821E3400): the avatar's bounding sphere in the
// world. (Native in avatar.h, which cannot be included beside actor_support.h.)
int32_t avatarExtentGetBoundingSphereTransformed(avatarInst_s* inst, ml::mlVec* centre, float* radius);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene. (As in the other pending headers.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarScaleSetVec(avatar, scale) (sub_821EC398). (Native in avatar.h, which cannot be included beside
// actor_support.h.)
void avatarScaleSetVec(avatarInst_s* inst, const ml::mlVec* scale);

}  // namespace detip::native::avatar

namespace detip::native::support {

// supportSceneIsThisASubGardenScene(scene) (stage 1 guest of that name). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (stage 1 guest of that name). (As in
// pinataactor_accessory_pending.h.)
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::scene {

struct scenePartitionInst_s;

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248): the garden region the avatar is in (3 the
// garden).
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::support {

// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8). (As in pinatajuice_pending.h.)
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);

}  // namespace detip::native::support

namespace detip::native::app {

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive) (sub_821C9DC0): the next scene set up
// and, with load, loaded into a free unit at once; the loaded scene, else null. (As in scene_region_pending.h.)
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);

}  // namespace detip::native::app

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

// The garden's Seedos controller at +19224 (0x4B18), null when it has none, and its Dastardos workspace (+19228). Read
// inline. (As in generator_pending.h and entity_scenecontrol_pinata_dastardos_pending.h.)
scene::sceneControl_s* gardenMainGetSeedosController(const gardenMain_s* garden);
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::support {

// supportPinataTagIsGardenFamilyHelper(tag) (stage 1 guest of that name). (As in entity_strategy_pending_id01.h.)
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);

// supportPinataTagClassify(tag) (sub_825A0818): the tag's class. (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (stage 1 guest of that name). (As in
// generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, value) (sub_82589E00).
uint32_t supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(avatar::avatarInst_s* actor, uint32_t value);

// supportPinataAnimalGetHomeListMeetingRequirements(actor, list) (sub_8255CFC8): the homes meeting the animal's
// requirements put in list (made here; blocks of avatarInst_s*).
uint32_t supportPinataAnimalGetHomeListMeetingRequirements(avatar::avatarInst_s* actor, ds::dsList2_s* list);

}  // namespace detip::native::support

namespace detip::native::pinataavatar {

// A pinata avatar's target group (+0x960, pinataavatarInst_s.targetGroup): the handle of its group of targets, null
// for none. Read inline; entity_avatar_support.h has the pinata avatar part but cannot be included beside the strategy
// headers yet.
ds::dsHandleUnit_s* pinataavatarGetTargetGroup(const avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::avatar {

// avatarPosGetDistanceToPoint(avatar, point) (stage 1 guest of that name). (Native in avatar.h, which cannot be
// included beside actor_support.h.)
float avatarPosGetDistanceToPoint(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar

// What the GoMining strategy (entity_strategy_pinata_animal_id_gomining.cpp) calls besides the above.

namespace detip::native::anim {

struct animPose_s;
struct animTable_s;
struct animTableEntry_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::stats {

struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// entity_strategy_pending_id05.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::garden {

// gardenBudgetIsInSubGardenOrLangston() (sub_824DC1B0) and gardenMainGetTopMostGardenScene() (sub_824E1158). (As in
// entity_strategy_pending_id05.h.)
int32_t gardenBudgetIsInSubGardenOrLangston();
app::appScene_s* gardenMainGetTopMostGardenScene();

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
// (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// The garden's scene (+0) and its time scale (the float at +16 of its clock, +19204). Read inline. (As in
// entity_body_pinata_animal_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);
float gardenMainGetTimeScale(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::app {

// appSceneGetActiveSceneId() (sub_821C9FA0). (As in entity_strategy_pending_id05.h.)
uint32_t appSceneGetActiveSceneId();

// The scene's A* (+212) and the first of its regions whose regionId is the one given, or null (a loop stage 1
// inlines). (As in entity_strategy_pending_id10.h.)
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);
scene::sceneRegion_s* appSceneFindRegionById(appScene_s* scene, uint32_t regionId);

}  // namespace detip::native::app

namespace detip::native::scene {

// sceneAStarGetUnoccupiedCylinderWithinRadiusSource(...) (sub_8225C6E8, native in scene_astar.h; declared here as
// scene_astar.h has it, since its types header and the actor pending headers name the A* workspace apart). (As in
// entity_strategy_pending_id10.h.)
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);

}  // namespace detip::native::scene

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::avatar {

// avatarAnimPostAttachUpdate(inst) (native in avatar.h, which clashes with the actor pending headers). The table calls
// GoMining makes come from actor_body_pending.h, whose return types differ from avatar.h's (avatar.h is right:
// avatarAnimTableGetAnimTableEntry returns a const entry, avatarAnimTableSetAnimFromExternTableEntry a uint32_t).
void avatarAnimPostAttachUpdate(avatarInst_s* inst);

}  // namespace detip::native::avatar

namespace detip::native::support {

struct supportPinataTagGroup_Unit_s;

// supportPinataTagGroupOpenAssetEx(aid, removeDuplicates) (sub_825A1428), supportPinataTagGroupGetRandomTag(group)
// (sub_825A19A8), supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat) (sub_8258AC58) and
// supportPinataMsg_Send_CalculateValue(object, a, b) (sub_8258A1C0): native in support_pinata_msg.h, which clashes with
// the pinata actor pending headers.
supportPinataTagGroup_Unit_s* supportPinataTagGroupOpenAssetEx(const uint8_t* aid, uint32_t removeDuplicates);
int32_t supportPinataTagGroupGetRandomTag(const supportPinataTagGroup_Unit_s* group);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* object, uint32_t a, uint32_t b);

}  // namespace detip::native::support

namespace detip::native::pinataavatar {

// pinataavatarInstSetMature(avatar, mature) (sub_825654D8). (As in entity_avatar_pending.h.)
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);

}  // namespace detip::native::pinataavatar

namespace detip::native::entity {

// The home (entityAvatarPinataHome): its stats unit (+2468) and residents (+3856, five). Read inline. (As in
// entity_strategy_pending_id05.h.)
stats::statsManagerUnit_s* entityAvatarPinataHomeGetStatsUnit(const avatar::avatarInst_s* home);
avatar::avatarInst_s* entityAvatarPinataHomeGetResident(const avatar::avatarInst_s* home, uint32_t index);

// entityAvatarPinataEggSetMode(egg, mode, a) (sub_82335830). (As in entity_scenecontrol_pinata_store_pending.h.)
void entityAvatarPinataEggSetMode(avatar::avatarInst_s* egg, uint32_t mode, uint32_t a);

// The fields of a dug up booty GoMining sets by its class, read and written inline (the entity avatar types are not
// native yet): a fruit's food source (+3776), wanted mode (+3796), maturity (+3832) and dropped flag (+4724); a
// produce's wanted mode (+3788) and notify on rest flag (+3796); a seed's wanted mode (+3792); a vegetable's mode word
// at +3792, the anim label at +3820 it plays and its notify on rest flag (+4768).
Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFruitFoodSource(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataFruitWantedMode(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataFruitMaturity(avatar::avatarInst_s* fruit);
uint32_t* entityAvatarPinataFruitDropped(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataProduceWantedMode(avatar::avatarInst_s* produce);
uint32_t* entityAvatarPinataProduceNotifyOnRest(avatar::avatarInst_s* produce);
int32_t* entityAvatarPinataSeedWantedMode(avatar::avatarInst_s* seed);
int32_t* entityAvatarPinataVegetableMode3792(avatar::avatarInst_s* vegetable);
const char* entityAvatarPinataVegetableAnimLabel(const avatar::avatarInst_s* vegetable);
uint32_t* entityAvatarPinataVegetableNotifyOnRest(avatar::avatarInst_s* vegetable);

}  // namespace detip::native::entity
