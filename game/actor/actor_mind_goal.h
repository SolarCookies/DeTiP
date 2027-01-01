#pragma once

// actor mind goals, native: the functions of a mind's goals that have native versions, by the source file they
// mirror: the goal list, the goal ids, the mind class's own achieve and initialise of a goal, and every goal's
// serialisers. Each is marked with its guest symbol where it is defined.
//
// actorMindGoalSerialiseInstall hands every goal type's _Serialise to the serialise module by its node type (14001 plus
// the goal's id), as the guest's structure function table has them; it has to run once before a native load reads a
// mind's goals.
//
// Every function of the stage 1 goal files is native. Stage 1 names ten goal serialisers wrongly
// (actor_mind_goal_serialise_goals.cpp says which): the native names follow the guest's structure function table.

#include <cstdint>

#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::actor {

struct actorMindInst_s;

// actor_mind/actor_mind_goal.cpp
actorMindGoal_s* actorMindGoalAdd(actorMindInst_s* mind, uint32_t id);
actorMindGoal_s* actorMindGoalAddToHead(actorMindInst_s* mind, uint32_t id);
void meRemoveGoal(actorMindInst_s* mind, actorMindGoal_s* goal);
void actorMindGoalListClear(actorMindInst_s* mind);
actorMindGoal_s* meAllocateAndInitialiseGoal(uint32_t id);

// actor_mind/actor_mind_goal/actor_mind_goal_id.cpp
uint32_t actorMindGoalIdGetFromName(const char* name);
const char* actorMindGoalIdGetName(uint32_t id);  // native only: the name without its prefix, null for none
int32_t actorMindGoalData_Serialise(serialise::serialiseStream_s* stream, actorMindGoalData_s* data);

// actor_mind/actor_mind_achievegoal.cpp
uint32_t _actorMindAchieveGoal(actorMindInst_s* mind, actorMindGoal_s* goal);

// actor_mind/actor_mind_initialisegoal.cpp
uint32_t _actorMindInitialiseGoal(actorMindInst_s* mind, actorMindGoal_s* goal);

// actor_mind/actor_mind_goal/actor_mind_goal_serialise.cpp: what every goal starts with, and the settings and running
// state structures of the goal types.
int32_t actorMindGoal_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_s* goal);
int32_t actorMindGoal_WalkTo_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkTo_Runtime_Common_s* runtime);
int32_t actorMindGoal_FlyTo_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyTo_Runtime_Common_s* runtime);
int32_t actorMindGoal_FlyTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyTo_Common_s* common);
int32_t actorMindGoal_GetStanding_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStanding_Runtime_Common_s* runtime);
int32_t actorMindGoal_Fly_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Fly_Runtime_Common_s* runtime);
int32_t actorMindGoal_Fly_Extra_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Fly_Extra_Common_s* extra);
int32_t actorMindGoal_WalkTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkTo_Common_s* common);
int32_t actorMindGoal_JumpTo_RunTime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpTo_RunTime_Common_s* runtime);
int32_t actorMindGoal_JumpTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpTo_Common_s* common);
int32_t actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s* extra);
int32_t actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s* extra);
int32_t actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_Extra_s* extra);
int32_t actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_Runtime_s* runtime);
int32_t actorMindGoal_AvatarCamBoundedCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBoundedCam_Extra_s* extra);
int32_t actorMindGoal_AvatarCamFight_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFight_Extra_s* extra);
int32_t actorMindGoal_AvatarCamCouchSocial_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamCouchSocial_Extra_s* extra);
int32_t actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s* extra);
int32_t actorMindGoal_AvatarCamTotemCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamTotemCam_Extra_s* extra);
int32_t actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBouncerBoardCam_Extra_s* extra);
int32_t actorMindGoal_BeginScript_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_BeginScript_Extra_s* extra);
int32_t actorMindGoal_CalloutExec_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CalloutExec_Extra_s* extra);
int32_t actorMindGoal_CameraShot_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_Extra_s* extra);
int32_t actorMindGoal_CameraShot_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_Runtime_s* runtime);
int32_t actorMindGoal_CelebrateIfFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CelebrateIfFlag_Extra_s* extra);
int32_t actorMindGoal_ClearGoals_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoals_Extra_s* extra);
int32_t actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfExitStatus_Extra_s* extra);
int32_t actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s* extra);
int32_t actorMindGoal_ClimbAround_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_Extra_s* extra);
int32_t actorMindGoal_ClimbAround_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_Runtime_s* runtime);
int32_t actorMindGoal_Evade_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_Extra_s* extra);
int32_t actorMindGoal_Evade_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_Runtime_s* runtime);
int32_t actorMindGoal_EvadeFly_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_Extra_s* extra);
int32_t actorMindGoal_EvadeFly_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_Runtime_s* runtime);
int32_t actorMindGoal_FlyAround_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_Extra_s* extra);
int32_t actorMindGoal_FlyAround_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_Runtime_s* runtime);
int32_t actorMindGoal_FlyToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestination_Extra_s* extra);
int32_t actorMindGoal_LandAtPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_Runtime_s* runtime);
int32_t actorMindGoal_FlyToDestinationWithLand_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_Extra_s* extra);
int32_t actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_Runtime_s* runtime);
int32_t actorMindGoal_FlyToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_Extra_s* extra);
int32_t actorMindGoal_FlyToPointWithDirection_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_Extra_s* extra);
int32_t actorMindGoal_FlyToPointWithDirection_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_Runtime_s* runtime);
int32_t actorMindGoal_FlyToTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToTarget_Extra_s* extra);
int32_t actorMindGoal_FlyToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_Runtime_s* runtime);
int32_t actorMindGoal_FollowFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FollowFocalActor_Extra_s* extra);
int32_t actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestinationInFront_Extra_s* extra);
int32_t actorMindGoal_GenerateLandTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_Extra_s* extra);
int32_t actorMindGoal_GenerateLandTarget_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_Runtime_s* runtime);
int32_t actorMindGoal_GenerateRandomDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestination_Extra_s* extra);
int32_t actorMindGoal_TakeOff_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_Extra_s* extra);
int32_t actorMindGoal_GetFlying_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetFlying_Runtime_s* runtime);
int32_t actorMindGoal_GetWalking_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_Runtime_s* runtime);
int32_t actorMindGoal_GetWalking_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_Extra_s* extra);
int32_t actorMindGoal_GoToStateUsingButtons_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GoToStateUsingButtons_Extra_s* extra);
int32_t actorMindGoal_JumpToDestinationPosition_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToDestinationPosition_Extra_s* extra);
int32_t actorMindGoal_JumpToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_Runtime_s* runtime);
int32_t actorMindGoal_JumpToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_Extra_s* extra);
int32_t actorMindGoal_LandAnywhere_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_Extra_s* extra);
int32_t actorMindGoal_LandAnywhere_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_Runtime_s* runtime);
int32_t actorMindGoal_LandAtPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_Extra_s* extra);
int32_t actorMindGoal_LandAtTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_Extra_s* extra);
int32_t actorMindGoal_LandAtTarget_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_Runtime_s* runtime);
int32_t actorMindGoal_MeanderToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_Extra_s* extra);
int32_t actorMindGoal_MeanderToDestination_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_Runtime_s* runtime);
int32_t actorMindGoal_MeanderWait_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderWait_Runtime_s* runtime);
int32_t actorMindGoal_ReformAtPosition_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_Extra_s* extra);
int32_t actorMindGoal_ReformAtPosition_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_Runtime_s* runtime);
int32_t actorMindGoal_ScaleActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ScaleActor_Extra_s* extra);
int32_t actorMindGoal_SetActorPadSticks_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetActorPadSticks_Extra_s* extra);
int32_t actorMindGoal_SetState_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetState_Extra_s* extra);
int32_t actorMindGoal_SetBodyFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetBodyFlag_Extra_s* extra);
int32_t actorMindGoal_SetDestinationToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_Extra_s* extra);
int32_t actorMindGoal_SetGoalFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetGoalFlag_Extra_s* extra);
int32_t actorMindGoal_SetHitsEnabled_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetHitsEnabled_Extra_s* extra);
int32_t actorMindGoal_SetPath_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetPath_Extra_s* extra);
int32_t actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s* extra);
int32_t actorMindGoal_SetStateIfFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlag_Extra_s* extra);
int32_t actorMindGoal_SetStateIfFlagRnd_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlagRnd_Extra_s* extra);
int32_t actorMindGoal_SetDestinationToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_Runtime_s* runtime);
int32_t actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPressWithAbort_Extra_s* extra);
int32_t actorMindGoal_SimulateButtonPress_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPress_Runtime_s* runtime);
int32_t actorMindGoal_StepInDirection_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_Extra_s* extra);
int32_t actorMindGoal_StepInDirection_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_Runtime_s* runtime);
int32_t actorMindGoal_TraverseClimbPole_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_Extra_s* extra);
int32_t actorMindGoal_TraverseClimbPole_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_Runtime_s* runtime);
int32_t actorMindGoal_TurnToFaceAvatar_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceAvatar_Extra_s* extra);
int32_t actorMindGoal_TurnToFaceDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceDestination_Extra_s* extra);
int32_t actorMindGoal_TurnToFacePoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_Runtime_s* runtime);
int32_t actorMindGoal_TurnToFacePoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_Extra_s* extra);
int32_t actorMindGoal_TurnToFaceTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceTarget_Extra_s* extra);
int32_t actorMindGoal_SetNoAttackTimer_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetNoAttackTimer_Extra_s* extra);
int32_t actorMindGoal_WaitForFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForFlag_Extra_s* extra);
int32_t actorMindGoal_WaitForPath_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_Extra_s* extra);
int32_t actorMindGoal_WaitForPath_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_Runtime_s* runtime);
int32_t actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPinataBodyFlag_Extra_s* extra);
int32_t actorMindGoal_WaitUntilCanAttack_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilCanAttack_Extra_s* extra);
int32_t actorMindGoal_WalkToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestination_Extra_s* extra);
int32_t actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s* extra);
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_Extra_s* extra);
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s* runtime);
int32_t actorMindGoal_WalkToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToPoint_Extra_s* extra);
int32_t actorMindGoal_WalkToTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTarget_Extra_s* extra);
int32_t actorMindGoal_WalkToTargetAvatar_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_Extra_s* extra);
int32_t actorMindGoal_WalkToTargetAvatar_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_Runtime_s* runtime);
int32_t actorMindGoal_TakeOff_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_Runtime_s* runtime);

// actor_mind/actor_mind_goal/actor_mind_goal_serialise_goals.cpp: each goal type whole, and their install by node type
// (native only, unmarked: the guest's structure function table is constant data).
int32_t actorMindGoal_Null_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Null_s* goal);
int32_t actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToCentreOfActors_s* goal);
int32_t actorMindGoal_AvatarCamAttachedToFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToFocalActor_s* goal);
int32_t actorMindGoal_AvatarCamAttachedToHead_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_s* goal);
int32_t actorMindGoal_AvatarCamBouncerBoardCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBouncerBoardCam_s* goal);
int32_t actorMindGoal_AvatarCamBoundedCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBoundedCam_s* goal);
int32_t actorMindGoal_AvatarCamCouchSocial_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamCouchSocial_s* goal);
int32_t actorMindGoal_AvatarCamFight_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFight_s* goal);
int32_t actorMindGoal_AvatarCamFrameAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFrameAvatar_s* goal);
int32_t actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamSpinningAroundFocalActor_s* goal);
int32_t actorMindGoal_AvatarCamStaticPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamStaticPosition_s* goal);
int32_t actorMindGoal_AvatarCamTotemCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamTotemCam_s* goal);
int32_t actorMindGoal_BeginScript_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_BeginScript_s* goal);
int32_t actorMindGoal_CalloutExec_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CalloutExec_s* goal);
int32_t actorMindGoal_CameraShot_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_s* goal);
int32_t actorMindGoal_Celebrate_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Celebrate_s* goal);
int32_t actorMindGoal_CelebrateIfFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CelebrateIfFlag_s* goal);
int32_t actorMindGoal_ClearGoals_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoals_s* goal);
int32_t actorMindGoal_ClearGoalsIfExitStatus_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfExitStatus_s* goal);
int32_t actorMindGoal_ClearGoalsIfFarFromTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfFarFromTarget_s* goal);
int32_t actorMindGoal_ClimbAround_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_s* goal);
int32_t actorMindGoal_Evade_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_s* goal);
int32_t actorMindGoal_EvadeFly_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_s* goal);
int32_t actorMindGoal_FlyAround_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_s* goal);
int32_t actorMindGoal_FlyToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestination_s* goal);
int32_t actorMindGoal_FlyToDestinationWithLand_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_s* goal);
int32_t actorMindGoal_FlyToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_s* goal);
int32_t actorMindGoal_FlyToPointWithDirection_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_s* goal);
int32_t actorMindGoal_FlyToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToTarget_s* goal);
int32_t actorMindGoal_FollowFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FollowFocalActor_s* goal);
int32_t actorMindGoal_GenerateEvasionDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateEvasionDestination_s* goal);
int32_t actorMindGoal_GenerateLandTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_s* goal);
int32_t actorMindGoal_GenerateRandomDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestination_s* goal);
int32_t actorMindGoal_GenerateRandomDestinationInFront_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestinationInFront_s* goal);
int32_t actorMindGoal_GetFlying_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetFlying_s* goal);
int32_t actorMindGoal_GetStanding_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStanding_s* goal);
int32_t actorMindGoal_GetStandingQuick_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStandingQuick_s* goal);
int32_t actorMindGoal_GetWalking_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_s* goal);
int32_t actorMindGoal_GoToStateUsingButtons_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GoToStateUsingButtons_s* goal);
int32_t actorMindGoal_Interactive_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Interactive_s* goal);
int32_t actorMindGoal_JumpToDestinationPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToDestinationPosition_s* goal);
int32_t actorMindGoal_JumpToPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPath_s* goal);
int32_t actorMindGoal_JumpToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_s* goal);
int32_t actorMindGoal_LandAnywhere_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_s* goal);
int32_t actorMindGoal_LandAtPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_s* goal);
int32_t actorMindGoal_LandAtTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_s* goal);
int32_t actorMindGoal_LandImmediately_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandImmediately_s* goal);
int32_t actorMindGoal_MeanderToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_s* goal);
int32_t actorMindGoal_MeanderWait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderWait_s* goal);
int32_t actorMindGoal_MonkeyPlayerButtonMash_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerButtonMash_s* goal);
int32_t actorMindGoal_MonkeyPlayerButtonPress_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerButtonPress_s* goal);
int32_t actorMindGoal_MonkeyPlayerMoveToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerMoveToDestination_s* goal);
int32_t actorMindGoal_MonkeyPlayerMoveToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerMoveToTarget_s* goal);
int32_t actorMindGoal_MonkeyPlayerSetDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetDestination_s* goal);
int32_t actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetRandomDestination_s* goal);
int32_t actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetRandomTarget_s* goal);
int32_t actorMindGoal_MonkeyPlayerWait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerWait_s* goal);
int32_t actorMindGoal_ObserveTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ObserveTarget_s* goal);
int32_t actorMindGoal_PopDestinationPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_PopDestinationPosition_s* goal);
int32_t actorMindGoal_ReformAtPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_s* goal);
int32_t actorMindGoal_ReturnToSetupPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReturnToSetupPosition_s* goal);
int32_t actorMindGoal_ScaleActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ScaleActor_s* goal);
int32_t actorMindGoal_SetActorPadSticks_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetActorPadSticks_s* goal);
int32_t actorMindGoal_SetAttackState_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetAttackState_s* goal);
int32_t actorMindGoal_SetBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetBodyFlag_s* goal);
int32_t actorMindGoal_SetDestinationToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_s* goal);
int32_t actorMindGoal_SetGoalFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetGoalFlag_s* goal);
int32_t actorMindGoal_SetHitsEnabled_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetHitsEnabled_s* goal);
int32_t actorMindGoal_SetNoAttackTimer_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetNoAttackTimer_s* goal);
int32_t actorMindGoal_SetPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetPath_s* goal);
int32_t actorMindGoal_SetState_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetState_s* goal);
int32_t actorMindGoal_SetStateIfAnimIsAtEnd_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfAnimIsAtEnd_s* goal);
int32_t actorMindGoal_SetStateIfFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlag_s* goal);
int32_t actorMindGoal_SetStateIfFlagRnd_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlagRnd_s* goal);
int32_t actorMindGoal_ShuffleToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ShuffleToDestination_s* goal);
int32_t actorMindGoal_SimulateButtonPress_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPress_s* goal);
int32_t actorMindGoal_SimulateButtonPressWithAbort_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPressWithAbort_s* goal);
int32_t actorMindGoal_StandIdle_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StandIdle_s* goal);
int32_t actorMindGoal_StepInDirection_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_s* goal);
int32_t actorMindGoal_TakeOff_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_s* goal);
int32_t actorMindGoal_TraverseClimbPole_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_s* goal);
int32_t actorMindGoal_TurnToFaceAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceAvatar_s* goal);
int32_t actorMindGoal_TurnToFaceDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceDestination_s* goal);
int32_t actorMindGoal_TurnToFacePoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_s* goal);
int32_t actorMindGoal_TurnToFaceTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceTarget_s* goal);
int32_t actorMindGoal_Wait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Wait_s* goal);
int32_t actorMindGoal_WaitForFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForFlag_s* goal);
int32_t actorMindGoal_WaitForPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_s* goal);
int32_t actorMindGoal_WaitForPinataBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPinataBodyFlag_s* goal);
int32_t actorMindGoal_WaitUntilCanAttack_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilCanAttack_s* goal);
int32_t actorMindGoal_WaitUntilInputEnabled_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilInputEnabled_s* goal);
int32_t actorMindGoal_WalkToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestination_s* goal);
int32_t actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationIgnoreObstructions_s* goal);
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_s* goal);
int32_t actorMindGoal_WalkToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToPoint_s* goal);
int32_t actorMindGoal_WalkToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTarget_s* goal);
int32_t actorMindGoal_WalkToTargetAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_s* goal);
int32_t actorMindGoal_Worried_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Worried_s* goal);
void actorMindGoalSerialiseInstall();

}  // namespace detip::native::actor
