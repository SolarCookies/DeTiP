// actor_mind_goal_serialise, native: the save and load of what every goal starts with, and of the settings and running
// state structures the goal types are made of (stage 1 game/actor/actor_mind/actor_mind_goal/
// actor_mind_goal_serialise.cpp; the goal types whole are in actor_mind_goal_serialise_goals.cpp).
//
// Each keeps stage 1's calls, names, node types and order. Where stage 1 drops a field's result (its enum fields) the
// LeaveSuccess calls keep the stream's success as it was. The lastWantedPosTap writes the original inlines
// (serialiseStreamWriteIntX with the tree's node made in place) are the plain write: it makes the same node.

#include <cstdint>

#include "game/actor/actor_mind/actor_mind_goal/actor_mind_goal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::actor {

// actorMindGoal_Serialise(stream, goal): what every goal starts with (20 bytes): id, initialised, PAD, time.
int32_t actorMindGoal_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_s* goal) {
  SetSize<actorMindGoal_s>(stream);
  RWIntLeaveSuccess(stream, &goal->id, "id");
  RWByte(stream, &goal->initialised, "initialised");
  RWByte(stream, &goal->PAD, "PAD");
  RWFloat(stream, &goal->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821A7DD0, actorMindGoal_Serialise);

// actorMindGoal_WalkTo_Runtime_Common_Serialise(stream, runtime): the WalkTo running state several goals share (16
// bytes): fracTopSpeed, previousStick.
int32_t actorMindGoal_WalkTo_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkTo_Runtime_Common_s* runtime) {
  SetSize<actorMindGoal_WalkTo_Runtime_Common_s>(stream);
  RWFloat(stream, &runtime->fracTopSpeed, "fracTopSpeed");
  SerialiseMember(stream, &runtime->previousStick, "previousStick", kNodeV2, 1, ml::mlV2_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821A7F50, actorMindGoal_WalkTo_Runtime_Common_Serialise);

// actorMindGoal_FlyTo_Runtime_Common_Serialise(stream, runtime): the FlyTo running state several goals share (8
// bytes): fracTopSpeed, takeOff.
int32_t actorMindGoal_FlyTo_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyTo_Runtime_Common_s* runtime) {
  SetSize<actorMindGoal_FlyTo_Runtime_Common_s>(stream);
  RWFloat(stream, &runtime->fracTopSpeed, "fracTopSpeed");
  RWBool(stream, &runtime->takeOff, "takeOff");
  return 1;
}
DETIP_NATIVE(sub_821A8068, actorMindGoal_FlyTo_Runtime_Common_Serialise);

// actorMindGoal_FlyTo_Common_Serialise(stream, common): the FlyTo settings several goals share (40 bytes):
// rndFracTopSpeed, heightAboveGround, heightTolerance, finalHeightTolerance, distTolerance, distBeforeDecel,
// descentDistFactor, verticalSpeed, urgency.
int32_t actorMindGoal_FlyTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyTo_Common_s* common) {
  SetSize<actorMindGoal_FlyTo_Common_s>(stream);
  SerialiseSubStructure(stream, &common->rndFracTopSpeed, sizeof(common->rndFracTopSpeed), "rndFracTopSpeed", [&] {
    SetSize<decltype(common->rndFracTopSpeed)>(stream);
    RWFloat(stream, &common->rndFracTopSpeed.min, "min");
    RWFloat(stream, &common->rndFracTopSpeed.max, "max");
  });
  RWFloat(stream, &common->heightAboveGround, "heightAboveGround");
  RWFloat(stream, &common->heightTolerance, "heightTolerance");
  RWFloat(stream, &common->finalHeightTolerance, "finalHeightTolerance");
  RWFloat(stream, &common->distTolerance, "distTolerance");
  RWFloat(stream, &common->distBeforeDecel, "distBeforeDecel");
  RWFloat(stream, &common->descentDistFactor, "descentDistFactor");
  RWFloat(stream, &common->verticalSpeed, "verticalSpeed");
  RWFloat(stream, &common->urgency, "urgency");
  return 1;
}
DETIP_NATIVE(sub_821A8158, actorMindGoal_FlyTo_Common_Serialise);

// actorMindGoal_GetStanding_Runtime_Common_Serialise(stream, runtime): the GetStanding running state several goals
// share (4 bytes): attempts.
int32_t actorMindGoal_GetStanding_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStanding_Runtime_Common_s* runtime) {
  SetSize<actorMindGoal_GetStanding_Runtime_Common_s>(stream);
  RWInt(stream, &runtime->attempts, "attempts");
  return 1;
}
DETIP_NATIVE(sub_821A8530, actorMindGoal_GetStanding_Runtime_Common_Serialise);

// actorMindGoal_Fly_Runtime_Common_Serialise(stream, runtime): the Fly running state several goals share (68 bytes):
// goalTimeRemaining, timer, initialised, radius, desiredHeight, heightTolerance, vertAccel, maxStickY, yawRate,
// desiredSpeedFrac, speedTolerance, desiredStick, collisionAvoidance, lastStickY, lastStickY2, lastYaw, stuckTimer.
int32_t actorMindGoal_Fly_Runtime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Fly_Runtime_Common_s* runtime) {
  SetSize<actorMindGoal_Fly_Runtime_Common_s>(stream);
  RWFloat(stream, &runtime->goalTimeRemaining, "goalTimeRemaining");
  RWFloat(stream, &runtime->timer, "timer");
  RWBool(stream, &runtime->initialised, "initialised");
  RWFloat(stream, &runtime->radius, "radius");
  RWFloat(stream, &runtime->desiredHeight, "desiredHeight");
  RWFloat(stream, &runtime->heightTolerance, "heightTolerance");
  RWFloat(stream, &runtime->vertAccel, "vertAccel");
  RWFloat(stream, &runtime->maxStickY, "maxStickY");
  RWFloat(stream, &runtime->yawRate, "yawRate");
  RWFloat(stream, &runtime->desiredSpeedFrac, "desiredSpeedFrac");
  RWFloat(stream, &runtime->speedTolerance, "speedTolerance");
  RWFloat(stream, &runtime->desiredStick, "desiredStick");
  RWInt(stream, &runtime->collisionAvoidance, "collisionAvoidance");
  RWFloat(stream, &runtime->lastStickY, "lastStickY");
  RWFloat(stream, &runtime->lastStickY2, "lastStickY2");
  RWFloat(stream, &runtime->lastYaw, "lastYaw");
  RWFloat(stream, &runtime->stuckTimer, "stuckTimer");
  return 1;
}
DETIP_NATIVE(sub_821A85C8, actorMindGoal_Fly_Runtime_Common_Serialise);

// actorMindGoal_Fly_Extra_Common_Serialise(stream, extra): the Fly settings several goals share (4 bytes): goalTime.
int32_t actorMindGoal_Fly_Extra_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Fly_Extra_Common_s* extra) {
  SetSize<actorMindGoal_Fly_Extra_Common_s>(stream);
  RWFloat(stream, &extra->goalTime, "goalTime");
  return 1;
}
DETIP_NATIVE(sub_821A8B30, actorMindGoal_Fly_Extra_Common_Serialise);

// actorMindGoal_WalkTo_Common_Serialise(stream, common): the WalkTo settings several goals share (24 bytes):
// rndFracTopSpeed, distThreshold, distBeforeDecel, urgency, ignoreUnsafeDest.
int32_t actorMindGoal_WalkTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkTo_Common_s* common) {
  SetSize<actorMindGoal_WalkTo_Common_s>(stream);
  SerialiseSubStructure(stream, &common->rndFracTopSpeed, sizeof(common->rndFracTopSpeed), "rndFracTopSpeed", [&] {
    SetSize<decltype(common->rndFracTopSpeed)>(stream);
    RWFloat(stream, &common->rndFracTopSpeed.min, "min");
    RWFloat(stream, &common->rndFracTopSpeed.max, "max");
  });
  RWFloat(stream, &common->distThreshold, "distThreshold");
  RWFloat(stream, &common->distBeforeDecel, "distBeforeDecel");
  RWFloat(stream, &common->urgency, "urgency");
  RWBool(stream, &common->ignoreUnsafeDest, "ignoreUnsafeDest");
  return 1;
}
DETIP_NATIVE(sub_821A8BC8, actorMindGoal_WalkTo_Common_Serialise);

// actorMindGoal_JumpTo_RunTime_Common_Serialise(stream, runtime): the JumpTo running state several goals share (44
// bytes): totalJumps, jumpCounter, timer, achievedFlag, setThisFlag, failureAABBmin, failureAABBmax.
int32_t actorMindGoal_JumpTo_RunTime_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpTo_RunTime_Common_s* runtime) {
  SetSize<actorMindGoal_JumpTo_RunTime_Common_s>(stream);
  RWInt(stream, &runtime->totalJumps, "totalJumps");
  RWInt(stream, &runtime->jumpCounter, "jumpCounter");
  RWFloat(stream, &runtime->timer, "timer");
  RWIntLeaveSuccess(stream, &runtime->achievedFlag, "achievedFlag");
  RWIntLeaveSuccess(stream, &runtime->setThisFlag, "setThisFlag");
  SerialiseMember(stream, &runtime->failureAABBmin, "failureAABBmin", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &runtime->failureAABBmax, "failureAABBmax", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821A8E70, actorMindGoal_JumpTo_RunTime_Common_Serialise);

// actorMindGoal_JumpTo_Common_Serialise(stream, common): the JumpTo settings several goals share (152 bytes):
// aabbDim, pauseTime, ignoreFloor, disableFailureAABB, achievedFlag, setThisFlag.
int32_t actorMindGoal_JumpTo_Common_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpTo_Common_s* common) {
  SetSize<actorMindGoal_JumpTo_Common_s>(stream);
  SerialiseMember(stream, &common->aabbDim, "aabbDim", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &common->pauseTime, "pauseTime");
  RWBool(stream, &common->ignoreFloor, "ignoreFloor");
  RWBool(stream, &common->disableFailureAABB, "disableFailureAABB");
  SerialiseMember(stream, &common->achievedFlag, "achievedFlag", kNodeBodyFlagIdDb, 1, [&] { actorBodyFlagIdDb_Serialise(stream, common->achievedFlag); });
  SerialiseMember(stream, &common->setThisFlag, "setThisFlag", kNodeBodyFlagIdDb, 1, [&] { actorBodyFlagIdDb_Serialise(stream, common->setThisFlag); });
  return 1;
}
DETIP_NATIVE(sub_821A90F8, actorMindGoal_JumpTo_Common_Serialise);

// actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise(stream, extra): the settings of an
// AvatarCamAttachedToCentreOfActors goal (40 bytes): avatar1, avatar2, firstTime, lastLookAt, reachedDest,
// lastPosition.
int32_t actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_s>(stream);
  RWPointer(stream, &extra->avatar1, "avatar1");
  RWPointer(stream, &extra->avatar2, "avatar2");
  RWBool(stream, &extra->firstTime, "firstTime");
  SerialiseMember(stream, &extra->lastLookAt, "lastLookAt", kNodeVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &extra->reachedDest, "reachedDest");
  SerialiseMember(stream, &extra->lastPosition, "lastPosition", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821A9370, actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise);

// actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise(stream, extra): the settings of an
// AvatarCamAttachedToFocalActor goal (1604 bytes): focalAvatar, firstTime, lastLookAt, lastPitchD, applyDamping,
// lookAtFilterTaps, lastLookAtTap, wantedPosFilterTaps, lastWantedPosTap, timer, blend.
int32_t actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamAttachedToFocalActor_Extra_s>(stream);
  RWPointer(stream, &extra->focalAvatar, "focalAvatar");
  RWBool(stream, &extra->firstTime, "firstTime");
  SerialiseMember(stream, &extra->lastLookAt, "lastLookAt", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &extra->lastPitchD, "lastPitchD");
  RWBool(stream, &extra->applyDamping, "applyDamping");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 64; ++i) {
    SerialiseMember(stream, &extra->lookAtFilterTaps[i], "lookAtFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &extra->lastLookAtTap, "lastLookAtTap");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 64; ++i) {
    SerialiseMember(stream, &extra->wantedPosFilterTaps[i], "wantedPosFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  // The original inlines the write (serialiseStreamWriteIntX); it makes the same node.
  RWInt(stream, &extra->lastWantedPosTap, "lastWantedPosTap");
  RWFloat(stream, &extra->timer, "timer");
  SerialiseSubStructure(stream, &extra->blend, sizeof(extra->blend), "blend", [&] {
    SetSize<decltype(extra->blend)>(stream);
    SerialiseMember(stream, &extra->blend.fromLookAt, "fromLookAt", kNodeVec, 1, ml::mlVec_Serialise);
    SerialiseMember(stream, &extra->blend.fromPos, "fromPos", kNodeVec, 1, ml::mlVec_Serialise);
    RWFloat(stream, &extra->blend.time, "time");
  });
  return 1;
}
DETIP_NATIVE(sub_821A9568, actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise);

// actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise(stream, extra): the settings of an AvatarCamAttachedToHead
// goal (8 bytes): avatar, cameraInPosition.
int32_t actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamAttachedToHead_Extra_s>(stream);
  RWPointer(stream, &extra->avatar, "avatar");
  RWBool(stream, &extra->cameraInPosition, "cameraInPosition");
  return 1;
}
DETIP_NATIVE(sub_821A9B70, actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise);

// actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise(stream, runtime): the running state of an
// AvatarCamAttachedToHead goal (4 bytes): blend.
int32_t actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_Runtime_s* runtime) {
  SetSize<actorMindGoal_AvatarCamAttachedToHead_Runtime_s>(stream);
  RWFloat(stream, &runtime->blend, "blend");
  return 1;
}
DETIP_NATIVE(sub_821A9C30, actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise);

// actorMindGoal_AvatarCamBoundedCam_Extra_Serialise(stream, extra): the settings of an AvatarCamBoundedCam goal (808
// bytes): focalAvatar, origCamPos, topLeftBound, bottomRightBound, lookAtFilterTaps, lastLookAtTap,
// wantedPosFilterTaps, lastWantedPosTap.
int32_t actorMindGoal_AvatarCamBoundedCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBoundedCam_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamBoundedCam_Extra_s>(stream);
  RWPointer(stream, &extra->focalAvatar, "focalAvatar");
  SerialiseMember(stream, &extra->origCamPos, "origCamPos", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->topLeftBound, "topLeftBound", kNodeV2, 1, ml::mlV2_Serialise);
  SerialiseMember(stream, &extra->bottomRightBound, "bottomRightBound", kNodeV2, 1, ml::mlV2_Serialise);
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 32; ++i) {
    SerialiseMember(stream, &extra->lookAtFilterTaps[i], "lookAtFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &extra->lastLookAtTap, "lastLookAtTap");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 32; ++i) {
    SerialiseMember(stream, &extra->wantedPosFilterTaps[i], "wantedPosFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  // The original inlines the write (serialiseStreamWriteIntX); it makes the same node.
  RWInt(stream, &extra->lastWantedPosTap, "lastWantedPosTap");
  return 1;
}
DETIP_NATIVE(sub_821A9CC8, actorMindGoal_AvatarCamBoundedCam_Extra_Serialise);

// actorMindGoal_AvatarCamFight_Extra_Serialise(stream, extra): the settings of an AvatarCamFight goal (808 bytes):
// avatar1, avatar2, timer, firstTime, topLeftBound, bottomRightBound, lookAtFilterTaps, lastLookAtTap,
// wantedPosFilterTaps, lastWantedPosTap.
int32_t actorMindGoal_AvatarCamFight_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFight_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamFight_Extra_s>(stream);
  RWPointer(stream, &extra->avatar1, "avatar1");
  RWPointer(stream, &extra->avatar2, "avatar2");
  RWFloat(stream, &extra->timer, "timer");
  RWBool(stream, &extra->firstTime, "firstTime");
  SerialiseMember(stream, &extra->topLeftBound, "topLeftBound", kNodeV2, 1, ml::mlV2_Serialise);
  SerialiseMember(stream, &extra->bottomRightBound, "bottomRightBound", kNodeV2, 1, ml::mlV2_Serialise);
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 32; ++i) {
    SerialiseMember(stream, &extra->lookAtFilterTaps[i], "lookAtFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &extra->lastLookAtTap, "lastLookAtTap");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 32; ++i) {
    SerialiseMember(stream, &extra->wantedPosFilterTaps[i], "wantedPosFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  // The original inlines the write (serialiseStreamWriteIntX); it makes the same node.
  RWInt(stream, &extra->lastWantedPosTap, "lastWantedPosTap");
  return 1;
}
DETIP_NATIVE(sub_821AA0C0, actorMindGoal_AvatarCamFight_Extra_Serialise);

// actorMindGoal_AvatarCamCouchSocial_Extra_Serialise(stream, extra): the settings of an AvatarCamCouchSocial goal
// (84 bytes): firstTime, cursorLocal, cursorCouch, timer, blend.
int32_t actorMindGoal_AvatarCamCouchSocial_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamCouchSocial_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamCouchSocial_Extra_s>(stream);
  RWBool(stream, &extra->firstTime, "firstTime");
  RWPointer(stream, &extra->cursorLocal, "cursorLocal");
  RWPointer(stream, &extra->cursorCouch, "cursorCouch");
  RWFloat(stream, &extra->timer, "timer");
  SerialiseSubStructure(stream, &extra->blend, sizeof(extra->blend), "blend", [&] {
    SetSize<decltype(extra->blend)>(stream);
    SerialiseMember(stream, &extra->blend.fromLookAt, "fromLookAt", kNodeVec, 1, ml::mlVec_Serialise);
    SerialiseMember(stream, &extra->blend.fromPos, "fromPos", kNodeVec, 1, ml::mlVec_Serialise);
    RWFloat(stream, &extra->blend.time, "time");
  });
  return 1;
}
DETIP_NATIVE(sub_821AA4F8, actorMindGoal_AvatarCamCouchSocial_Extra_Serialise);

// actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise(stream, extra): the settings of an
// AvatarCamSpinningAroundFocalActor goal (40 bytes): focalAvatar, firstTime, blendToStart, lastLookAt, spinRight,
// lastPosition.
int32_t actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_s>(stream);
  RWPointer(stream, &extra->focalAvatar, "focalAvatar");
  RWBool(stream, &extra->firstTime, "firstTime");
  RWBool(stream, &extra->blendToStart, "blendToStart");
  SerialiseMember(stream, &extra->lastLookAt, "lastLookAt", kNodeVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &extra->spinRight, "spinRight");
  SerialiseMember(stream, &extra->lastPosition, "lastPosition", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AA7E0, actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise);

// actorMindGoal_AvatarCamTotemCam_Extra_Serialise(stream, extra): the settings of an AvatarCamTotemCam goal (216
// bytes): focalAvatar, firstTime, focusedOnHead, adjustHeight, lookAtFilterTaps, lastLookAtTap, wantedPosFilterTaps,
// lastWantedPosTap.
int32_t actorMindGoal_AvatarCamTotemCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamTotemCam_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamTotemCam_Extra_s>(stream);
  RWPointer(stream, &extra->focalAvatar, "focalAvatar");
  RWBool(stream, &extra->firstTime, "firstTime");
  RWBool(stream, &extra->focusedOnHead, "focusedOnHead");
  RWBool(stream, &extra->adjustHeight, "adjustHeight");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 8; ++i) {
    SerialiseMember(stream, &extra->lookAtFilterTaps[i], "lookAtFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &extra->lastLookAtTap, "lastLookAtTap");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 8; ++i) {
    SerialiseMember(stream, &extra->wantedPosFilterTaps[i], "wantedPosFilterTaps", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  // The original inlines the write (serialiseStreamWriteIntX); it makes the same node.
  RWInt(stream, &extra->lastWantedPosTap, "lastWantedPosTap");
  return 1;
}
DETIP_NATIVE(sub_821AAA30, actorMindGoal_AvatarCamTotemCam_Extra_Serialise);

// actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise(stream, extra): the settings of an AvatarCamBouncerBoardCam
// goal (88 bytes): focalAvatar, direction, speed, progress, lookAtPositions, wantedPositions.
int32_t actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBouncerBoardCam_Extra_s* extra) {
  SetSize<actorMindGoal_AvatarCamBouncerBoardCam_Extra_s>(stream);
  RWPointer(stream, &extra->focalAvatar, "focalAvatar");
  RWInt(stream, &extra->direction, "direction");
  RWInt(stream, &extra->speed, "speed");
  RWInt(stream, &extra->progress, "progress");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 3; ++i) {
    SerialiseMember(stream, &extra->lookAtPositions[i], "lookAtPositions", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 3; ++i) {
    SerialiseMember(stream, &extra->wantedPositions[i], "wantedPositions", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821AADB8, actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise);

// actorMindGoal_BeginScript_Extra_Serialise(stream, extra): the settings of a BeginScript goal (48 bytes):
// scriptLabel.
int32_t actorMindGoal_BeginScript_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_BeginScript_Extra_s* extra) {
  SetSize<actorMindGoal_BeginScript_Extra_s>(stream);
  RWString(stream, extra->scriptLabel, 48, "scriptLabel");
  return 1;
}
DETIP_NATIVE(sub_821AB018, actorMindGoal_BeginScript_Extra_Serialise);

// actorMindGoal_CalloutExec_Extra_Serialise(stream, extra): the settings of a CalloutExec goal (64 bytes):
// calloutId.
int32_t actorMindGoal_CalloutExec_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CalloutExec_Extra_s* extra) {
  SetSize<actorMindGoal_CalloutExec_Extra_s>(stream);
  RWString(stream, extra->calloutId, 64, "calloutId");
  return 1;
}
DETIP_NATIVE(sub_821AB070, actorMindGoal_CalloutExec_Extra_Serialise);

// actorMindGoal_CameraShot_Extra_Serialise(stream, extra): the settings of a CameraShot goal (80 bytes):
// startingPosition, midPoint, requiredPosition, startingRotation, midRotation, requiredRotation, spliceT,
// timePeriod.
int32_t actorMindGoal_CameraShot_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_Extra_s* extra) {
  SetSize<actorMindGoal_CameraShot_Extra_s>(stream);
  SerialiseMember(stream, &extra->startingPosition, "startingPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->midPoint, "midPoint", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->requiredPosition, "requiredPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->startingRotation, "startingRotation", kNodeRot, 1, ml::mlRot_Serialise);
  SerialiseMember(stream, &extra->midRotation, "midRotation", kNodeRot, 1, ml::mlRot_Serialise);
  SerialiseMember(stream, &extra->requiredRotation, "requiredRotation", kNodeRot, 1, ml::mlRot_Serialise);
  RWFloat(stream, &extra->spliceT, "spliceT");
  RWFloat(stream, &extra->timePeriod, "timePeriod");
  return 1;
}
DETIP_NATIVE(sub_821AB0C8, actorMindGoal_CameraShot_Extra_Serialise);

// actorMindGoal_CameraShot_Runtime_Serialise(stream, runtime): the running state of a CameraShot goal (4 bytes):
// time.
int32_t actorMindGoal_CameraShot_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_Runtime_s* runtime) {
  SetSize<actorMindGoal_CameraShot_Runtime_s>(stream);
  RWFloat(stream, &runtime->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821AB450, actorMindGoal_CameraShot_Runtime_Serialise);

// actorMindGoal_CelebrateIfFlag_Extra_Serialise(stream, extra): the settings of a CelebrateIfFlag goal (52 bytes):
// flag, probability.
int32_t actorMindGoal_CelebrateIfFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CelebrateIfFlag_Extra_s* extra) {
  SetSize<actorMindGoal_CelebrateIfFlag_Extra_s>(stream);
  RWString(stream, extra->flag, 48, "flag");
  RWFloat(stream, &extra->probability, "probability");
  return 1;
}
DETIP_NATIVE(sub_821AB4E8, actorMindGoal_CelebrateIfFlag_Extra_Serialise);

// actorMindGoal_ClearGoals_Extra_Serialise(stream, extra): the settings of a ClearGoals goal (4 bytes):
// probOfClearing.
int32_t actorMindGoal_ClearGoals_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoals_Extra_s* extra) {
  SetSize<actorMindGoal_ClearGoals_Extra_s>(stream);
  RWFloat(stream, &extra->probOfClearing, "probOfClearing");
  return 1;
}
DETIP_NATIVE(sub_821AB5B0, actorMindGoal_ClearGoals_Extra_Serialise);

// actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise(stream, extra): the settings of a ClearGoalsIfExitStatus goal
// (4 bytes): exitStatus.
int32_t actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfExitStatus_Extra_s* extra) {
  SetSize<actorMindGoal_ClearGoalsIfExitStatus_Extra_s>(stream);
  RWIntLeaveSuccess(stream, &extra->exitStatus, "exitStatus");
  return 1;
}
DETIP_NATIVE(sub_821AB648, actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise);

// actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise(stream, extra): the settings of a
// ClearGoalsIfFarFromTarget goal (8 bytes): threshold, includeReach.
int32_t actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s* extra) {
  SetSize<actorMindGoal_ClearGoalsIfFarFromTarget_Extra_s>(stream);
  RWFloat(stream, &extra->threshold, "threshold");
  RWBool(stream, &extra->includeReach, "includeReach");
  return 1;
}
DETIP_NATIVE(sub_821AB6D0, actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise);

// actorMindGoal_ClimbAround_Extra_Serialise(stream, extra): the settings of a ClimbAround goal (20 bytes):
// direction, postEscapeDirection, desiredNode, stopMinTime, stopMaxTime.
int32_t actorMindGoal_ClimbAround_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_Extra_s* extra) {
  SetSize<actorMindGoal_ClimbAround_Extra_s>(stream);
  RWIntLeaveSuccess(stream, &extra->direction, "direction");
  RWIntLeaveSuccess(stream, &extra->postEscapeDirection, "postEscapeDirection");
  RWInt(stream, &extra->desiredNode, "desiredNode");
  RWFloat(stream, &extra->stopMinTime, "stopMinTime");
  RWFloat(stream, &extra->stopMaxTime, "stopMaxTime");
  return 1;
}
DETIP_NATIVE(sub_821AB7C0, actorMindGoal_ClimbAround_Extra_Serialise);

// actorMindGoal_ClimbAround_Runtime_Serialise(stream, runtime): the running state of a ClimbAround goal (24 bytes):
// stopTimer, pauseCountdown, deflectStuckTimer, trappedTimer, escapeCollisionNode, collisionFree.
int32_t actorMindGoal_ClimbAround_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_Runtime_s* runtime) {
  SetSize<actorMindGoal_ClimbAround_Runtime_s>(stream);
  RWFloat(stream, &runtime->stopTimer, "stopTimer");
  RWFloat(stream, &runtime->pauseCountdown, "pauseCountdown");
  RWFloat(stream, &runtime->deflectStuckTimer, "deflectStuckTimer");
  RWFloat(stream, &runtime->trappedTimer, "trappedTimer");
  RWInt(stream, &runtime->escapeCollisionNode, "escapeCollisionNode");
  RWBool(stream, &runtime->collisionFree, "collisionFree");
  return 1;
}
DETIP_NATIVE(sub_821AB980, actorMindGoal_ClimbAround_Runtime_Serialise);

// actorMindGoal_Evade_Extra_Serialise(stream, extra): the settings of an Evade goal (20 bytes): distAheadMin,
// distAheadMax, safeDistanceMin, safeDistanceMax, speedFraction.
int32_t actorMindGoal_Evade_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_Extra_s* extra) {
  SetSize<actorMindGoal_Evade_Extra_s>(stream);
  RWFloat(stream, &extra->distAheadMin, "distAheadMin");
  RWFloat(stream, &extra->distAheadMax, "distAheadMax");
  RWFloat(stream, &extra->safeDistanceMin, "safeDistanceMin");
  RWFloat(stream, &extra->safeDistanceMax, "safeDistanceMax");
  RWFloat(stream, &extra->speedFraction, "speedFraction");
  return 1;
}
DETIP_NATIVE(sub_821ABBA0, actorMindGoal_Evade_Extra_Serialise);

// actorMindGoal_Evade_Runtime_Serialise(stream, runtime): the running state of an Evade goal (28 bytes): walkTo,
// safeDistance, lastAngle, timer.
int32_t actorMindGoal_Evade_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_Runtime_s* runtime) {
  SetSize<actorMindGoal_Evade_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->walkTo, "walkTo", 14104, 1, actorMindGoal_WalkTo_Runtime_Common_Serialise);
  RWFloat(stream, &runtime->safeDistance, "safeDistance");
  RWFloat(stream, &runtime->lastAngle, "lastAngle");
  RWFloat(stream, &runtime->timer, "timer");
  return 1;
}
DETIP_NATIVE(sub_821ABD78, actorMindGoal_Evade_Runtime_Serialise);

// actorMindGoal_EvadeFly_Extra_Serialise(stream, extra): the settings of an EvadeFly goal (32 bytes):
// heightAboveGround, heightTolerance, distAheadMin, distAheadMax, safeDistanceMin, safeDistanceMax, speedFraction,
// verticalSpeed.
int32_t actorMindGoal_EvadeFly_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_Extra_s* extra) {
  SetSize<actorMindGoal_EvadeFly_Extra_s>(stream);
  RWFloat(stream, &extra->heightAboveGround, "heightAboveGround");
  RWFloat(stream, &extra->heightTolerance, "heightTolerance");
  RWFloat(stream, &extra->distAheadMin, "distAheadMin");
  RWFloat(stream, &extra->distAheadMax, "distAheadMax");
  RWFloat(stream, &extra->safeDistanceMin, "safeDistanceMin");
  RWFloat(stream, &extra->safeDistanceMax, "safeDistanceMax");
  RWFloat(stream, &extra->speedFraction, "speedFraction");
  RWFloat(stream, &extra->verticalSpeed, "verticalSpeed");
  return 1;
}
DETIP_NATIVE(sub_821ABF28, actorMindGoal_EvadeFly_Extra_Serialise);

// actorMindGoal_EvadeFly_Runtime_Serialise(stream, runtime): the running state of an EvadeFly goal (20 bytes):
// flyTo, safeDistance, lastAngle, timer.
int32_t actorMindGoal_EvadeFly_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_Runtime_s* runtime) {
  SetSize<actorMindGoal_EvadeFly_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->flyTo, "flyTo", 14105, 1, actorMindGoal_FlyTo_Runtime_Common_Serialise);
  RWFloat(stream, &runtime->safeDistance, "safeDistance");
  RWFloat(stream, &runtime->lastAngle, "lastAngle");
  RWFloat(stream, &runtime->timer, "timer");
  return 1;
}
DETIP_NATIVE(sub_821AC1E0, actorMindGoal_EvadeFly_Runtime_Serialise);

// actorMindGoal_FlyAround_Extra_Serialise(stream, extra): the settings of a FlyAround goal (12 bytes): _common,
// type, flyRegion.
int32_t actorMindGoal_FlyAround_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_Extra_s* extra) {
  SetSize<actorMindGoal_FlyAround_Extra_s>(stream);
  SerialiseMember(stream, &extra->_common, "_common", 14109, 1, actorMindGoal_Fly_Extra_Common_Serialise);
  RWIntLeaveSuccess(stream, &extra->type, "type");
  RWIntLeaveSuccess(stream, &extra->flyRegion, "flyRegion");
  return 1;
}
DETIP_NATIVE(sub_821AC390, actorMindGoal_FlyAround_Extra_Serialise);

// actorMindGoal_FlyAround_Runtime_Serialise(stream, runtime): the running state of a FlyAround goal (92 bytes):
// _common, type, takeOff, flyRegion, _birdProofFenceContactMonitor.
int32_t actorMindGoal_FlyAround_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_Runtime_s* runtime) {
  SetSize<actorMindGoal_FlyAround_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->_common, "_common", 14107, 1, actorMindGoal_Fly_Runtime_Common_Serialise);
  RWIntLeaveSuccess(stream, &runtime->type, "type");
  RWBool(stream, &runtime->takeOff, "takeOff");
  RWInt(stream, &runtime->flyRegion, "flyRegion");
  SerialiseSubStructure(stream, &runtime->_birdProofFenceContactMonitor, sizeof(runtime->_birdProofFenceContactMonitor), "_birdProofFenceContactMonitor", [&] {
    SetSize<decltype(runtime->_birdProofFenceContactMonitor)>(stream);
    RWFloat(stream, &runtime->_birdProofFenceContactMonitor.windowOfOpportunityTimer, "windowOfOpportunityTimer");
    RWFloat(stream, &runtime->_birdProofFenceContactMonitor.immunityTimer, "immunityTimer");
    RWInt(stream, &runtime->_birdProofFenceContactMonitor.recentContactsCount, "recentContactsCount");
  });
  return 1;
}
DETIP_NATIVE(sub_821AC4D0, actorMindGoal_FlyAround_Runtime_Serialise);

// actorMindGoal_FlyToDestination_Extra_Serialise(stream, extra): the settings of a FlyToDestination goal (32 bytes):
// _landAtTarget.
int32_t actorMindGoal_FlyToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestination_Extra_s* extra) {
  SetSize<actorMindGoal_FlyToDestination_Extra_s>(stream);
  SerialiseMember(stream, &extra->_landAtTarget, "_landAtTarget", 14202, 1, actorMindGoal_LandAtTarget_Extra_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AC7E0, actorMindGoal_FlyToDestination_Extra_Serialise);

// actorMindGoal_LandAtPoint_Runtime_Serialise(stream, runtime): the running state of a LandAtPoint goal (100 bytes):
// _landAtTarget, pointHandle.
//
// Retail quirk: the circle target's handle is saved as a plain int, the saving run's address, which means nothing once
// loaded. Natively the word written is the handle's low 32 bits, and a load leaves the goal without a circle.
int32_t actorMindGoal_LandAtPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_Runtime_s* runtime) {
  SetSize<actorMindGoal_LandAtPoint_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->_landAtTarget, "_landAtTarget", 14203, 1, actorMindGoal_LandAtTarget_Runtime_Serialise);
  int32_t pointWord = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(runtime->pointHandle.get())));
  RWInt(stream, &pointWord, "pointHandle");
  if (stream->streamType == serialise::kStreamRead || stream->streamType == serialise::kStreamReadStub) {
    runtime->pointHandle = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_821AC8A8, actorMindGoal_LandAtPoint_Runtime_Serialise);

// actorMindGoal_FlyToDestinationWithLand_Extra_Serialise(stream, extra): the settings of a FlyToDestinationWithLand
// goal (40 bytes): flyTo.
int32_t actorMindGoal_FlyToDestinationWithLand_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_Extra_s* extra) {
  SetSize<actorMindGoal_FlyToDestinationWithLand_Extra_s>(stream);
  SerialiseMember(stream, &extra->flyTo, "flyTo", 14106, 1, actorMindGoal_FlyTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AC9C0, actorMindGoal_FlyToDestinationWithLand_Extra_Serialise);

// actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise(stream, runtime): the running state of a
// FlyToDestinationWithLand goal (36 bytes): flyTo, landFromPos, landDirection, hoverLand.
int32_t actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_Runtime_s* runtime) {
  SetSize<actorMindGoal_FlyToDestinationWithLand_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->flyTo, "flyTo", 14105, 1, actorMindGoal_FlyTo_Runtime_Common_Serialise);
  SerialiseMember(stream, &runtime->landFromPos, "landFromPos", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &runtime->landDirection, "landDirection", kNodeVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &runtime->hoverLand, "hoverLand");
  return 1;
}
DETIP_NATIVE(sub_821ACA88, actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise);

// actorMindGoal_FlyToPoint_Extra_Serialise(stream, extra): the settings of a FlyToPoint goal (52 bytes):
// targetPosition, flyTo.
int32_t actorMindGoal_FlyToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_Extra_s* extra) {
  SetSize<actorMindGoal_FlyToPoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->flyTo, "flyTo", 14106, 1, actorMindGoal_FlyTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ACC70, actorMindGoal_FlyToPoint_Extra_Serialise);

// actorMindGoal_FlyToPointWithDirection_Extra_Serialise(stream, extra): the settings of a FlyToPointWithDirection
// goal (64 bytes): targetPosition, direction, flyTo.
int32_t actorMindGoal_FlyToPointWithDirection_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_Extra_s* extra) {
  SetSize<actorMindGoal_FlyToPointWithDirection_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->direction, "direction", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->flyTo, "flyTo", 14106, 1, actorMindGoal_FlyTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ACD90, actorMindGoal_FlyToPointWithDirection_Extra_Serialise);

// actorMindGoal_FlyToPointWithDirection_Runtime_Serialise(stream, runtime): the running state of a
// FlyToPointWithDirection goal (52 bytes): flyTo, radius, circleCentre, approachPoint, distTolerance.
int32_t actorMindGoal_FlyToPointWithDirection_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_Runtime_s* runtime) {
  SetSize<actorMindGoal_FlyToPointWithDirection_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->flyTo, "flyTo", 14105, 1, actorMindGoal_FlyTo_Runtime_Common_Serialise);
  RWFloat(stream, &runtime->radius, "radius");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < 2; ++i) {
    SerialiseMember(stream, &runtime->circleCentre[i], "circleCentre", kNodeVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  SerialiseMember(stream, &runtime->approachPoint, "approachPoint", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &runtime->distTolerance, "distTolerance");
  return 1;
}
DETIP_NATIVE(sub_821ACF20, actorMindGoal_FlyToPointWithDirection_Runtime_Serialise);

// actorMindGoal_FlyToTarget_Extra_Serialise(stream, extra): the settings of a FlyToTarget goal (52 bytes): flyTo,
// predictAheadTime, continueIfCannotAttack, waitIfTargetDisabled.
int32_t actorMindGoal_FlyToTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToTarget_Extra_s* extra) {
  SetSize<actorMindGoal_FlyToTarget_Extra_s>(stream);
  SerialiseMember(stream, &extra->flyTo, "flyTo", 14106, 1, actorMindGoal_FlyTo_Common_Serialise);
  RWFloat(stream, &extra->predictAheadTime, "predictAheadTime");
  RWBool(stream, &extra->continueIfCannotAttack, "continueIfCannotAttack");
  RWBool(stream, &extra->waitIfTargetDisabled, "waitIfTargetDisabled");
  return 1;
}
DETIP_NATIVE(sub_821AD178, actorMindGoal_FlyToTarget_Extra_Serialise);

// actorMindGoal_FlyToPoint_Runtime_Serialise(stream, runtime): the running state of a FlyToPoint goal (8 bytes):
// flyTo.
int32_t actorMindGoal_FlyToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_Runtime_s* runtime) {
  SetSize<actorMindGoal_FlyToPoint_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->flyTo, "flyTo", 14105, 1, actorMindGoal_FlyTo_Runtime_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AD328, actorMindGoal_FlyToPoint_Runtime_Serialise);

// actorMindGoal_FollowFocalActor_Extra_Serialise(stream, extra): the settings of a FollowFocalActor goal (4 bytes):
// overhead.
int32_t actorMindGoal_FollowFocalActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FollowFocalActor_Extra_s* extra) {
  SetSize<actorMindGoal_FollowFocalActor_Extra_s>(stream);
  RWBool(stream, &extra->overhead, "overhead");
  return 1;
}
DETIP_NATIVE(sub_821AD3F0, actorMindGoal_FollowFocalActor_Extra_Serialise);

// actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise(stream, extra): the settings of a
// GenerateRandomDestinationInFront goal (16 bytes): yawVariation, distAheadMin, distAheadMax, angleStep.
int32_t actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestinationInFront_Extra_s* extra) {
  SetSize<actorMindGoal_GenerateRandomDestinationInFront_Extra_s>(stream);
  RWFloat(stream, &extra->yawVariation, "yawVariation");
  RWFloat(stream, &extra->distAheadMin, "distAheadMin");
  RWFloat(stream, &extra->distAheadMax, "distAheadMax");
  RWFloat(stream, &extra->angleStep, "angleStep");
  return 1;
}
DETIP_NATIVE(sub_821AD488, actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise);

// actorMindGoal_GenerateLandTarget_Extra_Serialise(stream, extra): the settings of a GenerateLandTarget goal (16
// bytes): maxHeight, filterType, cosAngleTolerance.
int32_t actorMindGoal_GenerateLandTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_Extra_s* extra) {
  SetSize<actorMindGoal_GenerateLandTarget_Extra_s>(stream);
  RWFloat(stream, &extra->maxHeight, "maxHeight");
  ds::dsHandleRefSerialise(stream, &extra->handle);
  RWIntLeaveSuccess(stream, &extra->filterType, "filterType");
  RWFloat(stream, &extra->cosAngleTolerance, "cosAngleTolerance");
  return 1;
}
DETIP_NATIVE(sub_821AD610, actorMindGoal_GenerateLandTarget_Extra_Serialise);

// actorMindGoal_GenerateLandTarget_Runtime_Serialise(stream, runtime): the running state of a GenerateLandTarget
// goal (4 bytes): dummy.
int32_t actorMindGoal_GenerateLandTarget_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_Runtime_s* runtime) {
  SetSize<actorMindGoal_GenerateLandTarget_Runtime_s>(stream);
  RWInt(stream, &runtime->dummy, "dummy");
  return 1;
}
DETIP_NATIVE(sub_821AD750, actorMindGoal_GenerateLandTarget_Runtime_Serialise);

// actorMindGoal_GenerateRandomDestination_Extra_Serialise(stream, extra): the settings of a
// GenerateRandomDestination goal (12 bytes): distMin, distMax, relativeToSetupPosition.
int32_t actorMindGoal_GenerateRandomDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestination_Extra_s* extra) {
  SetSize<actorMindGoal_GenerateRandomDestination_Extra_s>(stream);
  RWFloat(stream, &extra->distMin, "distMin");
  RWFloat(stream, &extra->distMax, "distMax");
  RWBool(stream, &extra->relativeToSetupPosition, "relativeToSetupPosition");
  return 1;
}
DETIP_NATIVE(sub_821AD7E8, actorMindGoal_GenerateRandomDestination_Extra_Serialise);

// actorMindGoal_TakeOff_Extra_Serialise(stream, extra): the settings of a TakeOff goal (4 bytes): getFlyingQuick.
int32_t actorMindGoal_TakeOff_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_Extra_s* extra) {
  SetSize<actorMindGoal_TakeOff_Extra_s>(stream);
  RWBool(stream, &extra->getFlyingQuick, "getFlyingQuick");
  return 1;
}
DETIP_NATIVE(sub_821AD928, actorMindGoal_TakeOff_Extra_Serialise);

// actorMindGoal_GetFlying_Runtime_Serialise(stream, runtime): the running state of a GetFlying goal (8 bytes):
// attempts, addedTakeOffGoal.
int32_t actorMindGoal_GetFlying_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetFlying_Runtime_s* runtime) {
  SetSize<actorMindGoal_GetFlying_Runtime_s>(stream);
  RWInt(stream, &runtime->attempts, "attempts");
  RWBool(stream, &runtime->addedTakeOffGoal, "addedTakeOffGoal");
  return 1;
}
DETIP_NATIVE(sub_821AD9C0, actorMindGoal_GetFlying_Runtime_Serialise);

// actorMindGoal_GetWalking_Runtime_Serialise(stream, runtime): the running state of a GetWalking goal (4 bytes):
// _common.
int32_t actorMindGoal_GetWalking_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_Runtime_s* runtime) {
  SetSize<actorMindGoal_GetWalking_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->_common, "_common", 14108, 1, actorMindGoal_GetStanding_Runtime_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ADAB0, actorMindGoal_GetWalking_Runtime_Serialise);

// actorMindGoal_GetWalking_Extra_Serialise(stream, extra): the settings of a GetWalking goal (8 bytes): allowTiptoe,
// getWalkingQuick.
int32_t actorMindGoal_GetWalking_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_Extra_s* extra) {
  SetSize<actorMindGoal_GetWalking_Extra_s>(stream);
  RWBool(stream, &extra->allowTiptoe, "allowTiptoe");
  RWBool(stream, &extra->getWalkingQuick, "getWalkingQuick");
  return 1;
}
DETIP_NATIVE(sub_821ADB70, actorMindGoal_GetWalking_Extra_Serialise);

// actorMindGoal_GoToStateUsingButtons_Extra_Serialise(stream, extra): the settings of a GoToStateUsingButtons goal
// (64 bytes): transitionDb.
int32_t actorMindGoal_GoToStateUsingButtons_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GoToStateUsingButtons_Extra_s* extra) {
  SetSize<actorMindGoal_GoToStateUsingButtons_Extra_s>(stream);
  SerialiseMember(stream, &extra->transitionDb, "transitionDb", kNodeTransitionDb, 1, [&] { support::supportPinataActorStateTransitionDb_Serialise(stream, extra->transitionDb); });
  return 1;
}
DETIP_NATIVE(sub_821ADC60, actorMindGoal_GoToStateUsingButtons_Extra_Serialise);

// actorMindGoal_JumpToDestinationPosition_Extra_Serialise(stream, extra): the settings of a
// JumpToDestinationPosition goal (152 bytes): common.
int32_t actorMindGoal_JumpToDestinationPosition_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToDestinationPosition_Extra_s* extra) {
  SetSize<actorMindGoal_JumpToDestinationPosition_Extra_s>(stream);
  SerialiseMember(stream, &extra->common, "common", 14111, 1, actorMindGoal_JumpTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ADD28, actorMindGoal_JumpToDestinationPosition_Extra_Serialise);

// actorMindGoal_JumpToPoint_Runtime_Serialise(stream, runtime): the running state of a JumpToPoint goal (44 bytes):
// common.
int32_t actorMindGoal_JumpToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_Runtime_s* runtime) {
  SetSize<actorMindGoal_JumpToPoint_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->common, "common", 14110, 1, actorMindGoal_JumpTo_RunTime_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ADDF0, actorMindGoal_JumpToPoint_Runtime_Serialise);

// actorMindGoal_JumpToPoint_Extra_Serialise(stream, extra): the settings of a JumpToPoint goal (164 bytes): common,
// point.
int32_t actorMindGoal_JumpToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_Extra_s* extra) {
  SetSize<actorMindGoal_JumpToPoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->common, "common", 14111, 1, actorMindGoal_JumpTo_Common_Serialise);
  SerialiseMember(stream, &extra->point, "point", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821ADEB8, actorMindGoal_JumpToPoint_Extra_Serialise);

// actorMindGoal_LandAnywhere_Extra_Serialise(stream, extra): the settings of a LandAnywhere goal (24 bytes):
// _common, timeOutTimer, runOnlyIfLastGoalFailed, canLandOnReluctantSurface.
int32_t actorMindGoal_LandAnywhere_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_Extra_s* extra) {
  SetSize<actorMindGoal_LandAnywhere_Extra_s>(stream);
  SerialiseMember(stream, &extra->_common, "_common", 14158, 1, actorMindGoal_FlyAround_Extra_Serialise);
  RWFloat(stream, &extra->timeOutTimer, "timeOutTimer");
  RWBool(stream, &extra->runOnlyIfLastGoalFailed, "runOnlyIfLastGoalFailed");
  RWBool(stream, &extra->canLandOnReluctantSurface, "canLandOnReluctantSurface");
  return 1;
}
DETIP_NATIVE(sub_821ADFD8, actorMindGoal_LandAnywhere_Extra_Serialise);

// actorMindGoal_LandAnywhere_Runtime_Serialise(stream, runtime): the running state of a LandAnywhere goal (104
// bytes): _common, timeOutTimer, wasPreparedToCrossReluctant, wasBirdProofFenceInTheWay.
int32_t actorMindGoal_LandAnywhere_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_Runtime_s* runtime) {
  SetSize<actorMindGoal_LandAnywhere_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->_common, "_common", 14159, 1, actorMindGoal_FlyAround_Runtime_Serialise);
  RWFloat(stream, &runtime->timeOutTimer, "timeOutTimer");
  RWBool(stream, &runtime->wasPreparedToCrossReluctant, "wasPreparedToCrossReluctant");
  RWBool(stream, &runtime->wasBirdProofFenceInTheWay, "wasBirdProofFenceInTheWay");
  return 1;
}
DETIP_NATIVE(sub_821AE188, actorMindGoal_LandAnywhere_Runtime_Serialise);

// actorMindGoal_LandAtPoint_Extra_Serialise(stream, extra): the settings of a LandAtPoint goal (48 bytes):
// _landAtTarget, pos, useDestinationPtr.
int32_t actorMindGoal_LandAtPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_Extra_s* extra) {
  SetSize<actorMindGoal_LandAtPoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->_landAtTarget, "_landAtTarget", 14202, 1, actorMindGoal_LandAtTarget_Extra_Serialise);
  SerialiseMember(stream, &extra->pos, "pos", kNodeVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &extra->useDestinationPtr, "useDestinationPtr");
  return 1;
}
DETIP_NATIVE(sub_821AE338, actorMindGoal_LandAtPoint_Extra_Serialise);

// actorMindGoal_LandAtTarget_Extra_Serialise(stream, extra): the settings of a LandAtTarget goal (32 bytes):
// _common, filterType, timeOutTimer, cosAngleTolerance, noLand.
int32_t actorMindGoal_LandAtTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_Extra_s* extra) {
  SetSize<actorMindGoal_LandAtTarget_Extra_s>(stream);
  SerialiseMember(stream, &extra->_common, "_common", 14158, 1, actorMindGoal_FlyAround_Extra_Serialise);
  ds::dsHandleRefSerialise(stream, &extra->handle);
  RWIntLeaveSuccess(stream, &extra->filterType, "filterType");
  RWFloat(stream, &extra->timeOutTimer, "timeOutTimer");
  RWFloat(stream, &extra->cosAngleTolerance, "cosAngleTolerance");
  RWBool(stream, &extra->noLand, "noLand");
  return 1;
}
DETIP_NATIVE(sub_821AE4B0, actorMindGoal_LandAtTarget_Extra_Serialise);

// actorMindGoal_LandAtTarget_Runtime_Serialise(stream, runtime): the running state of a LandAtTarget goal (96
// bytes): _common, timeOutTimer.
int32_t actorMindGoal_LandAtTarget_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_Runtime_s* runtime) {
  SetSize<actorMindGoal_LandAtTarget_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->_common, "_common", 14159, 1, actorMindGoal_FlyAround_Runtime_Serialise);
  RWFloat(stream, &runtime->timeOutTimer, "timeOutTimer");
  return 1;
}
DETIP_NATIVE(sub_821AE6A8, actorMindGoal_LandAtTarget_Runtime_Serialise);

// actorMindGoal_MeanderToDestination_Extra_Serialise(stream, extra): the settings of a MeanderToDestination goal
// (120 bytes): deviationScript, finalStepScript, directnessMetricMin, idealPathStepLength, minDeviationAngle,
// maxDeviationAngle, urgency, legalRegionId.
int32_t actorMindGoal_MeanderToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_Extra_s* extra) {
  SetSize<actorMindGoal_MeanderToDestination_Extra_s>(stream);
  RWString(stream, extra->deviationScript, 48, "deviationScript");
  RWString(stream, extra->finalStepScript, 48, "finalStepScript");
  RWFloat(stream, &extra->directnessMetricMin, "directnessMetricMin");
  RWFloat(stream, &extra->idealPathStepLength, "idealPathStepLength");
  RWFloat(stream, &extra->minDeviationAngle, "minDeviationAngle");
  RWFloat(stream, &extra->maxDeviationAngle, "maxDeviationAngle");
  RWFloat(stream, &extra->urgency, "urgency");
  RWIntLeaveSuccess(stream, &extra->legalRegionId, "legalRegionId");
  return 1;
}
DETIP_NATIVE(sub_821AE7C0, actorMindGoal_MeanderToDestination_Extra_Serialise);

// actorMindGoal_MeanderToDestination_Runtime_Serialise(stream, runtime): the running state of a MeanderToDestination
// goal (32 bytes): currentCycle, cycleStepFraction, hasPushedDeviationScript, hasPushedDeviationDestination,
// hasPushedFinalStepScript, hasPushedFinalStepDestination, lastPushedScriptTick.
int32_t actorMindGoal_MeanderToDestination_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_Runtime_s* runtime) {
  SetSize<actorMindGoal_MeanderToDestination_Runtime_s>(stream);
  astar::aStarPathSerialise(stream, &runtime->path);
  RWFloat(stream, &runtime->currentCycle, "currentCycle");
  RWFloat(stream, &runtime->cycleStepFraction, "cycleStepFraction");
  RWBool(stream, &runtime->hasPushedDeviationScript, "hasPushedDeviationScript");
  RWBool(stream, &runtime->hasPushedDeviationDestination, "hasPushedDeviationDestination");
  RWBool(stream, &runtime->hasPushedFinalStepScript, "hasPushedFinalStepScript");
  RWBool(stream, &runtime->hasPushedFinalStepDestination, "hasPushedFinalStepDestination");
  RWInt(stream, &runtime->lastPushedScriptTick, "lastPushedScriptTick");
  return 1;
}
DETIP_NATIVE(sub_821AEA18, actorMindGoal_MeanderToDestination_Runtime_Serialise);

// actorMindGoal_MeanderWait_Runtime_Serialise(stream, runtime): the running state of a MeanderWait goal (4 bytes):
// waitDuration.
int32_t actorMindGoal_MeanderWait_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderWait_Runtime_s* runtime) {
  SetSize<actorMindGoal_MeanderWait_Runtime_s>(stream);
  RWFloat(stream, &runtime->waitDuration, "waitDuration");
  return 1;
}
DETIP_NATIVE(sub_821AEC90, actorMindGoal_MeanderWait_Runtime_Serialise);

// actorMindGoal_ReformAtPosition_Extra_Serialise(stream, extra): the settings of a ReformAtPosition goal (12 bytes):
// targetPosition.
int32_t actorMindGoal_ReformAtPosition_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_Extra_s* extra) {
  SetSize<actorMindGoal_ReformAtPosition_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AED78, actorMindGoal_ReformAtPosition_Extra_Serialise);

// actorMindGoal_ReformAtPosition_Runtime_Serialise(stream, runtime): the running state of a ReformAtPosition goal
// (20 bytes): timeout, stoppedTimer, lastPos.
int32_t actorMindGoal_ReformAtPosition_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_Runtime_s* runtime) {
  SetSize<actorMindGoal_ReformAtPosition_Runtime_s>(stream);
  RWFloat(stream, &runtime->timeout, "timeout");
  RWFloat(stream, &runtime->stoppedTimer, "stoppedTimer");
  SerialiseMember(stream, &runtime->lastPos, "lastPos", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AEE40, actorMindGoal_ReformAtPosition_Runtime_Serialise);

// actorMindGoal_ScaleActor_Extra_Serialise(stream, extra): the settings of a ScaleActor goal (4 bytes): scalar.
int32_t actorMindGoal_ScaleActor_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ScaleActor_Extra_s* extra) {
  SetSize<actorMindGoal_ScaleActor_Extra_s>(stream);
  RWFloat(stream, &extra->scalar, "scalar");
  return 1;
}
DETIP_NATIVE(sub_821AEFA8, actorMindGoal_ScaleActor_Extra_Serialise);

// actorMindGoal_SetActorPadSticks_Extra_Serialise(stream, extra): the settings of a SetActorPadSticks goal (24
// bytes): stickMainSet, stickMain, stickSubSet, stickSub.
int32_t actorMindGoal_SetActorPadSticks_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetActorPadSticks_Extra_s* extra) {
  SetSize<actorMindGoal_SetActorPadSticks_Extra_s>(stream);
  RWBool(stream, &extra->stickMainSet, "stickMainSet");
  SerialiseMember(stream, &extra->stickMain, "stickMain", kNodeV2, 1, ml::mlV2_Serialise);
  RWBool(stream, &extra->stickSubSet, "stickSubSet");
  SerialiseMember(stream, &extra->stickSub, "stickSub", kNodeV2, 1, ml::mlV2_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821AF040, actorMindGoal_SetActorPadSticks_Extra_Serialise);

// actorMindGoal_SetState_Extra_Serialise(stream, extra): the settings of a SetState goal (64 bytes): stateId.
int32_t actorMindGoal_SetState_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetState_Extra_s* extra) {
  SetSize<actorMindGoal_SetState_Extra_s>(stream);
  RWString(stream, extra->stateId, 64, "stateId");
  return 1;
}
DETIP_NATIVE(sub_821AF200, actorMindGoal_SetState_Extra_Serialise);

// actorMindGoal_SetBodyFlag_Extra_Serialise(stream, extra): the settings of a SetBodyFlag goal (52 bytes): flag.
int32_t actorMindGoal_SetBodyFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetBodyFlag_Extra_s* extra) {
  SetSize<actorMindGoal_SetBodyFlag_Extra_s>(stream);
  RWString(stream, extra->flag, 48, "flag");
  return 1;
}
DETIP_NATIVE(sub_821AF258, actorMindGoal_SetBodyFlag_Extra_Serialise);

// actorMindGoal_SetDestinationToPoint_Extra_Serialise(stream, extra): the settings of a SetDestinationToPoint goal
// (16 bytes): targetPosition, disableSafePosCheck.
int32_t actorMindGoal_SetDestinationToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_Extra_s* extra) {
  SetSize<actorMindGoal_SetDestinationToPoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &extra->disableSafePosCheck, "disableSafePosCheck");
  return 1;
}
DETIP_NATIVE(sub_821AF2B0, actorMindGoal_SetDestinationToPoint_Extra_Serialise);

// actorMindGoal_SetGoalFlag_Extra_Serialise(stream, extra): the settings of a SetGoalFlag goal (48 bytes): goalFlag.
int32_t actorMindGoal_SetGoalFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetGoalFlag_Extra_s* extra) {
  SetSize<actorMindGoal_SetGoalFlag_Extra_s>(stream);
  RWString(stream, extra->goalFlag, 48, "goalFlag");
  return 1;
}
DETIP_NATIVE(sub_821AF3C8, actorMindGoal_SetGoalFlag_Extra_Serialise);

// actorMindGoal_SetHitsEnabled_Extra_Serialise(stream, extra): the settings of a SetHitsEnabled goal (4 bytes):
// enableHits.
int32_t actorMindGoal_SetHitsEnabled_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetHitsEnabled_Extra_s* extra) {
  SetSize<actorMindGoal_SetHitsEnabled_Extra_s>(stream);
  RWBool(stream, &extra->enableHits, "enableHits");
  return 1;
}
DETIP_NATIVE(sub_821AF420, actorMindGoal_SetHitsEnabled_Extra_Serialise);

// actorMindGoal_SetPath_Extra_Serialise(stream, extra): the settings of a SetPath goal (12 bytes): nodeIndex,
// personalSpaceRadius.
int32_t actorMindGoal_SetPath_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetPath_Extra_s* extra) {
  SetSize<actorMindGoal_SetPath_Extra_s>(stream);
  ds::dsHandleRefSerialise(stream, &extra->handle);
  RWInt(stream, &extra->nodeIndex, "nodeIndex");
  RWFloat(stream, &extra->personalSpaceRadius, "personalSpaceRadius");
  return 1;
}
DETIP_NATIVE(sub_821AF4B8, actorMindGoal_SetPath_Extra_Serialise);

// actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise(stream, extra): the settings of a SetStateIfAnimIsAtEnd goal
// (68 bytes): streamId, stateId.
int32_t actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s* extra) {
  SetSize<actorMindGoal_SetStateIfAnimIsAtEnd_Extra_s>(stream);
  RWInt(stream, &extra->streamId, "streamId");
  RWString(stream, extra->stateId, 64, "stateId");
  return 1;
}
DETIP_NATIVE(sub_821AF5B8, actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise);

// actorMindGoal_SetStateIfFlag_Extra_Serialise(stream, extra): the settings of a SetStateIfFlag goal (120 bytes):
// stateId, flag, value, wait.
int32_t actorMindGoal_SetStateIfFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlag_Extra_s* extra) {
  SetSize<actorMindGoal_SetStateIfFlag_Extra_s>(stream);
  RWString(stream, extra->stateId, 64, "stateId");
  RWString(stream, extra->flag, 48, "flag");
  RWInt(stream, &extra->value, "value");
  RWBool(stream, &extra->wait, "wait");
  return 1;
}
DETIP_NATIVE(sub_821AF680, actorMindGoal_SetStateIfFlag_Extra_Serialise);

// actorMindGoal_SetStateIfFlagRnd_Extra_Serialise(stream, extra): the settings of a SetStateIfFlagRnd goal (124
// bytes): stateId, flag, value, probability, wait.
int32_t actorMindGoal_SetStateIfFlagRnd_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlagRnd_Extra_s* extra) {
  SetSize<actorMindGoal_SetStateIfFlagRnd_Extra_s>(stream);
  RWString(stream, extra->stateId, 64, "stateId");
  RWString(stream, extra->flag, 48, "flag");
  RWInt(stream, &extra->value, "value");
  RWFloat(stream, &extra->probability, "probability");
  RWBool(stream, &extra->wait, "wait");
  return 1;
}
DETIP_NATIVE(sub_821AF7B0, actorMindGoal_SetStateIfFlagRnd_Extra_Serialise);

// actorMindGoal_SetDestinationToPoint_Runtime_Serialise(stream, runtime): the running state of a
// SetDestinationToPoint goal (4 bytes): shuffleTo.
int32_t actorMindGoal_SetDestinationToPoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_Runtime_s* runtime) {
  SetSize<actorMindGoal_SetDestinationToPoint_Runtime_s>(stream);
  SerialiseUnsaved(stream, &runtime->shuffleTo, "shuffleTo", 14113, 1);
  return 1;
}
DETIP_NATIVE(sub_821AF930, actorMindGoal_SetDestinationToPoint_Runtime_Serialise);

// actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise(stream, extra): the settings of a
// SimulateButtonPressWithAbort goal (4 bytes): buttons.
int32_t actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPressWithAbort_Extra_s* extra) {
  SetSize<actorMindGoal_SimulateButtonPressWithAbort_Extra_s>(stream);
  RWIntLeaveSuccess(stream, &extra->buttons, "buttons");
  return 1;
}
DETIP_NATIVE(sub_821AF9E8, actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise);

// actorMindGoal_SimulateButtonPress_Runtime_Serialise(stream, runtime): the running state of a SimulateButtonPress
// goal (4 bytes): dummy.
int32_t actorMindGoal_SimulateButtonPress_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPress_Runtime_s* runtime) {
  SetSize<actorMindGoal_SimulateButtonPress_Runtime_s>(stream);
  SerialiseUnsaved(stream, &runtime->dummy, "dummy", 14113, 1);
  return 1;
}
DETIP_NATIVE(sub_821AFA70, actorMindGoal_SimulateButtonPress_Runtime_Serialise);

// actorMindGoal_StepInDirection_Extra_Serialise(stream, extra): the settings of a StepInDirection goal (24 bytes):
// yaw, variance, time, velocityFraction, notRelativeToPlayer, ignoreAStar.
int32_t actorMindGoal_StepInDirection_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_Extra_s* extra) {
  SetSize<actorMindGoal_StepInDirection_Extra_s>(stream);
  RWFloat(stream, &extra->yaw, "yaw");
  RWFloat(stream, &extra->variance, "variance");
  RWFloat(stream, &extra->time, "time");
  RWFloat(stream, &extra->velocityFraction, "velocityFraction");
  RWBool(stream, &extra->notRelativeToPlayer, "notRelativeToPlayer");
  RWBool(stream, &extra->ignoreAStar, "ignoreAStar");
  return 1;
}
DETIP_NATIVE(sub_821AFB28, actorMindGoal_StepInDirection_Extra_Serialise);

// actorMindGoal_StepInDirection_Runtime_Serialise(stream, runtime): the running state of a StepInDirection goal (4
// bytes): yawAbsoluteR.
int32_t actorMindGoal_StepInDirection_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_Runtime_s* runtime) {
  SetSize<actorMindGoal_StepInDirection_Runtime_s>(stream);
  RWFloat(stream, &runtime->yawAbsoluteR, "yawAbsoluteR");
  return 1;
}
DETIP_NATIVE(sub_821AFD48, actorMindGoal_StepInDirection_Runtime_Serialise);

// actorMindGoal_TraverseClimbPole_Extra_Serialise(stream, extra): the settings of a TraverseClimbPole goal (4
// bytes): up.
int32_t actorMindGoal_TraverseClimbPole_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_Extra_s* extra) {
  SetSize<actorMindGoal_TraverseClimbPole_Extra_s>(stream);
  RWBool(stream, &extra->up, "up");
  return 1;
}
DETIP_NATIVE(sub_821AFFD0, actorMindGoal_TraverseClimbPole_Extra_Serialise);

// actorMindGoal_TraverseClimbPole_Runtime_Serialise(stream, runtime): the running state of a TraverseClimbPole goal
// (16 bytes): gotSafeTopPosition, safeTopPosition.
int32_t actorMindGoal_TraverseClimbPole_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_Runtime_s* runtime) {
  SetSize<actorMindGoal_TraverseClimbPole_Runtime_s>(stream);
  RWBool(stream, &runtime->gotSafeTopPosition, "gotSafeTopPosition");
  SerialiseMember(stream, &runtime->safeTopPosition, "safeTopPosition", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0068, actorMindGoal_TraverseClimbPole_Runtime_Serialise);

// actorMindGoal_TurnToFaceAvatar_Extra_Serialise(stream, extra): the settings of a TurnToFaceAvatar goal (8 bytes):
// tolerance, tryTimer.
int32_t actorMindGoal_TurnToFaceAvatar_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceAvatar_Extra_s* extra) {
  SetSize<actorMindGoal_TurnToFaceAvatar_Extra_s>(stream);
  RWFloat(stream, &extra->tolerance, "tolerance");
  RWFloat(stream, &extra->tryTimer, "tryTimer");
  return 1;
}
DETIP_NATIVE(sub_821B0180, actorMindGoal_TurnToFaceAvatar_Extra_Serialise);

// actorMindGoal_TurnToFaceDestination_Extra_Serialise(stream, extra): the settings of a TurnToFaceDestination goal
// (8 bytes): tolerance, abortDistance.
int32_t actorMindGoal_TurnToFaceDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceDestination_Extra_s* extra) {
  SetSize<actorMindGoal_TurnToFaceDestination_Extra_s>(stream);
  RWFloat(stream, &extra->tolerance, "tolerance");
  RWFloat(stream, &extra->abortDistance, "abortDistance");
  return 1;
}
DETIP_NATIVE(sub_821B0270, actorMindGoal_TurnToFaceDestination_Extra_Serialise);

// actorMindGoal_TurnToFacePoint_Runtime_Serialise(stream, runtime): the running state of a TurnToFacePoint goal (8
// bytes): direction.
int32_t actorMindGoal_TurnToFacePoint_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_Runtime_s* runtime) {
  SetSize<actorMindGoal_TurnToFacePoint_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->direction, "direction", kNodeV2, 1, ml::mlV2_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0360, actorMindGoal_TurnToFacePoint_Runtime_Serialise);

// actorMindGoal_TurnToFacePoint_Extra_Serialise(stream, extra): the settings of a TurnToFacePoint goal (16 bytes):
// targetPosition, tolerance.
int32_t actorMindGoal_TurnToFacePoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_Extra_s* extra) {
  SetSize<actorMindGoal_TurnToFacePoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &extra->tolerance, "tolerance");
  return 1;
}
DETIP_NATIVE(sub_821B0428, actorMindGoal_TurnToFacePoint_Extra_Serialise);

// actorMindGoal_TurnToFaceTarget_Extra_Serialise(stream, extra): the settings of a TurnToFaceTarget goal (4 bytes):
// tolerance.
int32_t actorMindGoal_TurnToFaceTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceTarget_Extra_s* extra) {
  SetSize<actorMindGoal_TurnToFaceTarget_Extra_s>(stream);
  RWFloat(stream, &extra->tolerance, "tolerance");
  return 1;
}
DETIP_NATIVE(sub_821B0540, actorMindGoal_TurnToFaceTarget_Extra_Serialise);

// actorMindGoal_SetNoAttackTimer_Extra_Serialise(stream, extra): the settings of a SetNoAttackTimer goal (8 bytes):
// timeMin, timeMax.
int32_t actorMindGoal_SetNoAttackTimer_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetNoAttackTimer_Extra_s* extra) {
  SetSize<actorMindGoal_SetNoAttackTimer_Extra_s>(stream);
  RWFloat(stream, &extra->timeMin, "timeMin");
  RWFloat(stream, &extra->timeMax, "timeMax");
  return 1;
}
DETIP_NATIVE(sub_821B05D8, actorMindGoal_SetNoAttackTimer_Extra_Serialise);

// actorMindGoal_WaitForFlag_Extra_Serialise(stream, extra): the settings of a WaitForFlag goal (52 bytes): flag,
// value.
int32_t actorMindGoal_WaitForFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForFlag_Extra_s* extra) {
  SetSize<actorMindGoal_WaitForFlag_Extra_s>(stream);
  RWString(stream, extra->flag, 48, "flag");
  RWInt(stream, &extra->value, "value");
  return 1;
}
DETIP_NATIVE(sub_821B06C8, actorMindGoal_WaitForFlag_Extra_Serialise);

// actorMindGoal_WaitForPath_Extra_Serialise(stream, extra): the settings of a WaitForPath goal (8 bytes): direction,
// time.
int32_t actorMindGoal_WaitForPath_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_Extra_s* extra) {
  SetSize<actorMindGoal_WaitForPath_Extra_s>(stream);
  RWIntLeaveSuccess(stream, &extra->direction, "direction");
  RWFloat(stream, &extra->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821B0790, actorMindGoal_WaitForPath_Extra_Serialise);

// actorMindGoal_WaitForPath_Runtime_Serialise(stream, runtime): the running state of a WaitForPath goal (4 bytes):
// timeOut.
int32_t actorMindGoal_WaitForPath_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_Runtime_s* runtime) {
  SetSize<actorMindGoal_WaitForPath_Runtime_s>(stream);
  RWFloat(stream, &runtime->timeOut, "timeOut");
  return 1;
}
DETIP_NATIVE(sub_821B0878, actorMindGoal_WaitForPath_Runtime_Serialise);

// actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise(stream, extra): the settings of a WaitForPinataBodyFlag goal
// (8 bytes): flag, value.
int32_t actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPinataBodyFlag_Extra_s* extra) {
  SetSize<actorMindGoal_WaitForPinataBodyFlag_Extra_s>(stream);
  RWIntLeaveSuccess(stream, &extra->flag, "flag");
  RWBool(stream, &extra->value, "value");
  return 1;
}
DETIP_NATIVE(sub_821B0910, actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise);

// actorMindGoal_WaitUntilCanAttack_Extra_Serialise(stream, extra): the settings of a WaitUntilCanAttack goal (4
// bytes): allowChain.
int32_t actorMindGoal_WaitUntilCanAttack_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilCanAttack_Extra_s* extra) {
  SetSize<actorMindGoal_WaitUntilCanAttack_Extra_s>(stream);
  RWBool(stream, &extra->allowChain, "allowChain");
  return 1;
}
DETIP_NATIVE(sub_821B09F8, actorMindGoal_WaitUntilCanAttack_Extra_Serialise);

// actorMindGoal_WalkToDestination_Extra_Serialise(stream, extra): the settings of a WalkToDestination goal (28
// bytes): walkTo, dontRunIfLastGoalFailed.
int32_t actorMindGoal_WalkToDestination_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestination_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToDestination_Extra_s>(stream);
  SerialiseMember(stream, &extra->walkTo, "walkTo", 14103, 1, actorMindGoal_WalkTo_Common_Serialise);
  RWBool(stream, &extra->dontRunIfLastGoalFailed, "dontRunIfLastGoalFailed");
  return 1;
}
DETIP_NATIVE(sub_821B0A90, actorMindGoal_WalkToDestination_Extra_Serialise);

// actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise(stream, extra): the settings of a
// WalkToDestinationIgnoreObstructions goal (184 bytes): _walkToDest.
int32_t actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_s>(stream);
  SerialiseMember(stream, &extra->_walkToDest, "_walkToDest", 14298, 1, actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0BA8, actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise);

// actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise(stream, extra): the settings of a
// WalkToDestinationSurfaceAware goal (184 bytes): reluctantSurfaceScript, preferredSurfaceScript, openGateScript,
// isPlayerDirected, initWalkToCommonUsingSoftwareDefaults, failIfDestinationOccupied, ignoreActorOccupancy, walkTo.
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToDestinationSurfaceAware_Extra_s>(stream);
  RWString(stream, extra->reluctantSurfaceScript, 48, "reluctantSurfaceScript");
  RWString(stream, extra->preferredSurfaceScript, 48, "preferredSurfaceScript");
  RWString(stream, extra->openGateScript, 48, "openGateScript");
  RWBool(stream, &extra->isPlayerDirected, "isPlayerDirected");
  RWBool(stream, &extra->initWalkToCommonUsingSoftwareDefaults, "initWalkToCommonUsingSoftwareDefaults");
  RWBool(stream, &extra->failIfDestinationOccupied, "failIfDestinationOccupied");
  RWBool(stream, &extra->ignoreActorOccupancy, "ignoreActorOccupancy");
  SerialiseMember(stream, &extra->walkTo, "walkTo", 14103, 1, actorMindGoal_WalkTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0C70, actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise);

// actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise(stream, runtime): the running state of a
// WalkToDestinationSurfaceAware goal (20 bytes): tiptoeOnReluctantSurfaces, walkTo.
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s* runtime) {
  SetSize<actorMindGoal_WalkToDestinationSurfaceAware_Runtime_s>(stream);
  RWBool(stream, &runtime->tiptoeOnReluctantSurfaces, "tiptoeOnReluctantSurfaces");
  SerialiseMember(stream, &runtime->walkTo, "walkTo", 14104, 1, actorMindGoal_WalkTo_Runtime_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0ED0, actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise);

// actorMindGoal_WalkToPoint_Extra_Serialise(stream, extra): the settings of a WalkToPoint goal (36 bytes):
// targetPosition, walkTo.
int32_t actorMindGoal_WalkToPoint_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToPoint_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToPoint_Extra_s>(stream);
  SerialiseMember(stream, &extra->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &extra->walkTo, "walkTo", 14103, 1, actorMindGoal_WalkTo_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B0FE8, actorMindGoal_WalkToPoint_Extra_Serialise);

// actorMindGoal_WalkToTarget_Extra_Serialise(stream, extra): the settings of a WalkToTarget goal (36 bytes): walkTo,
// predictAheadTime, continueIfCannotAttack, waitIfTargetDisabled.
int32_t actorMindGoal_WalkToTarget_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTarget_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToTarget_Extra_s>(stream);
  SerialiseMember(stream, &extra->walkTo, "walkTo", 14103, 1, actorMindGoal_WalkTo_Common_Serialise);
  RWFloat(stream, &extra->predictAheadTime, "predictAheadTime");
  RWBool(stream, &extra->continueIfCannotAttack, "continueIfCannotAttack");
  RWBool(stream, &extra->waitIfTargetDisabled, "waitIfTargetDisabled");
  return 1;
}
DETIP_NATIVE(sub_821B1108, actorMindGoal_WalkToTarget_Extra_Serialise);

// actorMindGoal_WalkToTargetAvatar_Extra_Serialise(stream, extra): the settings of a WalkToTargetAvatar goal (40
// bytes): walkTo, destinationOffset, predictAheadTime.
int32_t actorMindGoal_WalkToTargetAvatar_Extra_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_Extra_s* extra) {
  SetSize<actorMindGoal_WalkToTargetAvatar_Extra_s>(stream);
  SerialiseMember(stream, &extra->walkTo, "walkTo", 14103, 1, actorMindGoal_WalkTo_Common_Serialise);
  SerialiseMember(stream, &extra->destinationOffset, "destinationOffset", kNodeVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &extra->predictAheadTime, "predictAheadTime");
  return 1;
}
DETIP_NATIVE(sub_821B12B8, actorMindGoal_WalkToTargetAvatar_Extra_Serialise);

// actorMindGoal_WalkToTargetAvatar_Runtime_Serialise(stream, runtime): the running state of a WalkToTargetAvatar
// goal (16 bytes): walkTo.
int32_t actorMindGoal_WalkToTargetAvatar_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_Runtime_s* runtime) {
  SetSize<actorMindGoal_WalkToTargetAvatar_Runtime_s>(stream);
  SerialiseMember(stream, &runtime->walkTo, "walkTo", 14104, 1, actorMindGoal_WalkTo_Runtime_Common_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B1430, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);

// actorMindGoal_TakeOff_Runtime_Serialise(stream, runtime): the attempts, waitForFlying, runwayOccupied and the stored
// exclusion line (an aStarNodeList_s the runtime owns: made anew on a read that finds one). A read or read stub stream
// looks the list's node up; any other writes the list the runtime has, if any.
int32_t actorMindGoal_TakeOff_Runtime_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_Runtime_s* runtime) {
  using namespace serialise;
  constexpr const char* kName = "storedExclusionLine";
  SetSize<actorMindGoal_TakeOff_Runtime_s>(stream);
  RWInt(stream, &runtime->attempts, "attempts");
  RWBool(stream, &runtime->waitForFlying, "waitForFlying");
  RWBool(stream, &runtime->runwayOccupied, "runwayOccupied");
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeNodeList, kName, 1);
    if (node == nullptr) {
      return 1;
    }
    auto* list = static_cast<astar::aStarNodeList_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(astar::aStarNodeList_s))));
    serialiseStreamReadBeginStructureX2(stream, node, list, kName, kNodeNodeList);
    runtime->storedExclusionLine = list;
    astar::aStarNodeList_Serialise(stream, list);
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  astar::aStarNodeList_s* list = runtime->storedExclusionLine;
  if (list == nullptr) {
    return 1;
  }
  serialiseStreamWriteBeginStructureX(stream, list, kName, kNodeNodeList, 1);
  astar::aStarNodeList_Serialise(stream, list);
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821AFDE0, actorMindGoal_TakeOff_Runtime_Serialise);

}  // namespace detip::native::actor
