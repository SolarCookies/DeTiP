// audiostatevariablefilter, native (stage 1 lib/fwaudio/audiostatevariablefilter.cpp): AudioStateVariableFilter_c,
// fwaudio's state variable filter, an XAudio effect: a Chamberlin filter per channel whose output is the low, band or
// high pass, picked by the type parameter. The DSP manager's occlusion low pass runs on it.
//
// Parameters: 0 the cutoff in Hz (0 to 16000), 1 the resonance Q (0.01 to 10), 2 the type (below 0 low pass, 0 band
// pass, above 0 high pass). Parameter calls hold the mixer's lock (XAudioLock on the guest).

#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kMaxCutoff = 16000.0f;     // 0x8209C7A8
constexpr float kDefaultCutoff = 5000.0f;  // 0x8209C7AC
constexpr float kMinResonance = 0.01f;     // 0x8209C7B0
constexpr float kMaxResonance = 10.0f;     // 0x8209C7B4
constexpr float kPiOverRate = std::bit_cast<float>(0x3889421Fu);  // 0x8209C7C0: pi / 48000, one bit above the float nearest

enum Parameter : uint8_t { kParamCutoff, kParamResonance, kParamType };

AudioStateVariableFilter_c* Filter(AudioEffect_s* self) {
  return static_cast<AudioStateVariableFilter_c*>(self);
}

// The filter's coefficient for its cutoff: 2 sin(cutoff pi / 48000).
void UpdateCoefficient(AudioStateVariableFilter_c* self) {
  const double s = std::sin(static_cast<double>(self->cutoff * kPiOverRate));
  self->coefficient = static_cast<float>(s) * 2.0f;
}

void ClearState(AudioStateVariableFilter_c* self) {
  for (uint32_t channel = 0; channel < kFilterChannels; ++channel) {
    self->low[channel] = 0.0f;
    self->band[channel] = 0.0f;
  }
}

}  // namespace

// AudioStateVariableFilter_c::GetInfo(self, info): one input, no flags. 0.
int32_t AudioStateVariableFilter_c__GetInfo(AudioEffect_s* self, AudioEffectInfo_s* info) {
  (void)self;
  info->inputs = 1;
  info->flags = 0;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D428, AudioStateVariableFilter_c__GetInfo);

// AudioStateVariableFilter_c::GetParam(self, index, unused, out): parameter `index` as a number into out, E_FAIL (and
// 0) for an unknown one. (The unused type argument is dropped natively.)
int32_t AudioStateVariableFilter_c__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value) {
  AudioStateVariableFilter_c* filter = Filter(self);
  float number = 0.0f;
  int32_t result = platform::audio::kEffectOk;
  platform::audio::MixerLock lock;
  switch (index) {
    case kParamCutoff:
      number = filter->cutoff;
      break;
    case kParamResonance:
      number = filter->resonance;
      break;
    case kParamType:
      number = static_cast<float>(filter->type);
      break;
    default:
      result = kEffectFail;
      break;
  }
  value->number = number;
  value->bytes = 0;
  return result;
}
DETIP_NATIVE(sub_82A6D440, AudioStateVariableFilter_c__GetParam);

// QuerySizeStateVariableFilterEffect(init, size): the effect's size in bytes. 0.
int32_t QuerySizeStateVariableFilterEffect(const void* init, uint32_t* bytes) {
  (void)init;
  *bytes = static_cast<uint32_t>(sizeof(AudioStateVariableFilter_c));
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D4E8, QuerySizeStateVariableFilterEffect);

// AudioStateVariableFilter_c::Process(self, buffer): every channel's samples of the frame filtered in place. The state
// starts silent each frame while the reset byte is set. 0. (As on the guest, a seventh channel would run on the band
// state's first word and an eighth on the coefficient; the adapter hands at most six.)
int32_t AudioStateVariableFilter_c__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame) {
  AudioStateVariableFilter_c* filter = Filter(self);
  if (filter->reset != 0) {
    ClearState(filter);
  }
  if (frame->channels == 0) {
    return platform::audio::kEffectOk;
  }
  for (int32_t channel = 0; channel < static_cast<int32_t>(frame->channels); ++channel) {
    float* samples = frame->samples + static_cast<uint32_t>(channel) * platform::audio::kEffectFrameLength;
    float& low = filter->low[channel];
    float& band = filter->band[channel];
    for (uint32_t i = 0; i < platform::audio::kEffectFrameLength; ++i) {
      const float lowIn = low;
      const float bandIn = band;
      const float high = samples[i] - lowIn - filter->damping * bandIn;
      const float newBand = bandIn + filter->coefficient * high;
      band = newBand;
      const float newLow = lowIn + filter->coefficient * newBand;
      low = newLow;
      const int32_t type = filter->type;
      samples[i] = type > 0 ? high : type == 0 ? newBand : newLow;
    }
  }
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D4F8, AudioStateVariableFilter_c__Process);

// AudioStateVariableFilter_c::SetParam(self, index, unused, value): parameter `index` set from the number; E_FAIL for
// an unknown one or a value out of range (a NaN passes the range checks). The type is the value's sign (a NaN low
// pass). (The unused type argument is dropped natively.)
int32_t AudioStateVariableFilter_c__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value) {
  AudioStateVariableFilter_c* filter = Filter(self);
  int32_t result = platform::audio::kEffectOk;
  platform::audio::MixerLock lock;
  switch (index) {
    case kParamCutoff: {
      const float cutoff = value->number;
      if (cutoff > kMaxCutoff || cutoff < 0.0f) {
        result = kEffectFail;
        break;
      }
      filter->cutoff = cutoff;
      UpdateCoefficient(filter);
      break;
    }
    case kParamResonance: {
      const float q = value->number;
      if (q > kMaxResonance || q < kMinResonance) {
        result = kEffectFail;
        break;
      }
      filter->resonance = q;
      filter->damping = 1.0f / q;
      break;
    }
    case kParamType: {
      const float type = value->number;
      if (!(type >= 0.0f)) {
        filter->type = -1;
      } else if (type <= 0.0f) {
        filter->type = 0;
      } else {
        filter->type = 1;
      }
      break;
    }
    default:
      result = kEffectFail;
      break;
  }
  return result;
}
DETIP_NATIVE(sub_82A6D5F0, AudioStateVariableFilter_c__SetParam);

// AudioStateVariableFilter_c::AudioStateVariableFilter_c(self, owner): a low pass at 5000 Hz with a Q of 1, a silent
// state, one reference. The reset byte is left as the allocator gave it. Returns self.
AudioStateVariableFilter_c* AudioStateVariableFilter_c__AudioStateVariableFilter_c(AudioStateVariableFilter_c* self, const void* owner) {
  self->vtable = AudioStateVariableFilterFuncs();
  self->owner = owner;
  self->resonance = 1.0f;
  self->refCount = 1;
  self->damping = 1.0f;
  self->type = -1;
  self->cutoff = kDefaultCutoff;
  ClearState(self);
  UpdateCoefficient(self);
  return self;
}
DETIP_NATIVE(sub_82A6D718, AudioStateVariableFilter_c__AudioStateVariableFilter_c);

// CreateStateVariableFilterEffect(init, allocator, out): a filter made in the bus's allocator with the init's context
// as its owner, into out (null when the allocation failed). 0.
int32_t CreateStateVariableFilterEffect(const AudioEffectInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect) {
  void* block = platform::audio::EffectAllocate(allocator, static_cast<uint32_t>(sizeof(AudioStateVariableFilter_c)));
  AudioStateVariableFilter_c* filter = nullptr;
  if (block != nullptr) {
    filter = AudioStateVariableFilter_c__AudioStateVariableFilter_c(static_cast<AudioStateVariableFilter_c*>(block), init->context);
  }
  *effect = filter;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D7D0, CreateStateVariableFilterEffect);

// The filter's vtable (0x8209C7C4), built on first use: the overdrive's AddRef, Release and context getter.
const AudioEffectFuncs_s* AudioStateVariableFilterFuncs() {
  static const AudioEffectFuncs_s* const funcs = New<AudioEffectFuncs_s>(AudioEffectFuncs_s{AudioFwEffect_s__AddRef, AudioOverdriveFilter_c__Release, AudioStateVariableFilter_c__GetInfo, AudioStateVariableFilter_c__GetParam, AudioStateVariableFilter_c__SetParam, Xui__MemoryResourceFileReader__GetBuffer, AudioStateVariableFilter_c__Process, nullptr});
  return funcs;
}

}  // namespace detip::native::fwaudio
