#pragma once

// cueinstance, native: AudioCueInstance_c, one playing cue (audiocueinstance.cpp), the functions each marked with its
// guest symbol where it is defined, and the two submix voice creators and the vector erase the guest's linker placed
// there. Sound handles are uint32_t, submix voice ids, listener ids and effect chains int32_t (-1 for none), volumes
// linear and times seconds.
//
// The declarations source_pending.h has for the sound sources are repeated here character for character.

#include <cstdint>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/cueinstance_pending.h"
#include "lib/fwaudio/cueinstance_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct AudioSubmixVoiceManager_c;
struct AudioSpecialEffectDesc_s;

// audiocueinstance.cpp: AudioCueInstance_c.
void AudioCueInstance_c__DestroyXactCue(AudioCueInstance_c* self);
void AudioCueInstance_c__Pause(AudioCueInstance_c* self, bool pause);
bool AudioCueInstance_c__IsPaused(AudioCueInstance_c* self);
void AudioCueInstance_c__Stop(AudioCueInstance_c* self, bool immediate);
void AudioCueInstance_c__StopTemporarily(AudioCueInstance_c* self);
uint32_t AudioCueInstance_c__Restart(AudioCueInstance_c* self);
void AudioCueInstance_c__SetReverbVolume(AudioCueInstance_c* self, float volume);
void AudioCueInstance_c__ClearConnections(AudioCueInstance_c* self);
void AudioCueInstance_c__EmptyMarkerList(AudioCueInstance_c* self);
void AudioCueInstance_c__dtor(AudioCueInstance_c* self);
void AudioCueInstance_c__SetSliderValue(AudioCueInstance_c* self, const char* name, float value);
void AudioCueInstance_c__Change(AudioCueInstance_c* self, AudioCueInfo_c* info);
uint32_t AudioCueInstance_c__PlayPrepared(AudioCueInstance_c* self);
bool AudioCueInstance_c__Prepare(AudioCueInstance_c* self);
bool AudioCueInstance_c__Initialise(AudioCueInstance_c* self, uint32_t flags, int32_t startOffset, bool positional, float playThreshold);
bool AudioCueInstance_c__Tick(AudioCueInstance_c* self, float seconds);
void AudioCueInstance_c__ProcessNotification(AudioCueInstance_c* self, const cue::Notification* notification);
AudioCueInstance_c* AudioCueInstance_c__AudioCueInstance_c(AudioCueInstance_c* self, AudioCueInfo_c* info, AudioWorkspace_c* workspace);
bool AudioCueInstance_c__InteractiveStateIsStop(AudioCueInstance_c* self);
void AudioCueInstance_c__DistanceCull(AudioCueInstance_c* self, float cullDistance, float distance);
void AudioCueInstance_c__ApplySliderValue(AudioCueInstance_c* self, const char* name, float value);
float AudioCueInstance_c__GetSliderValue(AudioCueInstance_c* self, const char* name);
void AudioCueInstance_c__ConnectToSubmixVoice(AudioCueInstance_c* self);
float AudioCueInstance_c__GetDuration(AudioCueInstance_c* self);
msstd::msString_s* AudioCueInstance_c__Get3DString(msstd::msString_s* result, AudioCueInstance_c* self);
void AudioCueInstance_c__DoDistanceCalculations(AudioCueInstance_c* self);
void AudioCueInstance_c__UpdateSecondaryDSPEffect(AudioCueInstance_c* self);
void AudioCueInstance_c__ShowStatus(AudioCueInstance_c* self);
void AudioCueInstance_c__Draw3DRange(AudioCueInstance_c* self, const ml::mlVec* position);
void AudioCueInstance_c__InitConnectionModel(AudioCueInstance_c* self, uint32_t model, int32_t voice, uint32_t connectionInfo, int32_t reverbOwner, uint32_t reverbType);
void AudioCueInstance_c__CreateMainSubmixVoice(AudioCueInstance_c* self, int32_t listener, uint32_t effectChain, uint32_t connectionInfo);

// audiocueinstance.cpp: AudioSubmixVoiceManager_c::CreateSubmixVoice<AudioSubmixVoiceVolume_c> and
// <AudioSubmixVoiceMulti_c>.
int32_t AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceVolume_c(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);
int32_t AudioSubmixVoiceManager_c__CreateSubmixVoice_AudioSubmixVoiceMulti_c(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, int32_t effectChain, const int32_t* levels, const int32_t* percents, const AudioSpecialEffectDesc_s* effect);

// The size of a cue instance, for the sound sources to allocate one (not a stage 1 function).
uint32_t AudioCueInstance_c__SizeOf();

// std::vector<AudioSoundSourceManager_c::ListenerInfo*>::erase(result, self, where) (sub_82A5CDB8): one copy the
// linker folded for every vector of pointers (the cue instance's markers and the secondary effect requests among them),
// so a template over those vectors. The elements after where moved down one and the end stepped back (no element
// destroyed: they are pointers); where is the result. Returns result.
template <typename Vector>
msstd::msVectorIterator_s<Vector>* std__vector_AudioSoundSourceManager_c_ListenerInfoPtr__erase(msstd::msVectorIterator_s<Vector>* result, Vector* self, msstd::msVectorIterator_s<Vector> where) {
  msstd::vector::Erase(self, where.element);
  *result = where;
  return result;
}
DETIP_NATIVE(sub_82A5CDB8, std__vector_AudioSoundSourceManager_c_ListenerInfoPtr__erase);

}  // namespace detip::native::fwaudio
