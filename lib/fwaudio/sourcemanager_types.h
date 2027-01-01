#pragma once

// sourcemanager_types, native: fwaudio's sound source manager (stage 1 lib/fwaudio/audiosoundsourcemanager.cpp).
//
// Each workspace's AudioSoundSourceManager_c keeps its sound sources (source_types.h) in a std::map by source handle;
// the game plays, stops and places sounds by source handle and sound handle, the source handle -2 standing for
// "whichever multichannel source plays the sound". Every listener gets a centre channel source of its own (a
// ListenerInfo), and four global sources (centre, stereo, quad and six channel) are made with the manager. A destroyed
// source moves to the stopping vector until its sounds have ended; fire and forget sources are deleted once they go
// quiet. The manager also counts the sounds of each cue playing, remembers the source of each sound, and, when the
// audio system caps the 3D sounds, keeps the priorities sorted with the sounds playing at each (SoundInfo), so a new
// sound may stop a lower priority one.
//
// Its vtable (0x82096B40) is direct calls natively (docs/native_progress_fwaudio.md, Decisions); the word stays in the
// layout, null.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/source_types.h"

namespace detip::native::fwaudio {

// A sound playing at a priority (SoundInfo, 8): its source's handle and its sound handle. Made with the game's operator
// new.
struct AudioSoundSourceManagerSoundInfo_s {
  int32_t source;
  uint32_t sound;  // +0x04
};

// A listener's own centre channel source (ListenerInfo, 8). Made with the game's operator new.
struct AudioSoundSourceManagerListenerInfo_s {
  uint32_t listener;
  int32_t source;  // +0x04: its handle
};

// The containers: std::vector<AudioSoundSource_c*>, std::vector<int>, std::vector<SoundInfo*>,
// std::vector<ListenerInfo*>, std::map<unsigned int, int> and std::map<int, std::vector<SoundInfo*>*>.
using audioSourceManagerSourceVector_s = msstd::msVector_s<Ptr<AudioSoundSource_c>, FwAllocator>;
using audioSourceManagerIntVector_s = msstd::msVector_s<int32_t, FwAllocator>;
using audioSourceManagerSoundInfoVector_s = msstd::msVector_s<Ptr<AudioSoundSourceManagerSoundInfo_s>, FwAllocator>;
using audioSourceManagerListenerVector_s = msstd::msVector_s<Ptr<AudioSoundSourceManagerListenerInfo_s>, FwAllocator>;
using audioSourceManagerUintIntMap_s = msstd::msMap_s<uint32_t, int32_t, FwAllocator>;
using audioSourceManagerPriorityMap_s = msstd::msMap_s<int32_t, Ptr<audioSourceManagerSoundInfoVector_s>, FwAllocator>;

// AudioSoundSourceManager_c (152).
struct AudioSoundSourceManager_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;                            // +0x04
  Ptr<AudioWorkspace_c> workspace;                      // +0x08
  uint32_t nextHandle;                                  // +0x0C: the source handle handed out next
  audioSoundSourceMap_s sources;                        // +0x10: by source handle
  audioSourceManagerSourceVector_s stopping;            // +0x1C: destroyed sources whose sounds still end
  audioSourceManagerUintIntMap_s soundIdCounts;         // +0x2C: how many sounds of each cue (its token) play
  uint32_t soundsPlaying;                               // +0x38: the total of those counts
  audioSourceManagerUintIntMap_s soundSources;          // +0x3C: the source handle of each registered sound handle
  audioSourceManagerIntVector_s priorities;             // +0x48: kept sorted
  audioSourceManagerPriorityMap_s priorityLists;        // +0x58: the sounds playing at each priority
  int32_t lowestPriority;                               // +0x64: -1 before the first
  int32_t highestPriority;                              // +0x68: -1 before the first
  audioSourceManagerListenerVector_s listeners;         // +0x6C
  int32_t globalCentre;                                 // +0x7C: the global sources' handles
  int32_t globalStereo;                                 // +0x80
  int32_t globalQuad;                                   // +0x84
  int32_t globalSix;                                    // +0x88
  uint8_t paused;                                       // +0x8C
  uint8_t pad_8D[3];
  int32_t cullDistance;                                 // +0x90: the distance past which the 3D sources cull their cues, 1
  uint32_t unknown_94;                                  // +0x94: 0, never read here
};

// A range of elements as std::_Unguarded_partition gives it (std::pair<T*, T*>): the run equal to the pivot.
template <typename T>
struct audioSourceManagerSortRange_s {
  Ptr<T> first;
  Ptr<T> second;
};

// The order the stop candidates are sorted in (AudioSoundSource_c::CloserDistanceLast, an empty functor): a source
// sorts before another when it is further from its listener (the sources' vtable slot 0x6C), so the closest come last.
struct AudioSoundSourceCloserDistanceLast_s {
  bool operator()(AudioSoundSource_c* a, AudioSoundSource_c* b) const;
};

// The kinds of source CreateSoundSource makes.
inline constexpr uint32_t kSoundSourceType3DPoint = 0;
inline constexpr uint32_t kSoundSourceType3DLine = 1;
inline constexpr uint32_t kSoundSourceTypeStereo = 2;
inline constexpr uint32_t kSoundSourceTypeCentre = 3;
inline constexpr uint32_t kSoundSourceTypeQuad = 4;
inline constexpr uint32_t kSoundSourceTypeSix = 5;

// No source handle, and the handle naming whichever multichannel source plays a sound.
inline constexpr int32_t kNoSoundSource = -1;
inline constexpr int32_t kAnyMultiSoundSource = -2;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(AudioSoundSourceManagerSoundInfo_s) == 8 && sizeof(AudioSoundSourceManagerListenerInfo_s) == 8);
static_assert(sizeof(audioSourceManagerUintIntMap_s::Node) == 24 && sizeof(audioSourceManagerPriorityMap_s::Node) == 24);
static_assert(sizeof(AudioSoundSourceManager_c) == 152);
#endif

}  // namespace detip::native::fwaudio
