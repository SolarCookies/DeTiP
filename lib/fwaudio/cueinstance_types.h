#pragma once

// cueinstance_types, native: AudioCueInstance_c, one playing cue (stage 1 lib/fwaudio/audiocueinstance.cpp; 156 bytes
// on the guest, docs/re/audio.md 4.1). A sound source makes one for each cue it plays: it holds the cue engine's cue
// (XACT's IXACTCue on the guest), its sound handle, its state, the volumes it last sent, the game's callbacks, the
// markers the cue reached, the cue variables set on it by name, and the submix voices it plays through (a main voice,
// a multi voice to the mastering voice, and a volume voice over that the cue is connected to).
//
// The XACT cue at +0x14 is natively a cue::CueId of 8 bytes where the guest had a 4 byte pointer: in 32 bit mode the
// class is kCueIdGrowth bytes past its guest size, its fields from +0x18 on that much further along than the offsets
// noted (which are the guest's).

#include <cstdint>

#include "core/native_ptr.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/dsp_types.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/source_pending.h"

namespace detip::native::fwaudio {

struct AudioCueInfo_c;
struct AudioSubmixVoiceManager_c;

// The bytes the cue id adds over the guest's cue pointer.
inline constexpr uint32_t kCueIdGrowth = static_cast<uint32_t>(sizeof(cue::CueId)) - 4;

// A cue instance's state (+0x18), named as AudioCueInstance_c::ShowStatus names them.
inline constexpr int32_t kCueInstanceNotPlaying = 0;
inline constexpr int32_t kCueInstanceWaiting = 1;    // its wave banks not ready yet
inline constexpr int32_t kCueInstanceDeferred = 2;   // too many cues prepared this frame
inline constexpr int32_t kCueInstancePreparing = 3;  // the engine's cue prepared, its prepared notification to come
inline constexpr int32_t kCueInstancePrepared = 4;
inline constexpr int32_t kCueInstancePlaying = 5;
inline constexpr int32_t kCueInstanceStopping = 6;
inline constexpr int32_t kCueInstanceStopped = 7;

// A cue instance's flags (+0x84).
inline constexpr uint16_t kCueInstancePlayRequested = 0x01;
inline constexpr uint16_t kCueInstanceIsPlaying = 0x02;
inline constexpr uint16_t kCueInstanceStoppedByGame = 0x04;
inline constexpr uint16_t kCueInstanceStoppedForNow = 0x10;  // distance culled, to restart back in range

// The id of no submix voice or effect chain.
inline constexpr int32_t kCueInstanceNoVoice = -1;

// The markers the cue reached (std::vector<AudioCueMarker_c*>).
using AudioCueMarkerPtrVector_s = msstd::msVector_s<Ptr<AudioCueMarker_c>, FwAllocator>;

// The cue variables set on the instance, by name (std::map<std::string, float>, the type of the audio system's global
// variable map).
using AudioCueVariableMap_s = msstd::msMap_s<msstd::msString_s, float, FwAllocator>;

// One request of the game's secondary DSP effect callback (44): the effect and parameter of the cue's volume voice to
// set and where the value comes from (kSecondaryEffect*), a constant or the name of a variable. Made with the game's
// operator new; fwaudio frees each one it uses.
struct AudioSecondaryEffectRequest_s {
  uint32_t effect;
  uint32_t param;          // +0x04
  uint32_t provider;       // +0x08
  float value;             // +0x0C: the constant
  msstd::msString_s name;  // +0x10: the variable
};

// Where a request's value comes from.
inline constexpr uint32_t kSecondaryEffectConstant = 0;
inline constexpr uint32_t kSecondaryEffectGlobalVariable = 1;
inline constexpr uint32_t kSecondaryEffectCueVariable = 2;

// The requests (std::vector<request*>) and the callback that fills them.
using AudioSecondaryEffectVector_s = msstd::msVector_s<Ptr<AudioSecondaryEffectRequest_s>, FwAllocator>;
using AudioSecondaryEffectsFunc = void (*)(AudioSecondaryEffectVector_s* requests);

// AudioCueInstance_c (156 on the guest).
struct AudioCueInstance_c {
  Ptr<AudioWorkspace_c> workspace;                // +0x00
  Ptr<AudioListenerManager_c> listeners;          // +0x04: the workspace's
  Ptr<AudioSubmixVoiceManager_c> submixVoices;    // +0x08: the workspace's
  Ptr<AudioSoundSourceManager_c> sources;         // +0x0C: the workspace's
  uint32_t handle;                                // +0x10: its sound handle
  cue::CueId cue;                                 // +0x14: the IXACTCue, natively the engine's cue (none once destroyed)
  int32_t state;                                  // +0x18: kCueInstanceNotPlaying and the others
  uint32_t startTick;                             // +0x1C: the tick count it was made at
  uint32_t startFrame;                            // +0x20: the frame it was made on
  float volume;                                   // +0x24
  float sentVolume;                               // +0x28: the volume last sent to the volume voice
  float volumeScale;                              // +0x2C: the distance volume DoDistanceCalculations works out
  float sentVolumeScale;                          // +0x30: the scale last sent
  Ptr<AudioCueInfo_c> info;                       // +0x34
  uint32_t cueId;                                 // +0x38: the token of the cue it plays
  float distance;                                 // +0x3C: from its listener
  Fn<AudioCueCallback> preparedCallback;          // +0x40
  Ptr<void> preparedContext;                      // +0x44
  Fn<AudioCueCallback> stoppedCallback;           // +0x48
  Ptr<void> stoppedContext;                       // +0x4C
  Fn<AudioCueMarkerCallback> markerCallback;      // +0x50
  Ptr<void> markerContext;                        // +0x54
  AudioCueMarkerPtrVector_s markers;              // +0x58
  AudioCueVariableMap_s variables;                // +0x68
  int32_t mainVoice;                              // +0x74: the multi voice to the mastering voice
  int32_t volumeVoice;                            // +0x78: the volume voice the cue is connected to
  int32_t effectChain;                            // +0x7C: the volume voice's effect chain, whose secondary effects the game drives
  uint8_t noEffectChain;                          // +0x80: Initialise's flag bit 0; the volume voice is made without the effect chain
  uint8_t keepsReverb;                            // +0x81: the reverb send stays on (else it is held at 0)
  uint8_t positional;                             // +0x82: the distance volume is worked out each tick
  uint8_t pad_83;
  uint16_t flags;                                 // +0x84: kCueInstancePlayRequested and the others
  uint16_t pauseCount;                            // +0x86: nested pauses need as many resumes
  float waited;                                   // +0x88: seconds since it started waiting to play
  float delay;                                    // +0x8C: it plays once waited reaches this
  Ptr<uint32_t> duckHandles;                      // +0x90: the category ducks it holds while playing, one per duck of its info
  int32_t tag;                                    // +0x94: -1 for none
  float startOffset;                              // +0x98: also the line pass angle of its main voice's special effect
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioSecondaryEffectRequest_s) == 44);
static_assert(sizeof(AudioCueInstance_c) == 156 + kCueIdGrowth);
#endif

}  // namespace detip::native::fwaudio
