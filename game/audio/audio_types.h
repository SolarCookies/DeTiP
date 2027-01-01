#pragma once

// audio_types, native: the game's side of the sound (stage 1 game/audio): the settings asset, the file requests the
// sound engine's file callbacks queue, and the two containers audio_main keeps them in.

#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/fs/fs_types.h"
#include "lib/fwaudio/fwaudio_init_types.h"
#include "lib/fwaudio/fwaudio_std.h"

namespace detip::native::audio {

inline constexpr uint32_t kCueIdSize = 128;  // an audioCueId_s is a name of 128 characters
inline constexpr uint32_t kAidStringSize = 128;

// audioMainSettings_s: the settings asset (aid_misc_pinata_audio_generalsettings, 1236 bytes on the console;
// docs/re/audio.md 2.2), kept open by audioMainInit (the guest's g_weatherSoundNames, 0x83D28C50), the data assetManOpen
// gives for it (docs/native_install.md 10.4, Misc as native records). Filled from the json's fields of the same names;
// the weather cues from rainCue and thunderCue, the test cues from sfxTestCue, musicTestCue and speechTestCue. The texts
// took 128 bytes each on the console; the 44 bytes of ambient sound values after releaseTime are read by no native
// reader yet and stay in the json.
struct audioMainSettings_s {
  float threeD[4];                  // 10, the distance scalar (1000), 18, 36
  uint8_t streams[3];
  float releaseTime;
  std::string cueListAsset;         // the default project's aid
  std::string muteTextureAsset;
  std::string missingSoundCue;
  std::string weatherCues[2];       // the rain's, then the thunder's
  std::string speechCueListAsset;   // the speech project's aid
  float voxSoundCone[4];            // the voice channels' cone
  std::string testCues[3];          // the options screen's sample cues (sfx, music, speech)
};

// The distance scalar is threeD[1].
inline constexpr uint32_t kSettingsDistanceScalar = 1;

// The kinds of file request.
inline constexpr uint32_t kRequestOpen = 0;
inline constexpr uint32_t kRequestRead = 1;
inline constexpr uint32_t kRequestClose = 2;

inline constexpr uint32_t kRequestPathSize = 260;

// audioAsyncRequest_s (292): a file request the engine's callbacks queue for meProcessAsyncRequests. An open uses the
// path and the open callback, a read the offset, size, buffer and read callback, a close only the handle.
struct audioAsyncRequest_s {
  uint32_t handle;                          // the engine's file handle; -1 for an open
  uint32_t type;                            // kRequestOpen, kRequestRead or kRequestClose
  char path[kRequestPathSize];
  Fn<fwaudio::audioFileDoneFunc> openDone;  // +0x10C
  uint32_t offset;                          // +0x110
  uint32_t size;
  Ptr<void> buffer;
  Fn<fwaudio::audioFileDoneFunc> readDone;  // +0x11C
  Ptr<void> arg;                            // +0x120: what both callbacks are given
};

// audioReadBlock_s (16): what meFileReadNow hands fsReadFile for its completion.
struct audioReadBlock_s {
  Fn<fwaudio::audioFileDoneFunc> done;
  Ptr<void> arg;
  uint32_t handle;
  uint32_t size;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioAsyncRequest_s) == 292 && sizeof(audioReadBlock_s) == 16);
#endif

// AudioFiles (the guest's std::map<handle, fsFile_s*> at 0x83E9C250): the open files by the engine's handle.
using audioFilesMap_s = msstd::msMap_s<uint32_t, Ptr<fs::FSObject_s>, msstd::NewAllocator>;
using audioFilesNode_s = audioFilesMap_s::Node;
using audioFilesIterator_s = msstd::msMapIterator_s<audioFilesMap_s>;

// AsyncRequestsQueue (the guest's std::list<audioAsyncRequest_s> at 0x83E9C25C).
using audioRequestList_s = msstd::msList_s<audioAsyncRequest_s, msstd::NewAllocator>;
using audioRequestNode_s = audioRequestList_s::Node;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioFilesNode_s) == 24 && sizeof(audioRequestNode_s) == 300);
#endif

// The counters audio_main keeps of what it gave the engine (0x83D28C54 to 0x83D28C60, 0x83D2F60C).
struct audioMemoryCounters_s {
  uint32_t heapAllocs;
  uint32_t heapBytes;
  uint32_t physicalAllocs;
  uint32_t openFiles;
  uint32_t physicalBytes;
};

}  // namespace detip::native::audio
