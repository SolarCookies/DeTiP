// audiocuemarker, native (stage 1 lib/fwaudio/audiocuemarker.cpp): AudioCueMarker_c, a marker a cue reached, kept for
// the frames until the game reads it. It holds the tick count and frame it was hit on, the marker's value and the cue's
// name (a std::string), and counts down how long it lives.

#include <cstdint>

#include "core/native.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr const char* kDtorName = "AudioCueMarker_c::~AudioCueMarker_c";                                   // 0x8209D0F8
constexpr const char* kDtorFormat = "%s - Deleting marker with value %u for cue %s on tick %d (frame %u).";  // 0x8209D0B0

}  // namespace

// AudioCueMarker_c::Update(self): the frames left, counted down by the frames since the marker was hit (never below 0).
void AudioCueMarker_c__Update(AudioCueMarker_c* self) {
  if (self->framesLeft <= 0) {
    return;
  }
  AudioSystem_c* system = AudioSystem_c__Instance();
  const uint32_t frame = AudioSystem_c__GetFrameNumber(system);
  const uint32_t left = self->frame - frame + static_cast<uint32_t>(self->framesLeft);
  self->framesLeft = static_cast<int32_t>(left);
  if (static_cast<int32_t>(left) < 0) {
    self->framesLeft = 0;
  }
}
DETIP_NATIVE(sub_82A6FAE0, AudioCueMarker_c__Update);

// AudioCueMarker_c::~AudioCueMarker_c(self): announced when the marker switch is on (with the tick count and frame of
// now), the name freed.
void AudioCueMarker_c__dtor(AudioCueMarker_c* self) {
  self->vtable = nullptr;
  if (AudioDebugShowMarkerInfo()) {
    const char* text = msstd::StringData(&self->name);
    const uint32_t frame = AudioSystem_c__GetFrameNumber(AudioSystem_c__Instance());
    const uint32_t tick = platform::TickCount();
    const uint32_t value = self->value;
    AudioSystem_c__PrintInfo(AudioSystem_c__Instance(), kDtorFormat, kDtorName, value, text, tick, frame);
  }
  msstd::std__basic_string_char___Tidy(&self->name, true, 0);
}
DETIP_NATIVE(sub_82A6FB40, AudioCueMarker_c__dtor);

// AudioCueMarker_c's scalar deleting destructor(self, flags): freed through the audio system when flags bit 0 is set.
// Returns self.
AudioCueMarker_c* AudioCueMarker_c__scalar_deleting_dtor(AudioCueMarker_c* self, uint32_t flags) {
  AudioCueMarker_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A6FBE8, AudioCueMarker_c__scalar_deleting_dtor);

// AudioCueMarker_c::AudioCueMarker_c(self, ticks, frame, value, name): a marker hit at that tick count and frame that
// lives one frame, with a copy of the cue's name. Returns self.
AudioCueMarker_c* AudioCueMarker_c__AudioCueMarker_c(AudioCueMarker_c* self, uint32_t ticks, uint32_t frame, uint32_t value, const msstd::msString_s* name) {
  self->ticks = ticks;
  self->frame = frame;
  self->value = value;
  self->framesLeft = 1;
  self->vtable = nullptr;
  msstd::std__basic_string_char__basic_string_copy(&self->name, name);
  return self;
}
DETIP_NATIVE(sub_82A6FC50, AudioCueMarker_c__AudioCueMarker_c);

}  // namespace detip::native::fwaudio
