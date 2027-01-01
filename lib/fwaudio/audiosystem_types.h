#pragma once

// audiosystem_types, native: AudioSystem_c, the engine at the root of fwaudio (stage 1 lib/fwaudio/audiosystem.cpp,
// 428 bytes): the cue engine standing for XACT, the game's callbacks and sizes from audioInitData, the managers, the
// cue maps, the queued notifications and the global variables. Fields are named after what AudioSystem_c::Init copies
// into them and what the converted functions do with them; the one the game's code never gives a meaning keeps its
// offset. The pointer the constructor sets (the guest's 0x82C07158) is AudioSystemGlobal; AudioSystem_c::Instance
// keeps its own (0x82C11160).
//
// fwaudio's own memory (its objects and its containers) comes from the game's allocator callbacks at +0x08 and +0x0C
// (FwAllocator).
//
// The guest's critical section over the notification queue (28 bytes) is natively a std::mutex reached through a
// pointer, the rest of its bytes kept; the queue is a linked list of pooled copies of the cue engine's notifications.
// The XACT cue map is keyed by the cue engine's cue id.

#include <cstdint>
#include <mutex>

#include "core/native_ptr.h"
#include "cue/cue_engine.h"
#include "cue/cue_x3d.h"
#include "lib/fwaudio/fwaudio_init_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/linkedlist/linkedlist.h"
#include "ml/ml_types.h"
#include "platform/platform_audio.h"

namespace detip::native::cue {

// The order of the XACT cue map: by index, then by generation.
inline bool KeyLess(const CueId& a, const CueId& b) {
  return a.index != b.index ? a.index < b.index : a.generation < b.generation;
}

}  // namespace detip::native::cue

namespace detip::native::fwaudio {

struct AudioSystem_c;
struct AudioWavebankManager_c;
struct AudioSoundbankManager_c;
struct AudioCategoryManager_c;
struct AudioWorkspaceManager_c;
struct AudioCueInfo_c;
struct AudioCueInstance_c;
struct AudioLoudSoundEvent_s;
struct AudioOcclusionQuery_s;
struct AudioSecondaryEffectRequest_s;
struct audioPathDebugDraw_s;
struct FwAllocator;

// The line the audio system's text callback draws (a debug display line): where, its colour, its scale and the text.
struct AudioSystemTextLine_s {
  float x;
  uint8_t colour[4];  // +0x04: the line's colour bytes, as each caller writes them
  uint8_t unknown_08[24];
  float y;            // +0x20
  float scale;        // +0x24
  Ptr<char> text;     // +0x28
};

using AudioSystemTextFunc = void (*)(AudioSystemTextLine_s* line);

// The X3DAudio instance X3DAudioInitialize fills (X3DAUDIO_HANDLE, 20 bytes): the speaker mask, count and LFE place and
// the speed of sound it was made with (cue/cue_x3d.h).
using AudioX3DHandle_s = cue::X3DHandle;

// The game's callbacks AudioSystem_c holds. The sources' (as source_pending.h declares them): an owner game object's
// position, velocity, direction and up; the reverb type at a position of a workspace; the listener the multi channel
// sources hear with.
using AudioReverbTypeFunc = uint32_t (*)(const ml::mlVec* position, uint32_t workspace);
using AudioMultiListenerFunc = int32_t (*)();
// The occlusion of a cluster (as submix_pending.h declares it).
using AudioOcclusionFunc = void (*)(AudioOcclusionQuery_s* query);
// The secondary DSP effect requests of a cue's volume voice (as cueinstance_types.h declares it).
using AudioSecondaryEffectVector_s = msstd::msVector_s<Ptr<AudioSecondaryEffectRequest_s>, FwAllocator>;
using AudioSecondaryEffectsFunc = void (*)(AudioSecondaryEffectVector_s* requests);
// A label or a shape of the debug displays drawn (path_types.h has the record).
using AudioDebugDrawFunc = void (*)(audioPathDebugDraw_s* draw);
// Out of memory: the audio system and the message it reports (null for its own "Out of memory.").
using AudioOutOfMemoryFunc = void (*)(AudioSystem_c* system, const char* message);
// A message of the print functions, handed over as ("%s", text).
using AudioMessageFunc = void (*)(const char* format, ...);
// The game's own lines of the debug display, written into text (size bytes).
using AudioDebugInfoFunc = void (*)(char* text, uint32_t size);

// The cue maps: the cue infos by token (+0xE4), the cue instances by the cue engine's cue (+0xE8, the guest's IXACTCue
// pointer) and the workspace of each sound handle (+0xEC).
using audioCueInfoMap_s = msstd::msMap_s<uint32_t, Ptr<AudioCueInfo_c>, FwAllocator>;
using audioCueInstanceMap_s = msstd::msMap_s<cue::CueId, Ptr<AudioCueInstance_c>, FwAllocator>;
using audioCueWorkspaceMap_s = msstd::msMap_s<uint32_t, int32_t, FwAllocator>;

// The global variables' last values by name (std::map<std::string, float>, the same type as a cue instance's variable
// map), and the pair its insert takes.
using audioGlobalVariableMap_s = msstd::msMap_s<msstd::msString_s, float, FwAllocator>;

struct audioGlobalVariablePair_s {
  msstd::msString_s name;
  float value;  // +0x1C
};

// The queued audio events (std::vector<AudioEvent*>): the loud sound events the sources raise for the game.
using audioEventVector_s = msstd::msVector_s<Ptr<AudioLoudSoundEvent_s>, FwAllocator>;

struct AudioSystem_c {
  Ptr<const void> vtable;
  Ptr<cue::Engine> engine;                                     // +0x04: the IXACTEngine
  Fn<audioAllocFunc> alloc;                                    // +0x08: the game's callbacks, from audioInitData
  Fn<audioFreeFunc> free;
  Fn<audioAllocFunc> allocAligned;
  Fn<audioFreeFunc> freeAligned;
  Fn<audioFileOpenFunc> fileOpen;                              // +0x18
  Fn<audioFileReadFunc> fileRead;
  Fn<audioFileCloseFunc> fileClose;
  Fn<audioFileTickFunc> fileTick;                              // +0x24: the game's I/O pump
  uint16_t dvdPacketSizeSectors;                               // +0x28: 64 when the game gives 0
  uint16_t pad_2A;
  float wavebankTimeOut;                                       // +0x2C
  uint32_t wavebankMemoryLimit;                                // +0x30
  uint8_t loadWavebanksOnRequest;                              // +0x34
  uint8_t pad_35[3];
  Fn<audioListenerFunc> listenerCallback;                      // +0x38
  Fn<AudioGameObjectFunc> gameObjectCallback;                  // +0x3C: where an owner game object is
  uint8_t useDistanceSlider;                                   // +0x40: also the cue list printout's distance columns
  uint8_t cullByDistance;                                      // +0x41
  uint8_t useDoppler;                                          // +0x42
  uint8_t mixAllListeners;                                     // +0x43: the 3D voices mix every listener's matrix
  float distanceScalar;                                        // +0x44: the global distance scale, 1 unless the game gives more than 0
  uint32_t maxCuesToPreparePerFrame;                           // +0x48
  float maxCueDeferTime;                                       // +0x4C
  uint32_t cuesPreparedThisFrame;                              // +0x50: cleared each running tick
  int32_t fallbackCue;                                         // +0x54: the token GetCueInfo gives for a missing cue, -1 for none
  uint8_t defaultDspChain;                                     // +0x58: each workspace makes a DSP chain of one empty effect
  uint8_t pad_59[3];
  uint32_t status;                                             // +0x5C: 0 never started, 1 idle, 2 running, 3 shutting down
  float volume;                                                // +0x60: the system volume the playing cues printout shows
  uint8_t mute;                                                // +0x64
  uint8_t pad_65[3];
  Ptr<AudioWavebankManager_c> wavebanks;                       // +0x68
  Ptr<AudioSoundbankManager_c> soundbanks;                     // +0x6C
  Ptr<AudioCategoryManager_c> categories;                      // +0x70
  Ptr<AudioWorkspaceManager_c> workspaces;                     // +0x74
  Ptr<std::mutex> notificationLock;                            // +0x78: the critical section over the notification queue
  uint8_t pad_7C[24];
  linkedlist::linkedlist notificationQueue;                    // +0x94: the queued notifications
  float channelAzimuths[13];                                   // +0x9C: X3DAudio's channel azimuths of 1, 2, 4 and 6 channels (from 0, 1, 3, 7)
  AudioX3DHandle_s x3dAudio;                                   // +0xD0
  Ptr<audioCueInfoMap_s> cueInfos;                             // +0xE4
  Ptr<audioCueInstanceMap_s> cueInstances;                     // +0xE8
  Ptr<audioCueWorkspaceMap_s> cueWorkspaces;                   // +0xEC
  audioEventVector_s events;                                   // +0xF0: reserved for max3DSounds events
  uint32_t nextSoundHandle;                                    // +0x100: the cues played so far, plus one
  int32_t debugLevel;                                          // +0x104: -1 until SetDebugLevel
  uint32_t xaudioMaxChannels;                                  // +0x108
  uint32_t reverbVoiceFlags;                                   // +0x10C: the reverb voices' create flags (AudioDSPManager_c::Init)
  uint32_t assertLevel;                                        // +0x110: starts at 3
  int32_t globalWorkspace;                                     // +0x114
  uint32_t submixVoice3DConnectionModel;                       // +0x118
  uint8_t xaudioEffects;                                       // +0x11C: the mastering voice gets its effect chain
  uint8_t pad_11D[3];
  float speakerVolumes[4];                                     // +0x120: the default speaker volumes
  Ptr<void> globalSettings;                                    // +0x130: the copy of the XGS, freed at shut down
  uint32_t globalSettingsBank;                                 // +0x134: the project whose unload shuts the engine down
  uint8_t useReverb;                                           // +0x138
  uint8_t simpleReverb;                                        // +0x139: one reverb voice per listener (the listeners' reverb switch)
  uint8_t pad_13A[2];
  int32_t loudnessThreshold;                                   // +0x13C
  Ptr<platform::audio::BusId> masteringVoice;                  // +0x140: XAudio's mastering voice, natively the master bus
  float delayScale;                                            // +0x144: the sources' delay scale and divisor
  float delayDivisor;                                          // +0x148
  float speakerLayoutAngles[5];                                // +0x14C: the speaker layout angles (0, 45, 135, 225, 315)
  uint32_t max3DSounds;                                        // +0x160: the cap on 3D sounds (0 for none)
  Fn<AudioOutOfMemoryFunc> outOfMemoryCallback;                // +0x164
  Fn<AudioMessageFunc> messageCallback;                        // +0x168: the game's callback for info, warnings and errors
  uint32_t callback16C;
  Fn<AudioMessageFunc> systemErrorCallback;                    // +0x170: the game's callback for AudioSystemError
  Fn<AudioDebugDrawFunc> debugTextCallback;                    // +0x174: draws a debug label
  Fn<AudioSystemTextFunc> showText;                            // +0x178: draws a debug display line
  Fn<AudioDebugDrawFunc> debugShapeCallback;                   // +0x17C: draws a debug shape
  Fn<audioGameTimeFunc> gameTimeCallback;                      // +0x180: the frame callback
  Fn<AudioOcclusionFunc> occlusionCallback;                    // +0x184
  Fn<audioLoudnessFunc> loudnessCallback;                      // +0x188
  Fn<AudioSecondaryEffectsFunc> secondaryEffectsCallback;      // +0x18C
  Fn<AudioReverbTypeFunc> reverbTypeCallback;                  // +0x190
  Fn<AudioMultiListenerFunc> multiListenerCallback;            // +0x194
  Fn<AudioDebugInfoFunc> debugInfoCallback;                    // +0x198: the game's own lines for the debug display
  Fn<audioXactReadFileFunc> xactReadFile;                      // +0x19C
  Fn<audioXactOverlappedResultFunc> xactOverlappedResult;      // +0x1A0
  uint8_t tagMessages;                                         // +0x1A4: the print functions put a tag before each message
  uint8_t pad_1A5[3];
  Ptr<audioGlobalVariableMap_s> globalVariables;               // +0x1A8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioSystemTextLine_s) == 44 && sizeof(audioGlobalVariablePair_s) == 32);
static_assert(sizeof(AudioSystem_c) == 428);
#endif

// The audio system every part of fwaudio reaches (0x82C07158), set by AudioSystem_c's constructor.
inline AudioSystem_c*& AudioSystemGlobal() {
  static AudioSystem_c* system = nullptr;
  return system;
}

// fwaudio's allocator: the game's alloc and free callbacks the audio system was given.
struct FwAllocator {
  static void* Allocate(uint32_t bytes) { return AudioSystemGlobal()->alloc(bytes); }
  static void Free(void* block) { AudioSystemGlobal()->free(block); }
};

// The message levels of AudioSystemError and the print functions.
inline constexpr uint32_t kInfoLevel = 1;
inline constexpr uint32_t kWarningLevel = 2;
inline constexpr uint32_t kErrorLevel = 3;

}  // namespace detip::native::fwaudio
