#pragma once

// anim, native: the functions of the game's animation layer that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/anim/anim_types.h"
#include "ml/ml_types.h"

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::skeleton {

struct skeletonBuild_s;

}  // namespace detip::native::skeleton

namespace detip::native::anim {

// anim_blendshape.cpp
Ptr<float>* animBlendShapeAlloc(uint32_t numBlendShapes);
void animBlendShapeUpdate(Ptr<float>* blendShapes, int32_t numBlendShapes);
void animBlendShapeMapAnimToModel(Ptr<float>* blendShapes, const animState_s* state, model::modelInst_s* model);

// anim_switch.cpp
void animSwitchUpdate(animSwitch_s* anSwitch, const animState_s* state, model::modelInst_s* model);
int32_t animSwitch_Serialise(serialise::serialiseStream_s* stream, animSwitch_s* anSwitch);

// anim_ctrl.cpp
animCtrl_s* animCtrlAlloc();
uint32_t animCtrlFree(animCtrl_s* ctrl);
void animCtrlPausedTick(animCtrl_s* ctrl);
void animCtrlUpdate(animCtrl_s* ctrl, skeleton::skeletonBuild_s* build, float secs, int32_t noDecompress);
void animCtrlBuild(animCtrl_s* ctrl, model::modelInst_s* model);
uint32_t meSetAnimation(animCtrl_s* ctrl, const animBase* anim, float position, float duration, uint32_t playMode, uint32_t playDirection, const uint8_t* aid);
uint32_t animCtrlIsJustPassedCycle(animCtrl_s* ctrl, float cycle);

// anim_ctrl/anim_ctrl_state.cpp
void animCtrlStateInit(animCtrlState_s* state, const animBase* anim, const uint8_t* aid);
void animCtrlStateFree(animCtrlState_s* state);
void animCtrlStateCopy(animCtrlState_s* state, const animCtrlState_s* source, uint32_t unused);

// anim_event.cpp
void animEventFlushEvents(animCtrl_s* ctrl, uint32_t owner, const animEvent_Common_Structure_s* events, animEventCallback eventCallback, animFlushCallback flushCallback, void* userData);
void animEventCatchUpEvents(animCtrl_s* ctrl, uint32_t owner, const animEvent_Common_Structure_s* events, animEventCallback eventCallback, void* userData);
uint32_t animEventIsLastEventTypeOfAnim(const animEvent_Common_Structure_s* events, const animEvent_Common_Structure_s* event);
float animEventIsAnimationEventPresent(const animEvent_Common_Structure_s* events);
uint32_t meCheckEvent(animCtrl_s* ctrl, uint32_t owner, uint32_t mode, const animEvent_Common_Structure_s* event, animEventCallback callback, void* userData);

// anim_joint/anim_joint_tweak.cpp
void animJointTweakRelease(animJointTweak_s* tweak);

// anim_jointmap.cpp
void animJointMapFree(animJointMap_s* map);
uint32_t meCreateSpaceInListsForFirstTime(animJointMap_s* map, uint32_t joint, skeleton::skeletonJointCallback callback, void* userData);
uint32_t meCreateSpaceInListsByInsertion(animJointMap_s* map, uint32_t joint);

// anim_mixer.cpp
animMixer_s* animMixerAlloc(uint32_t numStreams);
void animMixerFree(animMixer_s* mixer);
uint32_t animMixerStartStream(animMixer_s* mixer, uint32_t streamId, const animMixerStreamParams_s* params, const uint8_t* aid, const animBase* anim);
uint32_t animMixerUpdate(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build, int32_t noDecompress, float secs);
void animMixerBuild(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build);
const char* animMixerGetStreamAnimationName(const animMixerStreamUnit_s* stream);
uint32_t meUpdateStream(animMixer_s* mixer, skeleton::skeletonBuild_s* build, uint32_t streamId, float secs, int32_t noDecompress, float* cycleDelta);
void meSetBindPose(const ml::mlMtx44* bindMtx, model::modelInst_s* model);
void meBlendStreams(animMixer_s* mixer, model::modelInst_s* model);

// anim_mixer/anim_mixer_serialise.cpp: a stream as a save holds it (72 bytes on the guest).
struct animMixerSerialiseStream_s {
  uint8_t animationAidHash[8];  // +0x00 assetId_s
  uint8_t eventTableName[8];    // +0x08 assetId_s
  uint32_t anCtrlExists;        // +0x10
  float duration;               // +0x14
  uint32_t blendMode;           // +0x18
  float fadeTime;               // +0x1C
  float cyclePos;               // +0x20
  uint32_t playMode;            // +0x24
  uint32_t terminateMode;       // +0x28
  float tweenDuration;          // +0x2C
  uint32_t pauseCount;          // +0x30
  float lastCycle;              // +0x34
  float tweenTime;              // +0x38
  float updateSecs;             // +0x3C
  uint32_t updateCount;         // +0x40
  uint8_t unknown_44[4];        // +0x44
};
int32_t animMixer_Serialise(serialise::serialiseStream_s* stream, Ptr<animMixer_s>* mixerPtr);
int32_t animMixerSerialiseStream_Serialise(serialise::serialiseStream_s* stream, animMixerSerialiseStream_s* save);
uint32_t animMixerIsStreamAtEnd(const animCtrl_s* ctrl);
void animMixerGetDeltaRot(animMixer_s* mixer, ml::mlRot_s* rot);
uint32_t animMixerIsStreamMoveDataPresent(const animMixer_s* mixer, uint32_t streamId);
uint32_t animMixerIsStreamRotDataPresent(const animMixer_s* mixer, uint32_t streamId);
void animMixerKillStream(animMixer_s* mixer, uint32_t streamId);
void meEnsureBufferSize(animMixer_s* mixer, uint32_t numJoints);
void meFreeStream(animMixer_s* mixer, uint32_t streamId, int32_t flushEvents);
void meUpdateBlendThreshold(animMixer_s* mixer);

// anim_pose.cpp
animPose_s* animPoseAllocExtended(uint32_t numExtendedJoints, uint32_t numJoints, int32_t createMtxBuffer);
animPose_s* animPoseAllocCopy(const animPose_s* pose);
void animPoseReset(animPose_s* pose);

// anim_table.cpp
uint32_t animTableInit(animTable_s* table);
void animTableEntryInitialiseStreamParams(animTable_s* table, const animTableEntry_s* entry, animMixerStreamParams_s* params, int32_t keepPosition, int32_t noTween);
uint32_t animTableInitAsset(const animTableAsset_s* table);
const animTableEntry_s* animTableFindEntry(const animTable_s* table, const char* label);
const animTableEntry_s* animTableFindEntryIgnoreAliases(const animTable_s* table, const char* label);
int32_t animTable_Serialise(serialise::serialiseStream_s* stream, animTable_s* table);

}  // namespace detip::native::anim
