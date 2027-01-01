#pragma once

// entity strategy, native: what the id08 part's strategy files call that is not native yet (one part of the module's
// pending declarations, gathered into entity_strategy_pending.h when the module is done). Each is declared with its
// stage 1 symbol; a declaration another pending header has is repeated with the same signature.

#include <cstdint>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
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

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's position in the world. (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarDeflectAddIgnoreAvatar(inst, other) and meRemoveIgnoreAvatar(inst, other): native in avatar/avatar.h, declared
// here with the same signatures because avatar.h clashes with actor_body_pending.h for now.
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
int32_t meRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);

// avatarRotGetPYR(avatar, rot) (sub_821EBFB0): the avatar's pitch, yaw and roll. (As in actor_body_pending.h.)
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);

// The surfaces of the A* instance of an avatar's path object (avatar +908, its +32, +52), read inline. (As in
// entity_strategy_pending_id10.h.)
const astar::aStarSurfaceTable_s* avatarGetPathObjectSurfaces(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0). Read inline. (As in bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's reach (+32), the farthest a leading animal looks for somewhere to go. Read inline.
int32_t gardenMainGetReach(gardenMain_s* garden);

// gardenTotemPoleGetHeadFromTag(garden, tag) (sub_824E90D8): the totem pole head of tag, or null.
avatar::avatarInst_s* gardenTotemPoleGetHeadFromTag(gardenMain_s* garden, int32_t tag);

// gardenBudgetIsInSubGardenOrLangston() (sub_824DC1B0): nonzero while the main scene is Pinarctic, Dessert Desert or Langston's shop. (As in bif_pending.h.)
int32_t gardenBudgetIsInSubGardenOrLangston();

// gardenMainGetTopMostGardenScene() (sub_824E1158): the garden scene on top.
app::appScene_s* gardenMainGetTopMostGardenScene();

// gardenBudgetIsSubGardenOrLangstonShowing() (sub_824DC0E8): nonzero while Pinarctic, Dessert Desert or Langston's shop shows.
int32_t gardenBudgetIsSubGardenOrLangstonShowing();

// The garden budget workspace (0x83A5A8A8) as the burrowing pest's inlined space check reads it (stage 1 garden_budget
// and net_sync_budget.h name the words): the objects counted in the main garden (+27588), the budgets record's object
// count (+68's +2796), no limits (+27996, 1), the player's species (+27604 plus 8 a scene, by scene id), the fullness
// (+28028), the limits record (+27192: the most limited objects +300, two memory sizes +304 and +308), the limited
// objects (+27296), the memory reserved (+36) and used (+40), the hole package already loaded (+2868), the size used
// (+8), the effects (+27556), the objects used (+12) and their limit (+32). Read inline.
uint32_t gardenBudgetGetProduceCount();
uint32_t gardenBudgetGetBudgetsObjectCount();
int32_t gardenBudgetGetUnlimited();
int32_t gardenBudgetGetPlayerTag(uint32_t sceneId);
float gardenBudgetGetFullness();
uint32_t gardenBudgetGetLimitMax();
uint32_t gardenBudgetGetLimitSizeA();
uint32_t gardenBudgetGetLimitSizeB();
uint32_t gardenBudgetGetLimitedCount();
uint32_t gardenBudgetGetMemoryReserved();
uint32_t gardenBudgetGetMemoryUsed();
uint32_t gardenBudgetGetPackageLoaded();
uint32_t gardenBudgetGetSizeUsed();
uint32_t gardenBudgetGetTagCount();
uint32_t gardenBudgetGetCountUsed();
uint32_t gardenBudgetGetCountLimit();

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (As in
// entity_body_pinata_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// A refusal recorded (its tag, reason and kind at +28000, +28008 and +28004); returns the reason. (As in
// bif_pending.h.) And an acceptance recorded: the tag and kind accepted (+27596, +27600) and no refusal reason.
int32_t gardenBudgetRefuse(int32_t tag, uint32_t kind, uint32_t reason);
void gardenBudgetAccept(int32_t tag, uint32_t kind);

}  // namespace detip::native::garden

namespace detip::native::app {

// appSceneGetActiveSceneId() (sub_82290238): the active scene's id.
uint32_t appSceneGetActiveSceneId();

// The scene's partition (+0xA58), its controllers' list (+0xEC, sceneControlWorkspace_s, its sentinel first) and the
// garden of its pinata workspace (+0x4A00, its +0x8E4). Read inline; scene/scene_types.h has them but clashes with
// actor_body_pending.h (sceneAStar_s, scenePathObjectSystem_s) for now.
scene::scenePartitionCubeWorkspace_s* appSceneGetPartition(appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetControlList(appScene_s* scene);
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);

// The scene's regions (+2824, sceneRegionWorkspace_s: its regions from +4 to +8, 64 bytes each on the guest). Read
// inline, for the same reason.
scene::sceneRegionWorkspace_s* appSceneGetRegions(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::player {

struct playerInst_s;  // a player

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24), the tutorial running (+48)
// and just for fun (+52); and a player's level (+20). Read inline.
playerInst_s* playerWorkspaceGetLocalPlayer();
playerInst_s* playerWorkspaceGetTutorialPlayer();
int32_t playerWorkspaceGetTutorial();
int32_t playerWorkspaceGetJustForFun();
uint32_t playerInstGetLevel(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::requirements {

struct requirementsManagerUnit_s;

// The default requirement of what may be eaten (the pointer at 0x83D1B8B8, "babyeatreq"); the requirements module's
// workspace has it (requirementsGetWorkspace()->defaultRequirement).

}  // namespace detip::native::requirements

namespace detip::native::scene {

// meFindClose (sub_82547110) and its tests meMatchPinataClass (sub_825472B8) and scenePinataSearchIsFree (sub_82546C40)
// are native: game/scene/scene_pinata_foodsource.h.

}  // namespace detip::native::scene

namespace detip::native::ml {

// mlRndInstFloat(seed, chance) (the stage 1 guest of that name): nonzero with the chance given, the seed stepped. (As in
// other pending headers.)
bool mlRndInstFloat(uint32_t* seed, float chance);

// mlVecMeAddYawDist(vec, yaw, distance) (the stage 1 guest of that name): distance along the yaw added to vec.
void mlVecMeAddYawDist(mlVec* vec, float yaw, float distance);

}  // namespace detip::native::ml

namespace detip::native::pinataactor {

// pinataactorStatsGetAggressionLevel(actor): native in game/pinataactor/pinataactor.h, declared here because that
// header clashes with this module's declarations for now. (As in entity_strategy_pending_interrupt.h.)
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248): the garden region the avatar stands in.
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportPinataObjGetMaturity(avatar), supportPinataAnimalIsStillPlaying(actor) and
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);
uint32_t supportPinataAnimalIsStillPlaying(avatar::avatarInst_s* actor);  // native: support_pinata_animal.h

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, time) (sub_825507D8) and
// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, flag) (sub_82550720): a turn goal added to the mind.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

// supportPinataActorStrategyMoveToFrontOfTarget(strategy, target, distance, speed, a, b, flag, outMoveNeeded)
// (the stage 1 guest of that name): a move to the front of the target. (As in entity_strategy_pending_eat.h.)
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived);

// supportPinataSpecialAbilityCanProduceRequirementsCheck(actor, a) (the stage 1 guest of that name). (As in
// entity_body_pinata_animal_pending.h.)
int32_t supportPinataSpecialAbilityCanProduceRequirementsCheck(avatar::avatarInst_s* actor, uint32_t a);

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body (its happy meter at +1976)
struct entityHappyMeter_s;  // a pinata body's meter

// entityAvatarPinataSeedSetActionPlant(seed) (the stage 1 guest of that name, entity_avatar): the seed plants itself.
void entityAvatarPinataSeedSetActionPlant(avatar::avatarInst_s* seed);

}  // namespace detip::native::entity

// What the protect baby strategy (entity_strategy_pinata_animal_id_protectbaby.cpp) calls that is not native yet, or
// is native in a header that cannot be included here yet (the signature is then the native one).

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFactoryInst_s;  // the scene's fight factory

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::astar {

struct aStarInst_s;
struct aStarNodeList_s;

}  // namespace detip::native::astar

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneControlObjInst_s;
struct sceneMainPinataWorkspace_s;
struct scenePathObject_s;
struct sceneRegion_s;

// A region's id (+0): 3 for the garden's perimeter. Read inline. (scene_access.cpp; as in entity_strategy_pending_id01.h.)
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);

// sceneAStarListGrabUnoccupiedNodes(...) (sub_8225A290): native in scene_astar.h, which clashes with
// actor_body_pending.h for now (its sceneAStar_s alias).
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodes(sceneAStarWorkspace_s* aStarWorkspace, Ptr<astar::aStarNodeList_s>* nodeList, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);

// The A* instance of a path object (its +32). Read inline. (As in entity_strategy_pending_id07.h.)
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);

// The pinata workspace's factory (+4: the scene controller that made the scene's fights). Read inline. (As in
// scene_access.h.) Its fight settings are native in scene_pinata.h.
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::app {

// appSceneGetPinata(scene) (+0x4A00): native in scene_access.h, which clashes with actor_body_pending.h for now. (That
// header's appSceneGetAStar returns its own forward declared sceneAStar_s, the scene's sceneAStarWorkspace_s.)
scene::sceneMainPinataWorkspace_s* appSceneGetPinata(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGetDistanceToAvatar and avatarPosGetDistanceToAvatarSqr: native in avatar.h, declared here with the same
// signatures for the reason given above.
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other);
float avatarPosGetDistanceToAvatarSqr(avatarInst_s* inst, avatarInst_s* other);

}  // namespace detip::native::avatar

namespace detip::native::support {

// supportPinataAnimalTryToFight(actor, other, reason) (sub_8255D210) and supportPinataAvatarIsObstruction(avatar)
// (sub_8256F2D8): native in support_pinata_animal.h and support_pinata_avatar.h, which clash with this module's
// pending declarations for now; the signatures are the native ones.
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t reason);
uint32_t supportPinataAvatarIsObstruction(avatar::avatarInst_s* avatar);

// supportPinataFightGetStandApartDistance(actor) (the stage 1 guest of that name). (As in
// entity_strategy_pending_interrupt.h.)
float supportPinataFightGetStandApartDistance(avatar::avatarInst_s* actor);

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFightAudienceInst_s;

// meRegisterAudienceMember(inst, actor) (sub_823CEFC8): native in entity_scenecontrol_pinata_fightaudience.cpp, but in
// that file's anonymous namespace; it has to be exposed in entity_scenecontrol_pinata_fightaudience.h for this call to
// link.
void meRegisterAudienceMember(entitySceneControlPinataFightAudienceInst_s* inst, avatar::avatarInst_s* actor);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::scene {

// The regions' count and a region of them (native in scene_access.cpp).
uint32_t sceneRegionWorkspaceGetCount(const sceneRegionWorkspace_s* regions);
sceneRegion_s* sceneRegionWorkspaceGetRegion(sceneRegionWorkspace_s* regions, uint32_t index);

}  // namespace detip::native::scene
