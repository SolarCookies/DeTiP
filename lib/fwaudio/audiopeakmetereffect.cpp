// audiopeakmetereffect, native (stage 1 lib/fwaudio/audiopeakmetereffect.cpp): CPeakMeterEffect, an XAudio effect
// that measures what passes through a voice (the mastering voice's chain has one, for the debug meters). Each
// processed frame leaves, per channel, its RMS level, its peak and how many samples clipped in three ring buffers of
// frames, which parameter 0 averages and reduces to the levels the meters show. The mixer runs it on its own thread,
// under its lock; parameter calls take the lock themselves (XAudioLock on the guest).

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kClip = 1.0f;        // 0x8209C778
constexpr float kPerSample = 1.0f / 256.0f;  // 0x82161444

// The ring buffers a meter keeps (clips, peaks, levels).
constexpr uint32_t kRingBuffers = 3;

CPeakMeterEffect* Meter(AudioEffect_s* self) {
  return static_cast<CPeakMeterEffect*>(self);
}

// The meter's AddRef (XAudio's own CEffect function at 0x8267C738 its vtable uses; not a function of stage 1): one
// reference more. The count.
uint32_t PeakMeterAddRef(AudioEffect_s* self) {
  CPeakMeterEffect* meter = Meter(self);
  ++meter->refCount;
  return meter->refCount;
}

// The meter's context getter (XAudio's own at 0x82688590; not a function of stage 1): the init's context. 0.
int32_t PeakMeterGetContext(AudioEffect_s* self, const void** context) {
  *context = Meter(self)->init.base.context;
  return platform::audio::kEffectOk;
}

}  // namespace

// CPeakMeterEffect::GetParam(self, param, unused, data): param 0 only, into the levels block its buffer points at: the
// clip counts averaged over the ring buffers and the highest peak and level, per channel. E_FAIL for any other param.
// (The unused type argument is dropped natively.)
int32_t CPeakMeterEffect__GetParam(AudioEffect_s* self, uint8_t index, platform::audio::EffectParam* value) {
  CPeakMeterEffect* meter = Meter(self);
  platform::audio::MixerLock lock;
  int32_t result = platform::audio::kEffectOk;
  if (index != 0) {
    result = kEffectFail;
  } else {
    AudioPeakMeterLevels_s* out = static_cast<AudioPeakMeterLevels_s*>(value->buffer);
    out->frame = meter->frame;
    for (uint32_t channel = 0; channel < meter->init.channels; ++channel) {
      const uint32_t frames = meter->init.frames;
      const uint32_t stride = meter->init.channels;
      const float* clips = meter->clips + channel;
      const float* peaks = meter->peaks + channel;
      const float* levels = meter->levels + channel;
      float clipSum = 0.0f;
      float peak = 0.0f;
      float level = 0.0f;
      for (uint32_t frame = frames; frame != 0; --frame) {
        clipSum += *clips;
        const float framePeak = *peaks;
        peak = std::max(framePeak, peak);
        const float frameLevel = *levels;
        level = std::max(frameLevel, level);
        clips += stride;
        peaks += stride;
        levels += stride;
      }
      out->peaks[channel] = peak;
      out->levels[channel] = level;
      const float count = static_cast<float>(frames);
      out->clips[channel] = clipSum / count * kPerSample;
    }
    out->filled = meter->filled;
  }
  return result;
}
DETIP_NATIVE(sub_82A6CF50, CPeakMeterEffect__GetParam);

// CPeakMeterEffect::SetParam(self, param): nothing to set; E_FAIL for any param but 0.
int32_t CPeakMeterEffect__SetParam(AudioEffect_s* self, uint8_t index, const platform::audio::EffectParam* value) {
  (void)self;
  (void)value;
  platform::audio::MixerLock lock;
  return index != 0 ? kEffectFail : platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D098, CPeakMeterEffect__SetParam);

// CPeakMeterEffect::Release(self): one reference fewer. The last drops the clip and peak buffers (without freeing them:
// they are the bus allocator's; the levels buffer is kept, as retail does). The count left.
uint32_t CPeakMeterEffect__Release(AudioEffect_s* self) {
  CPeakMeterEffect* meter = Meter(self);
  const uint32_t count = meter->refCount - 1;
  meter->refCount = count;
  if (count != 0) {
    return count;
  }
  meter->clips = nullptr;
  meter->peaks = nullptr;
  return 0;
}
DETIP_NATIVE(sub_82A6D120, CPeakMeterEffect__Release);

// CPeakMeterEffect::Initialize(self, init, allocator): the init kept, the three ring buffers (frames times channels
// floats each) made in the bus's allocator and cleared. 0.
int32_t CPeakMeterEffect__Initialize(AudioEffect_s* self, const AudioPeakMeterInit_s* init, platform::audio::EffectAllocator* allocator) {
  CPeakMeterEffect* meter = Meter(self);
  meter->init = *init;
  meter->allocator = allocator;
  const uint32_t bytes = static_cast<uint32_t>(static_cast<int32_t>(init->frames) * static_cast<int32_t>(init->channels)) * static_cast<uint32_t>(sizeof(float));
  for (Ptr<float>* buffer : {&meter->clips, &meter->peaks, &meter->levels}) {
    void* memory = platform::audio::EffectAllocate(allocator, bytes);
    *buffer = static_cast<float*>(memory);
    std::memset(memory, 0, bytes);
  }
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D148, CPeakMeterEffect__Initialize);

// CPeakMeterEffect::Process(self, buffer): per channel of the meter (those the frame has, up to the meter's), the RMS
// level of the frame's samples, the peak, and how many clipped, into this frame's slot of the ring buffers; the
// channels the frame lacks get zeros. The meter counts as filled once it has processed as many frames as it has
// channels (retail compares the frame count with the channel count, not the ring's length). 0.
int32_t CPeakMeterEffect__Process(AudioEffect_s* self, const platform::audio::EffectFrame* frame) {
  CPeakMeterEffect* meter = Meter(self);
  const uint32_t channels = meter->init.channels;
  const uint32_t measured = std::min<uint32_t>(frame->channels, channels);

  // The sample index runs on from one channel to the next, which walks the frame's channels in turn.
  // The channel counter is a byte on the guest.
  uint32_t sample = 0;
  for (uint32_t channel = 0; channel < meter->init.channels; channel = static_cast<uint8_t>(channel + 1)) {
    const uint32_t frames = meter->init.frames;
    const uint32_t count = meter->frame;
    // The guest traps on a ring of no frames (twllei); its slot is then the frame count's.
    const uint32_t quotient = frames != 0 ? count / frames : 0;
    const uint32_t slot = (count - quotient * frames) * meter->init.channels + channel;
    float clips = 0.0f;
    float peak = 0.0f;
    float level = 0.0f;
    if (channel < measured) {
      for (uint32_t i = 0; i < platform::audio::kEffectFrameLength; ++i) {
        const float value = frame->samples[sample & 0xFFFF];
        level += value * value;
        if (!(peak > std::fabs(value))) {
          peak = std::fabs(value);
        }
        if (std::fabs(frame->samples[sample & 0xFFFF]) > kClip) {
          clips += kClip;
        }
        sample = (sample + 1) & 0xFFFF;
      }
      level = std::sqrt(level * kPerSample);
    }
    meter->levels[slot] = level;
    meter->clips[slot] = clips;
    meter->peaks[slot] = peak;
  }
  const uint32_t processed = meter->frame + 1;
  meter->frame = processed;
  if (processed == meter->init.channels) {
    meter->filled = 1;
  }
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D218, CPeakMeterEffect__Process);

// CreatePeakMeterEffect(init, allocator, effect): a new meter made in the bus's allocator, initialised from the init,
// into *effect. 0. Retail quirk: a failed allocation still calls Initialize through the null object (a crash); natively
// the call is skipped and the effect is null.
int32_t CreatePeakMeterEffect(const AudioPeakMeterInit_s* init, platform::audio::EffectAllocator* allocator, AudioEffect_s** effect) {
  CPeakMeterEffect* meter = static_cast<CPeakMeterEffect*>(platform::audio::EffectAllocate(allocator, static_cast<uint32_t>(sizeof(CPeakMeterEffect))));
  if (meter != nullptr) {
    meter->frame = 0;
    meter->refCount = 1;
    meter->vtable = CPeakMeterEffectFuncs();
    meter->clips = nullptr;
    meter->peaks = nullptr;
    meter->levels = nullptr;
    meter->filled = 0;
    meter->allocator = nullptr;
    meter->init = AudioPeakMeterInit_s{};
    meter->vtable->initialize(meter, init, allocator);
  }
  *effect = meter;
  return platform::audio::kEffectOk;
}
DETIP_NATIVE(sub_82A6D378, CreatePeakMeterEffect);

// The meter's QuerySize (0x82A6D0F8, its entry in the static effect table; not a function of stage 1): the effect's
// head and its three ring buffers, (frames * channels + 4) * 12 bytes on the guest. 0.
int32_t QuerySizePeakMeterEffect(const void* init, uint32_t* bytes) {
  const AudioPeakMeterInit_s* meter = static_cast<const AudioPeakMeterInit_s*>(init);
  const uint32_t samples = meter->frames * meter->channels;
  *bytes = static_cast<uint32_t>(sizeof(CPeakMeterEffect)) + samples * kRingBuffers * static_cast<uint32_t>(sizeof(float));
  return platform::audio::kEffectOk;
}

// The meter's vtable (0x8209C77C), built on first use: XAudio's AddRef and context getter, the overdrive's GetInfo.
const AudioEffectFuncs_s* CPeakMeterEffectFuncs() {
  static const AudioEffectFuncs_s* const funcs = New<AudioEffectFuncs_s>(AudioEffectFuncs_s{PeakMeterAddRef, CPeakMeterEffect__Release, AudioOverdriveFilter_c__GetInfo, CPeakMeterEffect__GetParam, CPeakMeterEffect__SetParam, PeakMeterGetContext, CPeakMeterEffect__Process, CPeakMeterEffect__Initialize});
  return funcs;
}

}  // namespace detip::native::fwaudio
