// actor_mind_goal_serialise_goals, native: the save and load of each goal type whole (its actorMindGoal_s, its
// settings and its running state; the rest of stage 1 game/actor/actor_mind/actor_mind_goal/
// actor_mind_goal_serialise.cpp), and their install by node type.
//
// Stage 1 names ten of these wrongly: its actorMindGoal_ObserveTarget_Serialise (821B64B0) and
// actorMindGoal_PopDestinationPosition_Serialise (821B6650) are the MonkeyPlayerButtonPress and
// MonkeyPlayerMoveToDestination goals', and the eight it names by address (821B62F0 to 821B71E0) are the other
// MonkeyPlayer goals', ObserveTarget's and PopDestinationPosition's. The guest's structure function table (0x82BE9D38)
// gives each the node type 14001 plus its goal's id, and the goal data table's sizes agree; the native names follow it.

#include <cstdint>

#include "game/actor/actor_mind/actor_mind_goal/actor_mind_goal_support.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// A goal type's _Serialise handed to the serialise module by its node type.
template <typename T, int32_t (*Serialise)(serialise::serialiseStream_s*, T*)>
void Install(uint32_t id) {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kNodeGoalBase + id), serialise::SerialiseFuncOf<T, Serialise>);
}

}  // namespace

// actorMindGoal_Null_Serialise(stream, goal): a Null goal: the goal, its settings and its running state (28 bytes):
// _goal, extra, runtime.
int32_t actorMindGoal_Null_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Null_s* goal) {
  SetSize<actorMindGoal_Null_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14112, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14113, 1);
  return 1;
}
DETIP_NATIVE(sub_821B14F8, actorMindGoal_Null_Serialise);

// actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise(stream, goal): an AvatarCamAttachedToCentreOfActors
// goal: the goal, its settings and its running state (64 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToCentreOfActors_s* goal) {
  SetSize<actorMindGoal_AvatarCamAttachedToCentreOfActors_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14114, 1, actorMindGoal_AvatarCamAttachedToCentreOfActors_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14115, 1);
  return 1;
}
DETIP_NATIVE(sub_821B1698, actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise);

// actorMindGoal_AvatarCamAttachedToFocalActor_Serialise(stream, goal): an AvatarCamAttachedToFocalActor goal: the
// goal, its settings and its running state (1628 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamAttachedToFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToFocalActor_s* goal) {
  SetSize<actorMindGoal_AvatarCamAttachedToFocalActor_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14116, 1, actorMindGoal_AvatarCamAttachedToFocalActor_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14117, 1);
  return 1;
}
DETIP_NATIVE(sub_821B1838, actorMindGoal_AvatarCamAttachedToFocalActor_Serialise);

// actorMindGoal_AvatarCamAttachedToHead_Serialise(stream, goal): an AvatarCamAttachedToHead goal: the goal, its
// settings and its running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamAttachedToHead_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamAttachedToHead_s* goal) {
  SetSize<actorMindGoal_AvatarCamAttachedToHead_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14118, 1, actorMindGoal_AvatarCamAttachedToHead_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14119, 1, actorMindGoal_AvatarCamAttachedToHead_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B19D8, actorMindGoal_AvatarCamAttachedToHead_Serialise);

// actorMindGoal_AvatarCamBouncerBoardCam_Serialise(stream, goal): an AvatarCamBouncerBoardCam goal: the goal, its
// settings and its running state (112 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamBouncerBoardCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBouncerBoardCam_s* goal) {
  SetSize<actorMindGoal_AvatarCamBouncerBoardCam_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14120, 1, actorMindGoal_AvatarCamBouncerBoardCam_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14121, 1);
  return 1;
}
DETIP_NATIVE(sub_821B1B60, actorMindGoal_AvatarCamBouncerBoardCam_Serialise);

// actorMindGoal_AvatarCamBoundedCam_Serialise(stream, goal): an AvatarCamBoundedCam goal: the goal, its settings and
// its running state (832 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamBoundedCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamBoundedCam_s* goal) {
  SetSize<actorMindGoal_AvatarCamBoundedCam_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14122, 1, actorMindGoal_AvatarCamBoundedCam_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14123, 1);
  return 1;
}
DETIP_NATIVE(sub_821B1D00, actorMindGoal_AvatarCamBoundedCam_Serialise);

// actorMindGoal_AvatarCamCouchSocial_Serialise(stream, goal): an AvatarCamCouchSocial goal: the goal, its settings
// and its running state (108 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamCouchSocial_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamCouchSocial_s* goal) {
  SetSize<actorMindGoal_AvatarCamCouchSocial_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14124, 1, actorMindGoal_AvatarCamCouchSocial_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14125, 1);
  return 1;
}
DETIP_NATIVE(sub_821B1EA0, actorMindGoal_AvatarCamCouchSocial_Serialise);

// actorMindGoal_AvatarCamFight_Serialise(stream, goal): an AvatarCamFight goal: the goal, its settings and its
// running state (832 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamFight_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFight_s* goal) {
  SetSize<actorMindGoal_AvatarCamFight_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14126, 1, actorMindGoal_AvatarCamFight_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14127, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2040, actorMindGoal_AvatarCamFight_Serialise);

// actorMindGoal_AvatarCamFrameAvatar_Serialise(stream, goal): an AvatarCamFrameAvatar goal: the goal, its settings
// and its running state (248 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamFrameAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamFrameAvatar_s* goal) {
  SetSize<actorMindGoal_AvatarCamFrameAvatar_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14128, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14129, 1);
  return 1;
}
DETIP_NATIVE(sub_821B21E0, actorMindGoal_AvatarCamFrameAvatar_Serialise);

// actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise(stream, goal): an AvatarCamSpinningAroundFocalActor
// goal: the goal, its settings and its running state (64 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamSpinningAroundFocalActor_s* goal) {
  SetSize<actorMindGoal_AvatarCamSpinningAroundFocalActor_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14130, 1, actorMindGoal_AvatarCamSpinningAroundFocalActor_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14131, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2390, actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise);

// actorMindGoal_AvatarCamStaticPosition_Serialise(stream, goal): an AvatarCamStaticPosition goal: the goal, its
// settings and its running state (256 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamStaticPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamStaticPosition_s* goal) {
  SetSize<actorMindGoal_AvatarCamStaticPosition_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14132, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14133, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2530, actorMindGoal_AvatarCamStaticPosition_Serialise);

// actorMindGoal_AvatarCamTotemCam_Serialise(stream, goal): an AvatarCamTotemCam goal: the goal, its settings and its
// running state (240 bytes): _goal, extra, runtime.
int32_t actorMindGoal_AvatarCamTotemCam_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_AvatarCamTotemCam_s* goal) {
  SetSize<actorMindGoal_AvatarCamTotemCam_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14134, 1, actorMindGoal_AvatarCamTotemCam_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14135, 1);
  return 1;
}
DETIP_NATIVE(sub_821B26E0, actorMindGoal_AvatarCamTotemCam_Serialise);

// actorMindGoal_BeginScript_Serialise(stream, goal): a BeginScript goal: the goal, its settings and its running
// state (72 bytes): _goal, extra, runtime.
int32_t actorMindGoal_BeginScript_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_BeginScript_s* goal) {
  SetSize<actorMindGoal_BeginScript_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14136, 1, actorMindGoal_BeginScript_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14137, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2880, actorMindGoal_BeginScript_Serialise);

// actorMindGoal_CalloutExec_Serialise(stream, goal): a CalloutExec goal: the goal, its settings and its running
// state (88 bytes): _goal, extra, runtime.
int32_t actorMindGoal_CalloutExec_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CalloutExec_s* goal) {
  SetSize<actorMindGoal_CalloutExec_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14138, 1, actorMindGoal_CalloutExec_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14139, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2A20, actorMindGoal_CalloutExec_Serialise);

// actorMindGoal_CameraShot_Serialise(stream, goal): a CameraShot goal: the goal, its settings and its running state
// (104 bytes): _goal, extra, runtime.
int32_t actorMindGoal_CameraShot_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CameraShot_s* goal) {
  SetSize<actorMindGoal_CameraShot_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14140, 1, actorMindGoal_CameraShot_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14141, 1, actorMindGoal_CameraShot_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B2BC0, actorMindGoal_CameraShot_Serialise);

// actorMindGoal_Celebrate_Serialise(stream, goal): a Celebrate goal: the goal, its settings and its running state
// (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_Celebrate_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Celebrate_s* goal) {
  SetSize<actorMindGoal_Celebrate_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14142, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14143, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2D48, actorMindGoal_Celebrate_Serialise);

// actorMindGoal_CelebrateIfFlag_Serialise(stream, goal): a CelebrateIfFlag goal: the goal, its settings and its
// running state (76 bytes): _goal, extra, runtime.
int32_t actorMindGoal_CelebrateIfFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_CelebrateIfFlag_s* goal) {
  SetSize<actorMindGoal_CelebrateIfFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14144, 1, actorMindGoal_CelebrateIfFlag_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14145, 1);
  return 1;
}
DETIP_NATIVE(sub_821B2EE8, actorMindGoal_CelebrateIfFlag_Serialise);

// actorMindGoal_ClearGoals_Serialise(stream, goal): a ClearGoals goal: the goal, its settings and its running state
// (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ClearGoals_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoals_s* goal) {
  SetSize<actorMindGoal_ClearGoals_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14146, 1, actorMindGoal_ClearGoals_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14147, 1);
  return 1;
}
DETIP_NATIVE(sub_821B3088, actorMindGoal_ClearGoals_Serialise);

// actorMindGoal_ClearGoalsIfExitStatus_Serialise(stream, goal): a ClearGoalsIfExitStatus goal: the goal, its
// settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ClearGoalsIfExitStatus_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfExitStatus_s* goal) {
  SetSize<actorMindGoal_ClearGoalsIfExitStatus_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14148, 1, actorMindGoal_ClearGoalsIfExitStatus_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14149, 1);
  return 1;
}
DETIP_NATIVE(sub_821B3218, actorMindGoal_ClearGoalsIfExitStatus_Serialise);

// actorMindGoal_ClearGoalsIfFarFromTarget_Serialise(stream, goal): a ClearGoalsIfFarFromTarget goal: the goal, its
// settings and its running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ClearGoalsIfFarFromTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClearGoalsIfFarFromTarget_s* goal) {
  SetSize<actorMindGoal_ClearGoalsIfFarFromTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14150, 1, actorMindGoal_ClearGoalsIfFarFromTarget_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14151, 1);
  return 1;
}
DETIP_NATIVE(sub_821B33A8, actorMindGoal_ClearGoalsIfFarFromTarget_Serialise);

// actorMindGoal_ClimbAround_Serialise(stream, goal): a ClimbAround goal: the goal, its settings and its running
// state (64 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ClimbAround_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ClimbAround_s* goal) {
  SetSize<actorMindGoal_ClimbAround_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14152, 1, actorMindGoal_ClimbAround_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14153, 1, actorMindGoal_ClimbAround_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B3548, actorMindGoal_ClimbAround_Serialise);

// actorMindGoal_Evade_Serialise(stream, goal): an Evade goal: the goal, its settings and its running state (68
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_Evade_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Evade_s* goal) {
  SetSize<actorMindGoal_Evade_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14154, 1, actorMindGoal_Evade_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14155, 1, actorMindGoal_Evade_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B36D8, actorMindGoal_Evade_Serialise);

// actorMindGoal_EvadeFly_Serialise(stream, goal): an EvadeFly goal: the goal, its settings and its running state (72
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_EvadeFly_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_EvadeFly_s* goal) {
  SetSize<actorMindGoal_EvadeFly_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14156, 1, actorMindGoal_EvadeFly_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14157, 1, actorMindGoal_EvadeFly_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B3868, actorMindGoal_EvadeFly_Serialise);

// actorMindGoal_FlyAround_Serialise(stream, goal): a FlyAround goal: the goal, its settings and its running state
// (124 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyAround_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyAround_s* goal) {
  SetSize<actorMindGoal_FlyAround_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14158, 1, actorMindGoal_FlyAround_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14159, 1, actorMindGoal_FlyAround_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B39F8, actorMindGoal_FlyAround_Serialise);

// actorMindGoal_FlyToDestination_Serialise(stream, goal): a FlyToDestination goal: the goal, its settings and its
// running state (152 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestination_s* goal) {
  SetSize<actorMindGoal_FlyToDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14160, 1, actorMindGoal_FlyToDestination_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14161, 1, actorMindGoal_LandAtPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B3B88, actorMindGoal_FlyToDestination_Serialise);

// actorMindGoal_FlyToDestinationWithLand_Serialise(stream, goal): a FlyToDestinationWithLand goal: the goal, its
// settings and its running state (96 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyToDestinationWithLand_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToDestinationWithLand_s* goal) {
  SetSize<actorMindGoal_FlyToDestinationWithLand_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14162, 1, actorMindGoal_FlyToDestinationWithLand_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14163, 1, actorMindGoal_FlyToDestinationWithLand_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B3D18, actorMindGoal_FlyToDestinationWithLand_Serialise);

// actorMindGoal_FlyToPoint_Serialise(stream, goal): a FlyToPoint goal: the goal, its settings and its running state
// (80 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPoint_s* goal) {
  SetSize<actorMindGoal_FlyToPoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14164, 1, actorMindGoal_FlyToPoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14165, 1, actorMindGoal_FlyToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B3EA8, actorMindGoal_FlyToPoint_Serialise);

// actorMindGoal_FlyToPointWithDirection_Serialise(stream, goal): a FlyToPointWithDirection goal: the goal, its
// settings and its running state (136 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyToPointWithDirection_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToPointWithDirection_s* goal) {
  SetSize<actorMindGoal_FlyToPointWithDirection_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14166, 1, actorMindGoal_FlyToPointWithDirection_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14167, 1, actorMindGoal_FlyToPointWithDirection_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4038, actorMindGoal_FlyToPointWithDirection_Serialise);

// actorMindGoal_FlyToTarget_Serialise(stream, goal): a FlyToTarget goal: the goal, its settings and its running
// state (80 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FlyToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FlyToTarget_s* goal) {
  SetSize<actorMindGoal_FlyToTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14168, 1, actorMindGoal_FlyToTarget_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14169, 1, actorMindGoal_FlyToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B41C8, actorMindGoal_FlyToTarget_Serialise);

// actorMindGoal_FollowFocalActor_Serialise(stream, goal): a FollowFocalActor goal: the goal, its settings and its
// running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_FollowFocalActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_FollowFocalActor_s* goal) {
  SetSize<actorMindGoal_FollowFocalActor_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14170, 1, actorMindGoal_FollowFocalActor_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14171, 1);
  return 1;
}
DETIP_NATIVE(sub_821B4358, actorMindGoal_FollowFocalActor_Serialise);

// actorMindGoal_GenerateEvasionDestination_Serialise(stream, goal): a GenerateEvasionDestination goal: the goal, its
// settings and its running state (40 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GenerateEvasionDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateEvasionDestination_s* goal) {
  SetSize<actorMindGoal_GenerateEvasionDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14172, 1, actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14173, 1);
  return 1;
}
DETIP_NATIVE(sub_821B44E8, actorMindGoal_GenerateEvasionDestination_Serialise);

// actorMindGoal_GenerateLandTarget_Serialise(stream, goal): a GenerateLandTarget goal: the goal, its settings and
// its running state (40 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GenerateLandTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateLandTarget_s* goal) {
  SetSize<actorMindGoal_GenerateLandTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14174, 1, actorMindGoal_GenerateLandTarget_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14175, 1, actorMindGoal_GenerateLandTarget_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4688, actorMindGoal_GenerateLandTarget_Serialise);

// actorMindGoal_GenerateRandomDestination_Serialise(stream, goal): a GenerateRandomDestination goal: the goal, its
// settings and its running state (36 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GenerateRandomDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestination_s* goal) {
  SetSize<actorMindGoal_GenerateRandomDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14176, 1, actorMindGoal_GenerateRandomDestination_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14177, 1);
  return 1;
}
DETIP_NATIVE(sub_821B4810, actorMindGoal_GenerateRandomDestination_Serialise);

// actorMindGoal_GenerateRandomDestinationInFront_Serialise(stream, goal): a GenerateRandomDestinationInFront goal:
// the goal, its settings and its running state (40 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GenerateRandomDestinationInFront_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GenerateRandomDestinationInFront_s* goal) {
  SetSize<actorMindGoal_GenerateRandomDestinationInFront_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14178, 1, actorMindGoal_GenerateRandomDestinationInFront_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14179, 1);
  return 1;
}
DETIP_NATIVE(sub_821B49B0, actorMindGoal_GenerateRandomDestinationInFront_Serialise);

// actorMindGoal_GetFlying_Serialise(stream, goal): a GetFlying goal: the goal, its settings and its running state
// (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GetFlying_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetFlying_s* goal) {
  SetSize<actorMindGoal_GetFlying_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14180, 1, actorMindGoal_TakeOff_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14181, 1, actorMindGoal_GetFlying_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4B50, actorMindGoal_GetFlying_Serialise);

// actorMindGoal_GetStanding_Serialise(stream, goal): a GetStanding goal: the goal, its settings and its running
// state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GetStanding_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStanding_s* goal) {
  SetSize<actorMindGoal_GetStanding_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14182, 1);
  SerialiseMember(stream, &goal->runtime, "runtime", 14183, 1, actorMindGoal_GetWalking_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4CD8, actorMindGoal_GetStanding_Serialise);

// actorMindGoal_GetStandingQuick_Serialise(stream, goal): a GetStandingQuick goal: the goal, its settings and its
// running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GetStandingQuick_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetStandingQuick_s* goal) {
  SetSize<actorMindGoal_GetStandingQuick_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14184, 1);
  SerialiseMember(stream, &goal->runtime, "runtime", 14185, 1, actorMindGoal_GetWalking_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4E68, actorMindGoal_GetStandingQuick_Serialise);

// actorMindGoal_GetWalking_Serialise(stream, goal): a GetWalking goal: the goal, its settings and its running state
// (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GetWalking_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GetWalking_s* goal) {
  SetSize<actorMindGoal_GetWalking_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14186, 1, actorMindGoal_GetWalking_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14187, 1, actorMindGoal_GetWalking_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B4FF8, actorMindGoal_GetWalking_Serialise);

// actorMindGoal_GoToStateUsingButtons_Serialise(stream, goal): a GoToStateUsingButtons goal: the goal, its settings
// and its running state (88 bytes): _goal, extra, runtime.
int32_t actorMindGoal_GoToStateUsingButtons_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_GoToStateUsingButtons_s* goal) {
  SetSize<actorMindGoal_GoToStateUsingButtons_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14188, 1, actorMindGoal_GoToStateUsingButtons_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14189, 1);
  return 1;
}
DETIP_NATIVE(sub_821B5180, actorMindGoal_GoToStateUsingButtons_Serialise);

// actorMindGoal_Interactive_Serialise(stream, goal): an Interactive goal: the goal, its settings and its running
// state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_Interactive_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Interactive_s* goal) {
  SetSize<actorMindGoal_Interactive_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14190, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14191, 1);
  return 1;
}
DETIP_NATIVE(sub_821B5320, actorMindGoal_Interactive_Serialise);

// actorMindGoal_JumpToDestinationPosition_Serialise(stream, goal): a JumpToDestinationPosition goal: the goal, its
// settings and its running state (216 bytes): _goal, extra, runtime.
int32_t actorMindGoal_JumpToDestinationPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToDestinationPosition_s* goal) {
  SetSize<actorMindGoal_JumpToDestinationPosition_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14192, 1, actorMindGoal_JumpToDestinationPosition_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14193, 1, actorMindGoal_JumpToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B54C0, actorMindGoal_JumpToDestinationPosition_Serialise);

// actorMindGoal_JumpToPath_Serialise(stream, goal): a JumpToPath goal: the goal, its settings and its running state
// (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_JumpToPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPath_s* goal) {
  SetSize<actorMindGoal_JumpToPath_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14194, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14195, 1);
  return 1;
}
DETIP_NATIVE(sub_821B5650, actorMindGoal_JumpToPath_Serialise);

// actorMindGoal_JumpToPoint_Serialise(stream, goal): a JumpToPoint goal: the goal, its settings and its running
// state (228 bytes): _goal, extra, runtime.
int32_t actorMindGoal_JumpToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_JumpToPoint_s* goal) {
  SetSize<actorMindGoal_JumpToPoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14196, 1, actorMindGoal_JumpToPoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14197, 1, actorMindGoal_JumpToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B57F0, actorMindGoal_JumpToPoint_Serialise);

// actorMindGoal_LandAnywhere_Serialise(stream, goal): a LandAnywhere goal: the goal, its settings and its running
// state (148 bytes): _goal, extra, runtime.
int32_t actorMindGoal_LandAnywhere_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAnywhere_s* goal) {
  SetSize<actorMindGoal_LandAnywhere_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14198, 1, actorMindGoal_LandAnywhere_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14199, 1, actorMindGoal_LandAnywhere_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B5980, actorMindGoal_LandAnywhere_Serialise);

// actorMindGoal_LandAtPoint_Serialise(stream, goal): a LandAtPoint goal: the goal, its settings and its running
// state (168 bytes): _goal, extra, runtime.
int32_t actorMindGoal_LandAtPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtPoint_s* goal) {
  SetSize<actorMindGoal_LandAtPoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14200, 1, actorMindGoal_LandAtPoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14201, 1, actorMindGoal_LandAtPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B5B10, actorMindGoal_LandAtPoint_Serialise);

// actorMindGoal_LandAtTarget_Serialise(stream, goal): a LandAtTarget goal: the goal, its settings and its running
// state (148 bytes): _goal, extra, runtime.
int32_t actorMindGoal_LandAtTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandAtTarget_s* goal) {
  SetSize<actorMindGoal_LandAtTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14202, 1, actorMindGoal_LandAtTarget_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14203, 1, actorMindGoal_LandAtTarget_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B5CA0, actorMindGoal_LandAtTarget_Serialise);

// actorMindGoal_LandImmediately_Serialise(stream, goal): a LandImmediately goal: the goal, its settings and its
// running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_LandImmediately_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_LandImmediately_s* goal) {
  SetSize<actorMindGoal_LandImmediately_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14204, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14205, 1);
  return 1;
}
DETIP_NATIVE(sub_821B5E30, actorMindGoal_LandImmediately_Serialise);

// actorMindGoal_MeanderToDestination_Serialise(stream, goal): a MeanderToDestination goal: the goal, its settings
// and its running state (172 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MeanderToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderToDestination_s* goal) {
  SetSize<actorMindGoal_MeanderToDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14206, 1, actorMindGoal_MeanderToDestination_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14207, 1, actorMindGoal_MeanderToDestination_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B5FD0, actorMindGoal_MeanderToDestination_Serialise);

// actorMindGoal_MeanderWait_Serialise(stream, goal): a MeanderWait goal: the goal, its settings and its running
// state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MeanderWait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MeanderWait_s* goal) {
  SetSize<actorMindGoal_MeanderWait_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14208, 1);
  SerialiseMember(stream, &goal->runtime, "runtime", 14209, 1, actorMindGoal_MeanderWait_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B6160, actorMindGoal_MeanderWait_Serialise);

// actorMindGoal_MonkeyPlayerButtonMash_Serialise(stream, goal): a MonkeyPlayerButtonMash goal (the guest's structure
// table gives it node type 14050): the goal, its settings and its running state (48 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MonkeyPlayerButtonMash_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerButtonMash_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerButtonMash_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14210, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14211, 1);
  return 1;
}
DETIP_NATIVE(sub_821B62F0, actorMindGoal_MonkeyPlayerButtonMash_Serialise);

// actorMindGoal_MonkeyPlayerButtonPress_Serialise(stream, goal): a MonkeyPlayerButtonPress goal: the goal, its
// settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MonkeyPlayerButtonPress_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerButtonPress_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerButtonPress_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14212, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14213, 1);
  return 1;
}
DETIP_NATIVE(sub_821B64B0, actorMindGoal_MonkeyPlayerButtonPress_Serialise);

// actorMindGoal_MonkeyPlayerMoveToDestination_Serialise(stream, goal): a MonkeyPlayerMoveToDestination goal: the
// goal, its settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MonkeyPlayerMoveToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerMoveToDestination_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerMoveToDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14214, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14215, 1);
  return 1;
}
DETIP_NATIVE(sub_821B6650, actorMindGoal_MonkeyPlayerMoveToDestination_Serialise);

// actorMindGoal_MonkeyPlayerMoveToTarget_Serialise(stream, goal): a MonkeyPlayerMoveToTarget goal (the guest's
// structure table gives it node type 14053): the goal, its settings and its running state (28 bytes): _goal, extra,
// runtime.
int32_t actorMindGoal_MonkeyPlayerMoveToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerMoveToTarget_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerMoveToTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14216, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14217, 1);
  return 1;
}
DETIP_NATIVE(sub_821B67F0, actorMindGoal_MonkeyPlayerMoveToTarget_Serialise);

// actorMindGoal_MonkeyPlayerSetDestination_Serialise(stream, goal): a MonkeyPlayerSetDestination goal (the guest's
// structure table gives it node type 14054): the goal, its settings and its running state (36 bytes): _goal, extra,
// runtime.
int32_t actorMindGoal_MonkeyPlayerSetDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetDestination_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerSetDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14218, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14219, 1);
  return 1;
}
DETIP_NATIVE(sub_821B6990, actorMindGoal_MonkeyPlayerSetDestination_Serialise);

// actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise(stream, goal): a MonkeyPlayerSetRandomDestination goal
// (the guest's structure table gives it node type 14055): the goal, its settings and its running state (28 bytes):
// _goal, extra, runtime.
int32_t actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetRandomDestination_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerSetRandomDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14220, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14221, 1);
  return 1;
}
DETIP_NATIVE(sub_821B6B40, actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise);

// actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise(stream, goal): a MonkeyPlayerSetRandomTarget goal (the guest's
// structure table gives it node type 14056): the goal, its settings and its running state (40 bytes): _goal, extra,
// runtime.
int32_t actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerSetRandomTarget_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerSetRandomTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14222, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14223, 1);
  return 1;
}
DETIP_NATIVE(sub_821B6CE0, actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise);

// actorMindGoal_MonkeyPlayerWait_Serialise(stream, goal): a MonkeyPlayerWait goal (the guest's structure table gives
// it node type 14057): the goal, its settings and its running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_MonkeyPlayerWait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_MonkeyPlayerWait_s* goal) {
  SetSize<actorMindGoal_MonkeyPlayerWait_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14224, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14225, 1);
  return 1;
}
DETIP_NATIVE(sub_821B6E90, actorMindGoal_MonkeyPlayerWait_Serialise);

// actorMindGoal_ObserveTarget_Serialise(stream, goal): an ObserveTarget goal (the guest's structure table gives it
// node type 14058): the goal, its settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ObserveTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ObserveTarget_s* goal) {
  SetSize<actorMindGoal_ObserveTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14226, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14227, 1);
  return 1;
}
DETIP_NATIVE(sub_821B7040, actorMindGoal_ObserveTarget_Serialise);

// actorMindGoal_PopDestinationPosition_Serialise(stream, goal): a PopDestinationPosition goal (the guest's structure
// table gives it node type 14059): the goal, its settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_PopDestinationPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_PopDestinationPosition_s* goal) {
  SetSize<actorMindGoal_PopDestinationPosition_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14228, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14229, 1);
  return 1;
}
DETIP_NATIVE(sub_821B71E0, actorMindGoal_PopDestinationPosition_Serialise);

// actorMindGoal_ReformAtPosition_Serialise(stream, goal): a ReformAtPosition goal: the goal, its settings and its
// running state (52 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ReformAtPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReformAtPosition_s* goal) {
  SetSize<actorMindGoal_ReformAtPosition_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14230, 1, actorMindGoal_ReformAtPosition_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14231, 1, actorMindGoal_ReformAtPosition_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B7380, actorMindGoal_ReformAtPosition_Serialise);

// actorMindGoal_ReturnToSetupPosition_Serialise(stream, goal): a ReturnToSetupPosition goal: the goal, its settings
// and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ReturnToSetupPosition_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ReturnToSetupPosition_s* goal) {
  SetSize<actorMindGoal_ReturnToSetupPosition_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14232, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14233, 1);
  return 1;
}
DETIP_NATIVE(sub_821B7510, actorMindGoal_ReturnToSetupPosition_Serialise);

// actorMindGoal_ScaleActor_Serialise(stream, goal): a ScaleActor goal: the goal, its settings and its running state
// (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ScaleActor_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ScaleActor_s* goal) {
  SetSize<actorMindGoal_ScaleActor_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14234, 1, actorMindGoal_ScaleActor_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14235, 1);
  return 1;
}
DETIP_NATIVE(sub_821B76B0, actorMindGoal_ScaleActor_Serialise);

// actorMindGoal_SetActorPadSticks_Serialise(stream, goal): a SetActorPadSticks goal: the goal, its settings and its
// running state (48 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetActorPadSticks_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetActorPadSticks_s* goal) {
  SetSize<actorMindGoal_SetActorPadSticks_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14236, 1, actorMindGoal_SetActorPadSticks_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14237, 1);
  return 1;
}
DETIP_NATIVE(sub_821B7840, actorMindGoal_SetActorPadSticks_Serialise);

// actorMindGoal_SetAttackState_Serialise(stream, goal): a SetAttackState goal: the goal, its settings and its
// running state (88 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetAttackState_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetAttackState_s* goal) {
  SetSize<actorMindGoal_SetAttackState_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14238, 1, actorMindGoal_SetState_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14239, 1);
  return 1;
}
DETIP_NATIVE(sub_821B79E0, actorMindGoal_SetAttackState_Serialise);

// actorMindGoal_SetBodyFlag_Serialise(stream, goal): a SetBodyFlag goal: the goal, its settings and its running
// state (76 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetBodyFlag_s* goal) {
  SetSize<actorMindGoal_SetBodyFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14240, 1, actorMindGoal_SetBodyFlag_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14241, 1);
  return 1;
}
DETIP_NATIVE(sub_821B7B80, actorMindGoal_SetBodyFlag_Serialise);

// actorMindGoal_SetDestinationToPoint_Serialise(stream, goal): a SetDestinationToPoint goal: the goal, its settings
// and its running state (40 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetDestinationToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetDestinationToPoint_s* goal) {
  SetSize<actorMindGoal_SetDestinationToPoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14242, 1, actorMindGoal_SetDestinationToPoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14243, 1, actorMindGoal_SetDestinationToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B7D20, actorMindGoal_SetDestinationToPoint_Serialise);

// actorMindGoal_SetGoalFlag_Serialise(stream, goal): a SetGoalFlag goal: the goal, its settings and its running
// state (72 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetGoalFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetGoalFlag_s* goal) {
  SetSize<actorMindGoal_SetGoalFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14244, 1, actorMindGoal_SetGoalFlag_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14245, 1);
  return 1;
}
DETIP_NATIVE(sub_821B7EA8, actorMindGoal_SetGoalFlag_Serialise);

// actorMindGoal_SetHitsEnabled_Serialise(stream, goal): a SetHitsEnabled goal: the goal, its settings and its
// running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetHitsEnabled_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetHitsEnabled_s* goal) {
  SetSize<actorMindGoal_SetHitsEnabled_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14246, 1, actorMindGoal_SetHitsEnabled_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14247, 1);
  return 1;
}
DETIP_NATIVE(sub_821B8048, actorMindGoal_SetHitsEnabled_Serialise);

// actorMindGoal_SetNoAttackTimer_Serialise(stream, goal): a SetNoAttackTimer goal: the goal, its settings and its
// running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetNoAttackTimer_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetNoAttackTimer_s* goal) {
  SetSize<actorMindGoal_SetNoAttackTimer_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14248, 1, actorMindGoal_SetNoAttackTimer_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14249, 1);
  return 1;
}
DETIP_NATIVE(sub_821B81D8, actorMindGoal_SetNoAttackTimer_Serialise);

// actorMindGoal_SetPath_Serialise(stream, goal): a SetPath goal: the goal, its settings and its running state (36
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetPath_s* goal) {
  SetSize<actorMindGoal_SetPath_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14250, 1, actorMindGoal_SetPath_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14251, 1);
  return 1;
}
DETIP_NATIVE(sub_821B8378, actorMindGoal_SetPath_Serialise);

// actorMindGoal_SetState_Serialise(stream, goal): a SetState goal: the goal, its settings and its running state (88
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetState_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetState_s* goal) {
  SetSize<actorMindGoal_SetState_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14252, 1, actorMindGoal_SetState_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14253, 1);
  return 1;
}
DETIP_NATIVE(sub_821B8518, actorMindGoal_SetState_Serialise);

// actorMindGoal_SetStateIfAnimIsAtEnd_Serialise(stream, goal): a SetStateIfAnimIsAtEnd goal: the goal, its settings
// and its running state (92 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetStateIfAnimIsAtEnd_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfAnimIsAtEnd_s* goal) {
  SetSize<actorMindGoal_SetStateIfAnimIsAtEnd_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14254, 1, actorMindGoal_SetStateIfAnimIsAtEnd_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14255, 1);
  return 1;
}
DETIP_NATIVE(sub_821B86B8, actorMindGoal_SetStateIfAnimIsAtEnd_Serialise);

// actorMindGoal_SetStateIfFlag_Serialise(stream, goal): a SetStateIfFlag goal: the goal, its settings and its
// running state (144 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetStateIfFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlag_s* goal) {
  SetSize<actorMindGoal_SetStateIfFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14256, 1, actorMindGoal_SetStateIfFlag_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14257, 1);
  return 1;
}
DETIP_NATIVE(sub_821B8858, actorMindGoal_SetStateIfFlag_Serialise);

// actorMindGoal_SetStateIfFlagRnd_Serialise(stream, goal): a SetStateIfFlagRnd goal: the goal, its settings and its
// running state (148 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SetStateIfFlagRnd_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SetStateIfFlagRnd_s* goal) {
  SetSize<actorMindGoal_SetStateIfFlagRnd_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14258, 1, actorMindGoal_SetStateIfFlagRnd_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14259, 1);
  return 1;
}
DETIP_NATIVE(sub_821B89F8, actorMindGoal_SetStateIfFlagRnd_Serialise);

// actorMindGoal_ShuffleToDestination_Serialise(stream, goal): a ShuffleToDestination goal: the goal, its settings
// and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_ShuffleToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_ShuffleToDestination_s* goal) {
  SetSize<actorMindGoal_ShuffleToDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14260, 1);
  SerialiseMember(stream, &goal->runtime, "runtime", 14261, 1, actorMindGoal_SetDestinationToPoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B8B98, actorMindGoal_ShuffleToDestination_Serialise);

// actorMindGoal_SimulateButtonPress_Serialise(stream, goal): a SimulateButtonPress goal: the goal, its settings and
// its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SimulateButtonPress_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPress_s* goal) {
  SetSize<actorMindGoal_SimulateButtonPress_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14262, 1, actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14263, 1, actorMindGoal_SimulateButtonPress_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B8D28, actorMindGoal_SimulateButtonPress_Serialise);

// actorMindGoal_SimulateButtonPressWithAbort_Serialise(stream, goal): a SimulateButtonPressWithAbort goal: the goal,
// its settings and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_SimulateButtonPressWithAbort_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_SimulateButtonPressWithAbort_s* goal) {
  SetSize<actorMindGoal_SimulateButtonPressWithAbort_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14264, 1, actorMindGoal_SimulateButtonPressWithAbort_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14265, 1, actorMindGoal_SimulateButtonPress_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B8EA0, actorMindGoal_SimulateButtonPressWithAbort_Serialise);

// actorMindGoal_StandIdle_Serialise(stream, goal): a StandIdle goal: the goal, its settings and its running state
// (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_StandIdle_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StandIdle_s* goal) {
  SetSize<actorMindGoal_StandIdle_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14266, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14267, 1);
  return 1;
}
DETIP_NATIVE(sub_821B9018, actorMindGoal_StandIdle_Serialise);

// actorMindGoal_StepInDirection_Serialise(stream, goal): a StepInDirection goal: the goal, its settings and its
// running state (48 bytes): _goal, extra, runtime.
int32_t actorMindGoal_StepInDirection_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_StepInDirection_s* goal) {
  SetSize<actorMindGoal_StepInDirection_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14268, 1, actorMindGoal_StepInDirection_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14269, 1, actorMindGoal_StepInDirection_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B91B8, actorMindGoal_StepInDirection_Serialise);

// actorMindGoal_TakeOff_Serialise(stream, goal): a TakeOff goal: the goal, its settings and its running state (40
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_TakeOff_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TakeOff_s* goal) {
  SetSize<actorMindGoal_TakeOff_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14270, 1, actorMindGoal_TakeOff_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14271, 1, actorMindGoal_TakeOff_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9340, actorMindGoal_TakeOff_Serialise);

// actorMindGoal_TraverseClimbPole_Serialise(stream, goal): a TraverseClimbPole goal: the goal, its settings and its
// running state (40 bytes): _goal, extra, runtime.
int32_t actorMindGoal_TraverseClimbPole_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TraverseClimbPole_s* goal) {
  SetSize<actorMindGoal_TraverseClimbPole_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14272, 1, actorMindGoal_TraverseClimbPole_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14273, 1, actorMindGoal_TraverseClimbPole_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B94C8, actorMindGoal_TraverseClimbPole_Serialise);

// actorMindGoal_TurnToFaceAvatar_Serialise(stream, goal): a TurnToFaceAvatar goal: the goal, its settings and its
// running state (36 bytes): _goal, extra, runtime.
int32_t actorMindGoal_TurnToFaceAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceAvatar_s* goal) {
  SetSize<actorMindGoal_TurnToFaceAvatar_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14274, 1, actorMindGoal_TurnToFaceAvatar_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14275, 1, actorMindGoal_TurnToFacePoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9650, actorMindGoal_TurnToFaceAvatar_Serialise);

// actorMindGoal_TurnToFaceDestination_Serialise(stream, goal): a TurnToFaceDestination goal: the goal, its settings
// and its running state (36 bytes): _goal, extra, runtime.
int32_t actorMindGoal_TurnToFaceDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceDestination_s* goal) {
  SetSize<actorMindGoal_TurnToFaceDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14276, 1, actorMindGoal_TurnToFaceDestination_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14277, 1, actorMindGoal_TurnToFacePoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B97E0, actorMindGoal_TurnToFaceDestination_Serialise);

// actorMindGoal_TurnToFacePoint_Serialise(stream, goal): a TurnToFacePoint goal: the goal, its settings and its
// running state (44 bytes): _goal, extra, runtime.
int32_t actorMindGoal_TurnToFacePoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFacePoint_s* goal) {
  SetSize<actorMindGoal_TurnToFacePoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14278, 1, actorMindGoal_TurnToFacePoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14279, 1, actorMindGoal_TurnToFacePoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9970, actorMindGoal_TurnToFacePoint_Serialise);

// actorMindGoal_TurnToFaceTarget_Serialise(stream, goal): a TurnToFaceTarget goal: the goal, its settings and its
// running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_TurnToFaceTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_TurnToFaceTarget_s* goal) {
  SetSize<actorMindGoal_TurnToFaceTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14280, 1, actorMindGoal_TurnToFaceTarget_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14281, 1, actorMindGoal_TurnToFacePoint_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9B00, actorMindGoal_TurnToFaceTarget_Serialise);

// actorMindGoal_Wait_Serialise(stream, goal): a Wait goal: the goal, its settings and its running state (32 bytes):
// _goal, extra, runtime.
int32_t actorMindGoal_Wait_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Wait_s* goal) {
  SetSize<actorMindGoal_Wait_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14282, 1, actorMindGoal_SetNoAttackTimer_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14283, 1, actorMindGoal_CameraShot_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9C88, actorMindGoal_Wait_Serialise);

// actorMindGoal_WaitForFlag_Serialise(stream, goal): a WaitForFlag goal: the goal, its settings and its running
// state (76 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WaitForFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForFlag_s* goal) {
  SetSize<actorMindGoal_WaitForFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14284, 1, actorMindGoal_WaitForFlag_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14285, 1, actorMindGoal_WaitForPath_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9E10, actorMindGoal_WaitForFlag_Serialise);

// actorMindGoal_WaitForPath_Serialise(stream, goal): a WaitForPath goal: the goal, its settings and its running
// state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WaitForPath_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPath_s* goal) {
  SetSize<actorMindGoal_WaitForPath_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14286, 1, actorMindGoal_WaitForPath_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14287, 1, actorMindGoal_WaitForPath_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821B9F98, actorMindGoal_WaitForPath_Serialise);

// actorMindGoal_WaitForPinataBodyFlag_Serialise(stream, goal): a WaitForPinataBodyFlag goal: the goal, its settings
// and its running state (32 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WaitForPinataBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitForPinataBodyFlag_s* goal) {
  SetSize<actorMindGoal_WaitForPinataBodyFlag_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14288, 1, actorMindGoal_WaitForPinataBodyFlag_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14289, 1, actorMindGoal_WaitForPath_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BA120, actorMindGoal_WaitForPinataBodyFlag_Serialise);

// actorMindGoal_WaitUntilCanAttack_Serialise(stream, goal): a WaitUntilCanAttack goal: the goal, its settings and
// its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WaitUntilCanAttack_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilCanAttack_s* goal) {
  SetSize<actorMindGoal_WaitUntilCanAttack_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14290, 1, actorMindGoal_WaitUntilCanAttack_Extra_Serialise);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14291, 1);
  return 1;
}
DETIP_NATIVE(sub_821BA2A8, actorMindGoal_WaitUntilCanAttack_Serialise);

// actorMindGoal_WaitUntilInputEnabled_Serialise(stream, goal): a WaitUntilInputEnabled goal: the goal, its settings
// and its running state (28 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WaitUntilInputEnabled_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WaitUntilInputEnabled_s* goal) {
  SetSize<actorMindGoal_WaitUntilInputEnabled_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14292, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14293, 1);
  return 1;
}
DETIP_NATIVE(sub_821BA438, actorMindGoal_WaitUntilInputEnabled_Serialise);

// actorMindGoal_WalkToDestination_Serialise(stream, goal): a WalkToDestination goal: the goal, its settings and its
// running state (64 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToDestination_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestination_s* goal) {
  SetSize<actorMindGoal_WalkToDestination_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14294, 1, actorMindGoal_WalkToDestination_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14295, 1, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BA5D8, actorMindGoal_WalkToDestination_Serialise);

// actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise(stream, goal): a WalkToDestinationIgnoreObstructions
// goal: the goal, its settings and its running state (220 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationIgnoreObstructions_s* goal) {
  SetSize<actorMindGoal_WalkToDestinationIgnoreObstructions_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14296, 1, actorMindGoal_WalkToDestinationIgnoreObstructions_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14297, 1, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BA768, actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise);

// actorMindGoal_WalkToDestinationSurfaceAware_Serialise(stream, goal): a WalkToDestinationSurfaceAware goal: the
// goal, its settings and its running state (224 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToDestinationSurfaceAware_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToDestinationSurfaceAware_s* goal) {
  SetSize<actorMindGoal_WalkToDestinationSurfaceAware_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14298, 1, actorMindGoal_WalkToDestinationSurfaceAware_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14299, 1, actorMindGoal_WalkToDestinationSurfaceAware_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BA8F8, actorMindGoal_WalkToDestinationSurfaceAware_Serialise);

// actorMindGoal_WalkToPoint_Serialise(stream, goal): a WalkToPoint goal: the goal, its settings and its running
// state (72 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToPoint_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToPoint_s* goal) {
  SetSize<actorMindGoal_WalkToPoint_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14300, 1, actorMindGoal_WalkToPoint_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14301, 1, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BAA88, actorMindGoal_WalkToPoint_Serialise);

// actorMindGoal_WalkToTarget_Serialise(stream, goal): a WalkToTarget goal: the goal, its settings and its running
// state (72 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToTarget_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTarget_s* goal) {
  SetSize<actorMindGoal_WalkToTarget_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14302, 1, actorMindGoal_WalkToTarget_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14303, 1, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BAC18, actorMindGoal_WalkToTarget_Serialise);

// actorMindGoal_WalkToTargetAvatar_Serialise(stream, goal): a WalkToTargetAvatar goal: the goal, its settings and
// its running state (76 bytes): _goal, extra, runtime.
int32_t actorMindGoal_WalkToTargetAvatar_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_WalkToTargetAvatar_s* goal) {
  SetSize<actorMindGoal_WalkToTargetAvatar_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseMember(stream, &goal->extra, "extra", 14304, 1, actorMindGoal_WalkToTargetAvatar_Extra_Serialise);
  SerialiseMember(stream, &goal->runtime, "runtime", 14305, 1, actorMindGoal_WalkToTargetAvatar_Runtime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BADA8, actorMindGoal_WalkToTargetAvatar_Serialise);

// actorMindGoal_Worried_Serialise(stream, goal): a Worried goal: the goal, its settings and its running state (28
// bytes): _goal, extra, runtime.
int32_t actorMindGoal_Worried_Serialise(serialise::serialiseStream_s* stream, actorMindGoal_Worried_s* goal) {
  SetSize<actorMindGoal_Worried_s>(stream);
  SerialiseMember(stream, &goal->_goal, "_goal", kNodeGoal, 1, actorMindGoal_Serialise);
  SerialiseUnsaved(stream, &goal->extra, "extra", 14306, 1);
  SerialiseUnsaved(stream, &goal->runtime, "runtime", 14307, 1);
  return 1;
}
DETIP_NATIVE(sub_821BAF38, actorMindGoal_Worried_Serialise);

// actorMindGoalSerialiseInstall(): every goal type's _Serialise under its node type (14001 plus its id), as the guest's
// structure function table has them, so a read stream can make a mind's goals by their node types. Native only; runs
// once before the first native load.
void actorMindGoalSerialiseInstall() {
  Install<actorMindGoal_Null_s, actorMindGoal_Null_Serialise>(actorMindGoalId_Null);
  Install<actorMindGoal_AvatarCamAttachedToCentreOfActors_s, actorMindGoal_AvatarCamAttachedToCentreOfActors_Serialise>(actorMindGoalId_AvatarCamAttachedToCentreOfActors);
  Install<actorMindGoal_AvatarCamAttachedToFocalActor_s, actorMindGoal_AvatarCamAttachedToFocalActor_Serialise>(actorMindGoalId_AvatarCamAttachedToFocalActor);
  Install<actorMindGoal_AvatarCamAttachedToHead_s, actorMindGoal_AvatarCamAttachedToHead_Serialise>(actorMindGoalId_AvatarCamAttachedToHead);
  Install<actorMindGoal_AvatarCamBouncerBoardCam_s, actorMindGoal_AvatarCamBouncerBoardCam_Serialise>(actorMindGoalId_AvatarCamBouncerBoardCam);
  Install<actorMindGoal_AvatarCamBoundedCam_s, actorMindGoal_AvatarCamBoundedCam_Serialise>(actorMindGoalId_AvatarCamBoundedCam);
  Install<actorMindGoal_AvatarCamCouchSocial_s, actorMindGoal_AvatarCamCouchSocial_Serialise>(actorMindGoalId_AvatarCamCouchSocial);
  Install<actorMindGoal_AvatarCamFight_s, actorMindGoal_AvatarCamFight_Serialise>(actorMindGoalId_AvatarCamFight);
  Install<actorMindGoal_AvatarCamFrameAvatar_s, actorMindGoal_AvatarCamFrameAvatar_Serialise>(actorMindGoalId_AvatarCamFrameAvatar);
  Install<actorMindGoal_AvatarCamSpinningAroundFocalActor_s, actorMindGoal_AvatarCamSpinningAroundFocalActor_Serialise>(actorMindGoalId_AvatarCamSpinningAroundFocalActor);
  Install<actorMindGoal_AvatarCamStaticPosition_s, actorMindGoal_AvatarCamStaticPosition_Serialise>(actorMindGoalId_AvatarCamStaticPosition);
  Install<actorMindGoal_AvatarCamTotemCam_s, actorMindGoal_AvatarCamTotemCam_Serialise>(actorMindGoalId_AvatarCamTotemCam);
  Install<actorMindGoal_BeginScript_s, actorMindGoal_BeginScript_Serialise>(actorMindGoalId_BeginScript);
  Install<actorMindGoal_CalloutExec_s, actorMindGoal_CalloutExec_Serialise>(actorMindGoalId_CalloutExec);
  Install<actorMindGoal_CameraShot_s, actorMindGoal_CameraShot_Serialise>(actorMindGoalId_CameraShot);
  Install<actorMindGoal_Celebrate_s, actorMindGoal_Celebrate_Serialise>(actorMindGoalId_Celebrate);
  Install<actorMindGoal_CelebrateIfFlag_s, actorMindGoal_CelebrateIfFlag_Serialise>(actorMindGoalId_CelebrateIfFlag);
  Install<actorMindGoal_ClearGoals_s, actorMindGoal_ClearGoals_Serialise>(actorMindGoalId_ClearGoals);
  Install<actorMindGoal_ClearGoalsIfExitStatus_s, actorMindGoal_ClearGoalsIfExitStatus_Serialise>(actorMindGoalId_ClearGoalsIfExitStatus);
  Install<actorMindGoal_ClearGoalsIfFarFromTarget_s, actorMindGoal_ClearGoalsIfFarFromTarget_Serialise>(actorMindGoalId_ClearGoalsIfFarFromTarget);
  Install<actorMindGoal_ClimbAround_s, actorMindGoal_ClimbAround_Serialise>(actorMindGoalId_ClimbAround);
  Install<actorMindGoal_Evade_s, actorMindGoal_Evade_Serialise>(actorMindGoalId_Evade);
  Install<actorMindGoal_EvadeFly_s, actorMindGoal_EvadeFly_Serialise>(actorMindGoalId_EvadeFly);
  Install<actorMindGoal_FlyAround_s, actorMindGoal_FlyAround_Serialise>(actorMindGoalId_FlyAround);
  Install<actorMindGoal_FlyToDestination_s, actorMindGoal_FlyToDestination_Serialise>(actorMindGoalId_FlyToDestination);
  Install<actorMindGoal_FlyToDestinationWithLand_s, actorMindGoal_FlyToDestinationWithLand_Serialise>(actorMindGoalId_FlyToDestinationWithLand);
  Install<actorMindGoal_FlyToPoint_s, actorMindGoal_FlyToPoint_Serialise>(actorMindGoalId_FlyToPoint);
  Install<actorMindGoal_FlyToPointWithDirection_s, actorMindGoal_FlyToPointWithDirection_Serialise>(actorMindGoalId_FlyToPointWithDirection);
  Install<actorMindGoal_FlyToTarget_s, actorMindGoal_FlyToTarget_Serialise>(actorMindGoalId_FlyToTarget);
  Install<actorMindGoal_FollowFocalActor_s, actorMindGoal_FollowFocalActor_Serialise>(actorMindGoalId_FollowFocalActor);
  Install<actorMindGoal_GenerateEvasionDestination_s, actorMindGoal_GenerateEvasionDestination_Serialise>(actorMindGoalId_GenerateEvasionDestination);
  Install<actorMindGoal_GenerateLandTarget_s, actorMindGoal_GenerateLandTarget_Serialise>(actorMindGoalId_GenerateLandTarget);
  Install<actorMindGoal_GenerateRandomDestination_s, actorMindGoal_GenerateRandomDestination_Serialise>(actorMindGoalId_GenerateRandomDestination);
  Install<actorMindGoal_GenerateRandomDestinationInFront_s, actorMindGoal_GenerateRandomDestinationInFront_Serialise>(actorMindGoalId_GenerateRandomDestinationInFront);
  Install<actorMindGoal_GetFlying_s, actorMindGoal_GetFlying_Serialise>(actorMindGoalId_GetFlying);
  Install<actorMindGoal_GetStanding_s, actorMindGoal_GetStanding_Serialise>(actorMindGoalId_GetStanding);
  Install<actorMindGoal_GetStandingQuick_s, actorMindGoal_GetStandingQuick_Serialise>(actorMindGoalId_GetStandingQuick);
  Install<actorMindGoal_GetWalking_s, actorMindGoal_GetWalking_Serialise>(actorMindGoalId_GetWalking);
  Install<actorMindGoal_GoToStateUsingButtons_s, actorMindGoal_GoToStateUsingButtons_Serialise>(actorMindGoalId_GoToStateUsingButtons);
  Install<actorMindGoal_Interactive_s, actorMindGoal_Interactive_Serialise>(actorMindGoalId_Interactive);
  Install<actorMindGoal_JumpToDestinationPosition_s, actorMindGoal_JumpToDestinationPosition_Serialise>(actorMindGoalId_JumpToDestinationPosition);
  Install<actorMindGoal_JumpToPath_s, actorMindGoal_JumpToPath_Serialise>(actorMindGoalId_JumpToPath);
  Install<actorMindGoal_JumpToPoint_s, actorMindGoal_JumpToPoint_Serialise>(actorMindGoalId_JumpToPoint);
  Install<actorMindGoal_LandAnywhere_s, actorMindGoal_LandAnywhere_Serialise>(actorMindGoalId_LandAnywhere);
  Install<actorMindGoal_LandAtPoint_s, actorMindGoal_LandAtPoint_Serialise>(actorMindGoalId_LandAtPoint);
  Install<actorMindGoal_LandAtTarget_s, actorMindGoal_LandAtTarget_Serialise>(actorMindGoalId_LandAtTarget);
  Install<actorMindGoal_LandImmediately_s, actorMindGoal_LandImmediately_Serialise>(actorMindGoalId_LandImmediately);
  Install<actorMindGoal_MeanderToDestination_s, actorMindGoal_MeanderToDestination_Serialise>(actorMindGoalId_MeanderToDestination);
  Install<actorMindGoal_MeanderWait_s, actorMindGoal_MeanderWait_Serialise>(actorMindGoalId_MeanderWait);
  Install<actorMindGoal_MonkeyPlayerButtonMash_s, actorMindGoal_MonkeyPlayerButtonMash_Serialise>(actorMindGoalId_MonkeyPlayerButtonMash);
  Install<actorMindGoal_MonkeyPlayerButtonPress_s, actorMindGoal_MonkeyPlayerButtonPress_Serialise>(actorMindGoalId_MonkeyPlayerButtonPress);
  Install<actorMindGoal_MonkeyPlayerMoveToDestination_s, actorMindGoal_MonkeyPlayerMoveToDestination_Serialise>(actorMindGoalId_MonkeyPlayerMoveToDestination);
  Install<actorMindGoal_MonkeyPlayerMoveToTarget_s, actorMindGoal_MonkeyPlayerMoveToTarget_Serialise>(actorMindGoalId_MonkeyPlayerMoveToTarget);
  Install<actorMindGoal_MonkeyPlayerSetDestination_s, actorMindGoal_MonkeyPlayerSetDestination_Serialise>(actorMindGoalId_MonkeyPlayerSetDestination);
  Install<actorMindGoal_MonkeyPlayerSetRandomDestination_s, actorMindGoal_MonkeyPlayerSetRandomDestination_Serialise>(actorMindGoalId_MonkeyPlayerSetRandomDestination);
  Install<actorMindGoal_MonkeyPlayerSetRandomTarget_s, actorMindGoal_MonkeyPlayerSetRandomTarget_Serialise>(actorMindGoalId_MonkeyPlayerSetRandomTarget);
  Install<actorMindGoal_MonkeyPlayerWait_s, actorMindGoal_MonkeyPlayerWait_Serialise>(actorMindGoalId_MonkeyPlayerWait);
  Install<actorMindGoal_ObserveTarget_s, actorMindGoal_ObserveTarget_Serialise>(actorMindGoalId_ObserveTarget);
  Install<actorMindGoal_PopDestinationPosition_s, actorMindGoal_PopDestinationPosition_Serialise>(actorMindGoalId_PopDestinationPosition);
  Install<actorMindGoal_ReformAtPosition_s, actorMindGoal_ReformAtPosition_Serialise>(actorMindGoalId_ReformAtPosition);
  Install<actorMindGoal_ReturnToSetupPosition_s, actorMindGoal_ReturnToSetupPosition_Serialise>(actorMindGoalId_ReturnToSetupPosition);
  Install<actorMindGoal_ScaleActor_s, actorMindGoal_ScaleActor_Serialise>(actorMindGoalId_ScaleActor);
  Install<actorMindGoal_SetActorPadSticks_s, actorMindGoal_SetActorPadSticks_Serialise>(actorMindGoalId_SetActorPadSticks);
  Install<actorMindGoal_SetAttackState_s, actorMindGoal_SetAttackState_Serialise>(actorMindGoalId_SetAttackState);
  Install<actorMindGoal_SetBodyFlag_s, actorMindGoal_SetBodyFlag_Serialise>(actorMindGoalId_SetBodyFlag);
  Install<actorMindGoal_SetDestinationToPoint_s, actorMindGoal_SetDestinationToPoint_Serialise>(actorMindGoalId_SetDestinationToPoint);
  Install<actorMindGoal_SetGoalFlag_s, actorMindGoal_SetGoalFlag_Serialise>(actorMindGoalId_SetGoalFlag);
  Install<actorMindGoal_SetHitsEnabled_s, actorMindGoal_SetHitsEnabled_Serialise>(actorMindGoalId_SetHitsEnabled);
  Install<actorMindGoal_SetNoAttackTimer_s, actorMindGoal_SetNoAttackTimer_Serialise>(actorMindGoalId_SetNoAttackTimer);
  Install<actorMindGoal_SetPath_s, actorMindGoal_SetPath_Serialise>(actorMindGoalId_SetPath);
  Install<actorMindGoal_SetState_s, actorMindGoal_SetState_Serialise>(actorMindGoalId_SetState);
  Install<actorMindGoal_SetStateIfAnimIsAtEnd_s, actorMindGoal_SetStateIfAnimIsAtEnd_Serialise>(actorMindGoalId_SetStateIfAnimIsAtEnd);
  Install<actorMindGoal_SetStateIfFlag_s, actorMindGoal_SetStateIfFlag_Serialise>(actorMindGoalId_SetStateIfFlag);
  Install<actorMindGoal_SetStateIfFlagRnd_s, actorMindGoal_SetStateIfFlagRnd_Serialise>(actorMindGoalId_SetStateIfFlagRnd);
  Install<actorMindGoal_ShuffleToDestination_s, actorMindGoal_ShuffleToDestination_Serialise>(actorMindGoalId_ShuffleToDestination);
  Install<actorMindGoal_SimulateButtonPress_s, actorMindGoal_SimulateButtonPress_Serialise>(actorMindGoalId_SimulateButtonPress);
  Install<actorMindGoal_SimulateButtonPressWithAbort_s, actorMindGoal_SimulateButtonPressWithAbort_Serialise>(actorMindGoalId_SimulateButtonPressWithAbort);
  Install<actorMindGoal_StandIdle_s, actorMindGoal_StandIdle_Serialise>(actorMindGoalId_StandIdle);
  Install<actorMindGoal_StepInDirection_s, actorMindGoal_StepInDirection_Serialise>(actorMindGoalId_StepInDirection);
  Install<actorMindGoal_TakeOff_s, actorMindGoal_TakeOff_Serialise>(actorMindGoalId_TakeOff);
  Install<actorMindGoal_TraverseClimbPole_s, actorMindGoal_TraverseClimbPole_Serialise>(actorMindGoalId_TraverseClimbPole);
  Install<actorMindGoal_TurnToFaceAvatar_s, actorMindGoal_TurnToFaceAvatar_Serialise>(actorMindGoalId_TurnToFaceAvatar);
  Install<actorMindGoal_TurnToFaceDestination_s, actorMindGoal_TurnToFaceDestination_Serialise>(actorMindGoalId_TurnToFaceDestination);
  Install<actorMindGoal_TurnToFacePoint_s, actorMindGoal_TurnToFacePoint_Serialise>(actorMindGoalId_TurnToFacePoint);
  Install<actorMindGoal_TurnToFaceTarget_s, actorMindGoal_TurnToFaceTarget_Serialise>(actorMindGoalId_TurnToFaceTarget);
  Install<actorMindGoal_Wait_s, actorMindGoal_Wait_Serialise>(actorMindGoalId_Wait);
  Install<actorMindGoal_WaitForFlag_s, actorMindGoal_WaitForFlag_Serialise>(actorMindGoalId_WaitForFlag);
  Install<actorMindGoal_WaitForPath_s, actorMindGoal_WaitForPath_Serialise>(actorMindGoalId_WaitForPath);
  Install<actorMindGoal_WaitForPinataBodyFlag_s, actorMindGoal_WaitForPinataBodyFlag_Serialise>(actorMindGoalId_WaitForPinataBodyFlag);
  Install<actorMindGoal_WaitUntilCanAttack_s, actorMindGoal_WaitUntilCanAttack_Serialise>(actorMindGoalId_WaitUntilCanAttack);
  Install<actorMindGoal_WaitUntilInputEnabled_s, actorMindGoal_WaitUntilInputEnabled_Serialise>(actorMindGoalId_WaitUntilInputEnabled);
  Install<actorMindGoal_WalkToDestination_s, actorMindGoal_WalkToDestination_Serialise>(actorMindGoalId_WalkToDestination);
  Install<actorMindGoal_WalkToDestinationIgnoreObstructions_s, actorMindGoal_WalkToDestinationIgnoreObstructions_Serialise>(actorMindGoalId_WalkToDestinationIgnoreObstructions);
  Install<actorMindGoal_WalkToDestinationSurfaceAware_s, actorMindGoal_WalkToDestinationSurfaceAware_Serialise>(actorMindGoalId_WalkToDestinationSurfaceAware);
  Install<actorMindGoal_WalkToPoint_s, actorMindGoal_WalkToPoint_Serialise>(actorMindGoalId_WalkToPoint);
  Install<actorMindGoal_WalkToTarget_s, actorMindGoal_WalkToTarget_Serialise>(actorMindGoalId_WalkToTarget);
  Install<actorMindGoal_WalkToTargetAvatar_s, actorMindGoal_WalkToTargetAvatar_Serialise>(actorMindGoalId_WalkToTargetAvatar);
  Install<actorMindGoal_Worried_s, actorMindGoal_Worried_Serialise>(actorMindGoalId_Worried);
}

}  // namespace detip::native::actor
