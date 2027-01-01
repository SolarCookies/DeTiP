// avatar_anim, native: an avatar's animation: its mixer and streams, the move data that walks it, and the events it
// hears.

#include <cmath>
#include <cstddef>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "lib/anim/anim.h"
#include "lib/skeleton/skeleton.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

using namespace serialise;

constexpr uint32_t kAnimTableNodeType = 5001;

constexpr const char* kEmptyName = "";       // 0x820CC68E: no mixer or no stream
constexpr const char* kEmptyAssetName = "";  // 0x820A0E08: the stream's asset has no name

// The bytes of an asset name.
constexpr uint32_t kAssetNameSize = 128;

constexpr float kDefaultFadeTime = 0.2f;   // 0x820C92DC
constexpr float kDefaultTweenTime = 0.5f;  // 0x820CC70C
constexpr uint32_t kDefaultBlendMode = anim::kBlendModeBlend;
constexpr uint32_t kDefaultTerminateMode = 64;

constexpr uint32_t kDefaultStreams = 4;  // the streams avatarAnimSetAnim allocates a mixer with

// The messages the event callbacks send the avatar (objMsg_e).
constexpr uint32_t kMsgAnimationEvent = 11;
constexpr uint32_t kMsgAnimationEventKillAnim = 12;

// avatarAnimMoveData mask bits of a translation.
constexpr uint32_t kMoveDataTranslation = 0x70;

// The static buffer avatarAnimGetAnimationNameForStream fills (0x83EB0740).
char gStreamName[kAssetNameSize];

// An unnamed global (0x83D28C64): while it is set, avatars of other boxes take no move data
// (avatarAnimIsAvatarAllowedMoveData, inlined). Nothing in the avatar code sets it.
uint32_t gRemoteMoveDataOff = 0;

// flt_82BF7BFC, a variable (-10, the blend mode's default influence): the default stream's influence.
float gDefaultInfluence = -10.0f;

// The controller of a mixer's stream, null for none.
anim::animCtrl_s* StreamCtrl(const anim::animMixer_s* mixer, uint32_t stream) {
  return mixer->streamUnits[stream].anCtrl;
}

// The skeleton build animMixerUpdate and animMixerBuild take: the avatar's, when it has a skeleton.
skeleton::skeletonBuild_s* SkeletonBuildFor(avatarInst_s* inst) {
  return inst->_skeleton.skeleton != nullptr ? &inst->_skeleton.build : nullptr;
}

// The first stream's controller, when the avatar has a mixer and the stream one.
anim::animCtrl_s* FirstStreamCtrl(const avatarInst_s* inst) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  return mixer == nullptr ? nullptr : StreamCtrl(mixer, 0);
}

// A vector of move data scaled by the avatar's scale (its z, as the original reads it). The vector is stored first and
// the scale read after it.
void StoreScaled(const avatarInst_s* inst, mlVec* out, const mlVec& move) {
  *out = move * inst->scale.z;
}

// The avatar's message handler (objFunc_s.message) given msg.
void SendMessage(avatarInst_s* inst, avatarAnimEventMsg_s* msg) {
  obj::objInstSendMsg(&inst->objectInstance, &msg->head);
}

}  // namespace

// The global that keeps other boxes' avatars from taking move data (0x83D28C64). Native only.
uint32_t* avatarAnimRemoteMoveDataOff() {
  return &gRemoteMoveDataOff;
}

// animMixerSetStreamCycle(mixer, stream, cycle): the stream's animation moved to cycle, and the mixer dirtied. The IDA
// name avatarAnimSetStreamCycle is the beta's caller; retail inlined it and kept this.
void animMixerSetStreamCycle(anim::animMixer_s* mixer, uint32_t stream, float cycle) {
  anim::animCtrl_s* ctrl = StreamCtrl(mixer, stream);
  if (ctrl != nullptr) {
    anim::animSetPosition(&ctrl->state.header, cycle);
    ctrl->lastCycle = cycle;
  }
  mixer->dirty = 1;
}
DETIP_NATIVE(sub_821C2CD8, animMixerSetStreamCycle);

// animMixerSetStreamCycleTime(mixer, stream, duration): the stream's animation played over duration seconds, or at its
// own speed for a duration that is not positive (NaN included).
void animMixerSetStreamCycleTime(anim::animMixer_s* mixer, uint32_t stream, float duration) {
  anim::animCtrl_s* ctrl = StreamCtrl(mixer, stream);
  if (ctrl != nullptr) {
    if (duration > 0.0f) {
      anim::animSetSpeedAsDuration(&ctrl->state.header, duration);
    } else {
      anim::animSetSpeed(&ctrl->state.header, 1.0f);
    }
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}
DETIP_NATIVE(sub_821C2D48, animMixerSetStreamCycleTime);

// avatarAnim_Serialise(stream, anim): the anim component; its table as a structure of its own, cleared on a read that
// does not have one. Afterwards the mixer's streams are pointed at the table's entries again.
int32_t avatarAnim_Serialise(serialiseStream_s* stream, avatarAnim_s* anim) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarAnim_s));
  if (serialiseStreamRW_BeginStructureX(stream, anim->table, "table", kAnimTableNodeType, 1) != 0) {
    anim::animTable_Serialise(stream, anim->table);
    serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == kStreamRead) {
    anim->table = nullptr;
  }
  RWBool(stream, &anim->tableIsAsset, "tableIsAsset");
  RWPointer(stream, &anim->jointMap, "jointMap");
  RWBool(stream, &anim->forceKeepCycle, "forceKeepCycle");
  RWBool(stream, &anim->forceNoTween, "forceNoTween");
  RWBool(stream, &anim->applyMoveData, "applyMoveData");
  RWBool(stream, &anim->dontAnimateWhenCulled, "dontAnimateWhenCulled");
  if (anim->table != nullptr && anim->mixer != nullptr) {
    anim::animMixerLinkStreamStats(anim->mixer, anim->table);
  }
  return 1;
}
DETIP_NATIVE(sub_821DDD20, avatarAnim_Serialise);

// avatarAnimFreeAll(inst): the mixer and the joint map freed, and the model's pose reset to its bind pose.
void avatarAnimFreeAll(avatarInst_s* inst) {
  avatarAnim_s& anim = inst->_anim;
  if (anim.mixer != nullptr) {
    anim::animMixerFree(anim.mixer);  // the original passes a second argument, 0, which it does not read
    anim.mixer = nullptr;
  }
  if (anim.jointMap != nullptr) {
    anim::animJointTweakRelease(&anim.jointTweak.tweak);
    anim::animJointMap_s* map = anim.jointMap;
    anim::animJointMapFree(map);
    gl::glMemFree(map);
    anim.jointMap = nullptr;
  }
  if (inst->_model.draw != nullptr) {
    anim::animPose_s* pose = gl::glModelGetPose(inst->_model.draw);
    if (pose != nullptr) {
      anim::animPoseReset(pose);
    }
  }
}
DETIP_NATIVE(sub_821DDF80, avatarAnimFreeAll);

// avatarAnimAllocMixer(inst, numStreams): the avatar's mixer, allocated with numStreams streams and the avatar's event
// callbacks the first time.
anim::animMixer_s* avatarAnimAllocMixer(avatarInst_s* inst, uint32_t numStreams) {
  avatarAnim_s& anim = inst->_anim;
  if (anim.mixer == nullptr) {
    anim::animMixer_s* mixer = anim::animMixerAlloc(numStreams);
    anim.mixer = mixer;
    mixer->eventUserData = inst;
    mixer->eventCallback = meHandleAnimationEvent;
    mixer->flushCallback = meHandleAnimationEventKillAnim;
  }
  return anim.mixer;
}
DETIP_NATIVE(sub_821DE008, avatarAnimAllocMixer);

// avatarAnimSetAnim(inst, stream, params, aid): an animation started on a stream: params' own animation when it has
// one (+0x28), else the asset aid. An avatar the anim manager drives plays it over its duration times
// animDurationScale. Returns animMixerStartStream's result.
uint32_t avatarAnimSetAnim(avatarInst_s* inst, uint32_t stream, anim::animMixerStreamParams_s* params, const uint8_t* aid) {
  anim::animMixer_s* mixer = avatarAnimAllocMixer(inst, kDefaultStreams);
  inst->_skeleton.build.resetAnimation = 1;
  uint32_t started;
  if (params->anim != nullptr) {
    started = anim::animMixerStartStream(mixer, stream, params, nullptr, params->anim);
  } else {
    started = anim::animMixerStartStream(mixer, stream, params, aid, nullptr);
  }
  if (inst->animManagerList != -1 && started != 0) {
    anim::animCtrl_s* ctrl = StreamCtrl(mixer, stream);
    float duration;
    if (ctrl != nullptr) {
      duration = anim::animGetSpeedAsDuration(&ctrl->state.header);
    } else {
      duration = 0.0f;
    }
    const float scale = inst->animDurationScale;
    animMixerSetStreamCycleTime(mixer, stream, scale * duration);
  }
  return started;
}
DETIP_NATIVE(sub_821DE188, avatarAnimSetAnim);

// avatarAnimSetAnimDefault(inst, aid, eventsAid): aid played on stream 0 with the default stream parameters (blended,
// tween 0.5, fade 0.2) and the event table eventsAid, when it is set.
uint32_t avatarAnimSetAnimDefault(avatarInst_s* inst, const uint8_t* aid, const uint8_t* eventsAid) {
  anim::animMixerStreamParams_s params{};
  params.duration = 0.0f;
  params.startCycle = 0.0f;
  params.blendMode = kDefaultBlendMode;
  params.fadeTime = kDefaultFadeTime;
  params.playMode = 0;
  params.influence = gDefaultInfluence;
  params.terminateMode = kDefaultTerminateMode;
  params.tweenTime = kDefaultTweenTime;
  asset::StoreAid(params.eventTableAid, 0);
  params.dataPtr = nullptr;
  params.anim = nullptr;
  params.events = nullptr;
  if (eventsAid != nullptr && asset::LoadAid(eventsAid) != 0 && params.eventTableAid != eventsAid) {
    asset::StoreAid(params.eventTableAid, asset::LoadAid(eventsAid));
  }
  return avatarAnimSetAnim(inst, 0, &params, aid);
}
DETIP_NATIVE(sub_821DE078, avatarAnimSetAnimDefault);

// avatarAnimUpdateAnimation(inst): the mixer advanced by the tick; with applyMoveData, the first stream's move data
// moves and turns the avatar, its absolute buffer's scale becomes the model's, and the matrices are rebuilt.
void avatarAnimUpdateAnimation(avatarInst_s* inst) {
  if (meUpdateAnim(inst, inst->_timer.secs) == 0 || inst->_anim.applyMoveData == 0) {
    return;
  }
  mlVec delta;
  mlRot_s turn;
  const float pitch = inst->rotation.p;
  const float yaw = inst->rotation.y;
  const float roll = inst->rotation.r;
  bool moved = false;
  if (avatarAnimGetMoveDeltaForStream(inst, 0, &delta, 1) == 0) {
    delta = {};
  } else {
    moved = true;
  }
  float turnP = 0.0f;
  float turnY;
  float turnR;
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer != nullptr && anim::animMixerIsStreamRotDataPresent(mixer, 0) != 0) {
    anim::animMixerGetDeltaRot(mixer, &turn);
    moved = true;
    turnR = turn.r;
    turnY = turn.y;
    turnP = turn.p;
  } else {
    turnR = turnP;
    turnY = turnP;
  }
  float scaleX;
  float scaleY;
  float scaleZ;
  if (avatarAnimIsMoveDataPresentInStream(inst, 0) != 0) {
    anim::animCtrl_s* ctrl = StreamCtrl(inst->_anim.mixer, 0);
    skeleton::skeletonMoveData* buffer = nullptr;
    skeleton::skeletonGetMoveDataAbsoluteBuffer(ctrl->state.header.skeleton, &buffer);
    scaleY = buffer->sy;
    scaleZ = buffer->sz;
    scaleX = buffer->sx;
  } else {
    scaleZ = 1.0f;
    scaleY = scaleZ;
    scaleX = scaleZ;
    if (!moved) {
      return;
    }
  }
  turn = {turnP + pitch, turnY + yaw, turnR + roll};
  ml::mlVecRotateByRotMtx(&delta, &turn, &delta);
  mlVec position = inst->position + delta;
  avatarPosSetLocal(inst, &position);
  mlVec& modelScale = inst->_model.scale;
  if (!(scaleX == modelScale.x) || !(scaleY == modelScale.y) || !(scaleZ == modelScale.z)) {
    modelScale = {scaleX, scaleY, scaleZ};
    const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags;
    inst->_mtx.isValid = 0;
    inst->objectInstance._netsync.actualDirtyFlags = flags | kDirtyModelScale;
  }
  avatarRotSetPYR(inst, &turn);
  avatarMtxBuild(inst);
}
DETIP_NATIVE(sub_821DE248, avatarAnimUpdateAnimation);

// avatarAnimBuildAnimation(inst): the look at joints updated and the model's pose built from the mixer, while the avatar
// is visible to some view. The skeleton's reset flags are cleared afterwards.
void avatarAnimBuildAnimation(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (inst->_anim.mixer == nullptr) {
    return;
  }
  skeleton::skeletonBuild_s& build = inst->_skeleton.build;
  if (inst->_skeleton.skeleton != nullptr) {
    build.updateSecs = inst->_timer.secs;
    skeleton::skeletonLookAtUpdate(&build, build.avatar);
  }
  skeleton::skeletonBuild_s* used = SkeletonBuildFor(inst);
  if (inst->_draw.visibilityFlags != 0) {
    anim::animMixerBuild(inst->_anim.mixer, model, used);
  }
  if (inst->_skeleton.skeleton != nullptr) {
    build.resetCurrentRot = 0;
    build.resetAnimation = 0;
  }
}
DETIP_NATIVE(sub_821DE430, avatarAnimBuildAnimation);

// avatarAnimPostAttachUpdate(inst): after the avatar was attached: the mixer updated without advancing, the pose and the
// matrices rebuilt and the proximity sphere rescaled. Name proposed by the IDB; the beta has no counterpart.
void avatarAnimPostAttachUpdate(avatarInst_s* inst) {
  meUpdateAnim(inst, 0.0f);
  avatarAnimBuildAnimation(inst);
  avatarMtxBuild(inst);
  avatarExtentUpdateProximitySphereScale(inst);
}
DETIP_NATIVE(sub_821DE4D8, avatarAnimPostAttachUpdate);

// avatarAnimGetMoveDelta(inst, delta): the mixer's blended move translation, scaled: 1 when its move data has a
// translation, else 0 and delta untouched.
int32_t avatarAnimGetMoveDelta(avatarInst_s* inst, mlVec* delta) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return 0;
  }
  const skeleton::skeletonMoveData* moveData = mixer->moveDataPtr;
  if ((moveData->mask & kMoveDataTranslation) == 0) {
    return 0;
  }
  StoreScaled(inst, delta, {moveData->x, moveData->y, moveData->z});
  return 1;
}
DETIP_NATIVE(sub_821DE528, avatarAnimGetMoveDelta);

// avatarAnimGetMoveDeltaForStream(inst, stream, delta, scaled): the stream's move translation this update, times the
// avatar's scale when scaled. 0 when the stream has no move data.
int32_t avatarAnimGetMoveDeltaForStream(avatarInst_s* inst, uint32_t stream, mlVec* delta, int32_t scaled) {
  if (avatarAnimIsMoveDataPresentInStream(inst, stream) == 0) {
    return 0;
  }
  anim::animCtrl_s* ctrl = StreamCtrl(inst->_anim.mixer, stream);
  anim::animGetMoveDataTranslationRelative(&ctrl->state.header, &delta->x, &delta->y, &delta->z);
  if (scaled != 0) {
    *delta *= inst->scale.z;
  }
  return 1;
}
DETIP_NATIVE(sub_821DE598, avatarAnimGetMoveDeltaForStream);

// avatarAnimGetTotalMoveDeltaForStream(inst, stream, delta): the first stream's total move translation (its state's
// move range), scaled. Stream 0 is used whatever the stream asked for.
int32_t avatarAnimGetTotalMoveDeltaForStream(avatarInst_s* inst, [[maybe_unused]] uint32_t stream, mlVec* delta) {
  if (avatarAnimIsMoveDataPresentInStream(inst, 0) == 0) {
    return 0;
  }
  const anim::animCtrl_s* ctrl = StreamCtrl(inst->_anim.mixer, 0);
  const anim::animMoveRange& range = ctrl->state.header.moveRange;
  StoreScaled(inst, delta, {range.x, range.y, range.z});
  return 1;
}
DETIP_NATIVE(sub_821DE640, avatarAnimGetTotalMoveDeltaForStream);

// avatarAnimGetMoveDataDeltaTranslationBase(inst, stream, delta): the first stream's absolute move translation, scaled.
// Stream 0 is used whatever the stream asked for.
int32_t avatarAnimGetMoveDataDeltaTranslationBase(avatarInst_s* inst, [[maybe_unused]] uint32_t stream, mlVec* delta) {
  if (avatarAnimIsMoveDataPresentInStream(inst, 0) == 0) {
    return 0;
  }
  anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  anim::animGetMoveDataTranslationAbsolute(&ctrl->state.header, &delta->x, &delta->y, &delta->z);
  const float scale = inst->scale.z;
  *delta *= scale;
  return 1;
}
DETIP_NATIVE(sub_821DE6D8, avatarAnimGetMoveDataDeltaTranslationBase);

// avatarAnimGetStreamAnimationName(inst, stream): the name of the first stream's animation, "" without one. stream is
// not passed on: animMixerGetStreamAnimationName takes only the stream units.
const char* avatarAnimGetStreamAnimationName(avatarInst_s* inst, [[maybe_unused]] uint32_t stream) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer != nullptr && StreamCtrl(mixer, 0) != nullptr) {
    return anim::animMixerGetStreamAnimationName(mixer->streamUnits);
  }
  return kEmptyName;
}
DETIP_NATIVE(sub_821DE780, avatarAnimGetStreamAnimationName);

// avatarAnimGetStreamPlayMode(inst): the first stream's play mode, 0 without one.
uint32_t avatarAnimGetStreamPlayMode(avatarInst_s* inst) {
  const anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return 0;
  }
  return anim::animGetPlayMode(&ctrl->state.header);
}
DETIP_NATIVE(sub_821DE7D8, avatarAnimGetStreamPlayMode);

// avatarAnimGetStreamCycle(inst): the first stream's position, 0 without one.
float avatarAnimGetStreamCycle(avatarInst_s* inst) {
  const anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return 0.0f;
  }
  return anim::animGetPosition(&ctrl->state.header);
}
DETIP_NATIVE(sub_821DE830, avatarAnimGetStreamCycle);

// avatarAnimGetStreamCycleTime(inst, stream): the seconds the stream's animation plays over, 0 without one.
float avatarAnimGetStreamCycleTime(avatarInst_s* inst, uint32_t stream) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  const anim::animCtrl_s* ctrl = mixer == nullptr ? nullptr : StreamCtrl(mixer, stream);
  if (ctrl == nullptr) {
    return 0.0f;
  }
  return anim::animGetSpeedAsDuration(&ctrl->state.header);
}
DETIP_NATIVE(sub_821DE888, avatarAnimGetStreamCycleTime);

// avatarAnimGetStreamDefaultCycleTime(inst): the first stream's animation length, 0 without one.
float avatarAnimGetStreamDefaultCycleTime(avatarInst_s* inst) {
  const anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return 0.0f;
  }
  return anim::animGetLength(&ctrl->state.header);
}
DETIP_NATIVE(sub_821DE8F0, avatarAnimGetStreamDefaultCycleTime);

// avatarAnimHasStreamJustPassedCycle(inst, stream, cycle): whether the first stream passed cycle this update.
int32_t avatarAnimHasStreamJustPassedCycle(avatarInst_s* inst, [[maybe_unused]] uint32_t stream, float cycle) {
  anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return 0;
  }
  return static_cast<int32_t>(anim::animCtrlIsJustPassedCycle(ctrl, cycle));
}
DETIP_NATIVE(sub_821DE948, avatarAnimHasStreamJustPassedCycle);

// avatarAnimIsMoveDataPresentInStream(inst, stream): whether the stream moves or turns the avatar. Never for an avatar
// of another box while the remote move data switch is set.
int32_t avatarAnimIsMoveDataPresentInStream(avatarInst_s* inst, uint32_t stream) {
  if (gRemoteMoveDataOff != 0) {
    const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
    const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
    if (local != -1) {
      return 0;
    }
  }
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return 0;
  }
  if (anim::animMixerIsStreamMoveDataPresent(mixer, stream) != 0) {
    return 1;
  }
  return anim::animMixerIsStreamRotDataPresent(mixer, stream) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_821DE998, avatarAnimIsMoveDataPresentInStream);

// avatarAnimGetAnimationNameForStream(inst, stream): the asset name of the first stream's animation, in a static
// buffer; "" when there is none or it has no name.
const char* avatarAnimGetAnimationNameForStream(avatarInst_s* inst, [[maybe_unused]] uint32_t stream) {
  const anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return kEmptyName;
  }
  if (asset::assetDbFindByHash(gStreamName, ctrl->state.animAid) != 0) {
    return gStreamName;
  }
  return kEmptyAssetName;
}
DETIP_NATIVE(sub_821DEA38, avatarAnimGetAnimationNameForStream);

// avatarAnimIsStreamAtEnd(inst, stream): whether the stream's animation finished; true without one.
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  const anim::animCtrl_s* ctrl = mixer == nullptr ? nullptr : StreamCtrl(mixer, stream);
  if (ctrl == nullptr) {
    return 1;
  }
  return static_cast<int32_t>(anim::animMixerIsStreamAtEnd(ctrl));
}
DETIP_NATIVE(sub_821DEAD0, avatarAnimIsStreamAtEnd);

// avatarAnimSetStreamPlayMode(inst, stream, mode): the first stream's play mode, and the mixer dirtied.
void avatarAnimSetStreamPlayMode(avatarInst_s* inst, [[maybe_unused]] uint32_t stream, uint32_t mode) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = StreamCtrl(mixer, 0);
  if (ctrl != nullptr) {
    anim::animSetPlayMode(&ctrl->state.header, mode);
  }
  mixer->dirty = 1;
}
DETIP_NATIVE(sub_821DEB30, avatarAnimSetStreamPlayMode);

// avatarAnimIsStreamPaused(inst): whether the first stream's controller is paused.
int32_t avatarAnimIsStreamPaused(avatarInst_s* inst) {
  const anim::animCtrl_s* ctrl = FirstStreamCtrl(inst);
  if (ctrl == nullptr) {
    return 0;
  }
  return ctrl->paused != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_821DEB88, avatarAnimIsStreamPaused);

// avatarAnimGetStreamNumberOfLoops(inst): the whole loops the first stream played, |updateTime / length| rounded
// down (the truncation corrected by one where it rounded up).
int32_t avatarAnimGetStreamNumberOfLoops(avatarInst_s* inst) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return 0;
  }
  const anim::animCtrl_s* ctrl = StreamCtrl(mixer, 0);
  if (ctrl == nullptr) {
    return 0;
  }
  const float length = anim::animGetLength(&ctrl->state.header);
  const float played = ctrl->updateTime;
  const float loops = std::fabs(played / length);
  int32_t whole = ml::fpu::ConvertToInt32TowardZero(loops);
  const float back = static_cast<float>(whole);
  if (back > loops) {
    whole -= 1;
  }
  return whole;
}
DETIP_NATIVE(sub_821DEBC0, avatarAnimGetStreamNumberOfLoops);

// meHandleAnimationEvent(event, id, cycle, inst, flush): a stream's event sent to the avatar as message 11.
void meHandleAnimationEvent(const anim::animEvent_Common_Structure_s* event, uint32_t id, float cycle, void* inst, uint32_t flush) {
  avatarAnimEventMsg_s msg{};
  obj::objMsgInit(&msg.head, kMsgAnimationEvent);
  msg.cycle = cycle;
  msg.id = id;
  msg.event = event;
  msg.phase = flush;
  SendMessage(static_cast<avatarInst_s*>(inst), &msg);
}
DETIP_NATIVE(sub_821DEC78, meHandleAnimationEvent);

// meHandleAnimationEventKillAnim(event, id, cycle, inst): an event flushed with its stream, sent as message 12. The
// phase word is left as the original's frame had it (natively 0).
void meHandleAnimationEventKillAnim(const anim::animEvent_Common_Structure_s* event, uint32_t id, float cycle, void* inst) {
  avatarAnimEventMsg_s msg{};
  obj::objMsgInit(&msg.head, kMsgAnimationEventKillAnim);
  msg.cycle = cycle;
  msg.id = id;
  msg.event = event;
  SendMessage(static_cast<avatarInst_s*>(inst), &msg);
}
DETIP_NATIVE(sub_821DECE0, meHandleAnimationEventKillAnim);

// meUpdateAnim(inst, secs): the mixer advanced by secs, decompressing only while the avatar is visible. 0 without a
// mixer or while dontAnimateWhenCulled is set.
int32_t meUpdateAnim(avatarInst_s* inst, float secs) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  model::modelInst_s* model = inst->_model.draw;
  if (mixer == nullptr || inst->_anim.dontAnimateWhenCulled != 0) {
    return 0;
  }
  skeleton::skeletonBuild_s* build = SkeletonBuildFor(inst);
  const int32_t noDecompress = inst->_draw.visibilityFlags == 0 ? 1 : 0;
  anim::animMixerUpdate(mixer, model, build, noDecompress, secs);
  return 1;
}
DETIP_NATIVE(sub_821DED40, meUpdateAnim);

}  // namespace detip::native::avatar
