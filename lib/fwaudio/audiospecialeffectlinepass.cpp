// audiospecialeffectlinepass, native (stage 1 lib/fwaudio/audiospecialeffectlinepass.cpp):
// AudioSpecialEffectLinePass_c, a sound passing along a line through the listener: it fades out of the two speakers
// either side of its entry angle and into the two either side of its exit angle (the entry plus 180 degrees) over its
// duration, and hands the submix voice a six speaker channel map each update.
//
// The effect keeps four speaker records, each a speaker and its start, end and current volume: the two entry speakers
// fading out, then the two exit speakers fading in.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr uint32_t kRecordCount = 4;
constexpr uint32_t kSpeakerSlots = 5;  // the speaker angles searched, the sixth closes the circle

// The speaker of each gap between angles, in angle order (0x8209D514).
constexpr int32_t kSpeakerOrder[kSpeakerSlots + 1] = {2, 0, 4, 5, 1, 2};

constexpr const char* kCreatingMessage = "AudioSpecialEffectLinePass_c::AudioSpecialEffectLinePass_c(0x%x) Creating AudioSpecialEffectLinePass_c";  // 0x8209D530
constexpr const char* kCalculationsMessage = "@@@@@@@@@@@@@ Line pass calculations\nTime: %f\nStep: %f\nEntry[0]: %d, Volume: %f\nEntry[1]: %d, Volume: %f\nExit[0]: %d, Volume: %f\nExit[1]: %d, Volume: %f";  // 0x8209D5D0
constexpr const char* kSpeakerMessage = "@@@@@@@@@@@@@ Speaker: %d, Volume: %f";  // 0x8209D5A8

// The record of speaker `channel`, or null. The four records are tested in order.
const AudioSpecialEffectRecord_s* RecordOf(const AudioSpecialEffect_c* self, uint32_t channel) {
  for (uint32_t index = 0; index < kRecordCount; ++index) {
    if (static_cast<int32_t>(channel) == self->records[index].speaker) {
      return &self->records[index];
    }
  }
  return nullptr;
}

// The pan between the speakers either side of angle (the share of the one before it), into the two records from
// `first`: the speakers, and their volumes through set(record, volume).
template <typename Set>
void PanRecords(AudioSpecialEffect_c* self, float angle, uint32_t first, Set set) {
  for (uint32_t slot = 0; slot < kSpeakerSlots; ++slot) {
    if (angle < self->speakerAngles[slot + 1]) {
      const float next = self->speakerAngles[slot + 1];
      const float pan = (next - angle) / (next - self->speakerAngles[slot]);
      self->records[first].speaker = kSpeakerOrder[slot];
      set(self->records[first], pan);
      self->records[first + 1].speaker = kSpeakerOrder[slot + 1];
      set(self->records[first + 1], 1.0f - pan);
      return;
    }
  }
}

}  // namespace

// AudioSpecialEffectLinePass_c::AudioSpecialEffectLinePass_c(self, desc): the effect, announced when the debug switch
// is on. Returns self.
AudioSpecialEffectLinePass_c* AudioSpecialEffectLinePass_c__AudioSpecialEffectLinePass_c(AudioSpecialEffectLinePass_c* self, const AudioSpecialEffectDesc_s* desc) {
  AudioSpecialEffect_c__AudioSpecialEffect_c(self, desc);
  self->vtable = AudioSpecialEffectLinePassFuncs();
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kCreatingMessage, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)));
  }
  return self;
}
DETIP_NATIVE(sub_82A72418, AudioSpecialEffectLinePass_c__AudioSpecialEffectLinePass_c);

// AudioSpecialEffectLinePass_c::PrepareChannelMapData(self): the four speaker records for the entry angle: the speakers
// either side of the entry angle start at volumes that pan between them and fade to 0, the two either side of the exit
// angle start at 0 and fade to the same pan. Marks the effect started.
void AudioSpecialEffectLinePass_c__PrepareChannelMapData(AudioSpecialEffect_c* self) {
  const int32_t entry = self->desc.angle % 360;
  const int32_t exit = (entry + 180) % 360;
  PanRecords(self, static_cast<float>(entry), 0, [](AudioSpecialEffectRecord_s& record, float volume) {
    record.end = 0.0f;
    record.start = volume;
    record.current = volume;
  });
  PanRecords(self, static_cast<float>(exit), 2, [](AudioSpecialEffectRecord_s& record, float volume) {
    record.start = 0.0f;
    record.current = 0.0f;
    record.end = volume;
  });
  self->started = 1;
  self->finished = 0;
}
DETIP_NATIVE(sub_82A72478, AudioSpecialEffectLinePass_c__PrepareChannelMapData);

// AudioSpecialEffectLinePass_c::GetChannelMapData(self, map): the six channel map entries at their current volumes (0
// for a speaker the effect does not use), input 0 to each speaker.
void AudioSpecialEffectLinePass_c__GetChannelMapData(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map) {
  for (uint32_t channel = 0; channel < kChannelMapEntries; ++channel) {
    AudioChannelMapEntry_s& entry = map[channel];
    entry.input = 0;
    entry.output = static_cast<uint8_t>(channel);
    const AudioSpecialEffectRecord_s* record = RecordOf(self, channel);
    entry.volume = record != nullptr ? record->current : 0.0f;
  }
}
DETIP_NATIVE(sub_82A725F0, AudioSpecialEffectLinePass_c__GetChannelMapData);

// AudioSpecialEffectLinePass_c::Update(self, map): once started and until finished, the frame's seconds added to the
// elapsed time and every record's volume moved toward its end by elapsed / duration, then the channel map filled. Past
// the duration the map takes the end volumes and the effect finishes. Retail quirk: here each entry's input byte is set
// to the speaker and its output byte is left as it was.
void AudioSpecialEffectLinePass_c__Update(AudioSpecialEffect_c* self, AudioChannelMapEntry_s* map) {
  if (self->started == 0 || self->finished != 0) {
    return;
  }
  const float frameSeconds = AudioSystem_c__GetFrameTimeInSecs(self->system);
  const float elapsed = frameSeconds + self->elapsed;
  const float duration = self->desc.duration;
  self->elapsed = elapsed;
  if (!(elapsed < duration)) {
    self->finished = 1;
    for (uint32_t channel = 0; channel < kChannelMapEntries; ++channel) {
      AudioChannelMapEntry_s& entry = map[channel];
      entry.input = static_cast<uint8_t>(channel);
      const AudioSpecialEffectRecord_s* record = RecordOf(self, channel);
      entry.volume = record != nullptr ? record->end : 0.0f;
    }
    return;
  }
  const float step = elapsed / duration;
  float current[kRecordCount];
  for (uint32_t index = 0; index < kRecordCount; ++index) {
    const AudioSpecialEffectRecord_s& record = self->records[index];
    current[index] = record.start + (record.end - record.start) * step;
  }
  for (uint32_t index = 0; index < kRecordCount; ++index) {
    self->records[index].current = current[index];
  }
  if (AudioDebugShowSpecialEffectInfo()) {
    const AudioSpecialEffectRecord_s* records = self->records;
    AudioSystem_c__PrintInfo(self->system, kCalculationsMessage, static_cast<double>(elapsed), static_cast<double>(step), records[0].speaker, static_cast<double>(current[0]), records[1].speaker, static_cast<double>(current[1]), records[2].speaker, static_cast<double>(current[2]), records[3].speaker, static_cast<double>(current[3]));
  }
  for (uint32_t channel = 0; channel < kChannelMapEntries; ++channel) {
    AudioChannelMapEntry_s& entry = map[channel];
    const AudioSpecialEffectRecord_s* record = RecordOf(self, channel);
    entry.input = static_cast<uint8_t>(channel);
    entry.volume = record != nullptr ? record->current : 0.0f;
    if (AudioDebugShowSpecialEffectInfo()) {
      AudioSystem_c__PrintInfo(self->system, kSpeakerMessage, static_cast<int32_t>(channel), static_cast<double>(entry.volume));
    }
  }
}
DETIP_NATIVE(sub_82A72690, AudioSpecialEffectLinePass_c__Update);

// AudioSpecialEffectLinePass_c's scalar deleting destructor(self, flags): the base destroyed, and the effect freed when
// flags bit 0 is set. Returns self.
AudioSpecialEffect_c* AudioSpecialEffectLinePass_c__scalar_deleting_dtor(AudioSpecialEffect_c* self, uint32_t flags) {
  self->vtable = AudioSpecialEffectLinePassFuncs();
  AudioSpecialEffect_c__dtor(self);
  if ((flags & 1) != 0) {
    AudioSpecialEffect_c__operator_delete(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A728F0, AudioSpecialEffectLinePass_c__scalar_deleting_dtor);

// The line pass's vtable (0x8209D598), built on first use.
const AudioSpecialEffectFuncs_s* AudioSpecialEffectLinePassFuncs() {
  static const AudioSpecialEffectFuncs_s* const funcs = New<AudioSpecialEffectFuncs_s>(AudioSpecialEffectFuncs_s{AudioSpecialEffectLinePass_c__PrepareChannelMapData, AudioSpecialEffectLinePass_c__Update, AudioSpecialEffectLinePass_c__GetChannelMapData, AudioSpecialEffectLinePass_c__scalar_deleting_dtor});
  return funcs;
}

}  // namespace detip::native::fwaudio
