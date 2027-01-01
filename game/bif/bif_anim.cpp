// bif_anim, native: the animation a plant part plays on its owner's anim mixer: started, stopped, paused, its speed and
// its ids.
//
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "lib/anim/anim.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"
#include "game/audio/audio.h"
#include "game/ml/ml_serialise.h"

namespace detip::native::bif {

namespace {

// The stream parameters the plant anims start with (bifAnim_meInitStreamParamsHardCoded).
constexpr float kFadeTimeDefault = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, overwritten by kHundredth
constexpr float kInfluenceDefault = -10.0f;
constexpr float kTweenTimeDefault = 0.5f;
constexpr uint32_t kPlayModeLoop = 1;
constexpr uint32_t kTerminateMode = 64;

// What an aid with no name gives as its variant: the original returns the empty string (0x820A0E08) moved past the
// stem and the prefix, which points into whatever data follows it. Natively an empty name.
constexpr char kNoVariant[] = "";

// The stream's pause count taken down by one (when it plays), and the mixer told.
void UnpauseAnimStream(bifAnim_s* anim) {
  anim::animMixer_s* mixer = anim->mixer;
  LowerPauseCount(AnimStream(anim));
  MixerSetDirty(mixer);
}

}  // namespace

// The bif stream weight (0x83DBD564): the tween time every plant anim starts with. Zero in the image; nothing in the
// IDB writes it, and bifAnim_meInitStreamParamsHardCoded is its only reader.
float& bifAnimStreamWeight() {
  static float weight = 0.0f;
  return weight;
}

// bifAnimStart(anim): the anim's stream started on the mixer at its speed; with random variation (and a variation
// range) at a random point of the range, in cycles of its duration. A stream left paused is unpaused once.
void bifAnimStart(bifAnim_s* anim) {
  anim::animMixerStreamParams_s params;
  bifAnim_meInitStreamParamsHardCoded(&params, anim);
  const uint8_t* aid = nullptr;
  if (params.anim == nullptr) {
    aid = anim->animationAid;
  }
  // The stream plays the asset aid names; the animation word is always cleared, so no animation is passed.
  anim::animMixerStartStream(anim->mixer, anim->animStreamId, &params, aid, nullptr);
  bifAnimSetAnimSpeed(anim, anim->animCycleDurationScale);
  if (anim->useRandomVariation != 0) {
    float duration = 0.0f;
    if (!(anim->animCycleDurationVariation.x == duration) || !(anim->animCycleDurationVariation.y == duration)) {
      const anim::animCtrl_s* stream = AnimStream(anim);
      if (stream != nullptr) {
        duration = anim::animGetSpeedAsDuration(&stream->state.header);
      }
      const float low = anim->animCycleDurationVariation.x * duration;
      const float high = anim->animCycleDurationVariation.y * duration;
      const uint32_t seed = NextRandomSeed();
      const float range = high - low;
      const float time = low + range * RandomUnit(seed) + duration;
      avatar::animMixerSetStreamCycleTime(anim->mixer, anim->animStreamId, time);
    }
  }
  const anim::animCtrl_s* stream = MixerStream(anim->mixer, anim->animStreamId);
  if (stream == nullptr || stream->paused == 0) {
    return;
  }
  UnpauseAnimStream(anim);
}
DETIP_NATIVE(sub_822B1198, bifAnimStart);

// bifAnimStop(anim): the anim's stream freed (its events flushed) when it plays; the mixer told either way.
void bifAnimStop(bifAnim_s* anim) {
  const uint32_t streamId = anim->animStreamId;
  anim::animMixer_s* mixer = anim->mixer;
  if (MixerStream(mixer, streamId) != nullptr) {
    anim::meFreeStream(mixer, streamId, 1);
  }
  MixerSetDirty(mixer);
}
DETIP_NATIVE(sub_822B1348, bifAnimStop);

// bifAnimUnPause(anim): the stream's pause count taken down to zero, the mixer told at each step.
void bifAnimUnPause(bifAnim_s* anim) {
  for (;;) {
    const anim::animCtrl_s* stream = AnimStream(anim);
    if (stream == nullptr || stream->paused == 0) {
      return;
    }
    UnpauseAnimStream(anim);
  }
}
DETIP_NATIVE(sub_822B13A8, bifAnimUnPause);

// bifAnimSetAnimSpeed(anim, speed): a positive speed kept and given to the stream (its cycle time the duration times
// the speed); others are ignored.
void bifAnimSetAnimSpeed(bifAnim_s* anim, float speed) {
  float duration = 0.0f;
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream != nullptr) {
    duration = anim::animGetLength(&stream->state.header);
  }
  if (!(speed > 0.0f)) {
    return;
  }
  anim->animCycleDurationScale = speed;
  avatar::animMixerSetStreamCycleTime(anim->mixer, anim->animStreamId, duration * speed);
}
DETIP_NATIVE(sub_822B1408, bifAnimSetAnimSpeed);

// bifAnimSetAnimAid(anim, aid, eventAid): the anim's ids; no event aid clears it.
void bifAnimSetAnimAid(bifAnim_s* anim, const uint8_t* aid, const uint8_t* eventAid) {
  CopyAid(anim->animationAid, aid);
  CopyAid(anim->animationEventAid, eventAid == nullptr ? kEmptyAid : eventAid);
}
DETIP_NATIVE(sub_822B14A0, bifAnimSetAnimAid);

// bifAnimIsStarted(anim): 1 when the anim's stream plays its animation aid.
uint32_t bifAnimIsStarted(const bifAnim_s* anim) {
  const anim::animMixer_s* mixer = anim->mixer;
  if (mixer == nullptr) {
    return 0;
  }
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream == nullptr) {
    return 0;
  }
  if (!AidEqual(stream->state.animAid, anim->animationAid)) {
    return 0;
  }
  return MixerStream(mixer, anim->animStreamId) != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_822B15B0, bifAnimIsStarted);

// bifAnimIsPaused(anim): 1 when the anim's stream is paused.
uint32_t bifAnimIsPaused(const bifAnim_s* anim) {
  if (anim->mixer == nullptr) {
    return 0;
  }
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream == nullptr) {
    return 0;
  }
  return stream->paused != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822B1620, bifAnimIsPaused);

// bifAnimIsComplete(anim): 1 when the anim's stream has reached the end of its cycle.
uint32_t bifAnimIsComplete(const bifAnim_s* anim) {
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream == nullptr) {
    return 0;
  }
  const float position = anim::animGetPosition(&stream->state.header);
  return !(position < 1.0f) ? 1u : 0u;
}
DETIP_NATIVE(sub_822B1670, bifAnimIsComplete);

// bifAnimGetVariantPartOfAid(aid, stem, prefix): the variant part of an aid's name, past the stem and the prefix and
// their two separators, in the asset name buffer. An aid with no name gives an empty name (see kNoVariant).
const char* bifAnimGetVariantPartOfAid(const uint8_t* aid, const char* stem, const char* prefix) {
  const uint32_t stemLength = static_cast<uint32_t>(std::strlen(stem));
  const uint32_t prefixLength = static_cast<uint32_t>(std::strlen(prefix));
  const uint32_t offset = (prefixLength + stemLength + 2) & 0xFFFFu;
  char* name = asset::assetDbGetNameBuffer();
  if (asset::assetDbFindByHash(name, aid) != 0) {
    return name + offset;
  }
  return kNoVariant;
}
DETIP_NATIVE(sub_822B16D0, bifAnimGetVariantPartOfAid);

// bifAnimGetNormalisedProgress(anim): the stream's position in its cycle clamped to 0 to 1 (0 with no stream).
float bifAnimGetNormalisedProgress(const bifAnim_s* anim) {
  float position = 0.0f;
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream != nullptr) {
    position = anim::animGetPosition(&stream->state.header);
  }
  return std::min(std::max(0.0f, position), 1.0f);
}
DETIP_NATIVE(sub_822B1780, bifAnimGetNormalisedProgress);

// bifAnim_meInitStreamParamsHardCoded(params, anim): the stream parameters' defaults, then the anim's blend mode, a
// fade time of 0.01, looping, the event aid when it names an asset that exists, and the bif stream weight as the tween
// time.
void bifAnim_meInitStreamParamsHardCoded(anim::animMixerStreamParams_s* params, const bifAnim_s* anim) {
  params->fadeTime = kFadeTimeDefault;
  params->blendMode = anim::kBlendModeBlend;
  params->influence = kInfluenceDefault;
  params->playMode = 0;
  params->duration = 0.0f;
  params->terminateMode = kTerminateMode;
  params->startCycle = 0.0f;
  params->tweenTime = kTweenTimeDefault;
  std::memset(params->eventTableAid, 0, kAidSize);
  params->dataPtr = nullptr;
  params->anim = nullptr;
  params->events = nullptr;
  params->fadeTime = 0.01f;
  params->blendMode = anim->blendMode;
  params->playMode = kPlayModeLoop;
  params->terminateMode = kTerminateMode;
  if (AidIsSet(anim->animationEventAid) && asset::assetDbExists(anim->animationEventAid) != 0) {
    CopyAid(params->eventTableAid, anim->animationEventAid);
  }
  params->startCycle = 0.0f;
  params->dataPtr = nullptr;
  params->tweenTime = bifAnimStreamWeight();
}
DETIP_NATIVE(sub_822B17F8, bifAnim_meInitStreamParamsHardCoded);

// bifAnim_Serialise(stream, anim): an anim (144 bytes): ownerAvatarName, animAidStem, animationAid,
// animationEventAid, mixer, animStreamId, animCycleDurationScale, animCycleDurationVariation, blendMode (its result not
// kept), startAnimsOnDemand and useRandomVariation. Always 1.
int32_t bifAnim_Serialise(serialise::serialiseStream_s* stream, bifAnim_s* anim) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifAnim_s)));
  serialiseStreamRW_StringX(stream, anim->ownerAvatarName, "ownerAvatarName", sizeof(anim->ownerAvatarName));
  serialiseStreamRW_StringX(stream, anim->animAidStem, "animAidStem", sizeof(anim->animAidStem));
  RWStructure(stream, &anim->animationAid, "animationAid", kNodeAssetId, 1, AidSerialise);
  RWStructure(stream, &anim->animationEventAid, "animationEventAid", kNodeAssetId, 1, AidSerialise);
  RWPointer(stream, &anim->mixer, "mixer");
  RWInt(stream, &anim->animStreamId, "animStreamId");
  RWFloat(stream, &anim->animCycleDurationScale, "animCycleDurationScale");
  RWStructure(stream, &anim->animCycleDurationVariation, "animCycleDurationVariation", kNodeV2, 1, V2Serialise);
  RWIntLeaveSuccess(stream, &anim->blendMode, "blendMode");
  RWBool(stream, &anim->startAnimsOnDemand, "startAnimsOnDemand");
  RWBool(stream, &anim->useRandomVariation, "useRandomVariation");
  return 1;
}
DETIP_NATIVE(sub_822B1918, bifAnim_Serialise);

}  // namespace detip::native::bif
