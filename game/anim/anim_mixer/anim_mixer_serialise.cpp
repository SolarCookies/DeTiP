// anim_mixer_serialise, native: a mixer saved as its header and one animMixerSerialiseStream_s per stream, and rebuilt
// from them on load by starting each stream again and restoring its controller's timing.

#include <cstring>

#include "game/audio/audio.h"
#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/serialise/serialise.h"
#include "lib/anim/anim.h"

namespace detip::native::anim {

namespace {

constexpr uint32_t kHeaderNodeType = 18;
constexpr uint32_t kStreamNodeType = 5002;   // animMixerSerialiseStream_s
constexpr uint32_t kAssetIdNodeType = 1002;  // assetId_s
constexpr float kDefaultInfluence = -10.0f;  // 0x82BF7BFC
constexpr uint32_t kDefaultTerminateMode = 64;

// animMixerSerialise_s: the mixer's header in a save (20 bytes, the original's local).
struct animMixerSerialise_s {
  int32_t numStreams;            // +0x00
  uint32_t updateCount;          // +0x04
  uint32_t checkLoadBalanceKey;  // +0x08
  uint8_t key;                   // +0x0C
  uint8_t unknown_0D[3];         // +0x0D
  Ptr<avatar::avatarInst_s> owner;  // +0x10
};

// An assetId_s structure: begin (registering its address), assetId_Serialise, end; a failure clears it on a read.
void SerialiseAssetId(serialise::serialiseStream_s* stream, uint8_t* aid, const char* name) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, aid, name, kAssetIdNodeType, 1) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, aid, 8);
}

// The header structure, read or written from the local.
void SerialiseHeader(serialise::serialiseStream_s* stream, animMixerSerialise_s* header) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, header, "animMixerSerialise", kHeaderNodeType, 0) == 0) {
    serialise::serialiseStreamRW_Failed(stream, header, sizeof(animMixerSerialise_s));
    return;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(animMixerSerialise_s));
  serialise::RWInt(stream, &header->numStreams, "numStreams");
  serialise::RWInt(stream, &header->updateCount, "updateCount");
  serialise::RWBool(stream, &header->checkLoadBalanceKey, "checkLoadBalanceKey");
  serialise::RWByte(stream, &header->key, "key");
  serialise::RWPointer(stream, &header->owner, "owner");
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// One stream structure, read or written from the local.
void SerialiseStream(serialise::serialiseStream_s* stream, animMixerSerialiseStream_s* save) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, save, "stream", kStreamNodeType, 0) != 0) {
    animMixerSerialiseStream_Serialise(stream, save);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, save, sizeof(animMixerSerialiseStream_s));
}

}  // namespace

// animMixer_Serialise(stream, mixerPtr): a read builds a new mixer from the save and starts its streams again; a write
// saves each stream's animation, event table and timing. The load balance fields are only ever written as 0, as the
// original never copies them into the header. A stream without a controller writes its timing fields from what the
// local held before (zero here: the guest's stack). Returns 1 (the guest returns nothing).
int32_t animMixer_Serialise(serialise::serialiseStream_s* stream, Ptr<animMixer_s>* mixerPtr) {
  animMixerSerialise_s header{};
  animMixerSerialiseStream_s save{};
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead) {
    SerialiseHeader(stream, &header);
    animMixer_s* mixer = nullptr;
    if (header.numStreams == 0) {
      header.numStreams = 0;
      *mixerPtr = nullptr;
    } else {
      mixer = animMixerAlloc(static_cast<uint32_t>(header.numStreams));
      *mixerPtr = mixer;
      mixer->updateCount = header.updateCount;
      mixer->checkLoadBalance = header.checkLoadBalanceKey;
      mixer->checkLoadBalanceKey = header.key;
      mixer->checkLoadBalanceOwner = header.owner;
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    animMixerStreamParams_s params{};
    for (int32_t i = 0; i < header.numStreams; ++i) {
      SerialiseStream(stream, &save);
      std::memset(params.eventTableAid, 0, sizeof(params.eventTableAid));
      params.dataPtr = nullptr;
      params.influence = kDefaultInfluence;
      params.anim = nullptr;
      params.duration = save.duration;
      params.events = nullptr;
      params.fadeTime = save.fadeTime;
      params.blendMode = save.blendMode;
      params.startCycle = save.cyclePos;
      params.playMode = save.playMode;
      params.tweenTime = save.tweenDuration;
      params.terminateMode = save.terminateMode;
      std::memcpy(params.eventTableAid, save.eventTableName, sizeof(params.eventTableAid));
      if (save.anCtrlExists == 0) {
        continue;
      }
      // The params' anim word (+0x28) was just cleared, so the stream always starts from the saved aid.
      animMixerStartStream(mixer, static_cast<uint32_t>(i), &params, save.animationAidHash, nullptr);
      // The stream's controller takes its saved timing. A stream that failed to start has none: the guest then writes
      // to the bottom of memory; natively nothing is written.
      animCtrl_s* const ctrl = mixer->streamUnits[i].anCtrl;
      if (ctrl == nullptr) {
        continue;
      }
      ctrl->paused = static_cast<uint8_t>(save.pauseCount);
      ctrl->lastCycle = save.lastCycle;
      ctrl->tweenTime = save.tweenTime;
      ctrl->updateSecs = save.updateSecs;
      ctrl->updateCount = save.updateCount;
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  } else if (type == serialise::kStreamWrite || type == serialise::kStreamWriteStub) {
    const animMixer_s* const mixer = *mixerPtr;
    if (mixer != nullptr) {
      header.numStreams = static_cast<int32_t>(mixer->numStreams);
      header.updateCount = mixer->updateCount;
    } else {
      header.numStreams = 0;
      header.updateCount = 0;
    }
    SerialiseHeader(stream, &header);
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
    for (int32_t i = 0; i < header.numStreams; ++i) {
      const animMixerStreamUnit_s* const unit = &mixer->streamUnits[i];
      const animCtrl_s* const ctrl = unit->anCtrl;
      float duration = 0.0f;
      if (ctrl != nullptr) {
        duration = ::detip::native::anim::animGetSpeedAsDuration(&ctrl->state.header);
      }
      save.duration = duration;
      save.blendMode = ctrl != nullptr ? unit->blendMode : kBlendModeBlend;
      save.fadeTime = unit->fadeTime;
      float position = 0.0f;
      if (ctrl != nullptr) {
        position = ::detip::native::anim::animGetPosition(&ctrl->state.header);
      }
      save.cyclePos = position;
      save.playMode = ctrl != nullptr ? ::detip::native::anim::animGetPlayMode(&ctrl->state.header) : 0u;
      save.terminateMode = unit->terminateMode;
      if (unit->events != nullptr) {
        asset::assetManGetAidFromAsset(unit->events, save.eventTableName);
      } else {
        std::memset(save.eventTableName, 0, sizeof(save.eventTableName));
      }
      if (ctrl != nullptr) {
        asset::assetManGetAidFromAsset(ctrl->state.header.header, save.animationAidHash);
        save.tweenDuration = ctrl->tweenDuration;
        save.pauseCount = ctrl->paused;
        save.lastCycle = ctrl->lastCycle;
        save.tweenTime = ctrl->tweenTime;
        save.updateSecs = ctrl->updateSecs;
        save.updateCount = ctrl->updateCount;
        uint64_t aid = 0;
        std::memcpy(&aid, save.animationAidHash, sizeof(aid));
        save.anCtrlExists = aid != 0 ? 1 : 0;
      } else {
        std::memset(save.animationAidHash, 0, sizeof(save.animationAidHash));
        save.anCtrlExists = 0;
        save.terminateMode = kDefaultTerminateMode;
        save.blendMode = kBlendModeBlend;
      }
      SerialiseStream(stream, &save);
    }
    serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  }
  if (mixerPtr != nullptr) {
    serialise::serialiseStreamRW_AddressX(stream, mixerPtr->get(), "mixerAddress");
  }
  return 1;
}
DETIP_NATIVE(sub_821C1290, animMixer_Serialise);

// animMixerSerialiseStream_Serialise(stream, save): one saved stream's fields. blendMode and terminateMode leave the
// stream's success as it was. Returns 1.
int32_t animMixerSerialiseStream_Serialise(serialise::serialiseStream_s* stream, animMixerSerialiseStream_s* save) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(animMixerSerialiseStream_s));
  SerialiseAssetId(stream, save->animationAidHash, "animationAidHash");
  SerialiseAssetId(stream, save->eventTableName, "eventTableName");
  serialise::RWBool(stream, &save->anCtrlExists, "anCtrlExists");
  serialise::RWFloat(stream, &save->duration, "duration");
  serialise::RWIntLeaveSuccess(stream, &save->blendMode, "blendMode");
  serialise::RWFloat(stream, &save->fadeTime, "fadeTime");
  serialise::RWFloat(stream, &save->cyclePos, "cyclePos");
  serialise::RWInt(stream, &save->playMode, "playMode");
  serialise::RWIntLeaveSuccess(stream, &save->terminateMode, "terminateMode");
  serialise::RWFloat(stream, &save->tweenDuration, "tweenDuration");
  serialise::RWInt(stream, &save->pauseCount, "pauseCount");
  serialise::RWFloat(stream, &save->lastCycle, "lastCycle");
  serialise::RWFloat(stream, &save->tweenTime, "tweenTime");
  serialise::RWFloat(stream, &save->updateSecs, "updateSecs");
  serialise::RWInt(stream, &save->updateCount, "updateCount");
  return 1;
}
DETIP_NATIVE(sub_821C1AD8, animMixerSerialiseStream_Serialise);

}  // namespace detip::native::anim
