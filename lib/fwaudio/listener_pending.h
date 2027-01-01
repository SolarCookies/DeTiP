#pragma once

// listener_pending, native: what the workspaces and listeners call that has no native version yet: other fwaudio
// classes, each declared with the stage 1 symbol it stands for, its type forward declared (listener_types.h) and never
// defined here. Each moves to its class's header once converted. The managers' virtual calls are these direct calls;
// the vtable slot each stands for is noted.

#include <cstdint>

#include "lib/fwaudio/listener_types.h"

namespace detip::native::fwaudio {

// audiosystem.cpp
// AudioSystem_c::AudioSystemError(self, level, format, ...): a message of a level formatted and handed to the game's
// message callback.
void AudioSystem_c__AudioSystemError(AudioSystem_c* self, uint32_t level, const char* format, ...);  // sub_82A4CBF0
// AudioSystem_c::NotificationTick(self, doWork): the queued XACT notifications handled, the engine's work done first
// when doWork.
void AudioSystem_c__NotificationTick(AudioSystem_c* self, bool doWork);                              // sub_82A4E4F8
// AudioSystem_c::PrintInfo(self, format, ...): an info message formatted and handed to the game's message callback.
void AudioSystem_c__PrintInfo(AudioSystem_c* self, const char* format, ...);                         // sub_82A4C740

// fwaudio's operator delete (IDA: AudioSpecialEffect_c::operator delete): a block given back through the audio
// system's free callback, nothing for null.
void AudioSpecialEffect_c__operator_delete(void* block);                                             // sub_82A70240

// audiodspeffects.cpp: AudioDSPManager_c (the guest's 2048 bytes, made with the game's operator new).
uint32_t AudioDSPManager_c__SizeOf();                                                                 // sizeof(AudioDSPManager_c) once defined
AudioDSPManager_c* AudioDSPManager_c__AudioDSPManager_c(AudioDSPManager_c* self, AudioWorkspace_c* workspace);  // sub_82A5DC58
void AudioDSPManager_c__Init(AudioDSPManager_c* self, uint32_t flags);                                // sub_82A5DE48
uint32_t AudioDSPManager_c__CreateDSPChain(AudioDSPManager_c* self, const AudioDSPEffectIdVector_s* effects);  // sub_82A5DF68, slot 0x08
void AudioDSPManager_c__Update(AudioDSPManager_c* self);                                              // sub_82A5D0A0
void AudioDSPManager_c__AssignReverbVoiceToOwner(AudioDSPManager_c* self, int32_t owner);             // sub_82A5D408
void AudioDSPManager_c__RemoveOwner(AudioDSPManager_c* self, int32_t owner);                          // sub_82A5D520
void AudioDSPManager_c__UpdateReverbVoice(AudioDSPManager_c* self, int32_t owner, uint32_t type, float wetDryMix);  // sub_82A5CD38
AudioDSPManager_c* AudioDSPManager_c__vector_deleting_dtor(AudioDSPManager_c* self, uint32_t flags);  // sub_82A5D8B8, slot 0x18

// audiosoundsourcemanager.cpp: AudioSoundSourceManager_c (the guest's 152 bytes, made with fwaudio's operator new).
// StopSound (slot 0x6C) and PauseSound (slot 0x70) are in fwaudio_pending.h.
uint32_t AudioSoundSourceManager_c__SizeOf();                                                         // sizeof(AudioSoundSourceManager_c) once defined
AudioSoundSourceManager_c* AudioSoundSourceManager_c__AudioSoundSourceManager_c(AudioSoundSourceManager_c* self, AudioWorkspace_c* workspace);  // sub_82A590E8
void AudioSoundSourceManager_c__Update(AudioSoundSourceManager_c* self);                              // sub_82A58130
void AudioSoundSourceManager_c__Show3DCues(AudioSoundSourceManager_c* self, bool showText, bool drawRange);  // sub_82A55AC8
void AudioSoundSourceManager_c__UpdateSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue);  // sub_82A570D0
bool AudioSoundSourceManager_c__RegisterListener(AudioSoundSourceManager_c* self, uint32_t listener);  // sub_82A586D0
bool AudioSoundSourceManager_c__UnregisterListener(AudioSoundSourceManager_c* self, uint32_t listener);  // sub_82A587A8
AudioSoundSourceManager_c* AudioSoundSourceManager_c__scalar_deleting_dtor(AudioSoundSourceManager_c* self, uint32_t flags);  // sub_82A591B0, slot 0xB8
// The count of sounds playing (+0x38, the total of its per cue counts).
uint32_t AudioSoundSourceManager_c__SoundsPlaying(const AudioSoundSourceManager_c* self);

// audiosubmixvoicemanager.cpp: AudioSubmixVoiceManager_c (the guest's 108 bytes, made with fwaudio's operator new).
uint32_t AudioSubmixVoiceManager_c__SizeOf();                                                         // sizeof(AudioSubmixVoiceManager_c) once defined
AudioSubmixVoiceManager_c* AudioSubmixVoiceManager_c__AudioSubmixVoiceManager_c(AudioSubmixVoiceManager_c* self, AudioWorkspace_c* workspace);  // sub_82A5F190
void AudioSubmixVoiceManager_c__ResetAllClusters(AudioSubmixVoiceManager_c* self);                    // sub_82A5E3B0
void AudioSubmixVoiceManager_c__Update(AudioSubmixVoiceManager_c* self);                              // sub_82A5EDA0
void AudioSubmixVoiceManager_c__dtor(AudioSubmixVoiceManager_c* self);                                // sub_82A5F020

// audiopathmanager.cpp: AudioPathManager_c (the guest's 60 bytes, made with fwaudio's operator new).
uint32_t AudioPathManager_c__SizeOf();                                                                // sizeof(AudioPathManager_c) once defined
AudioPathManager_c* AudioPathManager_c__AudioPathManager_c(AudioPathManager_c* self, AudioWorkspace_c* workspace);  // sub_82A65568
AudioPathManager_c* AudioPathManager_c__scalar_deleting_dtor(AudioPathManager_c* self, uint32_t flags);  // sub_82A655D8, slot 0x24

}  // namespace detip::native::fwaudio
