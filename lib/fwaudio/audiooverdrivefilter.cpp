// audiooverdrivefilter, native (stage 1 lib/fwaudio/audiooverdrivefilter.cpp): AudioOverdriveFilter_c, fwaudio's
// overdrive, an XAudio effect that distorts each channel: the input gain, then a sample below the lower threshold scaled
// by upper / lower, one above the upper threshold clipped to plus or minus 1, and one between them shaped by a quadratic
// curve, then the output gain.
//
// Parameters 0 to 3 are the input gain, output gain and the lower and upper thresholds in decibels, 4 to 7 the
// amplitudes they stand for. SetParam keeps each decibel parameter and its amplitude together, and the thresholds'
// range and ratio up to date. Parameter calls hold the mixer's lock (XAudioLock on the guest). Also here: the functions
// the XAudio effects share (Release, GetInfo and the context getter).
//
// The twelve dynamic initializers of this file's overdrive limits are in fwaudio_overdrive_limits.cpp.

#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

// The decibel parameters' defaults.
constexpr float kInputDbDefault = -20.0f;  // 0x8209C7EC
constexpr float kOutputDbDefault = 6.0f;   // 0x8209C7E8
constexpr float kLowerDbDefault = -24.0f;  // 0x8209C804

// SetParam's decibel limits.
constexpr float kGainDbMax = 6.0f;          // 0x8209C7E8: +6 dB
constexpr float kGainDbMin = -96.0f;        // 0x8209C7E4: -96 dB
constexpr float kLowerDbMin = -95.9f;       // 0x8209C7FC (bits 0xC2BFCCCD)
constexpr float kThresholdDbMax = 0.0f;     // 0x82000AC0
constexpr double kDbToExponent = 0.05;      // 0x82161350: 1 / 20
constexpr double kPowBase = 10.0;           // 0x821610F0
constexpr double kDbScale = 20.0;           // 0x82062678

AudioOverdriveFilter_c* Overdrive(AudioEffect_s* self) {
  return static_cast<AudioOverdriveFilter_c*>(self);
}

float Limit(OverdriveLimit which) {
  return AudioOverdriveFilterLimits().limits[which];
}

// pow(10, dB / 20): the amplitude of a level in decibels, rounded to float.
float Amplitude(float decibels) {
  return static_cast<float>(std::pow(kPowBase, static_cast<double>(decibels) * kDbToExponent));
}

// 20 log10(amplitude): the level of an amplitude in decibels, rounded to float.
float Decibels(float amplitude) {
  return static_cast<float>(std::log10(static_cast<double>(amplitude)) * kDbScale);
}

// The thresholds' derived range (the upper less the lower) and ratio (the upper over the lower).
void StoreRange(AudioOverdriveFilter_c* self, float upper, float lower) {
  self->range = upper - lower;
  self->ratio = upper / lower;
}

}  // namespace

// Xui::MemoryResourceFileReader::GetBuffer(self, out): the word at +4 (an effect's context, its owner) into out. 0 (the
// compiler folded every function of this shape into one, which the effects' vtables share).
int32_t Xui__MemoryResourceFileReader__GetBuffer(AudioEffect_s* self, const void** context) {
  *context = static_cast<AudioFwEffect_s*>(self)->owner;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_826DA590, Xui__MemoryResourceFileReader__GetBuffer);

// AudioOverdriveFilter_c::GetInfo(self, info): one input, flag 1 (the peak meter's vtable shares it).
int32_t AudioOverdriveFilter_c__GetInfo(AudioEffect_s* self, AudioEffectInfo_s* info) {
  (void)self;
  info->inputs = 1;
  info->flags = 1;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D840, AudioOverdriveFilter_c__GetInfo);

// AudioOverdriveFilter_c::GetParam(self, index, unused, out): parameter `index` (0 to 7) as a number into out, E_FAIL
// (and 0) for an unknown one. (The unused type argument is dropped natively.)
int32_t AudioOverdriveFilter_c__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value) {
  float number = 0.0f;
  int32_t result = platform::audio::kEffectOk;
  platform::audio::MixerLock lock;
  if (index < kOverdriveParamCount) {
    number = Overdrive(self)->params[index];
  } else {
    result = kEffectFail;
  }
  value->number = number;
  value->bytes = 0;
  return result;
}
DETIP_NATIVE(sub_82A6D858, AudioOverdriveFilter_c__GetParam);

// AudioOverdriveFilter_c::Release(self): one reference fewer (the filter's vtable shares it); the memory is the bus
// allocator's. The count left.
uint32_t AudioOverdriveFilter_c__Release(AudioEffect_s* self) {
  AudioFwEffect_s* effect = static_cast<AudioFwEffect_s*>(self);
  const uint32_t count = effect->refCount - 1;
  effect->refCount = count;
  return count;
}
DETIP_NATIVE(sub_82A6D950, AudioOverdriveFilter_c__Release);

// QuerySizeOverdriveEffect(init, size): the effect's size in bytes. 0.
int32_t QuerySizeOverdriveEffect(const void* init, uint32_t* bytes) {
  (void)init;
  *bytes = static_cast<uint32_t>(sizeof(AudioOverdriveFilter_c));
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D968, QuerySizeOverdriveEffect);

// AudioOverdriveFilter_c::Process(self, buffer): every channel's samples of the frame distorted in place. 0.
int32_t AudioOverdriveFilter_c__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame) {
  AudioOverdriveFilter_c* filter = Overdrive(self);
  if (frame->channels == 0) {
    return platform::audio::kEffectOk;
  }
  for (int32_t channel = 0; channel < static_cast<int32_t>(frame->channels); ++channel) {
    float* samples = frame->samples + static_cast<uint32_t>(channel) * platform::audio::kEffectFrameLength;
    for (uint32_t i = 0; i < platform::audio::kEffectFrameLength; ++i) {
      const float in = samples[i] * filter->params[kOverdriveInputGain];
      samples[i] = in;
      const float lower = filter->params[kOverdriveLowerThreshold];
      const float level = std::fabs(in);
      filter->level = level;
      float out;
      if (!(level >= lower)) {
        out = filter->ratio * samples[i];
      } else if (const float upper = filter->params[kOverdriveUpperThreshold]; !(level <= upper)) {
        out = samples[i] >= 0.0f ? 1.0f : -1.0f;
      } else {
        const float over = level - lower;
        const float slope = 1.0f / filter->range * over - 2.0f;
        filter->level = slope * over - upper;
        const bool negative = samples[i] < 0.0f;
        out = filter->level;
        if (!negative) {
          out = -out;
        }
      }
      samples[i] = out;
      samples[i] = out * filter->params[kOverdriveOutputGain];
    }
  }
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D978, AudioOverdriveFilter_c__Process);

// AudioOverdriveFilter_c::AudioOverdriveFilter_c(self, owner): the parameters at their defaults (the amplitudes from
// this file's overdrive limits), one reference. Returns self.
AudioOverdriveFilter_c* AudioOverdriveFilter_c__AudioOverdriveFilter_c(AudioOverdriveFilter_c* self, const void* owner) {
  self->owner = owner;
  const float upper = Limit(kUpperThresholdDefault);
  const float lower = Limit(kLowerThresholdDefault);
  const float range = upper - lower;
  const float ratio = upper / lower;
  const float inputGain = Limit(kInputGainDefault);
  const float outputGain = Limit(kOutputGainDefault);
  self->vtable = AudioOverdriveFilterFuncs();
  self->params[kOverdriveInputDb] = kInputDbDefault;
  self->refCount = 1;
  self->params[kOverdriveOutputDb] = kOutputDbDefault;
  self->params[kOverdriveLowerDb] = kLowerDbDefault;
  self->params[kOverdriveUpperDb] = 0.0f;
  self->params[kOverdriveInputGain] = inputGain;
  self->params[kOverdriveOutputGain] = outputGain;
  self->params[kOverdriveLowerThreshold] = lower;
  self->params[kOverdriveUpperThreshold] = upper;
  self->range = range;
  self->ratio = ratio;
  return self;
}
DETIP_NATIVE(sub_82A6DDF0, AudioOverdriveFilter_c__AudioOverdriveFilter_c);

// CreateOverdriveEffect(init, allocator, out): an overdrive made in the bus's allocator with the init's context as its
// owner, into out (null when the allocation failed). 0.
int32_t CreateOverdriveEffect(const AudioEffectInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect) {
  void* block = platform::audio::EffectAllocate(allocator, static_cast<uint32_t>(sizeof(AudioOverdriveFilter_c)));
  AudioOverdriveFilter_c* filter = nullptr;
  if (block != nullptr) {
    filter = AudioOverdriveFilter_c__AudioOverdriveFilter_c(static_cast<AudioOverdriveFilter_c*>(block), init->context);
  }
  *effect = filter;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6DE78, CreateOverdriveEffect);

// AudioOverdriveFilter_c::SetParam(self, index, unused, value): parameter `index` set from the number when it is within
// its limits (a threshold also on its side of the other one), with its counterpart (amplitude or decibels) and the
// thresholds' range and ratio. E_FAIL for an unknown index or a value out of range (a NaN passes the range checks).
// Retail quirk: an upper threshold amplitude out of range returns without leaving XAudio's lock; natively the lock is
// let go, as holding it would stop the mixer for good. (The unused type argument is dropped natively.)
int32_t AudioOverdriveFilter_c__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value) {
  AudioOverdriveFilter_c* filter = Overdrive(self);
  float* params = filter->params;
  platform::audio::MixerLock lock;
  int32_t result = platform::audio::kEffectOk;
  float wanted = 0.0f;
  if (index < kOverdriveParamCount) {
    wanted = value->number;
  }
  const auto outside = [&](float min, float max) { return wanted > max || wanted < min; };
  switch (index) {
    case kOverdriveInputDb:
    case kOverdriveOutputDb: {
      if (outside(kGainDbMin, kGainDbMax)) {
        result = kEffectFail;
        break;
      }
      params[index] = wanted;
      params[kOverdriveInputGain + index] = Amplitude(wanted);
      break;
    }
    case kOverdriveLowerDb: {
      if (wanted > kThresholdDbMax || wanted < kLowerDbMin || wanted > params[kOverdriveUpperDb]) {
        result = kEffectFail;
        break;
      }
      params[kOverdriveLowerDb] = wanted;
      const float lower = Amplitude(wanted);
      const float upper = params[kOverdriveUpperThreshold];
      params[kOverdriveLowerThreshold] = lower;
      StoreRange(filter, upper, lower);
      break;
    }
    case kOverdriveUpperDb: {
      if (wanted > kThresholdDbMax || wanted < kGainDbMin || wanted < params[kOverdriveLowerDb]) {
        result = kEffectFail;
        break;
      }
      params[kOverdriveUpperDb] = wanted;
      const float upper = Amplitude(wanted);
      const float lower = params[kOverdriveLowerThreshold];
      params[kOverdriveUpperThreshold] = upper;
      StoreRange(filter, upper, lower);
      break;
    }
    case kOverdriveInputGain:
    case kOverdriveOutputGain: {
      const bool input = index == kOverdriveInputGain;
      if (outside(Limit(input ? kInputGainMin : kOutputGainMin), Limit(input ? kInputGainMax : kOutputGainMax))) {
        result = kEffectFail;
        break;
      }
      params[input ? kOverdriveInputGain : kOverdriveOutputGain] = wanted;
      params[input ? kOverdriveInputDb : kOverdriveOutputDb] = Decibels(wanted);
      break;
    }
    case kOverdriveLowerThreshold: {
      if (outside(Limit(kLowerThresholdMin), Limit(kLowerThresholdMax)) || wanted > params[kOverdriveUpperThreshold]) {
        result = kEffectFail;
        break;
      }
      params[kOverdriveLowerThreshold] = wanted;
      const double log = std::log10(static_cast<double>(wanted));
      StoreRange(filter, params[kOverdriveUpperThreshold], params[kOverdriveLowerThreshold]);
      params[kOverdriveLowerDb] = static_cast<float>(log * kDbScale);
      break;
    }
    case kOverdriveUpperThreshold: {
      if (outside(Limit(kUpperThresholdMin), Limit(kUpperThresholdMax)) || wanted < params[kOverdriveLowerThreshold]) {
        return kEffectFail;
      }
      params[kOverdriveUpperThreshold] = wanted;
      const double log = std::log10(static_cast<double>(wanted));
      StoreRange(filter, params[kOverdriveUpperThreshold], params[kOverdriveLowerThreshold]);
      params[kOverdriveUpperDb] = static_cast<float>(log * kDbScale);
      break;
    }
    default:
      result = kEffectFail;
      break;
  }
  return result;
}
DETIP_NATIVE(sub_82A6DA98, AudioOverdriveFilter_c__SetParam);

// AudioOverdriveFilter_c's AddRef (0x82A6D938, the overdrive's and the filter's vtable slot 0; not a function of
// stage 1): one reference more. The count.
uint32_t AudioFwEffect_s__AddRef(AudioEffect_s* self) {
  AudioFwEffect_s* effect = static_cast<AudioFwEffect_s*>(self);
  ++effect->refCount;
  return effect->refCount;
}

// The overdrive's vtable (0x8209C828), built on first use.
const AudioEffectFuncs_s* AudioOverdriveFilterFuncs() {
  static const AudioEffectFuncs_s* const funcs = New<AudioEffectFuncs_s>(AudioEffectFuncs_s{AudioFwEffect_s__AddRef, AudioOverdriveFilter_c__Release, AudioOverdriveFilter_c__GetInfo, AudioOverdriveFilter_c__GetParam, AudioOverdriveFilter_c__SetParam, Xui__MemoryResourceFileReader__GetBuffer, AudioOverdriveFilter_c__Process, nullptr});
  return funcs;
}

}  // namespace detip::native::fwaudio
