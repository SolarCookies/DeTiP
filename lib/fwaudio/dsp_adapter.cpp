// dsp_adapter, native: the mixer's side of fwaudio's XAudio effects (not a stage 1 file). AudioEffectAdapter runs one
// of the effects (the overdrive, the state variable filter, the peak meter) as a platform::audio bus effect, and the
// Create*BusEffect functions are the effect types fwaudio registers with the mixer: each makes its effect with the
// effect's own Create function and wraps it.
//
// XAudio called an effect's Process with a frame of kEffectFrameLength samples a channel, each channel's samples
// together, on its own thread under its lock. The mixer calls a bus effect on its thread under its lock too, but with
// blocks of any length and each frame's channels together. The adapter gathers the mixer's samples into an XAudio
// frame, hands the full frame to the effect, and plays the processed frame back while it gathers the next: the effect
// sees exactly the frames it saw on XAudio, and its output comes one frame later.

#include <algorithm>
#include <memory>
#include <utility>

#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

// An effect made by its Create function from an init of type Init, wrapped for the mixer (null when it was not made).
// The Create function's status.
template <typename Init, typename Create>
int32_t MakeBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect, Create create) {
  AudioEffect_s* made = nullptr;
  const int32_t result = create(static_cast<const Init*>(init), allocator, &made);
  if (made != nullptr) {
    *effect = std::make_shared<AudioEffectAdapter>(made);
  } else {
    effect->reset();
  }
  return result;
}

}  // namespace

AudioEffectAdapter::AudioEffectAdapter(AudioEffect_s* effect) : effect_(effect) {}

AudioEffectAdapter::~AudioEffectAdapter() {
  effect_->vtable->release(effect_);
}

// A new channel count: the frames start again from silence. (The buffers grow on the mixer's thread only when a bus's
// channel count changes.)
void AudioEffectAdapter::Restart(uint32_t channels) {
  channels_ = channels;
  filled_ = 0;
  const uint32_t effectChannels = std::min(channels, platform::audio::kEffectMaxChannels);
  input_.assign(static_cast<size_t>(effectChannels) * platform::audio::kEffectFrameLength, 0.0f);
  output_.assign(static_cast<size_t>(effectChannels) * platform::audio::kEffectFrameLength, 0.0f);
}

void AudioEffectAdapter::Process(float* samples, uint32_t frames, uint32_t channels) {
  if (channels != channels_) {
    Restart(channels);
  }
  const uint32_t effectChannels = std::min(channels, platform::audio::kEffectMaxChannels);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    float* sample = samples + static_cast<size_t>(frame) * channels;
    for (uint32_t channel = 0; channel < effectChannels; ++channel) {
      const size_t at = static_cast<size_t>(channel) * platform::audio::kEffectFrameLength + filled_;
      input_[at] = sample[channel];
      sample[channel] = output_[at];
    }
    if (++filled_ < platform::audio::kEffectFrameLength) {
      continue;
    }
    platform::audio::EffectFrame effectFrame;
    effectFrame.channels = effectChannels;
    effectFrame.samples = input_.data();
    effect_->vtable->process(effect_, &effectFrame);
    std::swap(input_, output_);
    filled_ = 0;
  }
}

int32_t AudioEffectAdapter::GetParam(uint8_t index, platform::audio::EffectParam* value) {
  return effect_->vtable->getParam(effect_, index, value);
}

int32_t AudioEffectAdapter::SetParam(uint8_t index, const platform::audio::EffectParam& value) {
  return effect_->vtable->setParam(effect_, index, &value);
}

int32_t CreateOverdriveBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect) {
  return MakeBusEffect<AudioEffectInit_s>(init, allocator, effect, CreateOverdriveEffect);
}

int32_t CreateStateVariableFilterBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect) {
  return MakeBusEffect<AudioEffectInit_s>(init, allocator, effect, CreateStateVariableFilterEffect);
}

int32_t CreatePeakMeterBusEffect(const void* init, platform::audio::EffectAllocator* allocator, std::shared_ptr<platform::audio::BusEffect>* effect) {
  return MakeBusEffect<AudioPeakMeterInit_s>(init, allocator, effect, CreatePeakMeterEffect);
}

}  // namespace detip::native::fwaudio
