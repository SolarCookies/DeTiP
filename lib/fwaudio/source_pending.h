#pragma once

// source_pending, native: what the sound sources call that has no native version yet. Each declaration carries the
// stage 1 symbol it stands for and moves to its owner's header once that is converted; the types are forward declared
// (source_types.h, listener_types.h) and never defined here. The managers' virtual calls are these direct calls. The
// submix voice manager, the audio paths and the audio system's debug drawing are in the submix and path groups' headers
// (submix.h, path.h, path_pending.h).
//
// Fields of classes not converted yet are read and written through accessors named after the field, each with the
// guest offset it stands for, for the class's converter to define on its struct.

#include <cstdint>

#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/path.h"
#include "lib/fwaudio/path_pending.h"
#include "lib/fwaudio/source_types.h"
#include "lib/fwaudio/submix.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// audiosystem.cpp

// AudioSystem_c::GetCueInfo(self, cue): the AudioCueInfo_c of a cue's token, null when the system has none.
AudioCueInfo_c* AudioSystem_c__GetCueInfo(AudioSystem_c* self, uint32_t cue);                                           // sub_82A4CEE0
// AudioSystem_c::AddAudioEvent(self, event): a loud sound event queued for the game (the system owns it from here).
void AudioSystem_c__AddAudioEvent(AudioSystem_c* self, AudioLoudSoundEvent_s* event);                                   // sub_82A4DFC0

// The audio system's callbacks the sources call, each read from its field: +0x3C (gameObjectCallback), an owner game
// object's position, velocity, direction and up asked for each update of an owned 3D point source; +0x190
// (reverbTypeCallback), the reverb type at a position of a workspace; +0x194 (multiListenerCallback), the listener the
// multi channel sources hear with.
using AudioGameObjectFunc = void (*)(void* owner, uint32_t part, ml::mlVec* position, ml::mlVec* velocity, ml::mlVec* direction, ml::mlVec* up);
using AudioReverbTypeFunc = uint32_t (*)(const ml::mlVec* position, uint32_t workspace);
using AudioMultiListenerFunc = int32_t (*)();

AudioGameObjectFunc AudioSystem_c__GameObjectCallback(const AudioSystem_c* self);
AudioReverbTypeFunc AudioSystem_c__ReverbTypeCallback(const AudioSystem_c* self);
AudioMultiListenerFunc AudioSystem_c__MultiListenerCallback(const AudioSystem_c* self);

// fwaudio's debug switches the sources read: bytes of the XEX.
bool AudioDebugShowSourceInfo();   // 0x82C1116D: the sources' info lines
bool AudioDebugShow3DInfo();       // 0x82C11164: each 3D source's info drawn as text
bool AudioDebugShow3DSpheres();    // 0x82C11165: a sphere drawn at each 3D source

// ---------------------------------------------------------------------------------------------------------------------
// audiocueinfo.cpp: AudioCueInfo_c's fields the sources read.

const msstd::msString_s* AudioCueInfo_c__Name(const AudioCueInfo_c* self);         // +0x08: the cue's name
const msstd::msString_s* AudioCueInfo_c__MarkerName(const AudioCueInfo_c* self);   // +0x24: the second name, the one its markers carry
uint32_t AudioCueInfo_c__BankId(const AudioCueInfo_c* self);                        // +0x44: its sound bank's id
const msstd::msString_s* AudioCueInfo_c__BankName(const AudioCueInfo_c* self);     // +0x48
uint32_t AudioCueInfo_c__Priority(const AudioCueInfo_c* self);                      // +0x9C
int32_t AudioCueInfo_c__Channels(const AudioCueInfo_c* self);                       // +0xA0
float AudioCueInfo_c__MaxDistance(const AudioCueInfo_c* self);                      // +0xA8
bool AudioCueInfo_c__ReusesInstance(const AudioCueInfo_c* self);                    // +0xDC: an instance already playing is changed rather than a new one made
int32_t AudioCueInfo_c__Loudness(const AudioCueInfo_c* self);                       // +0x100: 0 for a sound that is not loud
int32_t AudioCueInfo_c__EmitterClass(const AudioCueInfo_c* self);                   // +0x104: 0 for none

// ---------------------------------------------------------------------------------------------------------------------
// audiocueinstance.cpp: AudioCueInstance_c (the guest's 156 bytes, made with fwaudio's operator new).

// A cue's marker callback: the cue's token, its handle, the context given and the marker's value.
using AudioCueMarkerCallback = void (*)(uint32_t token, uint32_t handle, void* context, uint32_t marker);

uint32_t AudioCueInstance_c__SizeOf();                                                                                  // sizeof(AudioCueInstance_c) once defined
AudioCueInstance_c* AudioCueInstance_c__AudioCueInstance_c(AudioCueInstance_c* self, AudioCueInfo_c* info, AudioWorkspace_c* workspace);  // sub_82A618F8
void AudioCueInstance_c__dtor(AudioCueInstance_c* self);                                                                // sub_82A61500
bool AudioCueInstance_c__Initialise(AudioCueInstance_c* self, uint32_t flags, int32_t startOffset, bool positional, float playThreshold);  // sub_82A621E0
void AudioCueInstance_c__Change(AudioCueInstance_c* self, AudioCueInfo_c* info);                                       // sub_82A61AE0
bool AudioCueInstance_c__Tick(AudioCueInstance_c* self, float seconds);                                                 // sub_82A61EA0
void AudioCueInstance_c__Stop(AudioCueInstance_c* self, bool immediate);                                                // sub_82A5FA60
void AudioCueInstance_c__Pause(AudioCueInstance_c* self, bool pause);                                                   // sub_82A5F8A8
bool AudioCueInstance_c__IsPaused(AudioCueInstance_c* self);                                                            // sub_82A5F9F0
uint32_t AudioCueInstance_c__PlayPrepared(AudioCueInstance_c* self);                                                    // sub_82A5FB88
void AudioCueInstance_c__SetSliderValue(AudioCueInstance_c* self, const char* name, float value);                      // sub_82A61A60
float AudioCueInstance_c__GetSliderValue(AudioCueInstance_c* self, const char* name);                                  // sub_82A60970
float AudioCueInstance_c__GetDuration(AudioCueInstance_c* self);                                                        // sub_82A60250
void AudioCueInstance_c__SetReverbVolume(AudioCueInstance_c* self, float volume);                                      // sub_82A5FDD8
void AudioCueInstance_c__ClearConnections(AudioCueInstance_c* self);                                                    // sub_82A5FE08
void AudioCueInstance_c__InitConnectionModel(AudioCueInstance_c* self, uint32_t model, int32_t voice, uint32_t connectionInfo, int32_t reverbOwner, uint32_t reverbType);  // sub_82A615A0
void AudioCueInstance_c__CreateMainSubmixVoice(AudioCueInstance_c* self, int32_t listener, uint32_t effectChain, uint32_t connectionInfo);  // sub_82A61738
// DistanceCull(self, cullDistance, distance): stage 1 does not read cullDistance; the sources pass it.
void AudioCueInstance_c__DistanceCull(AudioCueInstance_c* self, float cullDistance, float distance);                  // sub_82A60430
void AudioCueInstance_c__ShowStatus(AudioCueInstance_c* self);                                                          // sub_82A60518
void AudioCueInstance_c__Draw3DRange(AudioCueInstance_c* self, const ml::mlVec* position);                             // sub_82A5FE50
msstd::msString_s* AudioCueInstance_c__Get3DString(msstd::msString_s* result, AudioCueInstance_c* self);                // sub_82A60A98

// AudioCueInstance_c's fields the sources read and write.
uint32_t AudioCueInstance_c__Handle(const AudioCueInstance_c* self);                                                   // +0x10: its sound handle
int32_t AudioCueInstance_c__State(const AudioCueInstance_c* self);                                                     // +0x18: 1 and 2 preparing, 3 to 5 playing, 6 stopping, 7 stopped
uint32_t AudioCueInstance_c__StartTick(const AudioCueInstance_c* self);                                                // +0x1C: the tick count it was made at
uint32_t AudioCueInstance_c__StartFrame(const AudioCueInstance_c* self);                                               // +0x20: the frame it was made on
float AudioCueInstance_c__Volume(const AudioCueInstance_c* self);                                                      // +0x24
void AudioCueInstance_c__SetVolume(AudioCueInstance_c* self, float volume);                                            // +0x24
float AudioCueInstance_c__VolumeScale(const AudioCueInstance_c* self);                                                 // +0x2C
AudioCueInfo_c* AudioCueInstance_c__Info(const AudioCueInstance_c* self);                                              // +0x34
uint32_t AudioCueInstance_c__CueId(const AudioCueInstance_c* self);                                                    // +0x38: the token of the cue it plays
void AudioCueInstance_c__SetDistance(AudioCueInstance_c* self, float distance);                                       // +0x3C
void AudioCueInstance_c__SetPreparedCallback(AudioCueInstance_c* self, AudioCueCallback callback, void* context);     // +0x40, +0x44
void AudioCueInstance_c__SetStoppedCallback(AudioCueInstance_c* self, AudioCueCallback callback, void* context);      // +0x48, +0x4C
void AudioCueInstance_c__SetMarkerCallback(AudioCueInstance_c* self, AudioCueMarkerCallback callback, void* context);  // +0x50, +0x54
int32_t AudioCueInstance_c__Tag(const AudioCueInstance_c* self);                                                       // +0x94: -1 for none
void AudioCueInstance_c__SetTag(AudioCueInstance_c* self, int32_t tag);                                                // +0x94

// ---------------------------------------------------------------------------------------------------------------------
// audiosoundsourcemanager.cpp

// AudioSoundSource_c::GetPlayingSoundsNum(self): the source's cues that are neither prepared nor stopped (the guest's
// linker placed it with the manager).
uint32_t AudioSoundSource_c__GetPlayingSoundsNum(AudioSoundSource_c* self);                                             // sub_82A55938
void AudioSoundSourceManager_c__UnregisterSoundFromSoundSource(AudioSoundSourceManager_c* self, uint32_t sound);        // sub_82A580B8
void AudioSoundSourceManager_c__UnregisterSoundID(AudioSoundSourceManager_c* self, uint32_t id);                        // sub_82A58FF8
// The distance past which the 3D sources cull their cues (+0x90, an int).
int32_t AudioSoundSourceManager_c__CullDistance(const AudioSoundSourceManager_c* self);

}  // namespace detip::native::fwaudio

namespace detip::native::msstd {

// std::string::append(self, other, offset, count): count characters of other from offset appended (audiosystem.cpp).
// Returns self.
msString_s* std__basic_string_char__append_string_uint(msString_s* self, const msString_s* other, uint32_t offset, uint32_t count);  // sub_82A4BB68
// std::operator+(result, left, right): left followed by the text right, made at result (audiosystem.cpp). Returns
// result.
msString_s* std__operator_plus_char(msString_s* result, const msString_s* left, const char* right);                    // sub_82A4C6B8

}  // namespace detip::native::msstd
