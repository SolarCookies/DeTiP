#pragma once

// dsp_pending, native: what fwaudio's DSP group (the DSP manager and its effects, the XAudio effects, the speaker
// special effects and the cue markers) calls that has no native version yet. Each declaration carries the stage 1
// symbol it stands for and moves to its owner's header once that is converted.
//
// The first part is fwaudio's own: the audio system's print and frame functions, the reverb submix voices and their
// presets, the library's operator delete, the overdrive filter's limits, the debug switches. (The workspaces and the
// library's operator new are native already: listener.h.) Then the game's random numbers and the tick count. What the
// mixer offers in place of XAudio's effect registration, effect parameters and frame buffer is platform_audio.h's.

#include <cstdint>
#include <memory>

#include "lib/fwaudio/fwaudio_overdrive_limits.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "platform/platform_audio.h"
#include "platform/platform_win32.h"

namespace detip::native::fwaudio {

struct AudioSystem_c;
struct AudioWorkspace_c;
struct AudioDSPManager_c;
struct AudioSubmixVoice_c;
struct AudioSubmixVoiceReverb_c;
struct AudioReverbSettings_s;
struct FwAllocator;

// audiosystem.cpp. AudioSystemError hands a message of a level (kWarningLevel, kErrorLevel) to the game's callbacks;
// PrintInfo an info message. The frame functions read the game's frame callback (0 without one).
void AudioSystem_c__AudioSystemError(AudioSystem_c* self, uint32_t level, const char* format, ...);  // sub_82A4CBF0 (as in listener_pending.h)
void AudioSystem_c__PrintInfo(AudioSystem_c* self, const char* format, ...);                         // sub_82A4C740 (as in listener_pending.h)
uint32_t AudioSystem_c__GetFrameNumber(AudioSystem_c* self);                                         // sub_82A4A430
float AudioSystem_c__GetFrameTimeInSecs(AudioSystem_c* self);                                        // sub_82A4A470

// audiopath.cpp: fwaudio's operator delete, the audio system's free callback (nothing for null). (As in
// listener_pending.h.)
void AudioSpecialEffect_c__operator_delete(void* block);  // sub_82A70240

// audiosubmixvoicereverb.cpp: the reverb submix voices the DSP manager owns. Their vtable's slots (0x8209C898) are
// all the reverb voice's own, so they are direct calls: +0x04 Update, +0x08 GetWetDryMix, +0x20 GetReverbType, +0x28
// Create, +0x30 SetReverbType, +0x34 SetWetDryMix, +0x4C the vector deleting destructor.
using AudioSubmixVoicePtrVector_s = msstd::msVector_s<Ptr<AudioSubmixVoice_c>, FwAllocator>;

AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__AudioSubmixVoiceReverb_c(AudioSubmixVoiceReverb_c* self, AudioWorkspace_c* workspace);  // sub_82A6DF38
void AudioSubmixVoiceReverb_c__SetWetDryMix(AudioSubmixVoiceReverb_c* self, float mix);  // sub_82A6DFC0
float AudioSubmixVoiceReverb_c__GetWetDryMix(const AudioSubmixVoiceReverb_c* self);       // sub_82A6DFD0
uint32_t AudioSubmixVoiceReverb_c__GetReverbType(const AudioSubmixVoiceReverb_c* self);   // sub_82A6DFD8
void AudioSubmixVoiceReverb_c__SetReverbType(AudioSubmixVoiceReverb_c* self, uint32_t type);  // sub_82A6E070
AudioSubmixVoiceReverb_c* AudioSubmixVoiceReverb_c__vector_deleting_dtor(AudioSubmixVoiceReverb_c* self, uint32_t flags);  // sub_82A6E0C8
int32_t AudioSubmixVoiceReverb_c__Refresh(AudioSubmixVoiceReverb_c* self);                // sub_82A6E2E0
void AudioSubmixVoiceReverb_c__Update(AudioSubmixVoiceReverb_c* self);                    // sub_82A6E340
bool AudioSubmixVoiceReverb_c__Create(AudioSubmixVoiceReverb_c* self, const AudioSubmixVoicePtrVector_s* sends, uint32_t flags);  // sub_82A6E5F8

// The reverb voice's size (1776 bytes on the guest), for the DSP manager to allocate one.
uint32_t AudioSubmixVoiceReverb_c__Bytes();

// AudioSubmixVoice_c's fields the DSP manager reads and writes on its reverb voices: the reference count (+0x630), and
// the listener owning the voice (+0x638) with the byte saying it is owned (+0x634).
int32_t AudioSubmixVoiceReverb_c__RefCount(const AudioSubmixVoiceReverb_c* self);
bool AudioSubmixVoiceReverb_c__IsOwned(const AudioSubmixVoiceReverb_c* self);
int32_t AudioSubmixVoiceReverb_c__Owner(const AudioSubmixVoiceReverb_c* self);
void AudioSubmixVoiceReverb_c__SetOwner(AudioSubmixVoiceReverb_c* self, int32_t owner, bool owned);

// fwaudio's debug switches: bytes the XEX leaves at zero and nothing writes, so every print they guard is off.
bool AudioDebugShowReverbInfo();         // 0x82C1116B, audioCore::dispReverbInfo
bool AudioDebugShowMarkerInfo();         // 0x82C1116E
bool AudioDebugShowSubmixInfo();         // 0x82C1116F
bool AudioDebugShowSpecialEffectInfo();  // 0x82C11174

}  // namespace detip::native::fwaudio

namespace detip::native::maths {

// mathRandInRange(min, max): a number from min to max inclusive.
int32_t mathRandInRange(int32_t min, int32_t max);  // sub_82B15360

}  // namespace detip::native::maths
