// anim_mixer, native: animation streams faded in and out and blended into one final state. Starting, updating,
// blending and building streams go through the asset manager, the skeleton builds and the model, and wait for their
// native versions.

#include "game/anim/anim.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/anim/anim_event_types.h"
#include "game/anim/anim_pending.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/skeleton/skeleton_types.h"
#include "lib/anim/anim.h"
#include "lib/maths/mtx44.h"
#include "math/math_euler.h"
#include "math/math_vec.h"
#include "ml/ml_quat_b2.h"
#include "core/native.h"

namespace detip::native::anim {

using ml::mlQuat;

namespace {

constexpr uint32_t kEulerOrder = 5;
constexpr uint32_t kAnimPlayModeOnce = 1;
constexpr float kInitialCycleDelta = 0.001f;  // 0x8204A4A0: a new mixer blends on its first update

// The move data channels: the rotation axes and the translation axes.
constexpr uint16_t kMoveDataRotChannels = 0x7;
constexpr uint16_t kMoveDataMoveChannels = 0x70;

// The stream's controller, null without a stream.
const animCtrl_s* UnitCtrl(const animMixer_s* mixer, uint32_t streamId) {
  return mixer->streamUnits[streamId].anCtrl;
}

// The channels the relative move data of a controller's state drives.
uint16_t MoveDataChannels(const animCtrl_s* ctrl) {
  skeleton::skeletonMoveData* moveData;
  animGetMoveDataRelativeBuffer(&ctrl->state.header, &moveData);
  return moveData->mask;
}

}  // namespace

// animMixerAlloc(numStreams): a new mixer with its stream units (just past it, in the same allocation), all cleared.
animMixer_s* animMixerAlloc(uint32_t numStreams) {
  const uint32_t size = numStreams * static_cast<uint32_t>(sizeof(animMixerStreamUnit_s)) + static_cast<uint32_t>(sizeof(animMixer_s));
  uint8_t* const block = static_cast<uint8_t*>(gl::glMemAlloc(size));
  std::memset(block, 0, size);
  animMixer_s* const mixer = reinterpret_cast<animMixer_s*>(block);
  mixer->updateCount = 0;
  mixer->finalStatePtr = nullptr;
  mixer->checkLoadBalance = 0;
  mixer->checkLoadBalanceKey = 0;
  mixer->remapBlendShapes = 1;
  mixer->streamUnits = reinterpret_cast<animMixerStreamUnit_s*>(block + sizeof(animMixer_s));
  mixer->numStreams = static_cast<uint16_t>(numStreams);
  mixer->accumulativeCycleDelta = kInitialCycleDelta;
  mixer->moveDataPtr = &mixer->moveData;
  mixer->blendThreshold = 0.0f;
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
  mixer->pausedCount = 1;
  mixer->checkLoadBalanceOwner = nullptr;
  return mixer;
}
DETIP_NATIVE(sub_821C2328, animMixerAlloc);

// animMixerFree(mixer): every stream freed (without flushing its events), then the final state's buffers and the mixer.
// The original reads the output buffer a second time before freeing it, which gives the same pointer.
void animMixerFree(animMixer_s* mixer) {
  for (uint32_t i = 0; i < mixer->numStreams; ++i) {
    meFreeStream(mixer, i, 0);
  }
  animState* const finalState = &mixer->finalState;
  if (finalState->header != nullptr) {
    float* buffer = nullptr;
    animGetOutputBuffer(finalState, &buffer);
    if (buffer != nullptr) {
      gl::glMemFree(buffer);
      finalState->_skeleton.poseBuffer = nullptr;
    }
  }
  if (finalState->_skeleton.blendShapeBuffer != nullptr) {
    gl::glMemFree(finalState->_skeleton.blendShapeBuffer);
    finalState->_skeleton.blendShapeBuffer = nullptr;
  }
  gl::glMemFree(mixer);
}
DETIP_NATIVE(sub_821C23F8, animMixerFree);

// animMixerIsStreamAtEnd(ctrl): 1 when a stream playing once has reached its end (1 forwards, 0 backwards).
uint32_t animMixerIsStreamAtEnd(const animCtrl_s* ctrl) {
  const animState* state = &ctrl->state.header;
  if (animGetPlayMode(state) != kAnimPlayModeOnce) {
    return 0;
  }
  if (animGetPlayDirection(state) == 0) {
    return animGetPosition(state) < 1.0f ? 0 : 1;
  }
  return animGetPosition(state) > 0.0f ? 0 : 1;
}
DETIP_NATIVE(sub_821C04F0, animMixerIsStreamAtEnd);

// animMixerGetDeltaRot(mixer, rot): the rotation the mixer's move data turned by, as pitch, yaw and roll: from its
// quaternion when it has one, else from its euler angles (through a quaternion).
void animMixerGetDeltaRot(animMixer_s* mixer, ml::mlRot_s* rot) {
  const skeleton::skeletonMoveData* moveData = mixer->moveDataPtr;
  if (moveData->quat != 0) {
    const mlQuat quat = {moveData->rx, moveData->ry, moveData->rz, moveData->rw};
    mlQuat normalised;
    math::mathQuatNormalize(&quat, &normalised);
    ml::mlQuatGetRotPYR(&normalised, rot);
    return;
  }
  mlQuat converted;
  float x;
  float y;
  float z;
  math::mathEulerToQuat(0, moveData->rx, moveData->ry, moveData->rz, &converted);
  math::mathQuatToEuler(&converted, kEulerOrder, &y, &x, &z);
  *rot = {x, y, z};
}
DETIP_NATIVE(sub_821C2770, animMixerGetDeltaRot);

// animMixerIsStreamMoveDataPresent(mixer, streamId): the stream's movement channels (0 without a stream).
uint32_t animMixerIsStreamMoveDataPresent(const animMixer_s* mixer, uint32_t streamId) {
  const animCtrl_s* ctrl = UnitCtrl(mixer, streamId);
  if (ctrl == nullptr) {
    return 0;
  }
  return MoveDataChannels(ctrl) & kMoveDataMoveChannels;
}
DETIP_NATIVE(sub_821C2840, animMixerIsStreamMoveDataPresent);

// animMixerIsStreamRotDataPresent(mixer, streamId): the stream's rotation channels (0 without a stream).
uint32_t animMixerIsStreamRotDataPresent(const animMixer_s* mixer, uint32_t streamId) {
  const animCtrl_s* ctrl = UnitCtrl(mixer, streamId);
  if (ctrl == nullptr) {
    return 0;
  }
  return MoveDataChannels(ctrl) & kMoveDataRotChannels;
}
DETIP_NATIVE(sub_821C28A8, animMixerIsStreamRotDataPresent);

// animMixerKillStream(mixer, streamId): the stream freed with its events flushed, and the mixer marked dirty. (IDA has
// no name here; 821C34F8, which IDA calls animMixerKillStream, is the beta's meFreeStream.)
// Stage 1 not verified yet.
void animMixerKillStream(animMixer_s* mixer, uint32_t streamId) {
  if (UnitCtrl(mixer, streamId) != nullptr) {
    meFreeStream(mixer, streamId, 1);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}
DETIP_NATIVE(sub_821C2E48, animMixerKillStream);

// meEnsureBufferSize(mixer, numJoints): the final state's output buffer reallocated to the size it needs now.
void meEnsureBufferSize(animMixer_s* mixer, uint32_t numJoints) {
  animState* const finalState = &mixer->finalState;
  float* buffer = nullptr;
  if (finalState->header != nullptr) {
    animGetOutputBuffer(finalState, &buffer);
  }
  const uint32_t size = animGetOutputBufferSize(finalState);
  void* const resized = buffer != nullptr ? gl::glMemRealloc(buffer, size) : gl::glMemAlloc(size);
  animSetOutputBuffer(finalState, static_cast<float*>(resized));
  mixer->finalStateBufferJoints = static_cast<uint16_t>(numJoints);
}
DETIP_NATIVE(sub_821C31B0, meEnsureBufferSize);

// meFreeStream(mixer, streamId, flushEvents): the stream's events flushed (when asked, and only once its controller has
// updated) and closed unless they are the caller's, its controller freed, and the mixer marked to rebuild. The guest
// stores animCtrlFree's result, 0, as the controller.
void meFreeStream(animMixer_s* mixer, uint32_t streamId, int32_t flushEvents) {
  animMixerStreamUnit_s* const unit = &mixer->streamUnits[streamId];
  animEvent_Common_Structure_s* const events = unit->events;
  if (events != nullptr) {
    if (flushEvents != 0) {
      animCtrl_s* const ctrl = unit->anCtrl;
      if (ctrl->updateCount != 0) {
        animEventFlushEvents(ctrl, streamId, events, mixer->eventCallback, mixer->flushCallback, mixer->eventUserData);
      }
    }
    if (unit->eventsShared == 0) {
      asset::assetManCloseData(unit->events);
    }
    unit->events = nullptr;
    unit->eventsShared = 0;
  }
  if (unit->anCtrl != nullptr) {
    animCtrlFree(unit->anCtrl);
    unit->anCtrl = nullptr;
  }
  mixer->finalStatePtr = nullptr;
  mixer->moveDataPtr = nullptr;
  unit->fadeDir = 0;
  unit->blendValue = 0.0f;
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}
DETIP_NATIVE(sub_821C34F8, meFreeStream);

// meUpdateBlendThreshold(mixer): the blend threshold, progressThreshold of the shortest stream's duration (0 without
// streams).
void meUpdateBlendThreshold(animMixer_s* mixer) {
  bool firstStream = true;
  float shortest = 0.0f;
  for (int32_t i = 0; i < static_cast<int32_t>(mixer->numStreams); ++i) {
    const animCtrl_s* ctrl = UnitCtrl(mixer, static_cast<uint32_t>(i));
    if (ctrl == nullptr) {
      continue;
    }
    const float duration = animGetSpeedAsDuration(&ctrl->state.header);
    if (firstStream) {
      firstStream = false;
      shortest = duration;
    } else if (duration < shortest) {
      shortest = duration;
    }
  }
  mixer->blendThreshold = mixer->progressThreshold * shortest;
}
DETIP_NATIVE(sub_821C35B8, meUpdateBlendThreshold);

namespace {

constexpr float kKeepPosition = -1.0f;         // 0x820F5ABC: the stream's start cycle keeps the old position
constexpr float kRandomPosition = -2.0f;       // 0x82161104: the stream starts at a random cycle
constexpr float kDefaultInfluence = -10.0f;    // 0x82BF7BFC: the stream's blend influence is the default
constexpr float kBlendDefaultInfluence = 0.5f; // 0x820CC70C: the default influence of a blended stream
constexpr uint32_t kInterpBlend = 2;

// The matrix buffer of a pose: its matrices, or none when it has no matrix buffer.
ml::mlMtx44* PoseMatrices(animPose_s* pose) {
  return pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
}

skeleton::skeletonMoveData* RelativeMoveData(const animState_s* state) {
  skeleton::skeletonMoveData* moveData = nullptr;
  ::detip::native::anim::animGetMoveDataRelativeBuffer(state, &moveData);
  return moveData;
}

}  // namespace

// animMixerStartStream(mixer, streamId, params, aid, anim): the stream starts the animation (the asset aid, else anim):
// its old events flushed and closed, a controller made if it has none, the start cycle kept or made random as the
// params ask, the controller's tween time set, the animation started (backwards for a negative duration). Failing,
// a stream other than 0 is freed and 0 returned. Else the stream's influence, fade, modes and events are taken from the
// params and the mixer marked to rebuild; a paused controller is paused one level less.
uint32_t animMixerStartStream(animMixer_s* mixer, uint32_t streamId, const animMixerStreamParams_s* params, const uint8_t* aid, const animBase* anim) {
  const float duration = params->duration;
  float startCycle = params->startCycle;
  const uint32_t playDirection = duration < 0.0f ? 1 : 0;
  const uint32_t playMode = params->playMode;
  animMixerStreamUnit_s* const unit = &mixer->streamUnits[streamId];
  if (unit->events != nullptr) {
    animCtrl_s* const ctrl = unit->anCtrl;
    if (ctrl->updateCount != 0) {
      animEventFlushEvents(ctrl, streamId, unit->events, mixer->eventCallback, mixer->flushCallback, mixer->eventUserData);
    }
    if (unit->eventsShared == 0) {
      asset::assetManCloseData(unit->events);
    }
    unit->events = nullptr;
    unit->eventsShared = 0;
  }
  if (unit->anCtrl == nullptr) {
    animCtrl_s* const ctrl = animCtrlAlloc();
    unit->blendValue = 0.0f;
    unit->anCtrl = ctrl;
  }
  unit->fadeDir = 1;
  if (startCycle == kKeepPosition) {
    startCycle = ::detip::native::anim::animGetPosition(&unit->anCtrl->state.header);
  } else if (startCycle == kRandomPosition) {
    uint32_t* const seed = ml::mlRndGetGlobalPtr();
    const float random = ml::mlRndInstStepOneToTwo(seed);
    startCycle = random - 1.0f;
  }
  animCtrl_s* const ctrl = unit->anCtrl;
  ctrl->tweenDuration = params->tweenTime;
  const uint32_t result = aid != nullptr ? meSetAnimation(ctrl, nullptr, startCycle, std::fabs(duration), playMode, playDirection, aid) : meSetAnimation(ctrl, anim, startCycle, std::fabs(duration), playMode, playDirection, nullptr);
  if (result == 0) {
    if (streamId != 0) {
      meFreeStream(mixer, streamId, 0);
    }
    return 0;
  }
  if (params->influence == kDefaultInfluence) {
    unit->blendInfluence = params->blendMode == kBlendModeBlend ? kBlendDefaultInfluence : 1.0f;
  }
  if (params->fadeTime == 0.0f) {
    unit->blendValue = 1.0f;
    unit->fadeDir = 0;
  }
  unit->fadeTime = params->fadeTime;
  unit->blendMode = params->blendMode;
  unit->terminateMode = params->terminateMode;
  unit->dataPtr = params->dataPtr;
  animEvent_Common_Structure_s* const events = params->events;
  if (events != nullptr) {
    unit->events = events;
    unit->eventsShared = 1;
  } else {
    uint64_t eventAid = 0;
    std::memcpy(&eventAid, params->eventTableAid, sizeof(eventAid));
    if (eventAid != 0) {
      unit->events = static_cast<animEvent_Common_Structure_s*>(asset::assetManOpen_821D1CD0(params->eventTableAid));
    }
  }
  mixer->blendThresholdIsDirty = 1;
  mixer->updateSincePausedCount = 0;
  mixer->dirty = 1;
  mixer->remapBlendShapes = 1;
  animCtrl_s* const playing = unit->anCtrl;
  if (playing->paused != 0) {
    playing->paused = static_cast<uint8_t>(playing->paused - 1);
  }
  return result;
}
DETIP_NATIVE(sub_821C24C0, animMixerStartStream);

// animMixerUpdate(mixer, model, build, noDecompress, secs): every stream updated, unless all are paused or at their end
// (their paused ticks counted then): such a mixer still rebuilds for two updates, then only on its load balance frame
// slot when it balances its load, else not at all. The streams are blended when they moved past the blend threshold or
// the mixer is dirty. Returns 1, or 0 when it skipped the update.
uint32_t animMixerUpdate(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build, int32_t noDecompress, float secs) {
  float cycleDelta = 0.0f;
  mixer->pausedCount = 1;
  for (uint32_t i = 0; i < mixer->numStreams; ++i) {
    const animCtrl_s* const ctrl = UnitCtrl(mixer, i);
    if (ctrl != nullptr && ctrl->paused == 0 && animMixerIsStreamAtEnd(ctrl) == 0) {
      mixer->pausedCount = 0;
      break;
    }
  }
  if (mixer->pausedCount != 0) {
    for (uint32_t i = 0; i < mixer->numStreams; ++i) {
      animCtrl_s* const ctrl = mixer->streamUnits[i].anCtrl;
      if (ctrl != nullptr) {
        animCtrlPausedTick(ctrl);
      }
    }
    const int32_t sincePaused = static_cast<int32_t>(mixer->updateSincePausedCount);
    if (sincePaused < 2) {
      mixer->dirty = 1;
      mixer->updateSincePausedCount = static_cast<uint32_t>(sincePaused + 1);
      mixer->remapBlendShapes = sincePaused == 0 ? 1 : 0;
    } else if (mixer->checkLoadBalance != 0) {
      const uint32_t frame = animMixerGetOwnerFrame(mixer->checkLoadBalanceOwner);
      mixer->dirty = ((frame ^ mixer->checkLoadBalanceKey) & 0x3F) == 0 ? 1 : 0;
    }
    if (mixer->dirty == 0) {
      mixer->noBuild = 1;
      return 0;
    }
  }
  mixer->noBuild = 0;
  uint32_t updated = 0;
  for (uint32_t i = 0; i < mixer->numStreams; ++i) {
    updated += meUpdateStream(mixer, build, i, secs, noDecompress, &cycleDelta);
  }
  if (mixer->blendThresholdIsDirty != 0) {
    if (mixer->progressThreshold > 0.0f) {
      mixer->blendThresholdIsDirty = 0;
      meUpdateBlendThreshold(mixer);
    }
  }
  const float accumulated = mixer->accumulativeCycleDelta + cycleDelta;
  mixer->accumulativeCycleDelta = accumulated;
  if (updated != 0 && noDecompress == 0 && (!(accumulated < mixer->blendThreshold) || mixer->dirty != 0)) {
    meBlendStreams(mixer, model);
    mixer->accumulativeCycleDelta = 0.0f;
  }
  ++mixer->updateCount;
  return 1;
}
DETIP_NATIVE(sub_821C2910, animMixerUpdate);

// animMixerBuild(mixer, model, build): unless the last update skipped, the final state's matrices built into the model's
// pose (the build's joint callbacks set on it, or cleared without a joint map), the blend shape weights copied when the
// buffer fits, and the first stream's switches updated; without streams the model takes the bind pose. A paused mixer
// marks the model's double buffered pose dirty.
void animMixerBuild(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build) {
  if (mixer->noBuild != 0) {
    return;
  }
  animCtrl_s* first = nullptr;
  for (int32_t i = 0; i < static_cast<int32_t>(mixer->numStreams); ++i) {
    first = mixer->streamUnits[i].anCtrl;
    if (first != nullptr) {
      break;
    }
  }
  if (first == nullptr) {
    meSetBindPose(maths::Mtx44Identity(), model);
  } else {
    animPose_s* const pose = gl::glModelGetPose(model);
    if (pose != nullptr) {
      ml::mlMtx44* const matrices = PoseMatrices(pose);
      animState_s* const finalState = mixer->finalStatePtr;
      skeleton::skeletonJointMap_s* const jointMap = build != nullptr ? build->activeJointMap.get() : nullptr;
      if (jointMap != nullptr) {
        const ds::dsList_s* const callbacks = jointMap->jointMap.callbacks;
        if (callbacks != nullptr) {
          const ds::dsList_s* const indices = jointMap->jointMap.indices;
          ::detip::native::anim::animSetJointCallbacks(finalState, reinterpret_cast<const skeleton::skeletonJointCallbackHandle*>(callbacks->base.get()), build, reinterpret_cast<const uint16_t*>(indices->base.get()));
        }
      } else {
        ::detip::native::anim::animClearJointCallbacks(finalState);
      }
      ::detip::native::anim::animSetMatrixBuffer(finalState, matrices);
      ::detip::native::anim::animBuildMatrices(finalState);
      pose->valid = 1;
    }
    const animState_s* const finalState = mixer->finalStatePtr;
    const uint16_t numBlendShapes = finalState->numBlendShapes;
    if (numBlendShapes != 0 && numBlendShapes == mixer->finalStateBufferBlendShapes) {
      animBlendShapeUpdate(finalState->_skeleton.blendShapeBuffer, mixer->finalStateBufferBlendShapes);
    }
    animSwitchUpdate(&first->anSwitch, mixer->finalStatePtr, model);
  }
  mixer->dirty = 0;
  if (mixer->pausedCount != 0) {
    gl::glModelSetDoubleBufferedPoseDirty(model);
  }
}
DETIP_NATIVE(sub_821C2B48, animMixerBuild);

// animMixerGetStreamAnimationName(stream): the name of the stream's animation (the aid its controller starts with), ""
// without a controller or when the database does not know it.
const char* animMixerGetStreamAnimationName(const animMixerStreamUnit_s* stream) {
  const uint8_t* const aid = stream->anCtrl != nullptr ? stream->anCtrl->state.animAid : nullptr;
  if (aid == nullptr) {
    return "";
  }
  static char name[128];  // 0x83EB0740
  if (asset::assetDbFindByHash(name, aid) != 0) {
    return name;
  }
  return "";
}
DETIP_NATIVE(sub_821C2DC0, animMixerGetStreamAnimationName);

// meUpdateStream(mixer, build, streamId, secs, noDecompress, cycleDelta): one stream's fade moved on (in, or out and
// freed at 0 for a stream fading out at its end), its events caught up on its first update, its controller updated, the
// largest cycle change kept in *cycleDelta, the events it passed called, and the mixer marked dirty when it moved. 1
// when the stream was updated.
uint32_t meUpdateStream(animMixer_s* mixer, skeleton::skeletonBuild_s* build, uint32_t streamId, float secs, int32_t noDecompress, float* cycleDelta) {
  animMixerStreamUnit_s* const unit = &mixer->streamUnits[streamId];
  const float largestDelta = *cycleDelta;
  animCtrl_s* const ctrl = unit->anCtrl;
  const animEvent_Common_Structure_s* const events = unit->events;
  if (ctrl == nullptr) {
    return 0;
  }
  const int32_t fadeDir = unit->fadeDir;
  if (fadeDir == 1) {
    const float value = unit->blendValue + 1.0f / unit->fadeTime * secs;
    unit->blendValue = value;
    if (!(value < 1.0f)) {
      unit->blendValue = 1.0f;
      unit->fadeDir = 0;
    }
  } else if (fadeDir > 1 && fadeDir <= 3) {
    const float rate = 1.0f / unit->fadeTime;
    unit->blendValue -= rate * secs;
    const float clamped = std::max(unit->blendValue, 0.0f);
    unit->blendValue = clamped;
    if (fadeDir == 3 && !(clamped > 0.0f)) {
      meFreeStream(mixer, streamId, 1);
      return 0;
    }
  }
  if (unit->terminateMode == kTerminateFadeOutAtEnd && streamId != 0 && unit->fadeDir != 3 && animMixerIsStreamAtEnd(ctrl) != 0) {
    unit->fadeDir = 3;
  }
  if (events != nullptr && ctrl->updateCount == 0) {
    animEventCatchUpEvents(ctrl, streamId, unit->events, mixer->eventCallback, mixer->eventUserData);
  }
  animCtrlUpdate(ctrl, build, secs, noDecompress);
  const float position = ::detip::native::anim::animGetPosition(&ctrl->state.header);
  const float delta = std::fabs(position - ctrl->lastCycle);
  *cycleDelta = std::max(largestDelta, delta);
  if (events != nullptr && secs > 0.0f) {
    const animEventCallback callback = mixer->eventCallback;
    void* const userData = mixer->eventUserData;
    if (callback != nullptr) {
      for (const animEvent_Common_Structure_s* event = unit->events; event->eventId != 0;) {
        meCheckEvent(ctrl, streamId, 0, event, callback, userData);
        event = animEventNext(event);
      }
    }
  }
  if (ctrl->updateSecs > 0.0f) {
    mixer->dirty = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_821C2EA0, meUpdateStream);

// meSetBindPose(bindMtx, model): every joint of the model's pose set to the bind matrix, and the pose marked valid.
void meSetBindPose(const ml::mlMtx44* bindMtx, model::modelInst_s* model) {
  animPose_s* const pose = gl::glModelGetPose(model);
  ml::mlMtx44* matrix = PoseMatrices(pose);
  for (int32_t joint = 0; joint < gl::glModelGetNumberOfJoints(model); ++joint) {
    *matrix = *bindMtx;
    ++matrix;
  }
  pose->valid = 1;
}
DETIP_NATIVE(sub_821C30E0, meSetBindPose);

// meBlendStreams(mixer, model): the streams blended into the final state: it starts as the first stream's (output buffer
// and blend shapes kept), sized for the most joints and blend shapes among the streams, then each other stream is blended
// on in its blend mode by its influence times its fade. The blend shapes are mapped to the model again when asked.
void meBlendStreams(animMixer_s* mixer, model::modelInst_s* model) {
  animCtrl_s* first = nullptr;
  for (int32_t i = 0; i < static_cast<int32_t>(mixer->numStreams); ++i) {
    first = mixer->streamUnits[i].anCtrl;
    if (first != nullptr) {
      break;
    }
  }
  if (first == nullptr) {
    return;
  }
  animState_s* const finalState = &mixer->finalState;
  Ptr<Ptr<float>> const blendShapes = mixer->finalState._skeleton.blendShapeBuffer;
  float* buffer = nullptr;
  if (mixer->finalState.header != nullptr) {
    ::detip::native::anim::animGetOutputBuffer(finalState, &buffer);
  }
  animState_s* const firstState = &first->state.header;
  ::detip::native::anim::animInitState(finalState, firstState->header);
  mixer->finalState._skeleton.blendShapeBuffer = blendShapes;
  ::detip::native::anim::animSetOutputBuffer(finalState, buffer);
  ::detip::native::anim::animSetInterpMethod(finalState, kInterpBlend);
  ::detip::native::anim::animSetPlayMode(finalState, ::detip::native::anim::animGetPlayMode(firstState));
  uint32_t numJoints = ::detip::native::anim::animGetNumJoints(firstState);
  uint32_t numBlendShapes = ::detip::native::anim::animGetNumBlendShapes(firstState);
  for (uint32_t i = 0; i < mixer->numStreams; ++i) {
    animCtrl_s* const ctrl = mixer->streamUnits[i].anCtrl;
    if (ctrl == first || ctrl == nullptr) {
      continue;
    }
    const uint32_t joints = ::detip::native::anim::animGetNumJoints(&ctrl->state.header);
    const uint32_t shapes = ::detip::native::anim::animGetNumBlendShapes(&mixer->streamUnits[i].anCtrl->state.header);
    if (joints > numJoints) {
      numJoints = joints;  // a stream with more joints does not count its blend shapes, as in the original
    } else if (shapes > numBlendShapes) {
      numBlendShapes = shapes;
    }
  }
  if (mixer->finalStateBufferJoints < numJoints) {
    meEnsureBufferSize(mixer, numJoints);
  }
  if (mixer->finalStateBufferBlendShapes < numBlendShapes) {
    if (mixer->finalState._skeleton.blendShapeBuffer != nullptr) {
      gl::glMemFree(mixer->finalState._skeleton.blendShapeBuffer);
    }
    mixer->finalState._skeleton.blendShapeBuffer = animBlendShapeAlloc(numBlendShapes);
    mixer->finalStateBufferBlendShapes = static_cast<uint16_t>(numBlendShapes);
    if (numJoints != 0) {
      meEnsureBufferSize(mixer, numJoints);
    }
  }
  mixer->finalStatePtr = firstState;
  mixer->moveDataPtr = RelativeMoveData(firstState);
  skeleton::skeletonMoveData* const moveData = &mixer->moveData;
  for (uint32_t i = 0; i < mixer->numStreams; ++i) {
    const animMixerStreamUnit_s* const unit = &mixer->streamUnits[i];
    animCtrl_s* const ctrl = unit->anCtrl;
    if (ctrl == nullptr || ctrl == first) {
      continue;
    }
    skeleton::skeletonMoveData* const streamMoveData = RelativeMoveData(&ctrl->state.header);
    const animState_s* const streamState = &unit->anCtrl->state.header;
    const uint32_t blendMode = unit->blendMode;
    const float weight = unit->blendInfluence * unit->blendValue;
    const animState_s* const stateA = mixer->finalStatePtr;
    const skeleton::skeletonMoveData* const moveDataA = mixer->moveDataPtr;
    if (blendMode == kBlendModeBlend) {
      ::detip::native::anim::animBlend(stateA, moveDataA, streamState, streamMoveData, weight, finalState, moveData);
    } else if (blendMode == kBlendModeConcat) {
      ::detip::native::anim::animBlendConcat(stateA, moveDataA, streamState, streamMoveData, weight, finalState, moveData);
    } else if (blendMode == kBlendModeOverlayAnimated) {
      ::detip::native::anim::animBlendOverlayAnimated(stateA, streamState, finalState, weight);
    }
    mixer->finalStatePtr = finalState;
    mixer->moveDataPtr = moveData;
  }
  if (mixer->remapBlendShapes != 0) {
    const animState_s* const state = mixer->finalStatePtr;
    if (state->numBlendShapes != 0) {
      animBlendShapeMapAnimToModel(state->_skeleton.blendShapeBuffer, mixer->finalStatePtr, model);
    }
    mixer->remapBlendShapes = 0;
  }
}
DETIP_NATIVE(sub_821C3230, meBlendStreams);

}  // namespace detip::native::anim
