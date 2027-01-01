#pragma once

// support pinata actor group, native: the functions of stage 1 game/support's support_pinata_actor.cpp and its folder
// (animosity, avoid, body, explode, interaction and its net sync, the mind goals and input, move, path and path ignore,
// senses, the state files, strategy and its destinations, talk to player), support_pinata_strategy.cpp and
// support_pinata_alert.cpp, by the source file they mirror. Each is marked with its guest symbol where it is defined.
//
// A pinata actor is passed as the avatar it is; its body, mind and strategy as the actor objects (or, for a strategy,
// the entity strategy) they are. Register leftovers the original's functions take and never read are left out of the
// native signatures.

#include <cstdint>

#include "game/support/support_pinata_actor_types.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;
struct actorMindGoal_s;
struct actorMindGoal_WalkTo_Common_s;
struct actorStateInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbVertexPath_s;
struct dbVertexPathNode_s;

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::pinataactor {

struct pinataactorAccessories_s;

}  // namespace detip::native::pinataactor

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct scenePathObject_s;
struct sceneRegion_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// support_pinata_actor.cpp
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);
void supportPinataActorExplodeAndReconstruct(avatar::avatarInst_s* actor);
uint32_t supportPinataActorGetNearestSafeInRegion(avatar::avatarInst_s* actor, ml::mlVec* out, int32_t region, uint32_t unused, uint32_t clearSpace);
uint32_t supportPinataActorIsCloseEnough(avatar::avatarInst_s* actor, const ml::mlVec* pos);
uint32_t supportPinataActorIsCloserToTargetThanDestinationIs(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, const ml::mlVec* destination);
uint32_t supportPinataActorIsAvailableToFight(avatar::avatarInst_s* actor);
obj::objInst_s* supportPinataActorTryToAttack(avatar::avatarInst_s* attacker, avatar::avatarInst_s* target, uint32_t a, uint32_t b);
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);
uint32_t supportPinataActorPanicSelfDestruct(avatar::avatarInst_s* actor);
void supportPinataActorSelfDestruct(avatar::avatarInst_s* actor);
uint32_t supportPinataActorIsOnSurfaceWithPreference(avatar::avatarInst_s* actor, uint32_t preference);
void mePruneNodeListForClearSpace(astar::aStarNodeList_s* out, const astar::aStarNodeList_s* nodes, garden::gardenMain_s* garden);

// support_pinata_alert.cpp
void supportPinataAlertCreateAlertWithAvatarNameAsArg(uint32_t alert, uint32_t event, avatar::avatarInst_s* avatar);

// support_pinata_strategy.cpp
int32_t supportPinataStrategyHandlePathInterrupts(entity::entityStrategyPinataAnimalInst_s* strategy);

// support_pinata_actor_animosity.cpp
int32_t supportPinataActorAccessoryWorkspace_Serialise(serialise::serialiseStream_s* stream, pinataactor::pinataactorAccessories_s* workspace);
uint32_t supportPinataActorAnimosityIsEligable(avatar::avatarInst_s* actor, avatar::avatarInst_s* other);

// support_pinata_actor_avoid.cpp
uint32_t supportPinataActorAvoidSendAvoidMsg(avatar::avatarInst_s* actor, avatar::avatarInst_s* other);
void supportPinataActorAvoidLogicalSizeUpdate(avatar::avatarInst_s* actor, int32_t sizes);
void supportPinataActorAvoid_meAddToAvoidList(const ds::dsList2_s* actors, scene::scenePathObject_s* avoid, float radius, float range);

// support_pinata_actor_body.cpp
void supportPinataActorBodyTestForInWater(avatar::avatarInst_s* avatar, actor::actorBodyInst_s* body);

// support_pinata_actor_explode.cpp
void supportPinataActorExplodeBegin(avatar::avatarInst_s* actor, const char* sfx, uint32_t pause);
void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor);

// support_pinata_actor_interaction.cpp
int32_t supportPinataActorInteractionCanBeGivenCash(avatar::avatarInst_s* actor);
uint32_t meSpeechBubbleClosed(uint32_t playerTwo);
uint32_t supportPinataActorInteractionShowSpeechBubbleForActor(avatar::avatarInst_s* actor, const char* text, uint32_t kind, const ui::uiXuiClassSpeechBubbleParams_s* extra, uint32_t value, int32_t phrase, cursor::cursorInst_s* cursor);
void supportPinataActorInteractionSetTalkToPlayerNextStrategy(avatar::avatarInst_s* actor, int32_t strategy);
void supportPinataActorInteractionUserLeft(uint32_t user);
uint32_t supportPinataActorInteractionHandleCashGiven(avatar::avatarInst_s* helper, int32_t cash);

// support_pinata_actor_interaction/support_pinata_actor_interaction_netsync.cpp
uint32_t supportPinataActorInteractionNetSyncHandleRecvMsg(avatar::avatarInst_s* actor, uint32_t id, live::liveMsg_s* msg, uint32_t offset);
void supportPinataActorInteractionNetSyncRequestControl(avatar::avatarInst_s* actor);
void supportPinataActorInteractionNetSyncHandleBeginRequest(avatar::avatarInst_s* actor, uint32_t slot, uint8_t user);
void supportPinataActorInteractionNetSyncSetTalkToPlayerNextStrategy(avatar::avatarInst_s* actor, int32_t strategy);
void supportPinataActorInteractionNetSyncForceStopTalking(avatar::avatarInst_s* actor);
void supportPinataActorInteractionNetSyncSendReleaseControl(avatar::avatarInst_s* actor, uint32_t slot);
void supportPinataActorInteractionNetSyncSendGiveCashRequest(avatar::avatarInst_s* actor, uint32_t amount);
void supportPinataActorInteractionNetSyncTurnToTalkFinishedResponse(avatar::avatarInst_s* actor);

// support_pinata_actor_mind/support_pinata_actor_mind_goal.cpp
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_ReformAtPositionX(actor::actorMindInst_s* mind, const ml::mlVec* pos);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundX(actor::actorMindInst_s* mind, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundPursueX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyAroundEvadeX(actor::actorMindInst_s* mind, avatar::avatarInst_s* target, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_FlyToDestinationX(actor::actorMindInst_s* mind, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtPointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t hover, float minTime, float maxTime);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t atHead);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationX(actor::actorMindInst_s* mind, float speed);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(actor::actorMindInst_s* mind, uint32_t isPlayerDirected, uint32_t atHead, float speed);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WaitForPathX(actor::actorMindInst_s* mind, int32_t direction, float time);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GetWalkingX(actor::actorMindInst_s* mind, uint32_t quick);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* target);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GenerateLandTarget(actor::actorMindInst_s* mind, int32_t region, const Ptr<ds::dsHandleUnit_s>* target, uint32_t atHead, float radius);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetHitsEnabledX(actor::actorMindInst_s* mind, uint32_t enabled);
void meInitDefault_WalkToCommon(actor::actorMindInst_s* mind, actor::actorMindGoal_WalkTo_Common_s* walk, float speed);

// support_pinata_actor_mind/support_pinata_actor_mind_input.cpp
uint32_t supportPinataActorMindInputGenerateWalkToPointXZ(actor::actorMindInst_s* mind, pad::padInfo_s* input, const ml::mlVec* point, float tight, float least, float radius, float stopDistance, float tolerance, uint32_t a, uint32_t* done, uint32_t b);

// support_pinata_actor_move.cpp
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);
void supportPinataActorMoveSetMoveDataScale(actor::actorBodyInst_s* body, float scale);
void supportPinataActorMoveSetAddVelocityToPosition(actor::actorBodyInst_s* body, uint32_t x, uint32_t y, uint32_t z);
uint32_t supportPinataActorMoveAdjustForWater(actor::actorBodyInst_s* body, float* speed);

// support_pinata_actor_path.cpp
uint32_t supportPinataActorPathCheckProximity(actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, int32_t* cache, uint32_t force, uint32_t* moved);
void supportPinataActorPathAvoidAvatar(actor::actorBodyInst_s* body, const entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* avoid, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t* cache);
int32_t supportPinataActorPathFindNodeFromPos(avatar::avatarInst_s* path, int32_t node, int32_t from, const ml::mlVec* pos, uint32_t farthest, int32_t depth);
uint32_t supportPinataActorPathFindAndSetNextNode(avatar::avatarInst_s* actor, entity::entityBodyPinataPathMovement_s* next, entity::entityBodyPinataPath_s* path, int32_t mode, int32_t target);
uint32_t supportPinataActorPathIsNodeAvailable(avatar::avatarInst_s* actor, int32_t node, entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* excluded, uint32_t sharing);
uint32_t meIsCurrentPathNodeClear(avatar::avatarInst_s* actor);
int32_t supportPinataActorPathGetTargetPerchPosRot(actor::actorBodyInst_s* body, ml::mlVec* pos, ml::mlRot_s* pyr);

// support_pinata_actor_pathignore.cpp
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float range, uint32_t refresh);

// support_pinata_actor_senses.cpp
uint32_t supportPinataActorSensesIsPointInEyesightRange(avatar::avatarInst_s* actor, const ml::mlVec* point);

// support_pinata_actor_state.cpp
uint32_t supportPinataActorStateGetTransitionFromDb(const char* name);
const char* supportPinataActorStateTransitionGetName(uint32_t transition);
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* input, supportPinataActorStateWorkspace_s* workspace);
uint32_t supportPinataActorStateProcessStandStateTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg);
uint32_t supportPinataActorStateStandGetStateFromTransition(actor::actorStateInst_s* state, uint32_t transition);
uint32_t supportPinataActorStateCheckForStand(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace, const supportPinataActorStateStand_s* stand);
uint32_t supportPinataActorStateCheckForTiptoe(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace, const supportPinataActorStateTiptoe_s* tiptoe);
uint32_t supportPinataActorStateCheckForTurn(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace);
int32_t supportPinataActorStateTransitionDb_Serialise(serialise::serialiseStream_s* stream, char* transition);
int32_t supportPinataActorStateWalk_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateWalk_s* walk);
int32_t supportPinataActorStateStand_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateStand_s* stand);
int32_t supportPinataActorStateTiptoe_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateTiptoe_s* tiptoe);
int32_t supportPinataActorStateLocation_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateLocation_s* location);
int32_t supportPinataActorStateSwim_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateSwim_s* swim);
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateButtonTransition_s* transition);

// support_pinata_actor_state/support_pinata_actor_state_anim.cpp
int32_t supportPinataActorStateAnimGetNextWeightedAnim(actor::actorBodyInst_s* body, const char* prefix, supportPinataActorStateAnim_s* anim, int32_t* number);
int32_t* supportPinataActorStateAnimGetNumLoops(supportPinataActorStateAnim_s* anim);
int32_t* supportPinataActorStateAnimGetLiveAnimationNumber(supportPinataActorStateAnim_s* anim);
int32_t* supportPinataActorStateAnimGetLiveNumLoops(supportPinataActorStateAnim_s* anim);
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased);
float supportPinataActorStateAnimRandomGetTime(float min, float max);
int32_t supportPinataActorStateAnimListEntry_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateAnimListEntry_s* entry);
int32_t supportPinataActorStateAnim_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateAnim_s* anim);

// support_pinata_actor_state/support_pinata_actor_state_movement.cpp
void supportPinataActorStateMovementGetAnimationFromUrgency(actor::actorBodyInst_s* body, avatar::avatarInst_s* actor, uint32_t mode, uint32_t fallbackGait, uint32_t choose, uint32_t* gait, float* rate, float* speed, float urgency, float value);
float supportPinataActorStateMovementGetFlyRadius(avatar::avatarInst_s* avatar);
float supportPinataActorStateMovementGetUrgencyBasedOnModifier(actor::actorBodyInst_s* body, float urgency, float modifier);

// support_pinata_actor_state/support_pinata_actor_state_path.cpp
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t query);
uint32_t supportPinataActorStatePathGetStateIdFromNode(const db::dbVertexPathNode_s* node);
uint32_t supportPinataActorStatePathProcessGetButtonsMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg, uint32_t buttons);

// support_pinata_actor_state/support_pinata_actor_state_sfx.cpp
int32_t supportPinataActorStateSfxStartLoopingSound(avatar::avatarInst_s* actor, const char* name, int32_t* handle);

// support_pinata_actor_state/support_pinata_actor_state_walk.cpp
void supportPinataActorStateWalkConstruct(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t urgency, uint32_t keep);
uint32_t supportPinataActorStateWalkGenerateVelocity(actor::actorBodyInst_s* body, pad::padInfo_s* input, float* angle, float* magnitude, float scale);

// support_pinata_actor_strategy.cpp
actor::actorMindGoal_s* supportPinataActorStrategyStandQuick(entity::entityStrategyPinataAnimalInst_s* strategy);
uint32_t supportPinataActorStrategyTryToMeetTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
uint32_t supportPinataActorStrategyMoveToFrontOfTarget(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived);
uint32_t supportPinataActorStrategyMoveToDistanceInFrontOfTargetX(entity::entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, uint32_t face, uint32_t turn, uint32_t run, uint32_t* arrived, uint32_t flag, float speed, float radius, float distance);
uint32_t supportPinataActorStrategyMoveToFrontOfTargetPos(entity::entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t run, uint32_t* arrived, float speed, float radius);

// support_pinata_actor_strategy/support_pinata_actor_strategy_destination.cpp
uint32_t supportPinataActorStrategyDestinationSelectOutsideTrap(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);
uint32_t supportPinataActorStrategyDestinationSelectNearestTarget(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const Ptr<ds::dsHandleUnit_s>* target);
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);
uint32_t supportPinataActorStrategyDestinationSelectSafePointSectorExpand(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, float yaw, float speed, float radius);
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);
uint32_t supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, avatar::avatarInst_s* target, uint32_t exclusive, int32_t kind, uint32_t* closer, float speed);
void meCollectClearNodes(astar::aStarNodeList_s* out, const astar::aStarNodeList_s* nodes, scene::sceneAStarWorkspace_s* astar, const astar::aStarSurfaceTable_s* surfaces, float radius);

// support_pinata_actor_talktoplayer.cpp
void supportPinataActorTalkToPlayerStart(avatar::avatarInst_s* actor, const char* speech, uint32_t mustListen, int32_t standState, int32_t phraseType, const uint8_t* settings);
void supportPinataActorTalkToPlayerTick(avatar::avatarInst_s* actor);
void supportPinataActorTalkToPlayerStop(avatar::avatarInst_s* actor);
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor);
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor);
uint32_t supportPinataActorTalkToPlayerCheckCanTalk(avatar::avatarInst_s* actor);
void supportPinataActorTalkToPlayerTurnFinishedResponse(avatar::avatarInst_s* actor, const ml::mlVec* pos);
int32_t supportPinataTalkToPlayerData_Serialise(serialise::serialiseStream_s* stream, supportPinataTalkToPlayerData_s* data);

}  // namespace detip::native::support
