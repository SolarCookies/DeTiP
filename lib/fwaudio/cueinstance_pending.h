#pragma once

// cueinstance_pending, native: what AudioCueInstance_c (stage 1 lib/fwaudio/audiocueinstance.cpp) calls that has no
// native version yet. Each declaration carries the stage 1 symbol it stands for and moves to its owner's header once
// that is converted; the types are forward declared and never defined here. What the other groups already declare
// (source_pending.h, dsp_pending.h, listener_pending.h, path_pending.h, fwaudio_pending.h) is included, not repeated.
//
// Fields of classes not converted yet are read through accessors named after the field, each with the guest offset it
// stands for, for the class's converter to define on its struct.

#include <cstdint>

#include "cue/cue_engine.h"
#include "lib/fwaudio/cueinstance_types.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/source_pending.h"
#include "lib/fwaudio/submix_pending.h"

namespace detip::native::fwaudio {

struct AudioSystem_c;
struct AudioCueInfo_c;
struct AudioCueInstance_c;
struct AudioSoundbank_c;
struct AudioSpecialEffectDesc_s;

// ---------------------------------------------------------------------------------------------------------------------
// audiosystem.cpp

// AudioSystem_c::GetNextSoundHandle(self): the next sound handle (an error when the handles wrap).
uint32_t AudioSystem_c__GetNextSoundHandle(AudioSystem_c* self);                                                       // sub_82A4D030
// AudioSystem_c::RegisterCue(self, handle, workspace) and UnRegisterCue(self, handle): the workspace a sound handle
// plays in, recorded and forgotten.
void AudioSystem_c__RegisterCue(AudioSystem_c* self, uint32_t handle, uint32_t workspace);                              // sub_82A4E6B0
void AudioSystem_c__UnRegisterCue(AudioSystem_c* self, uint32_t handle);                                               // sub_82A4C468
// AudioSystem_c::RegisterXactCue(self, cue, instance) and UnregisterXactCue(self, cue): the instance playing an engine
// cue, recorded and forgotten (the map the notifications are handed on through, keyed by the cue id natively).
void AudioSystem_c__RegisterXactCue(AudioSystem_c* self, cue::CueId cue, AudioCueInstance_c* instance);                // sub_82A4E6F0
void AudioSystem_c__UnregisterXactCue(AudioSystem_c* self, cue::CueId cue);                                            // sub_82A4C4B8
// AudioSystem_c::GlobalVariableGetValue(self, name), its vtable's slot 0x28: a global variable's value.
float AudioSystem_c__GlobalVariableGetValue(AudioSystem_c* self, const char* name);                                    // sub_82A4F8B8

// The game's secondary DSP effect callback (AudioSystem_c +0x18C, secondaryEffectsCallback in audiosystem_types.h), null when the
// game gives none. An accessor until audiosystem_types.h names the field as a function.
AudioSecondaryEffectsFunc AudioSystem_c__SecondaryEffectsCallback(const AudioSystem_c* self);

// fwaudio's debug switch for the cue instances' info lines: a byte the XEX leaves at zero and nothing writes.
bool AudioDebugShowCueInfo();  // 0x82C1116C

// ---------------------------------------------------------------------------------------------------------------------
// audiocueinfo.cpp

// AudioCueInfo_c::MarkWavebanksAsUsed(self), AreWavebanksReady(self) and RequestWavebanks(self): the cue's wave banks
// kept from unloading, asked whether all are ready to play from, and asked to load.
void AudioCueInfo_c__MarkWavebanksAsUsed(AudioCueInfo_c* self);                                                        // sub_82A51BF0
bool AudioCueInfo_c__AreWavebanksReady(const AudioCueInfo_c* self);                                                    // sub_82A51A28
void AudioCueInfo_c__RequestWavebanks(AudioCueInfo_c* self);                                                           // sub_82A51B78

// AudioCueInfo_c's fields the cue instance reads (the others it reads are in source_pending.h and fwaudio_pending.h).
uint32_t AudioCueInfo_c__Token(const AudioCueInfo_c* self);                                     // +0x04: the cue's token
AudioSoundbank_c* AudioCueInfo_c__Soundbank(const AudioCueInfo_c* self);                        // +0x40: its sound bank
float AudioCueInfo_c__MinDistance(const AudioCueInfo_c* self);                                  // +0xA4
// The distance curve (+0xAC, a std::vector of 8 byte points, distance then volume): its points and their count (0
// without storage).
const cue::X3DDistanceCurvePoint* AudioCueInfo_c__DistanceCurvePoints(const AudioCueInfo_c* self);
uint32_t AudioCueInfo_c__DistanceCurvePointCount(const AudioCueInfo_c* self);
float AudioCueInfo_c__InteractiveValue(const AudioCueInfo_c* self);                             // +0xE0: the interactive variable's starting value
const msstd::msString_s* AudioCueInfo_c__InteractiveVariable(const AudioCueInfo_c* self);       // +0xE4: the interactive variable's name
const int32_t* AudioCueInfo_c__Levels(const AudioCueInfo_c* self);                              // +0x108: eight levels for the main voice
const int32_t* AudioCueInfo_c__Percents(const AudioCueInfo_c* self);                            // +0x128: five speaker percentages
const AudioSpecialEffectDesc_s* AudioCueInfo_c__SpecialEffect(const AudioCueInfo_c* self);      // +0x13C: five words, the kind first
// The ducks (+0x150, a std::vector of 40 byte records: the category's name, then the duck volume at +0x1C, the fade in
// at +0x20 and the fade out at +0x24): their count (0 without storage) and each one's fields.
uint32_t AudioCueInfo_c__DuckCount(const AudioCueInfo_c* self);
const char* AudioCueInfo_c__DuckCategory(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckVolume(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckFadeIn(const AudioCueInfo_c* self, uint32_t index);
float AudioCueInfo_c__DuckFadeOut(const AudioCueInfo_c* self, uint32_t index);

}  // namespace detip::native::fwaudio
