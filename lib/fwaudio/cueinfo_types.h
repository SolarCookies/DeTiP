#pragma once

// cueinfo_types, native: what fwaudio knows of a cue of the cue list (stage 1 lib/fwaudio/audiocueinfo.cpp). An
// AudioCueInfo_c is made per cue of a sound bank from its project record (audioDatabaseCue_s, bank_types.h), or from
// a cue the game describes itself (AudioCueEntry_s), and kept in the audio system's cue map under its token. It holds
// the cue's names, its sound bank, the wave banks it plays from, its 3D settings (distances, distance curve, priority,
// channels), its slider variables, and the categories it ducks while it plays (AudioDuck_s).
//
// The project records are the raw xcuelist asset; natively a loader fills them from the installed audio/project.json
// (docs/native_audio.md 5.1). AudioCueInfo_c only reads them while it is made.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/dsp_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/submix_pending.h"

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// The records a cue is made from

// AudioDatabaseDuck (16): a duck of a cue's record (audioDatabaseCue_s::ducks): the category it lowers, the volume it
// lowers it to and the fade times in and out.
struct audioDatabaseDuck_s {
  Ptr<const char> category;
  float volume;   // +0x04
  float fadeIn;   // +0x08
  float fadeOut;  // +0x0C
};

// AudioCueEntry (148): a cue the game describes itself (AudioSystem_c::RegisterCueInfo(entry)), with no sound bank or
// wave banks of its own. The fields follow AudioCueInfo_c's constructor from it.
struct AudioCueEntry_s {
  Ptr<const char> name;                    // the name; its hash is the cue's token
  Ptr<const char> markerName;              // +0x04
  Ptr<const char> bankName;                // +0x08: its hash is the cue's bank id
  Ptr<const char> category;                // +0x0C
  int32_t instanceLimit;                   // +0x10: 255 for none
  uint32_t priority;                       // +0x14
  int32_t channels;                        // +0x18
  float maxDistance;                       // +0x1C
  uint8_t interactive;                     // +0x20
  uint8_t pad_21[3];
  float interactiveValue;                  // +0x24
  Ptr<const char> interactiveVariable;     // +0x28
  uint32_t owner;                          // +0x2C: the project the cue counts as
  int32_t loudness;                        // +0x30
  int32_t levels[8];                       // +0x34
  int32_t percents[5];                     // +0x54
  uint32_t slidersNum;                     // +0x68
  Ptr<const Ptr<const char>> sliders;      // +0x6C: their names
  uint32_t distCurvePointsNum;             // +0x70
  Ptr<const float> distCurvePoints;        // +0x74: distance, setting pairs
  AudioSpecialEffectDesc_s specialEffect;  // +0x78
  uint32_t numDucks;                       // +0x8C
  Ptr<const audioDatabaseDuck_s> ducks;    // +0x90
};

// ---------------------------------------------------------------------------------------------------------------------
// AudioCueInfo_c

// AudioDuck (40): a category the cue lowers while it plays, to volume, fading in and out over the times given.
struct AudioDuck_s {
  msstd::msString_s category;
  float volume;   // +0x1C: 1 by default
  float fadeIn;   // +0x20
  float fadeOut;  // +0x24

  // AudioDuck::operator=, what the vector's insert assigns with (AudioDuck__operator_assign).
  AudioDuck_s& operator=(const AudioDuck_s& other);
};

// DistanceCurvePoint (8): a point of the cue's distance curve, X3DAudio's distance curve point (a normalised distance
// and the volume there), which the cue instance hands its emitter.
using DistanceCurvePoint_s = cue::X3DDistanceCurvePoint;

using audioCueCurveVector_s = msstd::msVector_s<DistanceCurvePoint_s, FwAllocator>;
using audioCueStringVector_s = msstd::msVector_s<msstd::msString_s, FwAllocator>;
using audioCueSliderVector_s = msstd::msVector_s<uint32_t, FwAllocator>;
using audioCueDuckVector_s = msstd::msVector_s<AudioDuck_s, FwAllocator>;

// The most elements each vector holds (max_size). The vectors of words and pointers hold kMaxVectorWords.
inline constexpr uint32_t kMaxCueStrings = 0x09249249;
inline constexpr uint32_t kMaxCueDucks = 0x06666666;
inline constexpr uint32_t kMaxCurvePoints = 0x1FFFFFFF;

// The flags (+0x78) of a cue that is never culled by distance.
inline constexpr uint32_t kNeverCulledFlags = 0x45;

// The cue's index in the engine's sound bank when the bank does not know it (XACTINDEX_INVALID).
inline constexpr uint16_t kNoEngineIndex = 0xFFFF;

// AudioCueInfo_c (360). Made with fwaudio's operator new.
struct AudioCueInfo_c {
  uint32_t owner;                             // the project that made it
  uint32_t token;                             // +0x04: the record's id, or the hash of the name
  msstd::msString_s name;                     // +0x08: the record's idString
  msstd::msString_s markerName;               // +0x24: the engine's cue name, the one its markers carry
  Ptr<AudioSoundbank_c> soundbank;            // +0x40
  uint32_t bankId;                            // +0x44
  msstd::msString_s bankName;                 // +0x48
  uint16_t engineIndex;                       // +0x64: the cue's index in the engine's sound bank, kNoEngineIndex
  uint16_t pad_66;
  audioWavebankVector_s wavebanks;            // +0x68: the wave banks it plays from
  uint32_t flags;                             // +0x78: bit 0 a cue that loops
  msstd::msString_s category;                 // +0x7C
  int32_t instanceLimit;                      // +0x98: the record's loopCount, -1 for its 255 (read as no limit)
  uint32_t priority;                          // +0x9C
  int32_t channels;                           // +0xA0
  float minDistance;                          // +0xA4
  float maxDistance;                          // +0xA8: past this (times the workspace's scale) the cue is culled
  audioCueCurveVector_s distanceCurve;        // +0xAC
  audioCueStringVector_s sliderNames;         // +0xBC
  audioCueSliderVector_s sliders;             // +0xCC: the hashes of the slider names
  uint8_t interactive;                        // +0xDC: an instance already playing is changed rather than a new one
  uint8_t pad_DD[3];
  float interactiveValue;                     // +0xE0
  msstd::msString_s interactiveVariable;      // +0xE4
  int32_t loudness;                           // +0x100: 0 for a sound that is not loud
  uint32_t emitterClass;                      // +0x104: the record's radius word, read as a signed class (0 for none)
  int32_t levels[8];                          // +0x108: the record's speakerBleed, the main submix voice's eight levels
  int32_t percents[5];                        // +0x128: the record's channelVolumes, five speaker percentages
  AudioSpecialEffectDesc_s specialEffect;     // +0x13C: the record's specialEffect, the kind first
  audioCueDuckVector_s ducks;                 // +0x150
  float unknown_160;                          // +0x160: 0 for a game described cue, unset from a record
  float unknown_164;                          // +0x164: the same
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioDatabaseDuck_s) == 16 && sizeof(AudioCueEntry_s) == 148);
static_assert(sizeof(AudioDuck_s) == 40 && sizeof(DistanceCurvePoint_s) == 8 && sizeof(AudioCueInfo_c) == 360);
#endif

}  // namespace detip::native::fwaudio
