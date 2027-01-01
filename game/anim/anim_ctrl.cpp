// anim_ctrl, native: an animation controller: the animation it plays and the one it tweens from. Updating and building
// a controller go through the skeleton builds and the model, and wait for their native versions.

#include "game/anim/anim.h"

#include <cstdlib>
#include <cstring>

#include "game/anim/anim_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

constexpr float kDefaultTweenDuration = 0.25f;  // 0x8212F904
constexpr uint32_t kPausedTicksToFreeTween = 1800;

}  // namespace

// animCtrlAlloc(): a new cleared controller with the default tween duration.
animCtrl_s* animCtrlAlloc() {
  animCtrl_s* const ctrl = static_cast<animCtrl_s*>(gl::glMemAlloc(sizeof(animCtrl_s)));
  std::memset(ctrl, 0, sizeof(animCtrl_s));
  ctrl->cacheWorkspaceSize = 0;
  ctrl->cacheWorkspace = nullptr;
  ctrl->paused = 0;
  ctrl->tweenTime = 0.0f;
  ctrl->pausedTicks = 0;
  ctrl->tweenDuration = kDefaultTweenDuration;
  ctrl->lastCycle = 0.0f;
  return ctrl;
}
DETIP_NATIVE(sub_821C00D8, animCtrlAlloc);

// animCtrlFree(ctrl): both states, the cache workspace and the controller freed. Returns 0.
uint32_t animCtrlFree(animCtrl_s* ctrl) {
  animCtrlStateFree(&ctrl->state);
  animCtrlStateFree(&ctrl->tweenState);
  if (ctrl->cacheWorkspace != nullptr) {
    gl::glMemFree(ctrl->cacheWorkspace);
    ctrl->cacheWorkspace = nullptr;
  }
  gl::glMemFree(ctrl);
  return 0;
}
DETIP_NATIVE(sub_821C0150, animCtrlFree);

// animCtrlPausedTick(ctrl): a paused controller counts its ticks; after 1800 it drops the tween it no longer plays.
void animCtrlPausedTick(animCtrl_s* ctrl) {
  if (ctrl->paused == 0) {
    return;
  }
  ++ctrl->pausedTicks;
  if (ctrl->pausedTicks != kPausedTicksToFreeTween) {
    return;
  }
  animSetWorkSpaceBuffer(&ctrl->state.header, nullptr);
  animCtrlStateFree(&ctrl->tweenState);
  std::memset(&ctrl->tweenState, 0, sizeof(animCtrlState_s));
  ctrl->tweenTime = 0.0f;
}
DETIP_NATIVE(sub_821C01B0, animCtrlPausedTick);

// animCtrlIsJustPassedCycle(ctrl, cycle): 1 when the last update moved the position past cycle, in the direction the
// animation plays: from lastCycle up to the position forwards, down to it backwards, either across the wrap when the
// range ends below where it starts.
uint32_t animCtrlIsJustPassedCycle(animCtrl_s* ctrl, float cycle) {
  const animState* state = &ctrl->state.header;
  float high = animGetPosition(state);
  if (high == ctrl->lastCycle) {
    return 0;
  }
  float low;
  if (animGetPlayDirection(state) == 0) {
    low = ctrl->lastCycle;
  } else {
    low = high;
    high = ctrl->lastCycle;
  }
  if (high > low) {
    return !(cycle < low) && cycle < high ? 1 : 0;
  }
  return !(cycle < low) || cycle < high ? 1 : 0;
}
DETIP_NATIVE(sub_821C0588, animCtrlIsJustPassedCycle);

namespace {

constexpr uint16_t kMoveDataRotChannels = 0x7;
constexpr uint16_t kMoveDataMoveChannels = 0x70;

skeleton::skeletonMoveData* MoveDataRelative(const animState_s* state) {
  skeleton::skeletonMoveData* moveData = nullptr;
  ::detip::native::anim::animGetMoveDataRelativeBuffer(state, &moveData);
  return moveData;
}

}  // namespace

// animCtrlUpdate(ctrl, build, secs, noDecompress): the controller's animation moved on by secs (none while paused, the
// paused tick counted then), its move data updated and, unless asked not to, decompressed. The kept joint rotations of
// the build are updated. A tween still running plays on and is blended under the animation by its time left; a finished
// tween is freed. The update is counted and timed.
void animCtrlUpdate(animCtrl_s* ctrl, skeleton::skeletonBuild_s* build, float secs, int32_t noDecompress) {
  animState_s* const state = &ctrl->state.header;
  if (state->header == nullptr) {
    return;
  }
  bool paused = false;
  ctrl->updateSecs = ctrl->paused != 0 ? 0.0f : secs;
  if (ctrl->updateSecs == 0.0f) {
    paused = true;
    animCtrlPausedTick(ctrl);
  } else {
    ctrl->pausedTicks = 0;
  }
  const float position = ::detip::native::anim::animGetPosition(state);
  ctrl->lastCycle = position;
  ::detip::native::anim::animUpdateState(state, ctrl->updateSecs);
  ::detip::native::anim::animUpdateMoveData(state);
  if (noDecompress == 0) {
    ::detip::native::anim::animDecompress(state);
    ctrl->validOutput = 1;
  }
  if (build != nullptr) {
    skeleton::skeletonJointKeepRotationUpdate(build, ctrl);
  }
  const float tweenTime = ctrl->tweenTime;
  if (tweenTime > 0.0f && !paused) {
    const float updateSecs = ctrl->updateSecs;
    const float left = tweenTime - updateSecs;
    ctrl->tweenTime = left;
    if (left > 0.0f && noDecompress == 0 && ctrl->tweenState.header._skeleton.poseBuffer != nullptr) {
      animState_s* const tween = &ctrl->tweenState.header;
      ::detip::native::anim::animUpdateState(tween, updateSecs);
      ::detip::native::anim::animUpdateMoveData(tween);
      const float weight = ctrl->tweenTime / ctrl->tweenDuration;
      skeleton::skeletonMoveData* moveData = MoveDataRelative(state);
      skeleton::skeletonMoveData* const tweenMoveData = MoveDataRelative(tween);
      if (((tweenMoveData->mask | moveData->mask) & kMoveDataRotChannels) != 0) {
        moveData = tweenMoveData;
      }
      skeleton::skeletonMoveData* const output = MoveDataRelative(state);
      ::detip::native::anim::animBlend(state, output, tween, tweenMoveData, weight, state, moveData);
    } else {
      animCtrlStateFree(&ctrl->tweenState);
      std::memset(&ctrl->tweenState, 0, sizeof(animCtrlState_s));
      ctrl->tweenTime = 0.0f;
    }
  }
  const uint32_t count = ctrl->updateCount + 1;
  ctrl->updateTime += ctrl->updateSecs;
  ctrl->updateCount = count;
}
DETIP_NATIVE(sub_821C0238, animCtrlUpdate);

// animCtrlBuild(ctrl, model): with a skinned scenegraph, the animation's matrices built into the model's pose (pointed at
// it again when the pose changed, the blend shapes mapped to the model then), the pose marked valid and the blend shape
// weights copied; then the model's switches updated.
void animCtrlBuild(animCtrl_s* ctrl, model::modelInst_s* model) {
  animState_s* const state = &ctrl->state.header;
  if (state->header == nullptr) {
    return;
  }
  if (gl::glModelHasSkinnedScenegraph(model) != 0) {
    animPose_s* const pose = gl::glModelGetPose(model);
    if (ctrl->currentPoseBuffer != pose) {
      ml::mlMtx44* const buffer = pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
      ::detip::native::anim::animSetMatrixBuffer(state, buffer);
      if (::detip::native::anim::animGetNumBlendShapes(state) != 0) {
        animBlendShapeMapAnimToModel(ctrl->state.header._skeleton.blendShapeBuffer, state, model);
      }
      ctrl->currentPoseBuffer = pose;
    }
    ::detip::native::anim::animBuildMatrices(state);
    pose->valid = 1;
    if (::detip::native::anim::animGetNumBlendShapes(state) != 0) {
      const uint32_t numBlendShapes = ::detip::native::anim::animGetNumBlendShapes(state);
      animBlendShapeUpdate(ctrl->state.header._skeleton.blendShapeBuffer, static_cast<int32_t>(numBlendShapes));
    }
  }
  animSwitchUpdate(&ctrl->anSwitch, state, model);
}
DETIP_NATIVE(sub_821C0408, animCtrlBuild);

// meSetAnimation(ctrl, anim, position, duration, playMode, playDirection, aid): the controller starts anim (the playing
// animation kept to tween from when the controller tweens and has output), linear, at position (0 when it is the
// duration), played over duration (or at speed 1 without one) in the mode and direction. The relative move data starts
// cleared (a unit rotation w) when the animation moves; each custom channel drives the switch its name gives after
// "SWITCH_ID_". Returns 1.
uint32_t meSetAnimation(animCtrl_s* ctrl, const animBase* anim, float position, float duration, uint32_t playMode, uint32_t playDirection, const uint8_t* aid) {
  animState_s* const state = &ctrl->state.header;
  if (position == duration) {
    position = 0.0f;
  }
  if (state->header != nullptr && ctrl->tweenDuration > 0.0f) {
    if (ctrl->validOutput != 0) {
      animCtrlStateFree(&ctrl->tweenState);
      animCtrlStateCopy(&ctrl->tweenState, &ctrl->state, 0);
      ctrl->state.header._skeleton.poseBuffer = nullptr;
      ctrl->state.header._skeleton.blendShapeBuffer = nullptr;
    }
    ctrl->tweenTime = ctrl->tweenDuration;
  } else {
    ctrl->tweenTime = 0.0f;
  }
  animCtrlStateFree(&ctrl->state);
  ctrl->currentPoseBuffer = nullptr;
  animCtrlStateInit(&ctrl->state, anim, aid);
  ::detip::native::anim::animSetInterpMethod(state, 1);
  ::detip::native::anim::animSetPlayMode(state, playMode);
  ::detip::native::anim::animSetPosition(state, position);
  if (!(duration > 0.0f)) {
    ::detip::native::anim::animSetSpeed(state, 1.0f);
  } else {
    ::detip::native::anim::animSetSpeedAsDuration(state, duration);
  }
  ::detip::native::anim::animSetPlayDirection(state, playDirection);
  ::detip::native::anim::animSetWorkSpaceBuffer(state, nullptr);
  ctrl->lastCycle = position;
  ctrl->updateTime = 0.0f;
  ctrl->updateCount = 0;
  ctrl->validOutput = 0;

  if ((MoveDataRelative(state)->mask & kMoveDataMoveChannels) != 0) {
    ::detip::native::anim::animUpdateMoveData(state);
    skeleton::skeletonMoveData* const moveData = MoveDataRelative(state);
    moveData->x = 0.0f;
    moveData->y = 0.0f;
    moveData->z = 0.0f;
    moveData->rx = 0.0f;
    moveData->ry = 0.0f;
    moveData->rz = 0.0f;
    moveData->rw = 1.0f;
  }

  // Each custom channel's name is "SWITCH_ID_" and the switch id it drives. More than 16 channels would run on past
  // channelToSwitchId, as in the original.
  const uint32_t numChannels = ::detip::native::anim::animGetNumCustomChannels(state);
  if (numChannels != 0) {
    constexpr const char* kSwitchIdPrefix = "SWITCH_ID_";
    const size_t prefixLength = std::strlen(kSwitchIdPrefix);
    const char* names[64] = {};
    ::detip::native::anim::animGetCustomChannelNames(state, names);
    int32_t* const switchIds = ctrl->anSwitch.channelToSwitchId;
    for (uint32_t i = 0; i < numChannels; ++i) {
      switchIds[i] = static_cast<int32_t>(std::strtol(names[i] + prefixLength, nullptr, 10));
    }
  }
  ctrl->anSwitch.enabled = 1;
  skeleton::skeletonMoveData* unused = nullptr;
  ::detip::native::anim::animGetMoveDataAbsoluteBuffer(state, &unused);
  ::detip::native::anim::animGetMoveDataRelativeBuffer(state, &unused);
  return 1;
}
DETIP_NATIVE(sub_821C0648, meSetAnimation);

}  // namespace detip::native::anim
