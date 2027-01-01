#pragma once

// entity scenecontrol pinata hunt and attack, native: what the attack and hunt scene controllers
// (entity_scenecontrol_pinata_attack.cpp, entity_scenecontrol_pinata_hunt.cpp and entity_scenecontrol_pinata_hunt/)
// call that has no native version yet, on top of entity_scenecontrol_pending.h. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// Fields of structures with no native layout yet (the stats record's hunt and fight fields, a scene's A* workspace, a
// path object's A* instance) are accessors with the offset the original reads. Declarations other headers already
// have are repeated word for word where including that header would clash (avatar.h, scene_astar.h and scene_region.h
// redefine types actor_pending.h forward declares, and common.h brings actor_pending.h in).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/game_event/game_event_netsync.h"
#include "game/game_event/game_event_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;                // an actor's body (game/actor)
struct actorMindInst_s;                // an actor's mind (game/actor)
struct actorMindGoal_s;                // a mind's goal (game/actor)
struct actorMindGoal_WalkTo_Common_s;  // a walk goal's common settings (game/actor)

}  // namespace detip::native::actor

namespace detip::native::astar {

struct aStarInst_s;            // a path search (game/astar)
struct aStarNodeList_s;        // a list of A* nodes (game/astar)
struct aStarSurfaceTable_s;    // the surfaces a search may cross (game/astar)

}  // namespace detip::native::astar

namespace detip::native::ds {

struct dsList_s;  // a growable array with its header (game/ds)

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityBodyPinataAnimalInst_s;

struct entityStrategyPinataAnimalInst_s;      // a pinata animal's strategy (game/entity/entity_strategy)
struct entityStrategyPinataAnimalIdParams_s;  // a strategy's parameter asset (game/entity/entity_strategy)
struct entityBodyPinataInst_s;            // a pinata body (game/entity/entity_body_types.h)
struct entityBodyPinataHappyMeter_s;      // a pinata body's happy meter (game/entity/entity_body_types.h)

}  // namespace detip::native::entity

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneLookAt_s;              // a point avatars look at (game/scene)
struct scenePathObject_s;          // an avatar's path object (game/scene)
struct scenePinataFoodSource_s;    // a food source (game/scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's record (game/stats)

}  // namespace detip::native::stats

namespace detip::native::app {

// The scene's A* workspace (sceneMainWorkspace_s +212). Read inline.
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);

// The scene's look at points (sceneMainWorkspace_s +436). (As in avatar_pending.h.)
scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarRotGetRelativeYawToAvatar(inst, other) (sub_821EC100) and avatarModelSetSwitchState(inst, index, state)
// (sub_821E9EE0): native in avatar.h, which clashes with actor_pending.h; repeated word for word.
float avatarRotGetRelativeYawToAvatar(const avatarInst_s* inst, const avatarInst_s* other);
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// entityStrategyPinataAnimalEatReleaseForStrategyId(strategy) (sub_82439298): GetFood's release, the food source let
// go.
void entityStrategyPinataAnimalEatReleaseForStrategyId(entityStrategyPinataAnimalInst_s* strategy);

// entityStrategyPinataAnimalLookAtPos(strategy, slot, pos) (sub_824A94F0): the look at point held in slot placed at pos
// (inserted into the scene's look ats the first time) and looked at next.
void entityStrategyPinataAnimalLookAtPos(entityStrategyPinataAnimalInst_s* strategy, Ptr<scene::sceneLookAt_s>* slot, const ml::mlVec* pos);


// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0): an event for a meter of the body.
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);

// entityBodyPinataAnimalTricksRequestTrick(body, trick, a) (sub_82382328): the animal body asked to do a trick.
uint32_t entityBodyPinataAnimalTricksRequestTrick(entityBodyPinataAnimalInst_s* body, int32_t trick);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataAmbientTuneSetEvent(event) (sub_823A3F60): an event for the garden's ambient tune (8 a fight
// starts, 9 it ends). (Native in this module: entity_scenecontrol_pinata_ambienttune.cpp.)
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event);

// entitySceneControlPinataRuffiansDoSomething(strategy) (sub_823F73D8): a ruffian picks what it does next. (Native in
// this module: entity_scenecontrol_pinata_ruffians.cpp.)
void entitySceneControlPinataRuffiansDoSomething(entityStrategyPinataAnimalInst_s* strategy);

// entitySceneControlPinataAttack_meInstDestruct(inst) (sub_823A6548): the bundles of both attack fighters freed, the
// attack's destructor. (Native in this module: entity_scenecontrol_pinata_fight2.cpp, where stage 1 has it.)
void entitySceneControlPinataAttack_meInstDestruct(scene::sceneControlObjInst_s* inst);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameEventSendFight(first, second, start, winner, params) (sub_824CAA88): the fight event of two animals; start 1 with
// the alert's params when it begins, 0 with the winner (1 or 2) when it ends.
uint32_t gameEventSendFight(avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t start, uint32_t winner, gameEventFightParams_s* params);

}  // namespace detip::native::game

namespace detip::native::garden {

// The scene of a garden (+0). (As in other pending headers.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionGetClosestBoundaryPoint(regions, type, pos, out, a) (sub_8226A2E0): the closest point of a boundary region
// of the type to pos into out. The hunt takes out when it answers 0.
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a);

}  // namespace detip::native::garden

namespace detip::native::scene {


// The native scene functions whose headers (scene_astar.h, scene_region.h) clash with actor_pending.h; repeated word
// for word with the scene's own names (sceneRegions_s is sceneRegionWorkspace_s).
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodesXZBox(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* min, const ml::mlVec* max, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneRegionGetBoundingBoxXZ(sceneRegionWorkspace_s* regions, uint32_t kind, ml::mlVec* min, ml::mlVec* max);

// A path object's A* instance (scenePathObject_s +0x20), read inline (scene_region_types.h has the struct but clashes
// with actor_pending.h).
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28): the cue of token played once. (As in
// fx_pending.h.)
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

namespace detip::native::support {

// The stage's functions: supportPinataStageAlloc(first, second, a, b, places) (sub_8259E910),
// supportPinataStageFree(stage, exclusion) (sub_8259EA18), supportPinataStageTickBuild(stage) (sub_8259EA80, nonzero
// once built), supportPinataStageDoExclusionZone(stage, a, b, exclusion) (sub_8259EF88) and supportPinataStage_Serialise
// (sub_8259F6A0).
supportPinataStage_s* supportPinataStageAlloc(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t useActorScale);
void supportPinataStageFree(supportPinataStage_s* stage, uint32_t exclusion);
int32_t supportPinataStageTickBuild(supportPinataStage_s* stage);
void supportPinataStageDoExclusionZone(supportPinataStage_s* stage, uint32_t a, uint32_t b, uint32_t exclusion);
int32_t supportPinataStage_Serialise(serialise::serialiseStream_s* stream, supportPinataStage_s* stage);

// supportPinataAStarBuildPathToActor(aStar, first, second) (sub_8255F040): the path from the first avatar to the second,
// null when there is none.
ds::dsList_s* supportPinataAStarBuildPathToActor(astar::aStarInst_s* aStar, avatar::avatarInst_s* first, avatar::avatarInst_s* second);

// supportPinataAStarDoExclusionZoneCircle(scene, pos, radius, a, b, flags) (sub_8255F320): an A* exclusion zone of the
// circle put up or taken down.
void supportPinataAStarDoExclusionZoneCircle(app::appScene_s* scene, const ml::mlVec* pos, uint32_t a, uint32_t solid, uint32_t nearCost, uint32_t data, float radius);

// supportPinataAStarIsWpSafeForActorX(actor, pos, a) (sub_8255FC70).
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a);

// supportPinataAStarReachCanPathFromActorToPosition(out, actor, from, to, flags) (sub_8255F4E8).
uint32_t supportPinataAStarReachCanPathFromActorToPosition(ds::dsList_s** result, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, uint32_t recalculate);

// supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, pos, a, target, b, distance, c, d) (sub_825569F8).
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, radius, size, a, b, c, d) (sub_82556550):
// a safe point near point into out; 0 when there is none.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// The mind goal adds of the support module: supportPinataActorMindGoalAdd_LandAtPointX(mind, pos, earliest, latest,
// flag, a) (sub_825505C0), _FlyAroundPursueX(mind, target, seconds) (sub_825502D8), _FlyAroundEvadeX(mind, target,
// seconds) (sub_82550360), _FlyAroundX(mind, seconds) (sub_82550260), _TurnToFacePointX(mind, point, a) (sub_82550720)
// and _TurnToFaceAvatarX(mind, avatar, seconds) (sub_825507D8). Each returns the goal it added.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtPointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t hover, float minTime, float maxTime);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundPursueX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundEvadeX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds);

// meInitDefault_WalkToCommon(mind, walk, urgency) (sub_82550CA8): a walk's common settings at their defaults.
void meInitDefault_WalkToCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_WalkTo_Common_s* walk, float urgency);

// supportPinataFightGetStandApartDistance(actor) (sub_825784A0).
float supportPinataFightGetStandApartDistance(avatar::avatarInst_s* actor);

// supportPinataAnimalScareDirectReaction(actor, scarer, seconds) (sub_8255B530).
void supportPinataAnimalScareDirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float seconds);

// supportPinataAnimalTricksShouldDoAutoTrick(actor, food) (sub_8255CC10): the trick to do for the food, 0 for none.
uint32_t supportPinataAnimalTricksShouldDoAutoTrick(avatar::avatarInst_s* actor, avatar::avatarInst_s* food);

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248): the garden region the avatar stands in.
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

// supportPinataHelperSetWorkplaceAbilities(actor, set) (sub_8257C110).
void supportPinataHelperSetWorkplaceAbilities(avatar::avatarInst_s* actor, uint32_t set);

// supportPinataScriptTutorialPreventsSickness(tag, scene) (sub_825938C0) and supportPinataScriptGetNothingHappens()
// (sub_825931A0, as in generator2_pending.h).
int32_t supportPinataScriptTutorialPreventsSickness(int32_t tag, app::appScene_s* scene);
int32_t supportPinataScriptGetNothingHappens();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8, as in generator2_pending.h). The other
// pinata messages are native (support_pinata_msg.h).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataActorExplodeAndReconstruct(actor) (sub_82558368). (As in pinataactor_accessory_pending.h.)
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor);

// meSendSwitchState(avatar, index, state) (sub_82564DA8): a model switch's state sent to the other boxes.
void meSendSwitchState(avatar::avatarInst_s* avatar, uint32_t index, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckOpened(alert) (sub_825AD868): nonzero once the alert has been opened.
int32_t uiGameAlertCheckOpened(uint32_t alert);

}  // namespace detip::native::ui
