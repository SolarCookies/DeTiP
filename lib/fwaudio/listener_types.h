#pragma once

// listener_types, native: fwaudio's workspaces and listeners (stage 1 lib/fwaudio/audioworkspace.cpp,
// audioworkspacemanager.cpp, audiolistener.cpp and audiolistenermanager.cpp).
//
// A workspace (AudioWorkspace_c) is one world of sounds (the garden, a menu): its volume, mute, pause and distance
// scalar, the sounds playing in it (a vector of source and cue pairs) and the five managers its sounds live in (DSP
// effects, sound sources, listeners, submix voices and paths). AudioWorkspaceManager_c owns every workspace in a
// std::map by id. A listener (AudioListener_c) is one ear the 3D sounds are heard with (the camera, or one per player in
// split screen): each tick it asks the game's listener callback where it is and what reverb it stands in, and keeps
// that as vectors and as the X3DAUDIO_LISTENER the sound sources hand X3DAudio. Each workspace's
// AudioListenerManager_c keeps its listeners in a std::map by listener id.
//
// The managers' vtables are direct calls natively (docs/native_progress_fwaudio.md, Decisions); their vtable words stay
// in the layouts, null.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct AudioDSPManager_c;
struct AudioSoundSourceManager_c;
struct AudioSubmixVoiceManager_c;
struct AudioPathManager_c;
struct AudioListenerManager_c;
struct AudioWorkspace_c;

// ---------------------------------------------------------------------------------------------------------------------
// Listeners

// X3DAUDIO_LISTENER (52): the listener as X3DAudio reads it. The cone is never set (null).
using AudioX3DListener_s = cue::X3DListener;

// AudioListener_c (128).
struct AudioListener_c {
  Ptr<AudioDSPManager_c> dsp;       // +0x00: the workspace's DSP manager, which owns the listener's reverb voice
  Ptr<AudioWorkspace_c> workspace;  // +0x04
  uint32_t id;                      // +0x08: the id the game's listener callback is asked about
  AudioX3DListener_s x3d;           // +0x0C
  ml::mlVec front;                  // +0x40
  ml::mlVec top;                    // +0x4C
  ml::mlVec position;               // +0x58
  ml::mlVec velocity;               // +0x64
  int32_t reverbOwner;              // +0x70: the owner id the reverb voice is assigned to
  uint32_t reverbType;              // +0x74
  float wetDryMix;                  // +0x78
  uint8_t active;                   // +0x7C: only an active listener asks the game where it is
  uint8_t hasReverb;                // +0x7D: the audio system's reverb switch when the listener was made
  uint8_t pad_7E[2];
};

// The listener map: std::map<int, AudioListener_c*>, ordered by the signed id.
using audioListenerMap_s = msstd::msMap_s<int32_t, Ptr<AudioListener_c>, FwAllocator>;
using audioListenerNode_s = audioListenerMap_s::Node;
using audioListenerIterator_s = msstd::msMapIterator_s<audioListenerMap_s>;
using audioListenerInsertResult_s = msstd::msMapInsertResult_s<audioListenerMap_s>;

// A pair of the map (std::pair<const int, AudioListener_c*>), as insert takes it.
struct audioListenerPair_s {
  int32_t id;
  Ptr<AudioListener_c> listener;
};

// What equal_range gives: the lower and the upper bound.
struct audioListenerRange_s {
  audioListenerIterator_s first;
  audioListenerIterator_s second;
};

// AudioListenerManager_c (28).
struct AudioListenerManager_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;        // +0x04
  Ptr<AudioWorkspace_c> workspace;  // +0x08
  audioListenerMap_s listeners;     // +0x0C
  uint32_t nextId;                  // +0x18: the id CreateListener(owner, reverb) hands out next
};

// Every int keyed map of words shares its node layout (and the guest's library code for it, folded): the path
// manager's map of node maps names the _Lrotate copy kept in audioworkspacemanager.cpp.
using audioIntWordMap_s = msstd::msMap_s<int32_t, Ptr<void>, FwAllocator>;

// ---------------------------------------------------------------------------------------------------------------------
// Workspaces

// A sound of a workspace (8): the sound source playing it and its cue handle. Made with the game's operator new.
struct AudioWorkspaceSound_s {
  int32_t source;
  uint32_t cue;
};

using audioWorkspaceSoundVector_s = msstd::msVector_s<Ptr<AudioWorkspaceSound_s>, FwAllocator>;

// std::vector<AudioDSPEffectID>: the effects of a DSP chain the DSP manager is asked to make.
using AudioDSPEffectIdVector_s = msstd::msVector_s<uint32_t, FwAllocator>;

// The most words a vector holds (max_size).
inline constexpr uint32_t kMaxVectorWords = 0x3FFFFFFF;

// AudioWorkspace_c (60).
struct AudioWorkspace_c {
  Ptr<AudioSystem_c> system;                  // +0x00
  uint32_t id;                                // +0x04
  audioWorkspaceSoundVector_s sounds;         // +0x08
  float volume;                               // +0x18: 0 to 1
  uint8_t muted;                              // +0x1C
  uint8_t paused;                             // +0x1D
  uint8_t pad_1E[2];
  float distanceScalar;                       // +0x20: 1 unless set above 0
  Ptr<AudioListenerManager_c> listeners;      // +0x24
  Ptr<AudioSoundSourceManager_c> sources;     // +0x28
  Ptr<AudioSubmixVoiceManager_c> submixVoices;  // +0x2C
  Ptr<AudioPathManager_c> paths;              // +0x30
  Ptr<AudioDSPManager_c> dsp;                 // +0x34
  uint32_t effectChain;                       // +0x38: the DSP chain of one empty effect, when the system asks for it
};

// The workspace map: std::map<unsigned int, AudioWorkspace_c*>, ordered by the unsigned id.
using audioWorkspaceMap_s = msstd::msMap_s<uint32_t, Ptr<AudioWorkspace_c>, FwAllocator>;
using audioWorkspaceNode_s = audioWorkspaceMap_s::Node;

// AudioWorkspaceManager_c (24).
struct AudioWorkspaceManager_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;       // +0x04
  audioWorkspaceMap_s workspaces;  // +0x08
  uint32_t nextId;                 // +0x14: the id CreateWorkspace tries first
};

// The id of no workspace (and of every workspace for StopAllSounds), and of no listener.
inline constexpr uint32_t kNoWorkspace = 0xFFFFFFFFu;
inline constexpr int32_t kNoListener = -1;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioX3DListener_s) == 52 && sizeof(AudioListener_c) == 128 && sizeof(AudioListenerManager_c) == 28);
static_assert(sizeof(audioListenerNode_s) == 24 && sizeof(audioWorkspaceNode_s) == 24);
static_assert(sizeof(AudioWorkspaceSound_s) == 8 && sizeof(AudioWorkspace_c) == 60 && sizeof(AudioWorkspaceManager_c) == 24);
#endif

}  // namespace detip::native::fwaudio
