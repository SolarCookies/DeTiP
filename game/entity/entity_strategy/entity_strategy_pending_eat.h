#pragma once

// entity strategy, native: what the animal eat, drink and home files and the pincam strategy files call that is not
// native yet (one part of the module's pending declarations, gathered into entity_strategy_pending.h when the module is
// done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/db/db.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "lib/maths/maths.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::scene {

struct scenePartitionCubeWorkspace_s;
struct scenePathObject_s;
struct scenePinataTargetWorkspace_s;
struct sceneTimerWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::astar {

struct aStarInst_s;

}  // namespace detip::native::astar

namespace detip::native::app {

struct appScene_s;

// The scene's fields the home and pincam files read inline, through accessors: sceneMainWorkspace_s (app::appScene_s)
// and its pinata workspace are laid out in scene_types.h, which cannot be included beside actor_pending.h (its forward
// declaration of scenePathObjectSystem_s clashes with scene_types.h's alias). Native only: the pinata workspace's target
// groups (+0x4A00, +0x7D4; as entity_strategy_pending_animal.h has it), the scene's timer (+0xC20; likewise) and its
// partition (+0xA58; as entity_strategy_pending_id04.h has it).
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);
scene::sceneTimerWorkspace_s* appSceneGetTimer(appScene_s* scene);
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarVolumeUnit_s;

// avatarPosGet(avatar, pos) (sub_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and avatarRotSetPYR(avatar,
// rot) (sub_821EC198). (Also in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotSetPYR(avatarInst_s* avatar, const ml::mlRot_s* rot);

// avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, mask) (sub_821E30F0). (Also in actor_body_pending.h.)
void avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatarInst_s* inst, uint32_t mask);

// avatarRotGetDirectionVector(avatar, dir) (sub_821EC048), avatarPosGetDistanceToPointSqr and
// avatarPosGetDistanceToAvatarSqr, native in avatar.h, which cannot be included beside the
// actor and entity pending headers yet (they declare the avatar functions it has with other return types).
void avatarRotGetDirectionVector(const avatarInst_s* avatar, ml::mlVec* dir);
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);
float avatarPosGetDistanceToAvatarSqr(avatarInst_s* inst, avatarInst_s* other);

// avatarPosSet(avatar, pos) (rex_meCursorCamCalculatePos_821EBE28), native in avatar.h. (Also in actor_pending.h.)
void avatarPosSet(avatarInst_s* avatar, const ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (Also in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ml {

struct mlV2_s;

// mlV2_Serialise(stream, v) (sub_8224ABB8): a two float vector (x, y). (Also in actor_mind_goal_pending.h.)
int32_t mlV2_Serialise(serialise::serialiseStream_s* stream, mlV2_s* v);

}  // namespace detip::native::ml

namespace detip::native::garden {

struct gardenMain_s;

// gardenRegionContainsPositionNudged(garden, region, pos) (sub_824E8178): whether pos, or pos pulled 16 in on x and z,
// lies in the garden region.
int32_t gardenRegionContainsPositionNudged(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::scene {

struct scenePinataFoodSource_s;

// A path object's A* search (+0x20), in scene_region_types.h, which cannot be included beside actor_support.h yet
// (scenePathObjectSystem_s). Native only.
astar::aStarInst_s* scenePathObjectGetAStar(scenePathObject_s* pathObject);

// scenePinataEffectCreateWaterSplash(scene, pos, size) (native in scene_region.h, which includes scene_region_types.h).
// scenePathObjectClearExtraCostZone(pathObject) (sub_82269550). (Also in actor_pending.h.)
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject);

void scenePinataEffectCreateWaterSplash(app::appScene_s* scene, const ml::mlVec* pos, float size);

// meFindClose (sub_82547110) and its tests meMatchPinataClass (sub_825472B8) and scenePinataSearchIsFree (sub_82546C40)
// are native: game/scene/scene_pinata_foodsource.h.

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataEntrance_s and its entries are laid out in support_pinata_garden_types.h.

// The messages asked of an avatar: supportPinataMsg_Send_GetFoodSource(avatar) (sub_82588748),
// _GetParentAttachedTo(avatar, a) (sub_825876F0) and _SetProduceWillFallNext(parent, produce) (sub_825881C8) (also in
// scene_pinata_foodsource_pending.h), _AbilityModify(avatar, ability, state) (sub_82588BF8) (also in
// pinataactor_accessory_pending.h), _SetClearPlayerStatForPlayer(stat) (sub_8258AC58) (also in
// generator2_pending.h), _SetHealth(inst, health, a, b) (sub_82588798), _GetFightState(actor) (sub_82589FC8),
// _SetFightState(actor, state) (sub_82589F68), _GetOpponent(actor) (sub_8258A4A8), _SetOpponent(actor, opponent)
// (sub_8258A448), _GetQueue(home) (sub_8258BD50), _GetEntrance(home) (sub_8258BD00), _GetIsOpen(home, out)
// (sub_82588A80), _Open(avatar, a) (sub_825889D0) and _CheckVacancies(home, avatar, a) (sub_8258BFE8).
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* avatar);
avatar::avatarInst_s* supportPinataMsg_Send_GetParentAttachedTo(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t supportPinataMsg_Send_SetProduceWillFallNext(avatar::avatarInst_s* parent, scene::scenePinataFoodSource_s* produce);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
uint32_t supportPinataMsg_Send_SetHealth(avatar::avatarInst_s* inst, float health, uint32_t a, uint32_t b);
int32_t supportPinataMsg_Send_GetFightState(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_SetFightState(avatar::avatarInst_s* actor, uint32_t state);
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_SetOpponent(avatar::avatarInst_s* actor, avatar::avatarInst_s* opponent);
supportPinataEntrance_s* supportPinataMsg_Send_GetEntrance(avatar::avatarInst_s* home);
int32_t supportPinataMsg_Send_GetIsOpen(avatar::avatarInst_s* home, uint32_t* out);
uint32_t supportPinataMsg_Send_Open(avatar::avatarInst_s* avatar, uint32_t a);
int32_t supportPinataMsg_Send_CheckVacancies(avatar::avatarInst_s* home, avatar::avatarInst_s* avatar, uint32_t a);

// supportPinataTagIsPest(tag) (sub_825A1CA8) (also in actor_pending.h), supportPinataTagClassify(tag) (sub_825A0818)
// (also in bif_pending.h) and supportPinataTagIsGardenFamilyHelper(tag) (sub_825A1EE8).
int32_t supportPinataTagIsPest(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);
uint32_t supportPinataTagIsGardenFamilyHelper(int32_t tag);

// supportPinataTagClassObjType(tagClass): the object type of each supportPinataTagClassify class (ClassTypes,
// 0x820D36F0; native in support_pinata_tag_names.cpp, as game/support/support_pinata_msg.h declares it).
int32_t supportPinataTagClassObjType(uint32_t tagClass);

// supportPinataAnimalTricksShouldDoAutoTrick(actor, food) (sub_8255CC10): the trick the eat makes the animal do, 0 for
// none. supportPinataAnimalEvolveGetTypePossible(actor) (sub_82559F98): what the animal could evolve into now, 0 for
// nothing.
uint32_t supportPinataAnimalTricksShouldDoAutoTrick(avatar::avatarInst_s* actor, avatar::avatarInst_s* food);
uint32_t supportPinataAnimalEvolveGetTypePossible(avatar::avatarInst_s* actor);

// supportPinataAvatarEatGetMouthWp(avatar, out) (sub_825613E8) and supportPinataAvatarFrontGetPosition(actor, target,
// pos, a, b) (sub_82563528).
void supportPinataAvatarEatGetMouthWp(avatar::avatarInst_s* avatar, ml::mlVec* out);
void supportPinataAvatarFrontGetPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, ml::mlVec* pos, uint32_t a, uint32_t b);

// The strategy moves: supportPinataActorStrategyMoveToFrontOfTarget(strategy, target, distance, speed, a, b, flag,
// outMoveNeeded) (sub_825571F8) and _MoveToFrontOfTargetPos(strategy, pos, distance, range, speed, a, flag,
// outMoveNeeded) (sub_82557550): 1 when the move started.
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived);
uint32_t supportPinataActorStrategyMoveToFrontOfTargetPos(entity::entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t run, uint32_t* arrived, float speed, float radius);

// The strategy destinations: supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, out, pos, target, r7,
// a, b, c, f1 min, f2 max) (sub_825569F8) and _SelectNearPoint(strategy, out, point, f1 min, f2 max, r8, r9, r10, the
// original's first stack slot) (sub_82556550): 1 when they found a spot.
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);

// The mind goals the support module adds: supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, a)
// (sub_82550720), _TurnToFaceAvatarX(mind, avatar, seconds) (sub_825507D8), _SetPathTarget(mind, handle)
// (sub_82550A88), _WaitForPathX(mind, a, time) (sub_825509A0), _LandAtTargetX(mind, mode, target, hover, region,
// minTime, maxTime, approach) (sub_82550458; its native signature, support_pinata_actor.h) and supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind, status)
// (sub_82285F30).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* handle);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);

// supportPinataEntranceInUseEntryHandleRemove is native (support_pinata_garden.h), and so are the garden's target
// searches (support_pinata_world.h).

// supportPinataQueueJoin(queue, avatar, priority) (sub_82590F68): the avatar joins the home's queue.
void supportPinataQueueJoin(ds::dsList2_s* queue, avatar::avatarInst_s* avatar, uint32_t priority);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (Also in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// meDoesHomeMeetAnimalRequirementsCallback(context, home) (sub_8255DBD8): the home search's extra test (support_pinata_animal.h).
int32_t meDoesHomeMeetAnimalRequirementsCallback(void* context, avatar::avatarInst_s* home);

}  // namespace detip::native::support

namespace detip::native::pinataavatar {

// The home's target group (a pinata avatar's +0x960, pinataavatarInst_s.targetGroup, which
// entity_avatar_types_pending.h keeps as a word): the handle of the group its entrance targets are in, null for none.
// Read inline.
Ptr<ds::dsHandleUnit_s> pinataavatarGetTargetGroup(avatar::avatarInst_s* home);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinataactor {

// pinataactorNetSyncSendSplash(actor, inWater) (sub_8250F840): the splash told to the other boxes.
void pinataactorNetSyncSendSplash(avatar::avatarInst_s* actor, uint32_t inWater);

}  // namespace detip::native::pinataactor

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body (as pinataactor_accessory_pending.h has it)
struct entityHappyMeter_s;   // its happy meter

// The frame's time step (the guest's word at 0x83D30254) the pincam's scene insert scales its tick by. Native only.
float entityStrategyPincamGetDeltaTick();

}  // namespace detip::native::entity
