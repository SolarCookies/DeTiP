// avatar_sfx, native: an avatar's sound channels: set up from the channel table, requested through the scene's sound
// units and released with the avatar.

#include <atomic>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "lib/fwaudio/audiosystemwrapper.h"  // audioCueSetCone
#include "ml/ml_rotate.h"

namespace detip::native::avatar {

namespace {

// The channel table (0x82115CF0): per channel its model joint reference (-1 for none) and its two follow flags.
struct ChannelTableEntry {
  int32_t ref;
  uint8_t followPosition;
  uint8_t followRotation;
};

constexpr ChannelTableEntry kChannelTable[kSfxChannels] = {
    {-1, 0, 0}, {4, 1, 1}, {-1, 0, 0}, {-1, 0, 0}, {-1, 1, 1}, {-1, 0, 0}, {4, 1, 1}, {-1, 1, 1}, {-1, 1, 1},
};

// A byte per channel handed to the sound units (0x82115D38).
constexpr uint8_t kChannelKinds[kSfxChannels] = {0, 0, 0, 1, 0, 0, 0, 0, 0};

// The two channels avatarSfxTransferSounds leaves.
constexpr uint32_t kKeepA = 4;
constexpr uint32_t kKeepB = 7;

// The channels whose sounds play in a cone (the voice channels).
constexpr int32_t kConeChannelA = 1;
constexpr int32_t kConeChannelB = 6;

constexpr uint8_t kNoJoint = 255;
constexpr uint16_t kNoJointRef = 0xFFFF;  // a channel's joint when it has none

constexpr float kStopped = -1.0f;  // 0x820F5ABC
constexpr ml::mlVec kZeroOffset = {0.0f, 0.0f, 0.0f};  // 0x820EB760, the zero vector the joint position is offset by

}  // namespace

// avatarSfxConstruct(inst): the nine sound channels cleared and set up from the channel table (their joint from the
// model reference, when the model has it), and the volume scale 1.
void avatarSfxConstruct(avatarInst_s* inst) {
  for (uint32_t i = 0; i < kSfxChannels; ++i) {
    avatarSfxChannel_s& channel = inst->_sfx.channelData[i];
    const ChannelTableEntry& entry = kChannelTable[i];
    std::memset(&channel.sfxUnit, 0, sizeof(channel.sfxUnit));
    channel.sfxUnit.rpc.value = kStopped;
    channel.sfxUnit.sfxRef = 0;
    channel.sfxUnit.isFirstFrame = 1;
    channel.sfxUnit.rpc.variable[0] = 0;
    channel.updatePosition = static_cast<int8_t>(entry.followPosition);
    channel.updateDirection = static_cast<int8_t>(entry.followRotation);
    const int32_t ref = entry.ref;
    uint32_t joint = 0xFFFFFFFFu;
    const db::dbModel_s* model = inst->_model.model;
    if (ref != -1 && model != nullptr) {
      const uint8_t* table = db::dbModelGetJointRemap(model);
      const uint32_t index = (table != nullptr ? table[static_cast<int16_t>(ref)] : kNoJoint) & 0xFFu;
      if (index != kNoJoint) {
        joint = index;
      }
    }
    channel.jointIndex = static_cast<int16_t>(joint);
  }
  inst->_sfx.volumeScale = 1.0f;
}
DETIP_NATIVE(sub_821EC418, avatarSfxConstruct);

// avatarSfxTransferSounds(to, from): the sounds just started on the other avatar's channels moved to this one's (the
// two channels 4 and 7 stay), each under the from scene's sound unit lock: whatever this channel played is released,
// the channel copied over with its place in the sound units' list, given its new avatar, and the old one cleared. The
// volume scale comes along. An avatar waiting to be deleted takes no sounds, only the releases.
void avatarSfxTransferSounds(avatarInst_s* to, avatarInst_s* from) {
  scene::sceneSfx_s* sfx = app::appSceneGetSfx(from->scene);
  for (uint32_t i = 0; i < kSfxChannels; ++i) {
    if (i == kKeepA || i == kKeepB) {
      continue;
    }
    scene::sceneSfxUnit_s* channel = &to->_sfx.channelData[i].sfxUnit;
    scene::sceneSfxUnit_s* source = &from->_sfx.channelData[i].sfxUnit;
    if (scene::sceneSfxUnitIsPendingOrJustStarted(sfx, source) == 0) {
      continue;
    }
    if (scene::sceneSfxUnitIsActiveOrPending(sfx, channel) != 0) {
      scene::sceneSfxUnitRelease(sfx, channel);
    }
    if (to->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    thread::threadSpinLockNested_s* lock = scene::sceneSfxGetLock(sfx);
    thread::threadSpinLockNestedLock(lock);
    ds::dsLinkedListNode_s* prev = source->listNode.prevPtr;
    ds::dsLinkedListNode_s* next = source->listNode.nextPtr;
    if (channel != source) {
      std::memcpy(channel, source, sizeof(scene::sceneSfxUnit_s));
    }
    channel->listNode.prevPtr = nullptr;
    channel->listNode.nextPtr = nullptr;
    if (prev != nullptr) {
      prev->nextPtr = &channel->listNode;
    }
    channel->listNode.prevPtr = prev;
    channel->listNode.nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = &channel->listNode;
    }
    channel->avatar = to;
    std::memset(source, 0, sizeof(scene::sceneSfxUnit_s));
    std::atomic_thread_fence(std::memory_order_acq_rel);
    thread::threadSpinLockNestedUnlock(lock);
  }
  to->_sfx.volumeScale = from->_sfx.volumeScale;
}
DETIP_NATIVE(sub_821EC6E0, avatarSfxTransferSounds);

// avatarSfxReleaseAll(inst): every channel in use reset in the scene's sound units (under their lock), then the sound
// units told the avatar went.
void avatarSfxReleaseAll(avatarInst_s* inst) {
  scene::sceneSfx_s* sfx = app::appSceneGetSfx(inst->scene);
  for (uint32_t i = 0; i < kSfxChannels; ++i) {
    scene::sceneSfxUnit_s* channel = &inst->_sfx.channelData[i].sfxUnit;
    if (channel->listNode.nextPtr == nullptr && channel->listNode.prevPtr == nullptr) {
      continue;
    }
    thread::threadSpinLockNested_s* lock = scene::sceneSfxGetLock(sfx);
    thread::threadSpinLockNestedLock(lock);
    scene::meUnitReset(sfx, channel);
    thread::threadSpinLockNestedUnlock(lock);
  }
  scene::sceneSfxAvatarRemoved(inst);
}
DETIP_NATIVE(sub_821EC500, avatarSfxReleaseAll);

// avatarSfxRequestExecDefault(inst, channel, cue, a, b, c, volume): the cue named cue played on the channel, by its
// token. 0 for an empty cue.
int32_t avatarSfxRequestExecDefault(avatarInst_s* inst, uint32_t channel, const char* cue, uint32_t a, uint32_t b, uint32_t c, float volume) {
  if (cue == nullptr || cue[0] == 0) {
    return 0;
  }
  const uint32_t token = audio::audioCueIdGetToken(cue);
  return avatarSfxRequestExec(inst, channel, &token, nullptr, 0, 0, volume);
}
DETIP_NATIVE(sub_821EC590, avatarSfxRequestExecDefault);

// avatarSfxRequestExec(inst, channel, token, position, b, c, volume): the sound *token requested on the channel at
// position (null for the avatar's own) at the avatar's volume scale times volume. 0 while the avatar waits to be
// deleted, is outside a scene, or for no token.
int32_t avatarSfxRequestExec(avatarInst_s* inst, uint32_t channel, const uint32_t* token, const mlVec* position, uint32_t b, uint32_t c, float volume) {
  app::appScene_s* scene = inst->scene;
  if (inst->deleteListNode.prevPtr != nullptr || scene == nullptr || token == nullptr || *token == 0) {
    return 0;
  }
  const float scaled = inst->_sfx.volumeScale * volume;
  avatarSfxChannel_s& unit = inst->_sfx.channelData[channel];
  const uint32_t kind = kChannelKinds[channel];
  scene::sceneSfxUnitRequestHash(app::appSceneGetSfx(scene), &unit.sfxUnit, kind, inst, token, channel, position, 0, scaled);
  unit.locator = nullptr;
  return 1;
}
DETIP_NATIVE(sub_821EC628, avatarSfxRequestExec);

// avatarSfxUpdatePosition(inst, unit): a playing sound moved with its channel: to the channel's locator, joint or the
// avatar's position when it follows position, turned to its joint's forward or the avatar's facing when it follows
// rotation, and given the sound settings' cone on the voice channels.
void avatarSfxUpdatePosition(avatarInst_s* inst, scene::sceneSfxUnit_s* unit) {
  const int32_t index = static_cast<int16_t>(unit->channel);
  const avatarSfxChannel_s& channel = inst->_sfx.channelData[index];
  mlVec vector;
  mlRot_s rotation;
  if (channel.updatePosition != 0) {
    const db::dbLocatorUnit_s* locator = channel.locator;
    if (locator != nullptr) {
      model::modelInst_s* model = inst->_model.draw;
      const anim::animPose_s* joints = model != nullptr ? gl::glModelGetPose(model) : nullptr;
      db::dbLocatorGetPosition(locator, &inst->_mtx.basis, joints, &vector);
    } else {
      const uint16_t joint = static_cast<uint16_t>(channel.jointIndex);
      if (joint != kNoJointRef) {
        avatarAnimJointGetPositionOffset(inst, joint, &kZeroOffset, &vector, 0);
      } else {
        avatarPosGet(inst, &vector);
      }
    }
    unit->position = vector;
  }
  if (channel.updateDirection != 0) {
    const uint16_t joint = static_cast<uint16_t>(channel.jointIndex);
    if (joint != kNoJointRef) {
      avatarAnimJointGetRotation(inst, joint, &rotation, 0);
      vector = {0.0f, 0.0f, 1.0f};
      ml::mlVecRotateByRot(&vector, &rotation, &vector);
    } else {
      avatarRotGetDirectionVector(inst, &vector);
    }
    unit->direction = vector;
  }
  if (index == kConeChannelA || index == kConeChannelB) {
    const float* cone = audio::audioMainSettings()->voxSoundCone;
    audio::audioCueSetCone(unit->sfxRef, cone[0], cone[1], 1.0f, 1.0f, cone[2], cone[3], 1.0f, 1.0f);
  }
}
DETIP_NATIVE(sub_821EC830, avatarSfxUpdatePosition);

}  // namespace detip::native::avatar
