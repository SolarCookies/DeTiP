#pragma once

// bank_types, native: fwaudio's sound banks and wave banks (stage 1 lib/fwaudio/audiosoundbank.cpp,
// audiosoundbankmanager.cpp, audiowavebank.cpp and audiowavebankmanager.cpp), and the project records they are made
// from.
//
// The records (audioDatabaseProject and the wave bank, sound bank and cue records it points at, docs/re/audio.md 2.3)
// are the raw xcuelist asset as the game hands it to audioLoad. Natively a loader fills them from the installed
// audio/project.json (docs/native_audio.md 5.1); fwaudio reads them only while it makes its banks.
//
// An AudioWavebank_c is one wave bank: its file opened through the game's file callbacks, then either streamed or read
// whole into fwaudio's memory, and handed to the cue engine (XACT's wave bank natively, docs/native_audio.md 4.3). It is
// unloaded once nothing has wanted it for the system's time out, or to make room in the wave bank memory budget.
// An AudioSoundbank_c is one sound bank: its record's data copied, the cue engine's bank of its name, and each of its
// cues registered with the audio system.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// The project records (raw asset records a native loader fills)

// audioDatabaseWavebank (16): a wave bank of the project. Its file name is the hex of its aid; its id the aid's low 32
// bits.
struct audioDatabaseWavebank_s {
  Ptr<const char> name;
  Ptr<const char> filename;  // +0x04
  uint32_t id;               // +0x08
  uint8_t isStreaming;       // +0x0C
  uint8_t isCompressed;      // +0x0D: an XMA bank, whose in memory copy lives in physical memory
  uint8_t pad_0E[2];
};

// audioDatabaseCue (0xA0): fwaudio's record of one cue of a sound bank (the project json's "fw" part). Only its size
// matters to the sound bank; AudioCueInfo_c reads the fields. Types follow docs/re/audio.md 2.3 and the stage 1 reads;
// the words copied as they are keep their raw form.
struct audioDatabaseCue_s {
  Ptr<const char> name;
  Ptr<const char> idString;               // +0x04
  uint32_t id;                            // +0x08: the cue's token
  uint16_t numRequiredWavebanks;          // +0x0C
  uint16_t pad_0E;
  Ptr<const uint32_t> requiredWavebanks;  // +0x10: wave bank ids
  float minDist;                          // +0x14
  float maxDist;                          // +0x18
  Ptr<const char> category;               // +0x1C
  uint32_t priority;                      // +0x20
  uint16_t loopCount;                     // +0x24: 255 loops forever
  uint16_t channelNum;                    // +0x26
  uint8_t interactive;                    // +0x28
  uint8_t pad_29[3];
  float interactiveValue;                 // +0x2C
  Ptr<const char> interactiveVar;         // +0x30
  int32_t loudness;                       // +0x34
  float radius;                           // +0x38
  uint8_t speakerBleed[32];               // +0x3C
  uint32_t channelVolumes[5];             // +0x5C
  uint32_t slidersNum;                    // +0x70
  Ptr<const Ptr<const char>> sliders;     // +0x74: their names
  uint32_t distCurvePointsNum;            // +0x78
  Ptr<const float> distCurvePoints;       // +0x7C: x, y pairs
  uint32_t numDucks;                      // +0x80
  Ptr<const void> ducks;                  // +0x84: 16 bytes each
  uint32_t specialEffect[5];              // +0x88
  uint32_t flags;                         // +0x9C: bit 0 a cue that loops
};

// audioDatabaseSoundbank (24): a sound bank of the project, its XSB bytes and its cues.
struct audioDatabaseSoundbank_s {
  uint32_t xsbSize;
  Ptr<const void> xsbData;            // +0x04
  Ptr<const char> name;               // +0x08
  uint32_t id;                        // +0x0C: -1 for the hash of the name
  uint32_t numCues;                   // +0x10
  Ptr<const audioDatabaseCue_s> cues; // +0x14
};

// audioDatabaseProject (24): an xcuelist asset, the project's global settings (the XGS) and its banks.
struct audioDatabaseProject_s {
  uint32_t xgsSize;
  Ptr<const void> xgsData;                        // +0x04
  uint32_t numWavebanks;                          // +0x08
  Ptr<const audioDatabaseWavebank_s> wavebanks;   // +0x0C
  uint32_t numSoundbanks;                         // +0x10
  Ptr<const audioDatabaseSoundbank_s> soundbanks; // +0x14
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioDatabaseWavebank_s) == 16 && sizeof(audioDatabaseCue_s) == 0xA0 && sizeof(audioDatabaseSoundbank_s) == 24 && sizeof(audioDatabaseProject_s) == 24);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The banks

// The cue engine's bank a fwaudio bank holds where it held XACT's bank object: its index in the engine's project
// (Project::waveBanks or Project::soundBanks), this when it has none (the null XACT bank).
inline constexpr uint32_t kNoEngineBank = 0xFFFFFFFFu;

// The file handle of a bank whose file is not open (INVALID_HANDLE_VALUE).
inline constexpr uint32_t kNoWavebankFile = 0xFFFFFFFFu;

// The banks of every id or owner, for SetRequired, Stop and the Destroy calls.
inline constexpr uint32_t kAllBanks = 0xFFFFFFFFu;

// A wave bank's state (+0x2C).
enum class AudioWavebankState : int32_t {
  kNew = 0,        // not opened yet
  kFailed = 1,     // its file did not open, or it did not load
  kOpening = 2,
  kOpen = 3,       // open and not loaded (again after an unload)
  kReading = 4,    // an in memory bank's read under way
  kLoaded = 5,     // handed to the engine, its prepared notification to come
  kPrepared = 6,   // ready to play from
  kUnloading = 7,
};

// How a wave bank is wanted (+0x28): not (it unloads), required (it loads, and unloads after the time out), or required
// and kept (it loads and stays). Anything higher leaves the bank as it is.
inline constexpr uint32_t kWavebankNotRequired = 0;
inline constexpr uint32_t kWavebankRequired = 1;
inline constexpr uint32_t kWavebankRequiredAndKept = 2;

// AudioWavebank_c (100).
struct AudioWavebank_c {
  msstd::msString_s name;
  uint32_t id;               // +0x1C
  uint32_t owner;            // +0x20: the project that made it
  uint32_t engineBank;       // +0x24: the IXACTWaveBank, natively the cue engine's wave bank (kNoEngineBank for none)
  uint32_t required;         // +0x28: kWavebankNotRequired and the others
  AudioWavebankState state;  // +0x2C
  float idleTime;            // +0x30: seconds since the bank was last wanted
  msstd::msString_s path;    // +0x34: the bank's file in the original; empty natively (no file is opened)
  uint32_t file;             // +0x50: its handle in the original; always kNoWavebankFile natively
  uint8_t streaming;         // +0x54
  uint8_t physical;          // +0x55: the in memory copy lives in physical memory (the record's isCompressed)
  uint8_t pad_56[2];
  Ptr<void> data;            // +0x58: the in memory copy in the original; null natively (the cue engine holds the waves)
  uint32_t size;             // +0x5C: the file's size in the original; 0 natively, so no budget counts it
  uint32_t unloadRefusals;   // +0x60: unloads refused while the bank was in use
};

using audioWavebankVector_s = msstd::msVector_s<Ptr<AudioWavebank_c>, FwAllocator>;

// AudioWavebankManager_c (20).
struct AudioWavebankManager_c {
  Ptr<const void> vtable;
  audioWavebankVector_s banks;  // +0x04
};

// AudioSoundbank_c (44).
struct AudioSoundbank_c {
  uint32_t id;              // the record's id, or the hash of its name
  uint32_t owner;           // +0x04: the project that made it
  Ptr<void> data;           // +0x08: the copy of the record's XSB bytes
  uint32_t engineBank;      // +0x0C: the IXACTSoundBank, natively the cue engine's sound bank (kNoEngineBank for none)
  msstd::msString_s name;   // +0x10
};

using audioSoundbankVector_s = msstd::msVector_s<Ptr<AudioSoundbank_c>, FwAllocator>;

// AudioSoundbankManager_c (16): the vector alone, with no vtable.
struct AudioSoundbankManager_c {
  audioSoundbankVector_s banks;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioWavebank_c) == 100 && sizeof(AudioWavebankManager_c) == 20 && sizeof(AudioSoundbank_c) == 44 && sizeof(AudioSoundbankManager_c) == 16);
#endif

// The most elements a vector of pointers holds (max_size).
inline constexpr uint32_t kMaxBankPointers = 0x3FFFFFFF;

}  // namespace detip::native::fwaudio
