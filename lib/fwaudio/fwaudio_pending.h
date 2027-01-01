#pragma once

// fwaudio_pending, native: what the converted parts of fwaudio call that has no native version yet.
//
// The first part is fwaudio's own classes, not converted yet (docs/native_progress_fwaudio.md has the order): each is
// declared with the stage 1 symbol it stands for and moves to its class's header once converted. Virtual calls on the
// singleton managers are these direct calls (each interface has one implementation; the vtable slots are in the
// progress doc).
//
// The second part, at the end, is what fwaudio asks of XACT, XAudio and X3DAudio that the cue engine (cue,
// namespace cue) and the mixer (platform, platform::audio) do not offer yet.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct audioInitData_s;
struct audioDatabaseProject_s;
struct AudioSystem_c;
struct AudioWorkspaceManager_c;
struct AudioListenerManager_c;
struct AudioSoundSourceManager_c;
struct AudioWavebankManager_c;
struct AudioCueInfo_c;

// A cue's stopped and prepared callbacks (the same type as audio::audioCueCallback).
using AudioCueCallback = void (*)(uint32_t token, uint32_t handle, void* context);

// audiosystem.cpp
AudioSystem_c* AudioSystem_c__Instance();                                                                                // rex_AudioSystem_c__Instance_82A4DC98
void AudioSystem_c__Init(AudioSystem_c* self, audioInitData_s* data);                                                    // sub_82A4EA38
void AudioSystem_c__Load(AudioSystem_c* self, const audioDatabaseProject_s* project, const char* path, uint32_t projectId);  // sub_82A4F008
void AudioSystem_c__Tick(AudioSystem_c* self, float seconds);                                                            // sub_82A4F358
int32_t AudioSystem_c__GetWorkspaceOwningCue(AudioSystem_c* self, uint32_t cue);                                         // sub_82A4BD08
uint32_t AudioSystem_c__GetCueToken(AudioSystem_c* self, uint32_t cue);                                                  // sub_82A4A3C8
AudioCueInfo_c* AudioSystem_c__GetCue(AudioSystem_c* self, uint32_t token);                                              // sub_82A4B7E8
// AudioSystem_c::PrintWarning(self, format, ...) and AudioSystem_c::OutOfMemory(self, size): a warning formatted and
// handed to the game's message callback; an out of memory report.
void AudioSystem_c__PrintWarning(AudioSystem_c* self, const char* format, ...);                                          // AudioSystem_c__PrintWarning
void AudioSystem_c__OutOfMemory(AudioSystem_c* self, uint32_t size);                                                     // AudioSystem_c__OutOfMemory

// audioworkspacemanager.cpp
AudioWorkspaceManager_c* AudioWorkspaceManager_c__Instance();                                                            // AudioWorkspaceManager_c_Instance
void AudioWorkspaceManager_c__Create(AudioWorkspaceManager_c* self, uint32_t workspace);                                 // its vtable's slot 0x00
void AudioWorkspaceManager_c__SetDistanceScalar(AudioWorkspaceManager_c* self, uint32_t workspace, float scalar);        // slot 0x28

// audiolistenermanager.cpp and audiopathmanager.cpp
AudioListenerManager_c* AudioListenerManager_c__GetManager(uint32_t workspace);                                          // rex_AudioListenerManager_c__GetManager_82A50788
void AudioListenerManager_c__DestroyListener(AudioListenerManager_c* self, uint32_t listener);                           // slot 0x04
void AudioListenerManager_c__CreateListener(AudioListenerManager_c* self, uint32_t listener, int32_t reverbOwner, uint32_t reverbType, float wetDryMix);  // slot 0x28

// audiosoundsourcemanager.cpp
AudioSoundSourceManager_c* AudioSoundSourceManager_c__GetManager(uint32_t workspace);                                    // sub_82A54D38
int32_t AudioSoundSourceManager_c__FindSoundSourceForSound(AudioSoundSourceManager_c* self, uint32_t cue);               // sub_82A574C8
uint32_t AudioSoundSourceManager_c__IsSoundPaused(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue);        // sub_82A57C48
int32_t AudioSoundSourceManager_c__GetCuePlayingStatus(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue);   // sub_82A56E28
void AudioSoundSourceManager_c__SetSoundSourcePosition(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* position);  // sub_82A57840
void AudioSoundSourceManager_c__SetSoundSourceDirection(AudioSoundSourceManager_c* self, int32_t source, const ml::mlVec* direction);  // sub_82A578B0
void AudioSoundSourceManager_c__SetSoundSourceCone(AudioSoundSourceManager_c* self, int32_t source, float inner, float outer, float innerVolume, float outerVolume, float innerLpf, float outerLpf, float innerReverb, float outerReverb);  // sub_82A57A00
void AudioSoundSourceManager_c__PlayPrepared(AudioSoundSourceManager_c* self, int32_t source, uint32_t* cue);            // sub_82A57B18
void AudioSoundSourceManager_c__StopSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t flags);  // sub_82A57B68
void AudioSoundSourceManager_c__PauseSound(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, uint32_t pause);  // sub_82A57BD8
void AudioSoundSourceManager_c__SetSoundVolume(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, float volume);  // sub_82A56EF0
void AudioSoundSourceManager_c__SetSliderValue(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, const char* slider, float value);  // sub_82A57148
float AudioSoundSourceManager_c__GetDuration(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue);             // sub_82A57238
void AudioSoundSourceManager_c__SetSoundStoppedCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, AudioCueCallback callback, void* context);  // sub_82A57620
void AudioSoundSourceManager_c__SetSoundPreparedCallback(AudioSoundSourceManager_c* self, int32_t source, uint32_t cue, AudioCueCallback callback, void* context);  // sub_82A57670

// audiowavebankmanager.cpp
AudioWavebankManager_c* AudioWavebankManager_c__Instance();                                                              // sub_82A5BF10
void AudioWavebankManager_c__SetRequired(AudioWavebankManager_c* self, uint32_t id, uint32_t required, uint32_t keep);   // sub_82A5BD10, slot 0x00
void AudioWavebankManager_c__UnloadAllUnused(AudioWavebankManager_c* self);                                              // slot 0x08

// audiocueinfo.cpp
// path is an audio path's id, -1 for none.
uint32_t audioCuePrepare(uint32_t token, const ml::mlVec* position, void* object, void* objectData, int32_t path, const char* slider, uint32_t unused, uint32_t workspace, float sliderValue);  // sub_82A51CE0
uint32_t audioCuePlay(uint32_t token, const ml::mlVec* position, void* object, void* objectData, int32_t path, const char* slider, uint32_t unused, uint32_t workspace, float sliderValue);     // sub_82A52098
// AudioCueInfo_c's flags (+0x78): bit 0 a cue that loops.
uint32_t AudioCueInfo_c__Flags(const AudioCueInfo_c* self);

}  // namespace detip::native::fwaudio
