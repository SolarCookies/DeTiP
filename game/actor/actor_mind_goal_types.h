#pragma once

// actor mind goals, native (stage 2): every goal's structure. A goal is actorMindGoal_s (actor_types.h) followed by
// its settings (extra) and its running state (runtime); several goal types share common settings and running state
// structures. The layouts come from the goals' _Serialise functions (stage 1
// game/actor/actor_mind/actor_mind_goal/actor_mind_goal_serialise.cpp), each named after the serialiser it comes
// from, with the guest size it gives; the goal sizes are also the guest's goal data table's (0x8210A670).
//
// Same conventions as actor_types.h: guest field order, Ptr for addresses, unknown_NN padding (NN the offset in the
// structure) for bytes no serialiser names. In 32 bit pointer mode every size is the guest's (checked at the end).
//
// Goal ids are the guest's actorMindGoalId_e as retail numbers them: the index of the goal's name in the sorted name
// table (0x82BF6BCC) plus one, 0 for the null goal. The goal of each id is the serialiser the guest's structure
// function table (0x82BE9D38) gives node type 14001 + id.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::astar {

struct aStarNodeList_s;  // the A* nodes a list holds (game/astar)

}  // namespace detip::native::astar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor

}  // namespace detip::native::cursor

namespace detip::native::actor {

// actorMindGoalId_e: the goals, by id.
enum actorMindGoalId_e : uint32_t {
  actorMindGoalId_Null = 0,
  actorMindGoalId_AvatarCamAttachedToCentreOfActors = 1,
  actorMindGoalId_AvatarCamAttachedToFocalActor = 2,
  actorMindGoalId_AvatarCamAttachedToHead = 3,
  actorMindGoalId_AvatarCamBouncerBoardCam = 4,
  actorMindGoalId_AvatarCamBoundedCam = 5,
  actorMindGoalId_AvatarCamCouchSocial = 6,
  actorMindGoalId_AvatarCamFight = 7,
  actorMindGoalId_AvatarCamFrameAvatar = 8,
  actorMindGoalId_AvatarCamSpinningAroundFocalActor = 9,
  actorMindGoalId_AvatarCamStaticPosition = 10,
  actorMindGoalId_AvatarCamTotemCam = 11,
  actorMindGoalId_BeginScript = 12,
  actorMindGoalId_CalloutExec = 13,
  actorMindGoalId_CameraShot = 14,
  actorMindGoalId_Celebrate = 15,
  actorMindGoalId_CelebrateIfFlag = 16,
  actorMindGoalId_ClearGoals = 17,
  actorMindGoalId_ClearGoalsIfExitStatus = 18,
  actorMindGoalId_ClearGoalsIfFarFromTarget = 19,
  actorMindGoalId_ClimbAround = 20,
  actorMindGoalId_Evade = 21,
  actorMindGoalId_EvadeFly = 22,
  actorMindGoalId_FlyAround = 23,
  actorMindGoalId_FlyToDestination = 24,
  actorMindGoalId_FlyToDestinationWithLand = 25,
  actorMindGoalId_FlyToPoint = 26,
  actorMindGoalId_FlyToPointWithDirection = 27,
  actorMindGoalId_FlyToTarget = 28,
  actorMindGoalId_FollowFocalActor = 29,
  actorMindGoalId_GenerateEvasionDestination = 30,
  actorMindGoalId_GenerateLandTarget = 31,
  actorMindGoalId_GenerateRandomDestination = 32,
  actorMindGoalId_GenerateRandomDestinationInFront = 33,
  actorMindGoalId_GetFlying = 34,
  actorMindGoalId_GetStanding = 35,
  actorMindGoalId_GetStandingQuick = 36,
  actorMindGoalId_GetWalking = 37,
  actorMindGoalId_GoToStateUsingButtons = 38,
  actorMindGoalId_Interactive = 39,
  actorMindGoalId_JumpToDestinationPosition = 40,
  actorMindGoalId_JumpToPath = 41,
  actorMindGoalId_JumpToPoint = 42,
  actorMindGoalId_LandAnywhere = 43,
  actorMindGoalId_LandAtPoint = 44,
  actorMindGoalId_LandAtTarget = 45,
  actorMindGoalId_LandImmediately = 46,
  actorMindGoalId_MeanderToDestination = 47,
  actorMindGoalId_MeanderWait = 48,
  actorMindGoalId_MonkeyPlayerButtonMash = 49,
  actorMindGoalId_MonkeyPlayerButtonPress = 50,
  actorMindGoalId_MonkeyPlayerMoveToDestination = 51,
  actorMindGoalId_MonkeyPlayerMoveToTarget = 52,
  actorMindGoalId_MonkeyPlayerSetDestination = 53,
  actorMindGoalId_MonkeyPlayerSetRandomDestination = 54,
  actorMindGoalId_MonkeyPlayerSetRandomTarget = 55,
  actorMindGoalId_MonkeyPlayerWait = 56,
  actorMindGoalId_ObserveTarget = 57,
  actorMindGoalId_PopDestinationPosition = 58,
  actorMindGoalId_ReformAtPosition = 59,
  actorMindGoalId_ReturnToSetupPosition = 60,
  actorMindGoalId_ScaleActor = 61,
  actorMindGoalId_SetActorPadSticks = 62,
  actorMindGoalId_SetAttackState = 63,
  actorMindGoalId_SetBodyFlag = 64,
  actorMindGoalId_SetDestinationToPoint = 65,
  actorMindGoalId_SetGoalFlag = 66,
  actorMindGoalId_SetHitsEnabled = 67,
  actorMindGoalId_SetNoAttackTimer = 68,
  actorMindGoalId_SetPath = 69,
  actorMindGoalId_SetState = 70,
  actorMindGoalId_SetStateIfAnimIsAtEnd = 71,
  actorMindGoalId_SetStateIfFlag = 72,
  actorMindGoalId_SetStateIfFlagRnd = 73,
  actorMindGoalId_ShuffleToDestination = 74,
  actorMindGoalId_SimulateButtonPress = 75,
  actorMindGoalId_SimulateButtonPressWithAbort = 76,
  actorMindGoalId_StandIdle = 77,
  actorMindGoalId_StepInDirection = 78,
  actorMindGoalId_TakeOff = 79,
  actorMindGoalId_TraverseClimbPole = 80,
  actorMindGoalId_TurnToFaceAvatar = 81,
  actorMindGoalId_TurnToFaceDestination = 82,
  actorMindGoalId_TurnToFacePoint = 83,
  actorMindGoalId_TurnToFaceTarget = 84,
  actorMindGoalId_Wait = 85,
  actorMindGoalId_WaitForFlag = 86,
  actorMindGoalId_WaitForPath = 87,
  actorMindGoalId_WaitForPinataBodyFlag = 88,
  actorMindGoalId_WaitUntilCanAttack = 89,
  actorMindGoalId_WaitUntilInputEnabled = 90,
  actorMindGoalId_WalkToDestination = 91,
  actorMindGoalId_WalkToDestinationIgnoreObstructions = 92,
  actorMindGoalId_WalkToDestinationSurfaceAware = 93,
  actorMindGoalId_WalkToPoint = 94,
  actorMindGoalId_WalkToTarget = 95,
  actorMindGoalId_WalkToTargetAvatar = 96,
  actorMindGoalId_Worried = 97,
};

inline constexpr uint32_t kGoalIdCount = 98;

// actorMindGoal_Status_e, what a goal's initialise and achieve return (the beta's names; actor_mind_tick says what the
// tick does with each).
inline constexpr uint32_t kGoalStatusProcessing = 1;
inline constexpr uint32_t kGoalStatusAchieved = 2;
inline constexpr uint32_t kGoalStatusAchievedAbort = 3;
inline constexpr uint32_t kGoalStatusClearGoalList = 4;
inline constexpr uint32_t kGoalStatusFailedRestart = 6;

// Settings or running state a goal type keeps but never saves: its serialiser only gives the structure its size.
template <uint32_t Bytes>
struct actorMindGoalUnsaved_s {
  uint8_t unknown_00[Bytes];
};

// actorMindGoal_TakeOff_Runtime_s: from actorMindGoal_TakeOff_Runtime_Serialise (sub_821AFDE0; 16 bytes on the guest).
// The stored exclusion line is an aStarNodeList_s the runtime owns.
struct actorMindGoal_TakeOff_Runtime_s {
  int32_t attempts;
  uint32_t waitForFlying;
  uint32_t runwayOccupied;
  Ptr<astar::aStarNodeList_s> storedExclusionLine;
};

// actorMindGoal_WalkTo_Runtime_Common_s: from actorMindGoal_WalkTo_Runtime_Common_Serialise (sub_821A7F50; 16 bytes
// on the guest).
struct actorMindGoal_WalkTo_Runtime_Common_s {
  float fracTopSpeed;
  uint8_t unknown_04[4];
  ml::mlV2_s previousStick;
};

// actorMindGoal_FlyTo_Runtime_Common_s: from actorMindGoal_FlyTo_Runtime_Common_Serialise (sub_821A8068; 8 bytes on
// the guest).
struct actorMindGoal_FlyTo_Runtime_Common_s {
  float fracTopSpeed;
  uint32_t takeOff;
};

// actorMindGoal_FlyTo_Common_s: from actorMindGoal_FlyTo_Common_Serialise (sub_821A8158; 40 bytes on the guest).
struct actorMindGoal_FlyTo_Common_s {
  struct RndFracTopSpeed_s {
    float min;
    float max;
  };
  RndFracTopSpeed_s rndFracTopSpeed;
  float heightAboveGround;
  float heightTolerance;
  float finalHeightTolerance;
  float distTolerance;
  float distBeforeDecel;
  float descentDistFactor;
  float verticalSpeed;
  float urgency;
};

// actorMindGoal_GetStanding_Runtime_Common_s: from actorMindGoal_GetStanding_Runtime_Common_Serialise (sub_821A8530;
// 4 bytes on the guest).
struct actorMindGoal_GetStanding_Runtime_Common_s {
  int32_t attempts;
};

// actorMindGoal_Fly_Runtime_Common_s: from actorMindGoal_Fly_Runtime_Common_Serialise (sub_821A85C8; 68 bytes on the
// guest).
struct actorMindGoal_Fly_Runtime_Common_s {
  float goalTimeRemaining;
  float timer;
  uint32_t initialised;
  float radius;
  float desiredHeight;
  float heightTolerance;
  float vertAccel;
  float maxStickY;
  float yawRate;
  float desiredSpeedFrac;
  float speedTolerance;
  float desiredStick;
  int32_t collisionAvoidance;
  float lastStickY;
  float lastStickY2;
  float lastYaw;
  float stuckTimer;
};

// actorMindGoal_Fly_Extra_Common_s: from actorMindGoal_Fly_Extra_Common_Serialise (sub_821A8B30; 4 bytes on the
// guest).
struct actorMindGoal_Fly_Extra_Common_s {
  float goalTime;
};

// actorMindGoal_WalkTo_Common_s: from actorMindGoal_WalkTo_Common_Serialise (sub_821A8BC8; 24 bytes on the guest).
struct actorMindGoal_WalkTo_Common_s {
  struct RndFracTopSpeed_s {
    float min;
    float max;
  };
  RndFracTopSpeed_s rndFracTopSpeed;
  float distThreshold;
  float distBeforeDecel;
  float urgency;
  uint32_t ignoreUnsafeDest;
};

// actorMindGoal_JumpTo_RunTime_Common_s: from actorMindGoal_JumpTo_RunTime_Common_Serialise (sub_821A8E70; 44 bytes
// on the guest).
struct actorMindGoal_JumpTo_RunTime_Common_s {
  int32_t totalJumps;
  int32_t jumpCounter;
  float timer;
  int32_t achievedFlag;
  int32_t setThisFlag;
  ml::mlVec failureAABBmin;
  ml::mlVec failureAABBmax;
};

// actorMindGoal_JumpTo_Common_s: from actorMindGoal_JumpTo_Common_Serialise (sub_821A90F8; 152 bytes on the guest).
struct actorMindGoal_JumpTo_Common_s {
  ml::mlVec aabbDim;
  float pauseTime;
  uint32_t ignoreFloor;
  uint32_t disableFailureAABB;
  char achievedFlag[64];
  char setThisFlag[64];
};

// actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s: from
// actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise (sub_821A9370; 40 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s {
  Ptr<avatar::avatarInst_s> avatar1;
  Ptr<avatar::avatarInst_s> avatar2;
  uint32_t firstTime;
  ml::mlVec lastLookAt;
  uint32_t reachedDest;
  ml::mlVec lastPosition;
};

// actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s: from
// actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise (sub_821A9568; 1604 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s {
  struct Blend_s {
    ml::mlVec fromLookAt;
    ml::mlVec fromPos;
    float time;
  };
  Ptr<avatar::avatarInst_s> focalAvatar;
  uint32_t firstTime;
  ml::mlVec lastLookAt;
  float lastPitchD;
  uint32_t applyDamping;
  ml::mlVec lookAtFilterTaps[64];
  int32_t lastLookAtTap;
  ml::mlVec wantedPosFilterTaps[64];
  int32_t lastWantedPosTap;
  float timer;
  Blend_s blend;
};

// actorMindGoal_AvatarCamAttachedToHead_Extra_s: from actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise
// (sub_821A9B70; 8 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToHead_Extra_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t cameraInPosition;
};

// actorMindGoal_AvatarCamAttachedToHead_Runtime_s: from actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise
// (sub_821A9C30; 4 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToHead_Runtime_s {
  float blend;
};

// actorMindGoal_AvatarCamBoundedCam_Extra_s: from actorMindGoal_AvatarCamBoundedCam_Extra_Serialise (sub_821A9CC8;
// 808 bytes on the guest).
struct actorMindGoal_AvatarCamBoundedCam_Extra_s {
  Ptr<avatar::avatarInst_s> focalAvatar;
  ml::mlVec origCamPos;
  ml::mlV2_s topLeftBound;
  ml::mlV2_s bottomRightBound;
  ml::mlVec lookAtFilterTaps[32];
  int32_t lastLookAtTap;
  ml::mlVec wantedPosFilterTaps[32];
  int32_t lastWantedPosTap;
};

// actorMindGoal_AvatarCamFight_Extra_s: from actorMindGoal_AvatarCamFight_Extra_Serialise (sub_821AA0C0; 808 bytes
// on the guest).
struct actorMindGoal_AvatarCamFight_Extra_s {
  Ptr<avatar::avatarInst_s> avatar1;
  Ptr<avatar::avatarInst_s> avatar2;
  float timer;
  uint32_t firstTime;
  ml::mlV2_s topLeftBound;
  ml::mlV2_s bottomRightBound;
  ml::mlVec lookAtFilterTaps[32];
  int32_t lastLookAtTap;
  ml::mlVec wantedPosFilterTaps[32];
  int32_t lastWantedPosTap;
};

// actorMindGoal_AvatarCamCouchSocial_Extra_s: from actorMindGoal_AvatarCamCouchSocial_Extra_Serialise (sub_821AA4F8;
// 84 bytes on the guest).
struct actorMindGoal_AvatarCamCouchSocial_Extra_s {
  struct Blend_s {
    ml::mlVec fromLookAt;
    ml::mlVec fromPos;
    float time;
  };
  uint32_t firstTime;
  Ptr<cursor::cursorInst_s> cursorLocal;
  Ptr<cursor::cursorInst_s> cursorCouch;
  float timer;
  uint8_t unknown_10[40];
  Blend_s blend;
};

// actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s: from
// actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise (sub_821AA7E0; 40 bytes on the guest).
struct actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s {
  Ptr<avatar::avatarInst_s> focalAvatar;
  uint32_t firstTime;
  uint32_t blendToStart;
  ml::mlVec lastLookAt;
  uint32_t spinRight;
  ml::mlVec lastPosition;
};

// actorMindGoal_AvatarCamTotemCam_Extra_s: from actorMindGoal_AvatarCamTotemCam_Extra_Serialise (sub_821AAA30; 216
// bytes on the guest).
struct actorMindGoal_AvatarCamTotemCam_Extra_s {
  Ptr<avatar::avatarInst_s> focalAvatar;
  uint32_t firstTime;
  uint32_t focusedOnHead;
  uint32_t adjustHeight;
  ml::mlVec lookAtFilterTaps[8];
  int32_t lastLookAtTap;
  ml::mlVec wantedPosFilterTaps[8];
  int32_t lastWantedPosTap;
};

// actorMindGoal_AvatarCamBouncerBoardCam_Extra_s: from actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise
// (sub_821AADB8; 88 bytes on the guest).
struct actorMindGoal_AvatarCamBouncerBoardCam_Extra_s {
  Ptr<avatar::avatarInst_s> focalAvatar;
  int32_t direction;
  int32_t speed;
  int32_t progress;
  ml::mlVec lookAtPositions[3];
  ml::mlVec wantedPositions[3];
};

// actorMindGoal_BeginScript_Extra_s: from actorMindGoal_BeginScript_Extra_Serialise (sub_821AB018; 48 bytes on the
// guest).
struct actorMindGoal_BeginScript_Extra_s {
  char scriptLabel[48];
};

// actorMindGoal_CalloutExec_Extra_s: from actorMindGoal_CalloutExec_Extra_Serialise (sub_821AB070; 64 bytes on the
// guest).
struct actorMindGoal_CalloutExec_Extra_s {
  char calloutId[64];
};

// actorMindGoal_CameraShot_Extra_s: from actorMindGoal_CameraShot_Extra_Serialise (sub_821AB0C8; 80 bytes on the
// guest).
struct actorMindGoal_CameraShot_Extra_s {
  ml::mlVec startingPosition;
  ml::mlVec midPoint;
  ml::mlVec requiredPosition;
  ml::mlRot_s startingRotation;
  ml::mlRot_s midRotation;
  ml::mlRot_s requiredRotation;
  float spliceT;
  float timePeriod;
};

// actorMindGoal_CameraShot_Runtime_s: from actorMindGoal_CameraShot_Runtime_Serialise (sub_821AB450; 4 bytes on the
// guest).
struct actorMindGoal_CameraShot_Runtime_s {
  float time;
};

// actorMindGoal_CelebrateIfFlag_Extra_s: from actorMindGoal_CelebrateIfFlag_Extra_Serialise (sub_821AB4E8; 52 bytes
// on the guest).
struct actorMindGoal_CelebrateIfFlag_Extra_s {
  char flag[48];
  float probability;
};

// actorMindGoal_ClearGoals_Extra_s: from actorMindGoal_ClearGoals_Extra_Serialise (sub_821AB5B0; 4 bytes on the
// guest).
struct actorMindGoal_ClearGoals_Extra_s {
  float probOfClearing;
};

// actorMindGoal_ClearGoalsIfExitStatus_Extra_s: from actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise
// (sub_821AB648; 4 bytes on the guest).
struct actorMindGoal_ClearGoalsIfExitStatus_Extra_s {
  int32_t exitStatus;
};

// actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s: from actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise
// (sub_821AB6D0; 8 bytes on the guest).
struct actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s {
  float threshold;
  uint32_t includeReach;
};

// actorMindGoal_ClimbAround_Extra_s: from actorMindGoal_ClimbAround_Extra_Serialise (sub_821AB7C0; 20 bytes on the
// guest).
struct actorMindGoal_ClimbAround_Extra_s {
  int32_t direction;
  int32_t postEscapeDirection;
  int32_t desiredNode;
  float stopMinTime;
  float stopMaxTime;
};

// actorMindGoal_ClimbAround_Runtime_s: from actorMindGoal_ClimbAround_Runtime_Serialise (sub_821AB980; 24 bytes on
// the guest).
struct actorMindGoal_ClimbAround_Runtime_s {
  float stopTimer;
  float pauseCountdown;
  float deflectStuckTimer;
  float trappedTimer;
  int32_t escapeCollisionNode;
  uint32_t collisionFree;
};

// actorMindGoal_Evade_Extra_s: from actorMindGoal_Evade_Extra_Serialise (sub_821ABBA0; 20 bytes on the guest).
struct actorMindGoal_Evade_Extra_s {
  float distAheadMin;
  float distAheadMax;
  float safeDistanceMin;
  float safeDistanceMax;
  float speedFraction;
};

// actorMindGoal_Evade_Runtime_s: from actorMindGoal_Evade_Runtime_Serialise (sub_821ABD78; 28 bytes on the guest).
struct actorMindGoal_Evade_Runtime_s {
  actorMindGoal_WalkTo_Runtime_Common_s walkTo;
  float safeDistance;
  float lastAngle;
  float timer;
};

// actorMindGoal_EvadeFly_Extra_s: from actorMindGoal_EvadeFly_Extra_Serialise (sub_821ABF28; 32 bytes on the guest).
struct actorMindGoal_EvadeFly_Extra_s {
  float heightAboveGround;
  float heightTolerance;
  float distAheadMin;
  float distAheadMax;
  float safeDistanceMin;
  float safeDistanceMax;
  float speedFraction;
  float verticalSpeed;
};

// actorMindGoal_EvadeFly_Runtime_s: from actorMindGoal_EvadeFly_Runtime_Serialise (sub_821AC1E0; 20 bytes on the
// guest).
struct actorMindGoal_EvadeFly_Runtime_s {
  actorMindGoal_FlyTo_Runtime_Common_s flyTo;
  float safeDistance;
  float lastAngle;
  float timer;
};

// actorMindGoal_FlyAround_Extra_s: from actorMindGoal_FlyAround_Extra_Serialise (sub_821AC390; 12 bytes on the
// guest).
struct actorMindGoal_FlyAround_Extra_s {
  actorMindGoal_Fly_Extra_Common_s _common;
  int32_t type;
  int32_t flyRegion;
};

// actorMindGoal_FlyAround_Runtime_s: from actorMindGoal_FlyAround_Runtime_Serialise (sub_821AC4D0; 92 bytes on the
// guest).
struct actorMindGoal_FlyAround_Runtime_s {
  struct BirdProofFenceContactMonitor_s {
    float windowOfOpportunityTimer;
    float immunityTimer;
    int32_t recentContactsCount;
  };
  actorMindGoal_Fly_Runtime_Common_s _common;
  int32_t type;
  uint32_t takeOff;
  int32_t flyRegion;
  BirdProofFenceContactMonitor_s _birdProofFenceContactMonitor;
};

// actorMindGoal_LandAtTarget_Extra_s: from actorMindGoal_LandAtTarget_Extra_Serialise (sub_821AE4B0; 32 bytes on the
// guest).
struct actorMindGoal_LandAtTarget_Extra_s {
  actorMindGoal_FlyAround_Extra_s _common;
  Ptr<ds::dsHandleUnit_s> handle;
  int32_t filterType;
  float timeOutTimer;
  float cosAngleTolerance;
  uint32_t noLand;
};

// actorMindGoal_FlyToDestination_Extra_s: from actorMindGoal_FlyToDestination_Extra_Serialise (sub_821AC7E0; 32
// bytes on the guest).
struct actorMindGoal_FlyToDestination_Extra_s {
  actorMindGoal_LandAtTarget_Extra_s _landAtTarget;
};

// actorMindGoal_LandAtTarget_Runtime_s: from actorMindGoal_LandAtTarget_Runtime_Serialise (sub_821AE6A8; 96 bytes on
// the guest).
struct actorMindGoal_LandAtTarget_Runtime_s {
  actorMindGoal_FlyAround_Runtime_s _common;
  float timeOutTimer;
};

// actorMindGoal_LandAtPoint_Runtime_s: from actorMindGoal_LandAtPoint_Runtime_Serialise (sub_821AC8A8; 100 bytes on
// the guest).
struct actorMindGoal_LandAtPoint_Runtime_s {
  actorMindGoal_LandAtTarget_Runtime_s _landAtTarget;
  Ptr<ds::dsHandleUnit_s> pointHandle;  // +0x60 the land circle target's handle (scenePinataTargetHandle_s)
};

// actorMindGoal_FlyToDestinationWithLand_Extra_s: from actorMindGoal_FlyToDestinationWithLand_Extra_Serialise
// (sub_821AC9C0; 40 bytes on the guest).
struct actorMindGoal_FlyToDestinationWithLand_Extra_s {
  actorMindGoal_FlyTo_Common_s flyTo;
};

// actorMindGoal_FlyToDestinationWithLand_Runtime_s: from actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise
// (sub_821ACA88; 36 bytes on the guest).
struct actorMindGoal_FlyToDestinationWithLand_Runtime_s {
  actorMindGoal_FlyTo_Runtime_Common_s flyTo;
  ml::mlVec landFromPos;
  ml::mlVec landDirection;
  uint32_t hoverLand;
};

// actorMindGoal_FlyToPoint_Extra_s: from actorMindGoal_FlyToPoint_Extra_Serialise (sub_821ACC70; 52 bytes on the
// guest).
struct actorMindGoal_FlyToPoint_Extra_s {
  ml::mlVec targetPosition;
  actorMindGoal_FlyTo_Common_s flyTo;
};

// actorMindGoal_FlyToPointWithDirection_Extra_s: from actorMindGoal_FlyToPointWithDirection_Extra_Serialise
// (sub_821ACD90; 64 bytes on the guest).
struct actorMindGoal_FlyToPointWithDirection_Extra_s {
  ml::mlVec targetPosition;
  ml::mlVec direction;
  actorMindGoal_FlyTo_Common_s flyTo;
};

// actorMindGoal_FlyToPointWithDirection_Runtime_s: from actorMindGoal_FlyToPointWithDirection_Runtime_Serialise
// (sub_821ACF20; 52 bytes on the guest).
struct actorMindGoal_FlyToPointWithDirection_Runtime_s {
  actorMindGoal_FlyTo_Runtime_Common_s flyTo;
  float radius;
  ml::mlVec circleCentre[2];
  ml::mlVec approachPoint;
  float distTolerance;
};

// actorMindGoal_FlyToTarget_Extra_s: from actorMindGoal_FlyToTarget_Extra_Serialise (sub_821AD178; 52 bytes on the
// guest).
struct actorMindGoal_FlyToTarget_Extra_s {
  actorMindGoal_FlyTo_Common_s flyTo;
  float predictAheadTime;
  uint32_t continueIfCannotAttack;
  uint32_t waitIfTargetDisabled;
};

// actorMindGoal_FlyToPoint_Runtime_s: from actorMindGoal_FlyToPoint_Runtime_Serialise (sub_821AD328; 8 bytes on the
// guest).
struct actorMindGoal_FlyToPoint_Runtime_s {
  actorMindGoal_FlyTo_Runtime_Common_s flyTo;
};

// actorMindGoal_FollowFocalActor_Extra_s: from actorMindGoal_FollowFocalActor_Extra_Serialise (sub_821AD3F0; 4 bytes
// on the guest).
struct actorMindGoal_FollowFocalActor_Extra_s {
  uint32_t overhead;
};

// actorMindGoal_GenerateRandomDestinationInFront_Extra_s: from
// actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise (sub_821AD488; 16 bytes on the guest).
struct actorMindGoal_GenerateRandomDestinationInFront_Extra_s {
  float yawVariation;
  float distAheadMin;
  float distAheadMax;
  float angleStep;
};

// actorMindGoal_GenerateLandTarget_Extra_s: from actorMindGoal_GenerateLandTarget_Extra_Serialise (sub_821AD610; 16
// bytes on the guest).
struct actorMindGoal_GenerateLandTarget_Extra_s {
  float maxHeight;
  Ptr<ds::dsHandleUnit_s> handle;
  int32_t filterType;
  float cosAngleTolerance;
};

// actorMindGoal_GenerateLandTarget_Runtime_s: from actorMindGoal_GenerateLandTarget_Runtime_Serialise (sub_821AD750;
// 4 bytes on the guest).
struct actorMindGoal_GenerateLandTarget_Runtime_s {
  int32_t dummy;
};

// actorMindGoal_GenerateRandomDestination_Extra_s: from actorMindGoal_GenerateRandomDestination_Extra_Serialise
// (sub_821AD7E8; 12 bytes on the guest).
struct actorMindGoal_GenerateRandomDestination_Extra_s {
  float distMin;
  float distMax;
  uint32_t relativeToSetupPosition;
};

// actorMindGoal_TakeOff_Extra_s: from actorMindGoal_TakeOff_Extra_Serialise (sub_821AD928; 4 bytes on the guest).
struct actorMindGoal_TakeOff_Extra_s {
  uint32_t getFlyingQuick;
};

// actorMindGoal_GetFlying_Runtime_s: from actorMindGoal_GetFlying_Runtime_Serialise (sub_821AD9C0; 8 bytes on the
// guest).
struct actorMindGoal_GetFlying_Runtime_s {
  int32_t attempts;
  uint32_t addedTakeOffGoal;
};

// actorMindGoal_GetWalking_Runtime_s: from actorMindGoal_GetWalking_Runtime_Serialise (sub_821ADAB0; 4 bytes on the
// guest).
struct actorMindGoal_GetWalking_Runtime_s {
  actorMindGoal_GetStanding_Runtime_Common_s _common;
};

// actorMindGoal_GetWalking_Extra_s: from actorMindGoal_GetWalking_Extra_Serialise (sub_821ADB70; 8 bytes on the
// guest).
struct actorMindGoal_GetWalking_Extra_s {
  uint32_t allowTiptoe;
  uint32_t getWalkingQuick;
};

// actorMindGoal_GoToStateUsingButtons_Extra_s: from actorMindGoal_GoToStateUsingButtons_Extra_Serialise
// (sub_821ADC60; 64 bytes on the guest).
struct actorMindGoal_GoToStateUsingButtons_Extra_s {
  char transitionDb[64];
};

// actorMindGoal_JumpToDestinationPosition_Extra_s: from actorMindGoal_JumpToDestinationPosition_Extra_Serialise
// (sub_821ADD28; 152 bytes on the guest).
struct actorMindGoal_JumpToDestinationPosition_Extra_s {
  actorMindGoal_JumpTo_Common_s common;
};

// actorMindGoal_JumpToPoint_Runtime_s: from actorMindGoal_JumpToPoint_Runtime_Serialise (sub_821ADDF0; 44 bytes on
// the guest).
struct actorMindGoal_JumpToPoint_Runtime_s {
  actorMindGoal_JumpTo_RunTime_Common_s common;
};

// actorMindGoal_JumpToPoint_Extra_s: from actorMindGoal_JumpToPoint_Extra_Serialise (sub_821ADEB8; 164 bytes on the
// guest).
struct actorMindGoal_JumpToPoint_Extra_s {
  actorMindGoal_JumpTo_Common_s common;
  ml::mlVec point;
};

// actorMindGoal_LandAnywhere_Extra_s: from actorMindGoal_LandAnywhere_Extra_Serialise (sub_821ADFD8; 24 bytes on the
// guest).
struct actorMindGoal_LandAnywhere_Extra_s {
  actorMindGoal_FlyAround_Extra_s _common;
  float timeOutTimer;
  uint32_t runOnlyIfLastGoalFailed;
  uint32_t canLandOnReluctantSurface;
};

// actorMindGoal_LandAnywhere_Runtime_s: from actorMindGoal_LandAnywhere_Runtime_Serialise (sub_821AE188; 104 bytes
// on the guest).
struct actorMindGoal_LandAnywhere_Runtime_s {
  actorMindGoal_FlyAround_Runtime_s _common;
  float timeOutTimer;
  uint32_t wasPreparedToCrossReluctant;
  uint32_t wasBirdProofFenceInTheWay;
};

// actorMindGoal_LandAtPoint_Extra_s: from actorMindGoal_LandAtPoint_Extra_Serialise (sub_821AE338; 48 bytes on the
// guest).
struct actorMindGoal_LandAtPoint_Extra_s {
  actorMindGoal_LandAtTarget_Extra_s _landAtTarget;
  ml::mlVec pos;
  uint32_t useDestinationPtr;
};

// actorMindGoal_MeanderToDestination_Extra_s: from actorMindGoal_MeanderToDestination_Extra_Serialise (sub_821AE7C0;
// 120 bytes on the guest).
struct actorMindGoal_MeanderToDestination_Extra_s {
  char deviationScript[48];
  char finalStepScript[48];
  float directnessMetricMin;
  float idealPathStepLength;
  float minDeviationAngle;
  float maxDeviationAngle;
  float urgency;
  int32_t legalRegionId;
};

// actorMindGoal_MeanderToDestination_Runtime_s: from actorMindGoal_MeanderToDestination_Runtime_Serialise
// (sub_821AEA18; 32 bytes on the guest).
struct actorMindGoal_MeanderToDestination_Runtime_s {
  Ptr<ds::dsList_s> path;
  float currentCycle;
  float cycleStepFraction;
  uint32_t hasPushedDeviationScript;
  uint32_t hasPushedDeviationDestination;
  uint32_t hasPushedFinalStepScript;
  uint32_t hasPushedFinalStepDestination;
  int32_t lastPushedScriptTick;
};

// actorMindGoal_MeanderWait_Runtime_s: from actorMindGoal_MeanderWait_Runtime_Serialise (sub_821AEC90; 4 bytes on
// the guest).
struct actorMindGoal_MeanderWait_Runtime_s {
  float waitDuration;
};

// actorMindGoal_ReformAtPosition_Extra_s: from actorMindGoal_ReformAtPosition_Extra_Serialise (sub_821AED78; 12
// bytes on the guest).
struct actorMindGoal_ReformAtPosition_Extra_s {
  ml::mlVec targetPosition;
};

// actorMindGoal_ReformAtPosition_Runtime_s: from actorMindGoal_ReformAtPosition_Runtime_Serialise (sub_821AEE40; 20
// bytes on the guest).
struct actorMindGoal_ReformAtPosition_Runtime_s {
  float timeout;
  float stoppedTimer;
  ml::mlVec lastPos;
};

// actorMindGoal_ScaleActor_Extra_s: from actorMindGoal_ScaleActor_Extra_Serialise (sub_821AEFA8; 4 bytes on the
// guest).
struct actorMindGoal_ScaleActor_Extra_s {
  float scalar;
};

// actorMindGoal_SetActorPadSticks_Extra_s: from actorMindGoal_SetActorPadSticks_Extra_Serialise (sub_821AF040; 24
// bytes on the guest).
struct actorMindGoal_SetActorPadSticks_Extra_s {
  uint32_t stickMainSet;
  ml::mlV2_s stickMain;
  uint32_t stickSubSet;
  ml::mlV2_s stickSub;
};

// actorMindGoal_SetState_Extra_s: from actorMindGoal_SetState_Extra_Serialise (sub_821AF200; 64 bytes on the guest).
struct actorMindGoal_SetState_Extra_s {
  char stateId[64];
};

// actorMindGoal_SetBodyFlag_Extra_s: from actorMindGoal_SetBodyFlag_Extra_Serialise (sub_821AF258; 52 bytes on the
// guest).
struct actorMindGoal_SetBodyFlag_Extra_s {
  char flag[48];
  uint32_t set;  // nonzero sets the flag, 0 clears it (not saved)
};

// actorMindGoal_SetDestinationToPoint_Extra_s: from actorMindGoal_SetDestinationToPoint_Extra_Serialise
// (sub_821AF2B0; 16 bytes on the guest).
struct actorMindGoal_SetDestinationToPoint_Extra_s {
  ml::mlVec targetPosition;
  uint32_t disableSafePosCheck;
};

// actorMindGoal_SetGoalFlag_Extra_s: from actorMindGoal_SetGoalFlag_Extra_Serialise (sub_821AF3C8; 48 bytes on the
// guest).
struct actorMindGoal_SetGoalFlag_Extra_s {
  char goalFlag[48];
};

// actorMindGoal_SetHitsEnabled_Extra_s: from actorMindGoal_SetHitsEnabled_Extra_Serialise (sub_821AF420; 4 bytes on
// the guest).
struct actorMindGoal_SetHitsEnabled_Extra_s {
  uint32_t enableHits;
};

// actorMindGoal_SetPath_Extra_s: from actorMindGoal_SetPath_Extra_Serialise (sub_821AF4B8; 12 bytes on the guest).
struct actorMindGoal_SetPath_Extra_s {
  Ptr<ds::dsHandleUnit_s> handle;
  int32_t nodeIndex;
  float personalSpaceRadius;
};

// actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s: from actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise
// (sub_821AF5B8; 68 bytes on the guest).
struct actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s {
  int32_t streamId;
  char stateId[64];
};

// actorMindGoal_SetStateIfFlag_Extra_s: from actorMindGoal_SetStateIfFlag_Extra_Serialise (sub_821AF680; 120 bytes
// on the guest).
struct actorMindGoal_SetStateIfFlag_Extra_s {
  char stateId[64];
  char flag[48];
  int32_t value;
  uint32_t wait;
};

// actorMindGoal_SetStateIfFlagRnd_Extra_s: from actorMindGoal_SetStateIfFlagRnd_Extra_Serialise (sub_821AF7B0; 124
// bytes on the guest).
struct actorMindGoal_SetStateIfFlagRnd_Extra_s {
  char stateId[64];
  char flag[48];
  int32_t value;
  float probability;
  uint32_t wait;
};

// actorMindGoal_SetDestinationToPoint_Runtime_s: from actorMindGoal_SetDestinationToPoint_Runtime_Serialise
// (sub_821AF930; 4 bytes on the guest).
struct actorMindGoal_SetDestinationToPoint_Runtime_s {
  actorMindGoalUnsaved_s<4> shuffleTo;
};

// actorMindGoal_SimulateButtonPressWithAbort_Extra_s: from
// actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise (sub_821AF9E8; 4 bytes on the guest).
struct actorMindGoal_SimulateButtonPressWithAbort_Extra_s {
  int32_t buttons;
};

// actorMindGoal_SimulateButtonPress_Runtime_s: from actorMindGoal_SimulateButtonPress_Runtime_Serialise
// (sub_821AFA70; 4 bytes on the guest).
struct actorMindGoal_SimulateButtonPress_Runtime_s {
  actorMindGoalUnsaved_s<4> dummy;
};

// actorMindGoal_StepInDirection_Extra_s: from actorMindGoal_StepInDirection_Extra_Serialise (sub_821AFB28; 24 bytes
// on the guest).
struct actorMindGoal_StepInDirection_Extra_s {
  float yaw;
  float variance;
  float time;
  float velocityFraction;
  uint32_t notRelativeToPlayer;
  uint32_t ignoreAStar;
};

// actorMindGoal_StepInDirection_Runtime_s: from actorMindGoal_StepInDirection_Runtime_Serialise (sub_821AFD48; 4
// bytes on the guest).
struct actorMindGoal_StepInDirection_Runtime_s {
  float yawAbsoluteR;
};

// actorMindGoal_TraverseClimbPole_Extra_s: from actorMindGoal_TraverseClimbPole_Extra_Serialise (sub_821AFFD0; 4
// bytes on the guest).
struct actorMindGoal_TraverseClimbPole_Extra_s {
  uint32_t up;
};

// actorMindGoal_TraverseClimbPole_Runtime_s: from actorMindGoal_TraverseClimbPole_Runtime_Serialise (sub_821B0068;
// 16 bytes on the guest).
struct actorMindGoal_TraverseClimbPole_Runtime_s {
  uint32_t gotSafeTopPosition;
  ml::mlVec safeTopPosition;
};

// actorMindGoal_TurnToFaceAvatar_Extra_s: from actorMindGoal_TurnToFaceAvatar_Extra_Serialise (sub_821B0180; 8 bytes
// on the guest).
struct actorMindGoal_TurnToFaceAvatar_Extra_s {
  float tolerance;
  float tryTimer;
};

// actorMindGoal_TurnToFaceDestination_Extra_s: from actorMindGoal_TurnToFaceDestination_Extra_Serialise
// (sub_821B0270; 8 bytes on the guest).
struct actorMindGoal_TurnToFaceDestination_Extra_s {
  float tolerance;
  float abortDistance;
};

// actorMindGoal_TurnToFacePoint_Runtime_s: from actorMindGoal_TurnToFacePoint_Runtime_Serialise (sub_821B0360; 8
// bytes on the guest).
struct actorMindGoal_TurnToFacePoint_Runtime_s {
  ml::mlV2_s direction;
};

// actorMindGoal_TurnToFacePoint_Extra_s: from actorMindGoal_TurnToFacePoint_Extra_Serialise (sub_821B0428; 16 bytes
// on the guest).
struct actorMindGoal_TurnToFacePoint_Extra_s {
  ml::mlVec targetPosition;
  float tolerance;
};

// actorMindGoal_TurnToFaceTarget_Extra_s: from actorMindGoal_TurnToFaceTarget_Extra_Serialise (sub_821B0540; 4 bytes
// on the guest).
struct actorMindGoal_TurnToFaceTarget_Extra_s {
  float tolerance;
};

// actorMindGoal_SetNoAttackTimer_Extra_s: from actorMindGoal_SetNoAttackTimer_Extra_Serialise (sub_821B05D8; 8 bytes
// on the guest).
struct actorMindGoal_SetNoAttackTimer_Extra_s {
  float timeMin;
  float timeMax;
};

// actorMindGoal_WaitForFlag_Extra_s: from actorMindGoal_WaitForFlag_Extra_Serialise (sub_821B06C8; 52 bytes on the
// guest).
struct actorMindGoal_WaitForFlag_Extra_s {
  char flag[48];
  int32_t value;
};

// actorMindGoal_WaitForPath_Extra_s: from actorMindGoal_WaitForPath_Extra_Serialise (sub_821B0790; 8 bytes on the
// guest).
struct actorMindGoal_WaitForPath_Extra_s {
  int32_t direction;
  float time;
};

// actorMindGoal_WaitForPath_Runtime_s: from actorMindGoal_WaitForPath_Runtime_Serialise (sub_821B0878; 4 bytes on
// the guest).
struct actorMindGoal_WaitForPath_Runtime_s {
  float timeOut;
};

// actorMindGoal_WaitForPinataBodyFlag_Extra_s: from actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise
// (sub_821B0910; 8 bytes on the guest).
struct actorMindGoal_WaitForPinataBodyFlag_Extra_s {
  int32_t flag;
  uint32_t value;
};

// actorMindGoal_WaitUntilCanAttack_Extra_s: from actorMindGoal_WaitUntilCanAttack_Extra_Serialise (sub_821B09F8; 4
// bytes on the guest).
struct actorMindGoal_WaitUntilCanAttack_Extra_s {
  uint32_t allowChain;
};

// actorMindGoal_WalkToDestination_Extra_s: from actorMindGoal_WalkToDestination_Extra_Serialise (sub_821B0A90; 28
// bytes on the guest).
struct actorMindGoal_WalkToDestination_Extra_s {
  actorMindGoal_WalkTo_Common_s walkTo;
  uint32_t dontRunIfLastGoalFailed;
};

// actorMindGoal_WalkToDestinationSurfaceAware_Extra_s: from
// actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise (sub_821B0C70; 184 bytes on the guest).
struct actorMindGoal_WalkToDestinationSurfaceAware_Extra_s {
  char reluctantSurfaceScript[48];
  char preferredSurfaceScript[48];
  char openGateScript[48];
  uint32_t isPlayerDirected;
  uint32_t initWalkToCommonUsingSoftwareDefaults;
  uint32_t failIfDestinationOccupied;
  uint32_t ignoreActorOccupancy;
  actorMindGoal_WalkTo_Common_s walkTo;
};

// actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s: from
// actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise (sub_821B0BA8; 184 bytes on the guest).
struct actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s {
  actorMindGoal_WalkToDestinationSurfaceAware_Extra_s _walkToDest;
};

// actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s: from
// actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise (sub_821B0ED0; 20 bytes on the guest).
struct actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s {
  uint32_t tiptoeOnReluctantSurfaces;
  actorMindGoal_WalkTo_Runtime_Common_s walkTo;
};

// actorMindGoal_WalkToPoint_Extra_s: from actorMindGoal_WalkToPoint_Extra_Serialise (sub_821B0FE8; 36 bytes on the
// guest).
struct actorMindGoal_WalkToPoint_Extra_s {
  ml::mlVec targetPosition;
  actorMindGoal_WalkTo_Common_s walkTo;
};

// actorMindGoal_WalkToTarget_Extra_s: from actorMindGoal_WalkToTarget_Extra_Serialise (sub_821B1108; 36 bytes on the
// guest).
struct actorMindGoal_WalkToTarget_Extra_s {
  actorMindGoal_WalkTo_Common_s walkTo;
  float predictAheadTime;
  uint32_t continueIfCannotAttack;
  uint32_t waitIfTargetDisabled;
};

// actorMindGoal_WalkToTargetAvatar_Extra_s: from actorMindGoal_WalkToTargetAvatar_Extra_Serialise (sub_821B12B8; 40
// bytes on the guest).
struct actorMindGoal_WalkToTargetAvatar_Extra_s {
  actorMindGoal_WalkTo_Common_s walkTo;
  ml::mlVec destinationOffset;
  float predictAheadTime;
};

// actorMindGoal_WalkToTargetAvatar_Runtime_s: from actorMindGoal_WalkToTargetAvatar_Runtime_Serialise (sub_821B1430;
// 16 bytes on the guest).
struct actorMindGoal_WalkToTargetAvatar_Runtime_s {
  actorMindGoal_WalkTo_Runtime_Common_s walkTo;
};

// actorMindGoal_Null_s: from actorMindGoal_Null_Serialise (sub_821B14F8; 28 bytes on the guest).
struct actorMindGoal_Null_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamAttachedToCentreOfActors_s: from actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise
// (sub_821B1698; 64 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToCentreOfActors_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamAttachedToFocalActor_s: from actorMindGoal_AvatarCamAttachedToFocalActor_Serialise
// (sub_821B1838; 1628 bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToFocalActor_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamAttachedToHead_s: from actorMindGoal_AvatarCamAttachedToHead_Serialise (sub_821B19D8; 32
// bytes on the guest).
struct actorMindGoal_AvatarCamAttachedToHead_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamAttachedToHead_Extra_s extra;
  actorMindGoal_AvatarCamAttachedToHead_Runtime_s runtime;
};

// actorMindGoal_AvatarCamBouncerBoardCam_s: from actorMindGoal_AvatarCamBouncerBoardCam_Serialise (sub_821B1B60; 112
// bytes on the guest).
struct actorMindGoal_AvatarCamBouncerBoardCam_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamBouncerBoardCam_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamBoundedCam_s: from actorMindGoal_AvatarCamBoundedCam_Serialise (sub_821B1D00; 832 bytes on
// the guest).
struct actorMindGoal_AvatarCamBoundedCam_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamBoundedCam_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamCouchSocial_s: from actorMindGoal_AvatarCamCouchSocial_Serialise (sub_821B1EA0; 108 bytes
// on the guest).
struct actorMindGoal_AvatarCamCouchSocial_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamCouchSocial_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamFight_s: from actorMindGoal_AvatarCamFight_Serialise (sub_821B2040; 832 bytes on the
// guest).
struct actorMindGoal_AvatarCamFight_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamFight_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamFrameAvatar_s: from actorMindGoal_AvatarCamFrameAvatar_Serialise (sub_821B21E0; 248 bytes
// on the guest).
struct actorMindGoal_AvatarCamFrameAvatar_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<224> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamSpinningAroundFocalActor_s: from actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise
// (sub_821B2390; 64 bytes on the guest).
struct actorMindGoal_AvatarCamSpinningAroundFocalActor_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamStaticPosition_s: from actorMindGoal_AvatarCamStaticPosition_Serialise (sub_821B2530; 256
// bytes on the guest).
struct actorMindGoal_AvatarCamStaticPosition_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<232> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_AvatarCamTotemCam_s: from actorMindGoal_AvatarCamTotemCam_Serialise (sub_821B26E0; 240 bytes on the
// guest).
struct actorMindGoal_AvatarCamTotemCam_s {
  actorMindGoal_s _goal;
  actorMindGoal_AvatarCamTotemCam_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_BeginScript_s: from actorMindGoal_BeginScript_Serialise (sub_821B2880; 72 bytes on the guest).
struct actorMindGoal_BeginScript_s {
  actorMindGoal_s _goal;
  actorMindGoal_BeginScript_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_CalloutExec_s: from actorMindGoal_CalloutExec_Serialise (sub_821B2A20; 88 bytes on the guest).
struct actorMindGoal_CalloutExec_s {
  actorMindGoal_s _goal;
  actorMindGoal_CalloutExec_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_CameraShot_s: from actorMindGoal_CameraShot_Serialise (sub_821B2BC0; 104 bytes on the guest).
struct actorMindGoal_CameraShot_s {
  actorMindGoal_s _goal;
  actorMindGoal_CameraShot_Extra_s extra;
  actorMindGoal_CameraShot_Runtime_s runtime;
};

// actorMindGoal_Celebrate_s: from actorMindGoal_Celebrate_Serialise (sub_821B2D48; 28 bytes on the guest).
struct actorMindGoal_Celebrate_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_CelebrateIfFlag_s: from actorMindGoal_CelebrateIfFlag_Serialise (sub_821B2EE8; 76 bytes on the
// guest).
struct actorMindGoal_CelebrateIfFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_CelebrateIfFlag_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ClearGoals_s: from actorMindGoal_ClearGoals_Serialise (sub_821B3088; 28 bytes on the guest).
struct actorMindGoal_ClearGoals_s {
  actorMindGoal_s _goal;
  actorMindGoal_ClearGoals_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ClearGoalsIfExitStatus_s: from actorMindGoal_ClearGoalsIfExitStatus_Serialise (sub_821B3218; 28
// bytes on the guest).
struct actorMindGoal_ClearGoalsIfExitStatus_s {
  actorMindGoal_s _goal;
  actorMindGoal_ClearGoalsIfExitStatus_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ClearGoalsIfFarFromTarget_s: from actorMindGoal_ClearGoalsIfFarFromTarget_Serialise (sub_821B33A8;
// 32 bytes on the guest).
struct actorMindGoal_ClearGoalsIfFarFromTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ClimbAround_s: from actorMindGoal_ClimbAround_Serialise (sub_821B3548; 64 bytes on the guest).
struct actorMindGoal_ClimbAround_s {
  actorMindGoal_s _goal;
  actorMindGoal_ClimbAround_Extra_s extra;
  actorMindGoal_ClimbAround_Runtime_s runtime;
};

// actorMindGoal_Evade_s: from actorMindGoal_Evade_Serialise (sub_821B36D8; 68 bytes on the guest).
struct actorMindGoal_Evade_s {
  actorMindGoal_s _goal;
  actorMindGoal_Evade_Extra_s extra;
  actorMindGoal_Evade_Runtime_s runtime;
};

// actorMindGoal_EvadeFly_s: from actorMindGoal_EvadeFly_Serialise (sub_821B3868; 72 bytes on the guest).
struct actorMindGoal_EvadeFly_s {
  actorMindGoal_s _goal;
  actorMindGoal_EvadeFly_Extra_s extra;
  actorMindGoal_EvadeFly_Runtime_s runtime;
};

// actorMindGoal_FlyAround_s: from actorMindGoal_FlyAround_Serialise (sub_821B39F8; 124 bytes on the guest).
struct actorMindGoal_FlyAround_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyAround_Extra_s extra;
  actorMindGoal_FlyAround_Runtime_s runtime;
};

// actorMindGoal_FlyToDestination_s: from actorMindGoal_FlyToDestination_Serialise (sub_821B3B88; 152 bytes on the
// guest).
struct actorMindGoal_FlyToDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyToDestination_Extra_s extra;
  actorMindGoal_LandAtPoint_Runtime_s runtime;
};

// actorMindGoal_FlyToDestinationWithLand_s: from actorMindGoal_FlyToDestinationWithLand_Serialise (sub_821B3D18; 96
// bytes on the guest).
struct actorMindGoal_FlyToDestinationWithLand_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyToDestinationWithLand_Extra_s extra;
  actorMindGoal_FlyToDestinationWithLand_Runtime_s runtime;
};

// actorMindGoal_FlyToPoint_s: from actorMindGoal_FlyToPoint_Serialise (sub_821B3EA8; 80 bytes on the guest).
struct actorMindGoal_FlyToPoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyToPoint_Extra_s extra;
  actorMindGoal_FlyToPoint_Runtime_s runtime;
};

// actorMindGoal_FlyToPointWithDirection_s: from actorMindGoal_FlyToPointWithDirection_Serialise (sub_821B4038; 136
// bytes on the guest).
struct actorMindGoal_FlyToPointWithDirection_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyToPointWithDirection_Extra_s extra;
  actorMindGoal_FlyToPointWithDirection_Runtime_s runtime;
};

// actorMindGoal_FlyToTarget_s: from actorMindGoal_FlyToTarget_Serialise (sub_821B41C8; 80 bytes on the guest).
struct actorMindGoal_FlyToTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_FlyToTarget_Extra_s extra;
  actorMindGoal_FlyToPoint_Runtime_s runtime;
};

// actorMindGoal_FollowFocalActor_s: from actorMindGoal_FollowFocalActor_Serialise (sub_821B4358; 28 bytes on the
// guest).
struct actorMindGoal_FollowFocalActor_s {
  actorMindGoal_s _goal;
  actorMindGoal_FollowFocalActor_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_GenerateEvasionDestination_s: from actorMindGoal_GenerateEvasionDestination_Serialise (sub_821B44E8;
// 40 bytes on the guest).
struct actorMindGoal_GenerateEvasionDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_GenerateRandomDestinationInFront_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_GenerateLandTarget_s: from actorMindGoal_GenerateLandTarget_Serialise (sub_821B4688; 40 bytes on the
// guest).
struct actorMindGoal_GenerateLandTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_GenerateLandTarget_Extra_s extra;
  actorMindGoal_GenerateLandTarget_Runtime_s runtime;
};

// actorMindGoal_GenerateRandomDestination_s: from actorMindGoal_GenerateRandomDestination_Serialise (sub_821B4810;
// 36 bytes on the guest).
struct actorMindGoal_GenerateRandomDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_GenerateRandomDestination_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_GenerateRandomDestinationInFront_s: from actorMindGoal_GenerateRandomDestinationInFront_Serialise
// (sub_821B49B0; 40 bytes on the guest).
struct actorMindGoal_GenerateRandomDestinationInFront_s {
  actorMindGoal_s _goal;
  actorMindGoal_GenerateRandomDestinationInFront_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_GetFlying_s: from actorMindGoal_GetFlying_Serialise (sub_821B4B50; 32 bytes on the guest).
struct actorMindGoal_GetFlying_s {
  actorMindGoal_s _goal;
  actorMindGoal_TakeOff_Extra_s extra;
  actorMindGoal_GetFlying_Runtime_s runtime;
};

// actorMindGoal_GetStanding_s: from actorMindGoal_GetStanding_Serialise (sub_821B4CD8; 28 bytes on the guest).
struct actorMindGoal_GetStanding_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoal_GetWalking_Runtime_s runtime;
};

// actorMindGoal_GetStandingQuick_s: from actorMindGoal_GetStandingQuick_Serialise (sub_821B4E68; 28 bytes on the
// guest).
struct actorMindGoal_GetStandingQuick_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoal_GetWalking_Runtime_s runtime;
};

// actorMindGoal_GetWalking_s: from actorMindGoal_GetWalking_Serialise (sub_821B4FF8; 32 bytes on the guest).
struct actorMindGoal_GetWalking_s {
  actorMindGoal_s _goal;
  actorMindGoal_GetWalking_Extra_s extra;
  actorMindGoal_GetWalking_Runtime_s runtime;
};

// actorMindGoal_GoToStateUsingButtons_s: from actorMindGoal_GoToStateUsingButtons_Serialise (sub_821B5180; 88 bytes
// on the guest).
struct actorMindGoal_GoToStateUsingButtons_s {
  actorMindGoal_s _goal;
  actorMindGoal_GoToStateUsingButtons_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_Interactive_s: from actorMindGoal_Interactive_Serialise (sub_821B5320; 28 bytes on the guest).
struct actorMindGoal_Interactive_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_JumpToDestinationPosition_s: from actorMindGoal_JumpToDestinationPosition_Serialise (sub_821B54C0;
// 216 bytes on the guest).
struct actorMindGoal_JumpToDestinationPosition_s {
  actorMindGoal_s _goal;
  actorMindGoal_JumpToDestinationPosition_Extra_s extra;
  actorMindGoal_JumpToPoint_Runtime_s runtime;
};

// actorMindGoal_JumpToPath_s: from actorMindGoal_JumpToPath_Serialise (sub_821B5650; 28 bytes on the guest).
struct actorMindGoal_JumpToPath_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_JumpToPoint_s: from actorMindGoal_JumpToPoint_Serialise (sub_821B57F0; 228 bytes on the guest).
struct actorMindGoal_JumpToPoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_JumpToPoint_Extra_s extra;
  actorMindGoal_JumpToPoint_Runtime_s runtime;
};

// actorMindGoal_LandAnywhere_s: from actorMindGoal_LandAnywhere_Serialise (sub_821B5980; 148 bytes on the guest).
struct actorMindGoal_LandAnywhere_s {
  actorMindGoal_s _goal;
  actorMindGoal_LandAnywhere_Extra_s extra;
  actorMindGoal_LandAnywhere_Runtime_s runtime;
};

// actorMindGoal_LandAtPoint_s: from actorMindGoal_LandAtPoint_Serialise (sub_821B5B10; 168 bytes on the guest).
struct actorMindGoal_LandAtPoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_LandAtPoint_Extra_s extra;
  actorMindGoal_LandAtPoint_Runtime_s runtime;
};

// actorMindGoal_LandAtTarget_s: from actorMindGoal_LandAtTarget_Serialise (sub_821B5CA0; 148 bytes on the guest).
struct actorMindGoal_LandAtTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_LandAtTarget_Extra_s extra;
  actorMindGoal_LandAtTarget_Runtime_s runtime;
};

// actorMindGoal_LandImmediately_s: from actorMindGoal_LandImmediately_Serialise (sub_821B5E30; 28 bytes on the
// guest).
struct actorMindGoal_LandImmediately_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MeanderToDestination_s: from actorMindGoal_MeanderToDestination_Serialise (sub_821B5FD0; 172 bytes
// on the guest).
struct actorMindGoal_MeanderToDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_MeanderToDestination_Extra_s extra;
  actorMindGoal_MeanderToDestination_Runtime_s runtime;
};

// actorMindGoal_MeanderWait_s: from actorMindGoal_MeanderWait_Serialise (sub_821B6160; 28 bytes on the guest).
struct actorMindGoal_MeanderWait_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoal_MeanderWait_Runtime_s runtime;
};

// actorMindGoal_MonkeyPlayerButtonMash_s: from actorMindGoal_MonkeyPlayerButtonMash_Serialise (sub_821B62F0; 48
// bytes on the guest).
struct actorMindGoal_MonkeyPlayerButtonMash_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<20> extra;
  actorMindGoalUnsaved_s<8> runtime;
};

// actorMindGoal_MonkeyPlayerButtonPress_s: from actorMindGoal_MonkeyPlayerButtonPress_Serialise (sub_821B64B0; 28
// bytes on the guest).
struct actorMindGoal_MonkeyPlayerButtonPress_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerMoveToDestination_s: from actorMindGoal_MonkeyPlayerMoveToDestination_Serialise
// (sub_821B6650; 28 bytes on the guest).
struct actorMindGoal_MonkeyPlayerMoveToDestination_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerMoveToTarget_s: from actorMindGoal_MonkeyPlayerMoveToTarget_Serialise (sub_821B67F0; 28
// bytes on the guest).
struct actorMindGoal_MonkeyPlayerMoveToTarget_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerSetDestination_s: from actorMindGoal_MonkeyPlayerSetDestination_Serialise (sub_821B6990;
// 36 bytes on the guest).
struct actorMindGoal_MonkeyPlayerSetDestination_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<12> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerSetRandomDestination_s: from actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise
// (sub_821B6B40; 28 bytes on the guest).
struct actorMindGoal_MonkeyPlayerSetRandomDestination_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerSetRandomTarget_s: from actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise
// (sub_821B6CE0; 40 bytes on the guest).
struct actorMindGoal_MonkeyPlayerSetRandomTarget_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<16> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_MonkeyPlayerWait_s: from actorMindGoal_MonkeyPlayerWait_Serialise (sub_821B6E90; 32 bytes on the
// guest).
struct actorMindGoal_MonkeyPlayerWait_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<8> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ObserveTarget_s: from actorMindGoal_ObserveTarget_Serialise (sub_821B7040; 28 bytes on the guest).
struct actorMindGoal_ObserveTarget_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_PopDestinationPosition_s: from actorMindGoal_PopDestinationPosition_Serialise (sub_821B71E0; 28
// bytes on the guest).
struct actorMindGoal_PopDestinationPosition_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ReformAtPosition_s: from actorMindGoal_ReformAtPosition_Serialise (sub_821B7380; 52 bytes on the
// guest).
struct actorMindGoal_ReformAtPosition_s {
  actorMindGoal_s _goal;
  actorMindGoal_ReformAtPosition_Extra_s extra;
  actorMindGoal_ReformAtPosition_Runtime_s runtime;
};

// actorMindGoal_ReturnToSetupPosition_s: from actorMindGoal_ReturnToSetupPosition_Serialise (sub_821B7510; 28 bytes
// on the guest).
struct actorMindGoal_ReturnToSetupPosition_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ScaleActor_s: from actorMindGoal_ScaleActor_Serialise (sub_821B76B0; 28 bytes on the guest).
struct actorMindGoal_ScaleActor_s {
  actorMindGoal_s _goal;
  actorMindGoal_ScaleActor_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetActorPadSticks_s: from actorMindGoal_SetActorPadSticks_Serialise (sub_821B7840; 48 bytes on the
// guest).
struct actorMindGoal_SetActorPadSticks_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetActorPadSticks_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetAttackState_s: from actorMindGoal_SetAttackState_Serialise (sub_821B79E0; 88 bytes on the guest).
struct actorMindGoal_SetAttackState_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetState_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetBodyFlag_s: from actorMindGoal_SetBodyFlag_Serialise (sub_821B7B80; 76 bytes on the guest).
struct actorMindGoal_SetBodyFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetBodyFlag_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetDestinationToPoint_s: from actorMindGoal_SetDestinationToPoint_Serialise (sub_821B7D20; 40 bytes
// on the guest).
struct actorMindGoal_SetDestinationToPoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetDestinationToPoint_Extra_s extra;
  actorMindGoal_SetDestinationToPoint_Runtime_s runtime;
};

// actorMindGoal_SetGoalFlag_s: from actorMindGoal_SetGoalFlag_Serialise (sub_821B7EA8; 72 bytes on the guest).
struct actorMindGoal_SetGoalFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetGoalFlag_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetHitsEnabled_s: from actorMindGoal_SetHitsEnabled_Serialise (sub_821B8048; 28 bytes on the guest).
struct actorMindGoal_SetHitsEnabled_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetHitsEnabled_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetNoAttackTimer_s: from actorMindGoal_SetNoAttackTimer_Serialise (sub_821B81D8; 32 bytes on the
// guest).
struct actorMindGoal_SetNoAttackTimer_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetNoAttackTimer_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetPath_s: from actorMindGoal_SetPath_Serialise (sub_821B8378; 36 bytes on the guest).
struct actorMindGoal_SetPath_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetPath_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetState_s: from actorMindGoal_SetState_Serialise (sub_821B8518; 88 bytes on the guest).
struct actorMindGoal_SetState_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetState_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetStateIfAnimIsAtEnd_s: from actorMindGoal_SetStateIfAnimIsAtEnd_Serialise (sub_821B86B8; 92 bytes
// on the guest).
struct actorMindGoal_SetStateIfAnimIsAtEnd_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetStateIfFlag_s: from actorMindGoal_SetStateIfFlag_Serialise (sub_821B8858; 144 bytes on the
// guest).
struct actorMindGoal_SetStateIfFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetStateIfFlag_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_SetStateIfFlagRnd_s: from actorMindGoal_SetStateIfFlagRnd_Serialise (sub_821B89F8; 148 bytes on the
// guest).
struct actorMindGoal_SetStateIfFlagRnd_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetStateIfFlagRnd_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_ShuffleToDestination_s: from actorMindGoal_ShuffleToDestination_Serialise (sub_821B8B98; 28 bytes on
// the guest).
struct actorMindGoal_ShuffleToDestination_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoal_SetDestinationToPoint_Runtime_s runtime;
};

// actorMindGoal_SimulateButtonPress_s: from actorMindGoal_SimulateButtonPress_Serialise (sub_821B8D28; 28 bytes on
// the guest).
struct actorMindGoal_SimulateButtonPress_s {
  actorMindGoal_s _goal;
  actorMindGoal_SimulateButtonPressWithAbort_Extra_s extra;
  actorMindGoal_SimulateButtonPress_Runtime_s runtime;
};

// actorMindGoal_SimulateButtonPressWithAbort_s: from actorMindGoal_SimulateButtonPressWithAbort_Serialise
// (sub_821B8EA0; 28 bytes on the guest).
struct actorMindGoal_SimulateButtonPressWithAbort_s {
  actorMindGoal_s _goal;
  actorMindGoal_SimulateButtonPressWithAbort_Extra_s extra;
  actorMindGoal_SimulateButtonPress_Runtime_s runtime;
};

// actorMindGoal_StandIdle_s: from actorMindGoal_StandIdle_Serialise (sub_821B9018; 28 bytes on the guest).
struct actorMindGoal_StandIdle_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_StepInDirection_s: from actorMindGoal_StepInDirection_Serialise (sub_821B91B8; 48 bytes on the
// guest).
struct actorMindGoal_StepInDirection_s {
  actorMindGoal_s _goal;
  actorMindGoal_StepInDirection_Extra_s extra;
  actorMindGoal_StepInDirection_Runtime_s runtime;
};

// actorMindGoal_TakeOff_s: from actorMindGoal_TakeOff_Serialise (sub_821B9340; 40 bytes on the guest).
struct actorMindGoal_TakeOff_s {
  actorMindGoal_s _goal;
  actorMindGoal_TakeOff_Extra_s extra;
  actorMindGoal_TakeOff_Runtime_s runtime;
};

// actorMindGoal_TraverseClimbPole_s: from actorMindGoal_TraverseClimbPole_Serialise (sub_821B94C8; 40 bytes on the
// guest).
struct actorMindGoal_TraverseClimbPole_s {
  actorMindGoal_s _goal;
  actorMindGoal_TraverseClimbPole_Extra_s extra;
  actorMindGoal_TraverseClimbPole_Runtime_s runtime;
};

// actorMindGoal_TurnToFaceAvatar_s: from actorMindGoal_TurnToFaceAvatar_Serialise (sub_821B9650; 36 bytes on the
// guest).
struct actorMindGoal_TurnToFaceAvatar_s {
  actorMindGoal_s _goal;
  actorMindGoal_TurnToFaceAvatar_Extra_s extra;
  actorMindGoal_TurnToFacePoint_Runtime_s runtime;
};

// actorMindGoal_TurnToFaceDestination_s: from actorMindGoal_TurnToFaceDestination_Serialise (sub_821B97E0; 36 bytes
// on the guest).
struct actorMindGoal_TurnToFaceDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_TurnToFaceDestination_Extra_s extra;
  actorMindGoal_TurnToFacePoint_Runtime_s runtime;
};

// actorMindGoal_TurnToFacePoint_s: from actorMindGoal_TurnToFacePoint_Serialise (sub_821B9970; 44 bytes on the
// guest).
struct actorMindGoal_TurnToFacePoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_TurnToFacePoint_Extra_s extra;
  actorMindGoal_TurnToFacePoint_Runtime_s runtime;
};

// actorMindGoal_TurnToFaceTarget_s: from actorMindGoal_TurnToFaceTarget_Serialise (sub_821B9B00; 32 bytes on the
// guest).
struct actorMindGoal_TurnToFaceTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_TurnToFaceTarget_Extra_s extra;
  actorMindGoal_TurnToFacePoint_Runtime_s runtime;
};

// actorMindGoal_Wait_s: from actorMindGoal_Wait_Serialise (sub_821B9C88; 32 bytes on the guest).
struct actorMindGoal_Wait_s {
  actorMindGoal_s _goal;
  actorMindGoal_SetNoAttackTimer_Extra_s extra;
  actorMindGoal_CameraShot_Runtime_s runtime;
};

// actorMindGoal_WaitForFlag_s: from actorMindGoal_WaitForFlag_Serialise (sub_821B9E10; 76 bytes on the guest).
struct actorMindGoal_WaitForFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_WaitForFlag_Extra_s extra;
  actorMindGoal_WaitForPath_Runtime_s runtime;
};

// actorMindGoal_WaitForPath_s: from actorMindGoal_WaitForPath_Serialise (sub_821B9F98; 32 bytes on the guest).
struct actorMindGoal_WaitForPath_s {
  actorMindGoal_s _goal;
  actorMindGoal_WaitForPath_Extra_s extra;
  actorMindGoal_WaitForPath_Runtime_s runtime;
};

// actorMindGoal_WaitForPinataBodyFlag_s: from actorMindGoal_WaitForPinataBodyFlag_Serialise (sub_821BA120; 32 bytes
// on the guest).
struct actorMindGoal_WaitForPinataBodyFlag_s {
  actorMindGoal_s _goal;
  actorMindGoal_WaitForPinataBodyFlag_Extra_s extra;
  actorMindGoal_WaitForPath_Runtime_s runtime;
};

// actorMindGoal_WaitUntilCanAttack_s: from actorMindGoal_WaitUntilCanAttack_Serialise (sub_821BA2A8; 28 bytes on the
// guest).
struct actorMindGoal_WaitUntilCanAttack_s {
  actorMindGoal_s _goal;
  actorMindGoal_WaitUntilCanAttack_Extra_s extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_WaitUntilInputEnabled_s: from actorMindGoal_WaitUntilInputEnabled_Serialise (sub_821BA438; 28 bytes
// on the guest).
struct actorMindGoal_WaitUntilInputEnabled_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// actorMindGoal_WalkToDestination_s: from actorMindGoal_WalkToDestination_Serialise (sub_821BA5D8; 64 bytes on the
// guest).
struct actorMindGoal_WalkToDestination_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToDestination_Extra_s extra;
  actorMindGoal_WalkToTargetAvatar_Runtime_s runtime;
};

// actorMindGoal_WalkToDestinationIgnoreObstructions_s: from
// actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise (sub_821BA768; 220 bytes on the guest).
struct actorMindGoal_WalkToDestinationIgnoreObstructions_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s extra;
  actorMindGoal_WalkToTargetAvatar_Runtime_s runtime;
};

// actorMindGoal_WalkToDestinationSurfaceAware_s: from actorMindGoal_WalkToDestinationSurfaceAware_Serialise
// (sub_821BA8F8; 224 bytes on the guest).
struct actorMindGoal_WalkToDestinationSurfaceAware_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToDestinationSurfaceAware_Extra_s extra;
  actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s runtime;
};

// actorMindGoal_WalkToPoint_s: from actorMindGoal_WalkToPoint_Serialise (sub_821BAA88; 72 bytes on the guest).
struct actorMindGoal_WalkToPoint_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToPoint_Extra_s extra;
  actorMindGoal_WalkToTargetAvatar_Runtime_s runtime;
};

// actorMindGoal_WalkToTarget_s: from actorMindGoal_WalkToTarget_Serialise (sub_821BAC18; 72 bytes on the guest).
struct actorMindGoal_WalkToTarget_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToTarget_Extra_s extra;
  actorMindGoal_WalkToTargetAvatar_Runtime_s runtime;
};

// actorMindGoal_WalkToTargetAvatar_s: from actorMindGoal_WalkToTargetAvatar_Serialise (sub_821BADA8; 76 bytes on the
// guest).
struct actorMindGoal_WalkToTargetAvatar_s {
  actorMindGoal_s _goal;
  actorMindGoal_WalkToTargetAvatar_Extra_s extra;
  actorMindGoal_WalkToTargetAvatar_Runtime_s runtime;
};

// actorMindGoal_Worried_s: from actorMindGoal_Worried_Serialise (sub_821BAF38; 28 bytes on the guest).
struct actorMindGoal_Worried_s {
  actorMindGoal_s _goal;
  actorMindGoalUnsaved_s<4> extra;
  actorMindGoalUnsaved_s<4> runtime;
};

// The bytes of each goal type's native structure, by id (the guest's goal data table at 0x8210A670 has the guest's
// structSize; meAllocateAndInitialiseGoal allocates this instead).
inline constexpr uint32_t kGoalSizes[kGoalIdCount] = {
    static_cast<uint32_t>(sizeof(actorMindGoal_Null_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamAttachedToCentreOfActors_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamAttachedToFocalActor_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamAttachedToHead_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamBouncerBoardCam_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamBoundedCam_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamCouchSocial_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamFight_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamFrameAvatar_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamSpinningAroundFocalActor_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamStaticPosition_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_AvatarCamTotemCam_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_BeginScript_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_CalloutExec_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_CameraShot_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_Celebrate_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_CelebrateIfFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ClearGoals_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ClearGoalsIfExitStatus_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ClearGoalsIfFarFromTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ClimbAround_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_Evade_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_EvadeFly_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyAround_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyToDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyToDestinationWithLand_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyToPoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyToPointWithDirection_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FlyToTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_FollowFocalActor_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GenerateEvasionDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GenerateLandTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GenerateRandomDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GenerateRandomDestinationInFront_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GetFlying_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GetStanding_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GetStandingQuick_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GetWalking_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_GoToStateUsingButtons_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_Interactive_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_JumpToDestinationPosition_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_JumpToPath_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_JumpToPoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_LandAnywhere_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_LandAtPoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_LandAtTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_LandImmediately_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MeanderToDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MeanderWait_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerButtonMash_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerButtonPress_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerMoveToDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerMoveToTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerSetDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerSetRandomDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerSetRandomTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_MonkeyPlayerWait_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ObserveTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_PopDestinationPosition_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ReformAtPosition_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ReturnToSetupPosition_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ScaleActor_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetActorPadSticks_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetAttackState_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetBodyFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetDestinationToPoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetGoalFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetHitsEnabled_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetNoAttackTimer_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetPath_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetState_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetStateIfAnimIsAtEnd_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetStateIfFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SetStateIfFlagRnd_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_ShuffleToDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SimulateButtonPress_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_SimulateButtonPressWithAbort_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_StandIdle_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_StepInDirection_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TakeOff_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TraverseClimbPole_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TurnToFaceAvatar_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TurnToFaceDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TurnToFacePoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_TurnToFaceTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_Wait_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WaitForFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WaitForPath_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WaitForPinataBodyFlag_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WaitUntilCanAttack_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WaitUntilInputEnabled_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToDestination_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToDestinationIgnoreObstructions_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToDestinationSurfaceAware_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToPoint_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToTarget_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_WalkToTargetAvatar_s)),
    static_cast<uint32_t>(sizeof(actorMindGoal_Worried_s)),
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorMindGoal_TakeOff_Runtime_s) == 16);
static_assert(sizeof(actorMindGoal_WalkTo_Runtime_Common_s) == 16);
static_assert(sizeof(actorMindGoal_FlyTo_Runtime_Common_s) == 8);
static_assert(sizeof(actorMindGoal_FlyTo_Common_s) == 40);
static_assert(sizeof(actorMindGoal_GetStanding_Runtime_Common_s) == 4);
static_assert(sizeof(actorMindGoal_Fly_Runtime_Common_s) == 68);
static_assert(sizeof(actorMindGoal_Fly_Extra_Common_s) == 4);
static_assert(sizeof(actorMindGoal_WalkTo_Common_s) == 24);
static_assert(sizeof(actorMindGoal_JumpTo_RunTime_Common_s) == 44);
static_assert(sizeof(actorMindGoal_JumpTo_Common_s) == 152);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s) == 40);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s) == 1604);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToHead_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToHead_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_AvatarCamBoundedCam_Extra_s) == 808);
static_assert(sizeof(actorMindGoal_AvatarCamFight_Extra_s) == 808);
static_assert(sizeof(actorMindGoal_AvatarCamCouchSocial_Extra_s) == 84);
static_assert(sizeof(actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s) == 40);
static_assert(sizeof(actorMindGoal_AvatarCamTotemCam_Extra_s) == 216);
static_assert(sizeof(actorMindGoal_AvatarCamBouncerBoardCam_Extra_s) == 88);
static_assert(sizeof(actorMindGoal_BeginScript_Extra_s) == 48);
static_assert(sizeof(actorMindGoal_CalloutExec_Extra_s) == 64);
static_assert(sizeof(actorMindGoal_CameraShot_Extra_s) == 80);
static_assert(sizeof(actorMindGoal_CameraShot_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_CelebrateIfFlag_Extra_s) == 52);
static_assert(sizeof(actorMindGoal_ClearGoals_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_ClearGoalsIfExitStatus_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_ClimbAround_Extra_s) == 20);
static_assert(sizeof(actorMindGoal_ClimbAround_Runtime_s) == 24);
static_assert(sizeof(actorMindGoal_Evade_Extra_s) == 20);
static_assert(sizeof(actorMindGoal_Evade_Runtime_s) == 28);
static_assert(sizeof(actorMindGoal_EvadeFly_Extra_s) == 32);
static_assert(sizeof(actorMindGoal_EvadeFly_Runtime_s) == 20);
static_assert(sizeof(actorMindGoal_FlyAround_Extra_s) == 12);
static_assert(sizeof(actorMindGoal_FlyAround_Runtime_s) == 92);
static_assert(sizeof(actorMindGoal_LandAtTarget_Extra_s) == 32);
static_assert(sizeof(actorMindGoal_FlyToDestination_Extra_s) == 32);
static_assert(sizeof(actorMindGoal_LandAtTarget_Runtime_s) == 96);
static_assert(sizeof(actorMindGoal_LandAtPoint_Runtime_s) == 100);
static_assert(sizeof(actorMindGoal_FlyToDestinationWithLand_Extra_s) == 40);
static_assert(sizeof(actorMindGoal_FlyToDestinationWithLand_Runtime_s) == 36);
static_assert(sizeof(actorMindGoal_FlyToPoint_Extra_s) == 52);
static_assert(sizeof(actorMindGoal_FlyToPointWithDirection_Extra_s) == 64);
static_assert(sizeof(actorMindGoal_FlyToPointWithDirection_Runtime_s) == 52);
static_assert(sizeof(actorMindGoal_FlyToTarget_Extra_s) == 52);
static_assert(sizeof(actorMindGoal_FlyToPoint_Runtime_s) == 8);
static_assert(sizeof(actorMindGoal_FollowFocalActor_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_GenerateRandomDestinationInFront_Extra_s) == 16);
static_assert(sizeof(actorMindGoal_GenerateLandTarget_Extra_s) == 16);
static_assert(sizeof(actorMindGoal_GenerateLandTarget_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_GenerateRandomDestination_Extra_s) == 12);
static_assert(sizeof(actorMindGoal_TakeOff_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_GetFlying_Runtime_s) == 8);
static_assert(sizeof(actorMindGoal_GetWalking_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_GetWalking_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_GoToStateUsingButtons_Extra_s) == 64);
static_assert(sizeof(actorMindGoal_JumpToDestinationPosition_Extra_s) == 152);
static_assert(sizeof(actorMindGoal_JumpToPoint_Runtime_s) == 44);
static_assert(sizeof(actorMindGoal_JumpToPoint_Extra_s) == 164);
static_assert(sizeof(actorMindGoal_LandAnywhere_Extra_s) == 24);
static_assert(sizeof(actorMindGoal_LandAnywhere_Runtime_s) == 104);
static_assert(sizeof(actorMindGoal_LandAtPoint_Extra_s) == 48);
static_assert(sizeof(actorMindGoal_MeanderToDestination_Extra_s) == 120);
static_assert(sizeof(actorMindGoal_MeanderToDestination_Runtime_s) == 32);
static_assert(sizeof(actorMindGoal_MeanderWait_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_ReformAtPosition_Extra_s) == 12);
static_assert(sizeof(actorMindGoal_ReformAtPosition_Runtime_s) == 20);
static_assert(sizeof(actorMindGoal_ScaleActor_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_SetActorPadSticks_Extra_s) == 24);
static_assert(sizeof(actorMindGoal_SetState_Extra_s) == 64);
static_assert(sizeof(actorMindGoal_SetBodyFlag_Extra_s) == 52);
static_assert(sizeof(actorMindGoal_SetDestinationToPoint_Extra_s) == 16);
static_assert(sizeof(actorMindGoal_SetGoalFlag_Extra_s) == 48);
static_assert(sizeof(actorMindGoal_SetHitsEnabled_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_SetPath_Extra_s) == 12);
static_assert(sizeof(actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s) == 68);
static_assert(sizeof(actorMindGoal_SetStateIfFlag_Extra_s) == 120);
static_assert(sizeof(actorMindGoal_SetStateIfFlagRnd_Extra_s) == 124);
static_assert(sizeof(actorMindGoal_SetDestinationToPoint_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_SimulateButtonPressWithAbort_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_SimulateButtonPress_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_StepInDirection_Extra_s) == 24);
static_assert(sizeof(actorMindGoal_StepInDirection_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_TraverseClimbPole_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_TraverseClimbPole_Runtime_s) == 16);
static_assert(sizeof(actorMindGoal_TurnToFaceAvatar_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_TurnToFaceDestination_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_TurnToFacePoint_Runtime_s) == 8);
static_assert(sizeof(actorMindGoal_TurnToFacePoint_Extra_s) == 16);
static_assert(sizeof(actorMindGoal_TurnToFaceTarget_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_SetNoAttackTimer_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_WaitForFlag_Extra_s) == 52);
static_assert(sizeof(actorMindGoal_WaitForPath_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_WaitForPath_Runtime_s) == 4);
static_assert(sizeof(actorMindGoal_WaitForPinataBodyFlag_Extra_s) == 8);
static_assert(sizeof(actorMindGoal_WaitUntilCanAttack_Extra_s) == 4);
static_assert(sizeof(actorMindGoal_WalkToDestination_Extra_s) == 28);
static_assert(sizeof(actorMindGoal_WalkToDestinationSurfaceAware_Extra_s) == 184);
static_assert(sizeof(actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s) == 184);
static_assert(sizeof(actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s) == 20);
static_assert(sizeof(actorMindGoal_WalkToPoint_Extra_s) == 36);
static_assert(sizeof(actorMindGoal_WalkToTarget_Extra_s) == 36);
static_assert(sizeof(actorMindGoal_WalkToTargetAvatar_Extra_s) == 40);
static_assert(sizeof(actorMindGoal_WalkToTargetAvatar_Runtime_s) == 16);
static_assert(sizeof(actorMindGoal_Null_s) == 28);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToCentreOfActors_s) == 64);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToFocalActor_s) == 1628);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToHead_s) == 32);
static_assert(sizeof(actorMindGoal_AvatarCamBouncerBoardCam_s) == 112);
static_assert(sizeof(actorMindGoal_AvatarCamBoundedCam_s) == 832);
static_assert(sizeof(actorMindGoal_AvatarCamCouchSocial_s) == 108);
static_assert(sizeof(actorMindGoal_AvatarCamFight_s) == 832);
static_assert(sizeof(actorMindGoal_AvatarCamFrameAvatar_s) == 248);
static_assert(sizeof(actorMindGoal_AvatarCamSpinningAroundFocalActor_s) == 64);
static_assert(sizeof(actorMindGoal_AvatarCamStaticPosition_s) == 256);
static_assert(sizeof(actorMindGoal_AvatarCamTotemCam_s) == 240);
static_assert(sizeof(actorMindGoal_BeginScript_s) == 72);
static_assert(sizeof(actorMindGoal_CalloutExec_s) == 88);
static_assert(sizeof(actorMindGoal_CameraShot_s) == 104);
static_assert(sizeof(actorMindGoal_Celebrate_s) == 28);
static_assert(sizeof(actorMindGoal_CelebrateIfFlag_s) == 76);
static_assert(sizeof(actorMindGoal_ClearGoals_s) == 28);
static_assert(sizeof(actorMindGoal_ClearGoalsIfExitStatus_s) == 28);
static_assert(sizeof(actorMindGoal_ClearGoalsIfFarFromTarget_s) == 32);
static_assert(sizeof(actorMindGoal_ClimbAround_s) == 64);
static_assert(sizeof(actorMindGoal_Evade_s) == 68);
static_assert(sizeof(actorMindGoal_EvadeFly_s) == 72);
static_assert(sizeof(actorMindGoal_FlyAround_s) == 124);
static_assert(sizeof(actorMindGoal_FlyToDestination_s) == 152);
static_assert(sizeof(actorMindGoal_FlyToDestinationWithLand_s) == 96);
static_assert(sizeof(actorMindGoal_FlyToPoint_s) == 80);
static_assert(sizeof(actorMindGoal_FlyToPointWithDirection_s) == 136);
static_assert(sizeof(actorMindGoal_FlyToTarget_s) == 80);
static_assert(sizeof(actorMindGoal_FollowFocalActor_s) == 28);
static_assert(sizeof(actorMindGoal_GenerateEvasionDestination_s) == 40);
static_assert(sizeof(actorMindGoal_GenerateLandTarget_s) == 40);
static_assert(sizeof(actorMindGoal_GenerateRandomDestination_s) == 36);
static_assert(sizeof(actorMindGoal_GenerateRandomDestinationInFront_s) == 40);
static_assert(sizeof(actorMindGoal_GetFlying_s) == 32);
static_assert(sizeof(actorMindGoal_GetStanding_s) == 28);
static_assert(sizeof(actorMindGoal_GetStandingQuick_s) == 28);
static_assert(sizeof(actorMindGoal_GetWalking_s) == 32);
static_assert(sizeof(actorMindGoal_GoToStateUsingButtons_s) == 88);
static_assert(sizeof(actorMindGoal_Interactive_s) == 28);
static_assert(sizeof(actorMindGoal_JumpToDestinationPosition_s) == 216);
static_assert(sizeof(actorMindGoal_JumpToPath_s) == 28);
static_assert(sizeof(actorMindGoal_JumpToPoint_s) == 228);
static_assert(sizeof(actorMindGoal_LandAnywhere_s) == 148);
static_assert(sizeof(actorMindGoal_LandAtPoint_s) == 168);
static_assert(sizeof(actorMindGoal_LandAtTarget_s) == 148);
static_assert(sizeof(actorMindGoal_LandImmediately_s) == 28);
static_assert(sizeof(actorMindGoal_MeanderToDestination_s) == 172);
static_assert(sizeof(actorMindGoal_MeanderWait_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerButtonMash_s) == 48);
static_assert(sizeof(actorMindGoal_MonkeyPlayerButtonPress_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerMoveToDestination_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerMoveToTarget_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetDestination_s) == 36);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetRandomDestination_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetRandomTarget_s) == 40);
static_assert(sizeof(actorMindGoal_MonkeyPlayerWait_s) == 32);
static_assert(sizeof(actorMindGoal_ObserveTarget_s) == 28);
static_assert(sizeof(actorMindGoal_PopDestinationPosition_s) == 28);
static_assert(sizeof(actorMindGoal_ReformAtPosition_s) == 52);
static_assert(sizeof(actorMindGoal_ReturnToSetupPosition_s) == 28);
static_assert(sizeof(actorMindGoal_ScaleActor_s) == 28);
static_assert(sizeof(actorMindGoal_SetActorPadSticks_s) == 48);
static_assert(sizeof(actorMindGoal_SetAttackState_s) == 88);
static_assert(sizeof(actorMindGoal_SetBodyFlag_s) == 76);
static_assert(sizeof(actorMindGoal_SetDestinationToPoint_s) == 40);
static_assert(sizeof(actorMindGoal_SetGoalFlag_s) == 72);
static_assert(sizeof(actorMindGoal_SetHitsEnabled_s) == 28);
static_assert(sizeof(actorMindGoal_SetNoAttackTimer_s) == 32);
static_assert(sizeof(actorMindGoal_SetPath_s) == 36);
static_assert(sizeof(actorMindGoal_SetState_s) == 88);
static_assert(sizeof(actorMindGoal_SetStateIfAnimIsAtEnd_s) == 92);
static_assert(sizeof(actorMindGoal_SetStateIfFlag_s) == 144);
static_assert(sizeof(actorMindGoal_SetStateIfFlagRnd_s) == 148);
static_assert(sizeof(actorMindGoal_ShuffleToDestination_s) == 28);
static_assert(sizeof(actorMindGoal_SimulateButtonPress_s) == 28);
static_assert(sizeof(actorMindGoal_SimulateButtonPressWithAbort_s) == 28);
static_assert(sizeof(actorMindGoal_StandIdle_s) == 28);
static_assert(sizeof(actorMindGoal_StepInDirection_s) == 48);
static_assert(sizeof(actorMindGoal_TakeOff_s) == 40);
static_assert(sizeof(actorMindGoal_TraverseClimbPole_s) == 40);
static_assert(sizeof(actorMindGoal_TurnToFaceAvatar_s) == 36);
static_assert(sizeof(actorMindGoal_TurnToFaceDestination_s) == 36);
static_assert(sizeof(actorMindGoal_TurnToFacePoint_s) == 44);
static_assert(sizeof(actorMindGoal_TurnToFaceTarget_s) == 32);
static_assert(sizeof(actorMindGoal_Wait_s) == 32);
static_assert(sizeof(actorMindGoal_WaitForFlag_s) == 76);
static_assert(sizeof(actorMindGoal_WaitForPath_s) == 32);
static_assert(sizeof(actorMindGoal_WaitForPinataBodyFlag_s) == 32);
static_assert(sizeof(actorMindGoal_WaitUntilCanAttack_s) == 28);
static_assert(sizeof(actorMindGoal_WaitUntilInputEnabled_s) == 28);
static_assert(sizeof(actorMindGoal_WalkToDestination_s) == 64);
static_assert(sizeof(actorMindGoal_WalkToDestinationIgnoreObstructions_s) == 220);
static_assert(sizeof(actorMindGoal_WalkToDestinationSurfaceAware_s) == 224);
static_assert(sizeof(actorMindGoal_WalkToPoint_s) == 72);
static_assert(sizeof(actorMindGoal_WalkToTarget_s) == 72);
static_assert(sizeof(actorMindGoal_WalkToTargetAvatar_s) == 76);
static_assert(sizeof(actorMindGoal_Worried_s) == 28);

// The guest's goal data table's structSize of each goal.
static_assert(sizeof(actorMindGoal_Null_s) == 28);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToCentreOfActors_s) == 64);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToFocalActor_s) == 1628);
static_assert(sizeof(actorMindGoal_AvatarCamAttachedToHead_s) == 32);
static_assert(sizeof(actorMindGoal_AvatarCamBouncerBoardCam_s) == 112);
static_assert(sizeof(actorMindGoal_AvatarCamBoundedCam_s) == 832);
static_assert(sizeof(actorMindGoal_AvatarCamCouchSocial_s) == 108);
static_assert(sizeof(actorMindGoal_AvatarCamFight_s) == 832);
static_assert(sizeof(actorMindGoal_AvatarCamFrameAvatar_s) == 248);
static_assert(sizeof(actorMindGoal_AvatarCamSpinningAroundFocalActor_s) == 64);
static_assert(sizeof(actorMindGoal_AvatarCamStaticPosition_s) == 256);
static_assert(sizeof(actorMindGoal_AvatarCamTotemCam_s) == 240);
static_assert(sizeof(actorMindGoal_BeginScript_s) == 72);
static_assert(sizeof(actorMindGoal_CalloutExec_s) == 88);
static_assert(sizeof(actorMindGoal_CameraShot_s) == 104);
static_assert(sizeof(actorMindGoal_Celebrate_s) == 28);
static_assert(sizeof(actorMindGoal_CelebrateIfFlag_s) == 76);
static_assert(sizeof(actorMindGoal_ClearGoals_s) == 28);
static_assert(sizeof(actorMindGoal_ClearGoalsIfExitStatus_s) == 28);
static_assert(sizeof(actorMindGoal_ClearGoalsIfFarFromTarget_s) == 32);
static_assert(sizeof(actorMindGoal_ClimbAround_s) == 64);
static_assert(sizeof(actorMindGoal_Evade_s) == 68);
static_assert(sizeof(actorMindGoal_EvadeFly_s) == 72);
static_assert(sizeof(actorMindGoal_FlyAround_s) == 124);
static_assert(sizeof(actorMindGoal_FlyToDestination_s) == 152);
static_assert(sizeof(actorMindGoal_FlyToDestinationWithLand_s) == 96);
static_assert(sizeof(actorMindGoal_FlyToPoint_s) == 80);
static_assert(sizeof(actorMindGoal_FlyToPointWithDirection_s) == 136);
static_assert(sizeof(actorMindGoal_FlyToTarget_s) == 80);
static_assert(sizeof(actorMindGoal_FollowFocalActor_s) == 28);
static_assert(sizeof(actorMindGoal_GenerateEvasionDestination_s) == 40);
static_assert(sizeof(actorMindGoal_GenerateLandTarget_s) == 40);
static_assert(sizeof(actorMindGoal_GenerateRandomDestination_s) == 36);
static_assert(sizeof(actorMindGoal_GenerateRandomDestinationInFront_s) == 40);
static_assert(sizeof(actorMindGoal_GetFlying_s) == 32);
static_assert(sizeof(actorMindGoal_GetStanding_s) == 28);
static_assert(sizeof(actorMindGoal_GetStandingQuick_s) == 28);
static_assert(sizeof(actorMindGoal_GetWalking_s) == 32);
static_assert(sizeof(actorMindGoal_GoToStateUsingButtons_s) == 88);
static_assert(sizeof(actorMindGoal_Interactive_s) == 28);
static_assert(sizeof(actorMindGoal_JumpToDestinationPosition_s) == 216);
static_assert(sizeof(actorMindGoal_JumpToPath_s) == 28);
static_assert(sizeof(actorMindGoal_JumpToPoint_s) == 228);
static_assert(sizeof(actorMindGoal_LandAnywhere_s) == 148);
static_assert(sizeof(actorMindGoal_LandAtPoint_s) == 168);
static_assert(sizeof(actorMindGoal_LandAtTarget_s) == 148);
static_assert(sizeof(actorMindGoal_LandImmediately_s) == 28);
static_assert(sizeof(actorMindGoal_MeanderToDestination_s) == 172);
static_assert(sizeof(actorMindGoal_MeanderWait_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerButtonMash_s) == 48);
static_assert(sizeof(actorMindGoal_MonkeyPlayerButtonPress_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerMoveToDestination_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerMoveToTarget_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetDestination_s) == 36);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetRandomDestination_s) == 28);
static_assert(sizeof(actorMindGoal_MonkeyPlayerSetRandomTarget_s) == 40);
static_assert(sizeof(actorMindGoal_MonkeyPlayerWait_s) == 32);
static_assert(sizeof(actorMindGoal_ObserveTarget_s) == 28);
static_assert(sizeof(actorMindGoal_PopDestinationPosition_s) == 28);
static_assert(sizeof(actorMindGoal_ReformAtPosition_s) == 52);
static_assert(sizeof(actorMindGoal_ReturnToSetupPosition_s) == 28);
static_assert(sizeof(actorMindGoal_ScaleActor_s) == 28);
static_assert(sizeof(actorMindGoal_SetActorPadSticks_s) == 48);
static_assert(sizeof(actorMindGoal_SetAttackState_s) == 88);
static_assert(sizeof(actorMindGoal_SetBodyFlag_s) == 76);
static_assert(sizeof(actorMindGoal_SetDestinationToPoint_s) == 40);
static_assert(sizeof(actorMindGoal_SetGoalFlag_s) == 72);
static_assert(sizeof(actorMindGoal_SetHitsEnabled_s) == 28);
static_assert(sizeof(actorMindGoal_SetNoAttackTimer_s) == 32);
static_assert(sizeof(actorMindGoal_SetPath_s) == 36);
static_assert(sizeof(actorMindGoal_SetState_s) == 88);
static_assert(sizeof(actorMindGoal_SetStateIfAnimIsAtEnd_s) == 92);
static_assert(sizeof(actorMindGoal_SetStateIfFlag_s) == 144);
static_assert(sizeof(actorMindGoal_SetStateIfFlagRnd_s) == 148);
static_assert(sizeof(actorMindGoal_ShuffleToDestination_s) == 28);
static_assert(sizeof(actorMindGoal_SimulateButtonPress_s) == 28);
static_assert(sizeof(actorMindGoal_SimulateButtonPressWithAbort_s) == 28);
static_assert(sizeof(actorMindGoal_StandIdle_s) == 28);
static_assert(sizeof(actorMindGoal_StepInDirection_s) == 48);
static_assert(sizeof(actorMindGoal_TakeOff_s) == 40);
static_assert(sizeof(actorMindGoal_TraverseClimbPole_s) == 40);
static_assert(sizeof(actorMindGoal_TurnToFaceAvatar_s) == 36);
static_assert(sizeof(actorMindGoal_TurnToFaceDestination_s) == 36);
static_assert(sizeof(actorMindGoal_TurnToFacePoint_s) == 44);
static_assert(sizeof(actorMindGoal_TurnToFaceTarget_s) == 32);
static_assert(sizeof(actorMindGoal_Wait_s) == 32);
static_assert(sizeof(actorMindGoal_WaitForFlag_s) == 76);
static_assert(sizeof(actorMindGoal_WaitForPath_s) == 32);
static_assert(sizeof(actorMindGoal_WaitForPinataBodyFlag_s) == 32);
static_assert(sizeof(actorMindGoal_WaitUntilCanAttack_s) == 28);
static_assert(sizeof(actorMindGoal_WaitUntilInputEnabled_s) == 28);
static_assert(sizeof(actorMindGoal_WalkToDestination_s) == 64);
static_assert(sizeof(actorMindGoal_WalkToDestinationIgnoreObstructions_s) == 220);
static_assert(sizeof(actorMindGoal_WalkToDestinationSurfaceAware_s) == 224);
static_assert(sizeof(actorMindGoal_WalkToPoint_s) == 72);
static_assert(sizeof(actorMindGoal_WalkToTarget_s) == 72);
static_assert(sizeof(actorMindGoal_WalkToTargetAvatar_s) == 76);
static_assert(sizeof(actorMindGoal_Worried_s) == 28);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Mind scripts
// ---------------------------------------------------------------------------------------------------------------------

// actorMindScriptGoalSettings_u: a mind script goal's settings, the extra structure of its goal type (the goal types
// the retail scripts use; a goal with no settings has none).
union actorMindScriptGoalSettings_u {
  actorMindGoal_TakeOff_Extra_s takeOff;  // GetFlying, TakeOff
  actorMindGoal_LandAtTarget_Extra_s landAtTarget;
  actorMindGoal_LandAnywhere_Extra_s landAnywhere;
  actorMindGoal_GoToStateUsingButtons_Extra_s goToStateUsingButtons;
  actorMindGoal_ClimbAround_Extra_s climbAround;
  actorMindGoal_GenerateRandomDestination_Extra_s generateRandomDestination;
  actorMindGoal_WalkToDestination_Extra_s walkToDestination;
  actorMindGoal_WaitForFlag_Extra_s waitForFlag;
  actorMindGoal_WalkToDestinationSurfaceAware_Extra_s walkToDestinationSurfaceAware;
  actorMindGoal_ClearGoalsIfExitStatus_Extra_s clearGoalsIfExitStatus;
  actorMindGoal_GetWalking_Extra_s getWalking;
  actorMindGoal_SimulateButtonPressWithAbort_Extra_s simulateButtonPressWithAbort;
  actorMindGoal_SetNoAttackTimer_Extra_s wait;  // Wait
};

// actorMindScriptGoal_s: one goal of a mind script: its goal type and its settings, `settingsBytes` of them (the
// native size of the goal type's extra structure, 0 for a goal with none), copied as they are into a new goal of the
// type after its actorMindGoal_s part, where every goal structure keeps its extra.
struct actorMindScriptGoal_s {
  uint32_t id;  // actorMindGoalId_e, never the null goal
  uint32_t settingsBytes;
  actorMindScriptGoalSettings_u settings;
};

// actorMindScriptAsset_s: a mind script asset (aid_actorgoals_<name>), the data assetManOpen gives for one
// (docs/native_install.md 10.4, Actorgoals): its goals in order, up to the asset's end goal (not kept). It is installed
// as content/actorgoals/<name>.json by the installer's actor goals converter (install/converters/actorgoals.cpp)
// and filled by the actor goals loader (assets/loaders/actorgoals.cpp); actorMindScriptBegin and
// actorMindScriptPush (actor_mind_script.cpp) add its goals to a mind.
struct actorMindScriptAsset_s {
  std::vector<actorMindScriptGoal_s> goals;
};

// The goal structures whose settings a mind script gives keep them right after their actorMindGoal_s part.
static_assert(offsetof(actorMindGoal_LandAtTarget_s, extra) == sizeof(actorMindGoal_s) && offsetof(actorMindGoal_WalkToDestinationSurfaceAware_s, extra) == sizeof(actorMindGoal_s));
static_assert(offsetof(actorMindGoal_GetFlying_s, extra) == sizeof(actorMindGoal_s) && offsetof(actorMindGoal_Wait_s, extra) == sizeof(actorMindGoal_s));

}  // namespace detip::native::actor
