#pragma once

// audio, native (stage 1 game/audio): the game's side of the sound engine. Cue ids and their tokens, the asset id
// serialisers, the engine's start up and tick, playing a cue by its token, and the callbacks the engine is given: the
// memory and file callbacks (the file requests queued and worked through each tick), the listener, game time and
// loudness callbacks. The engine itself is fwaudio (lib/fwaudio, its C interface in audiosystemwrapper.h).
//
// A cue the game holds is the engine's sound handle (a number; 0 when a prepare failed), as audiosystemwrapper.h says.

#include <cstdint>

#include "game/audio/audio_types.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::audio {

// audio_cue
int32_t assetId_Serialise(serialise::serialiseStream_s* stream, uint8_t* aid);
int32_t audioCueIdPrintf(char* cueId, const char* format, ...);
uint32_t audioCueIdGetToken(const char* cueId);
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* text);

// audio_main: the game's start up, tick and plays.
int32_t audioCueId_Serialise(serialise::serialiseStream_s* stream, uint32_t* cue);
void audioMainInit();
uint32_t audioMainTick();
uint32_t audioMainPlayHash(const uint32_t* cue, float volume);
uint32_t audioMainPlayHashPosDir(const uint32_t* cue, const ml::mlVec* pos, const ml::mlVec* dir, float volume);
int32_t audioMainRestartAudioRef(uint32_t* ref);
void meAudioMainLoadSpeechCueList();

// The settings asset audioMainInit opened (the guest's g_weatherSoundNames); null before it. Native only: other
// modules read it inline on the guest.
audioMainSettings_s*& audioMainSettings();

// The settings' distance scalar (threeD[1], the settings' +4): what a scene that scales the 3D sounds' distances puts
// back when it is done. Native only: the guest reads it inline.
float audioMainGetDistanceScalar();
// The weather's cue names in the settings (the guest's +452 and +580, which the weather copies inline): the rain's and
// the thunder's. Native only.
inline constexpr uint32_t kWeatherCueRain = 0;
inline constexpr uint32_t kWeatherCueThunder = 1;
const char* audioMainGetWeatherCue(uint32_t which);
// The counters of what the engine was given. Native only.
audioMemoryCounters_s* audioMainGetCounters();

// audio_main: the engine's callbacks.
void* meAllocThunk(uint32_t size);
void* meAlloc(uint32_t size);
void* meAllocAligned(uint32_t size);
void meFree(void* block);
void meFreeAligned(void* block);
float meGetLoudness(int32_t loudness);
void meAudioListenerOrientationCallback(uint32_t listener, ml::mlVec* pos, ml::mlVec* vel, ml::mlVec* forward, ml::mlVec* up, uint32_t* reverbType, float* reverbAmount);
void meAudioGameTimeCallback(fwaudio::audioGameTime_s* time);
void meFileOpenAsync(const char* path, fwaudio::audioFileDoneFunc done, void* arg);
void meFileReadAsync(uint32_t handle, uint32_t offset, uint32_t size, void* buffer, fwaudio::audioFileDoneFunc done, void* arg);
void meFileCloseAsync(uint32_t handle);
void meFileTickAsync();
void meFileReadNow(uint32_t handle, uint32_t offset, uint32_t size, void* buffer, fwaudio::audioFileDoneFunc done, void* arg);
void meFileWasReadAsync(fs::FSObject_s* file, int32_t error, void* block);
void meProcessAsyncRequests();

// audio_main: the two containers (AudioFiles, AsyncRequestsQueue), made on first use as their dynamic initializers
// made them at start up.
audioFilesMap_s* audioFiles();
audioRequestList_s* asyncRequests();
int32_t dynamic_initializer_for_AudioFiles();
int32_t dynamic_initializer_for_AsyncRequestsQueue();
void dynamic_atexit_destructor_for_AudioFiles();
void dynamic_atexit_destructor_for_AsyncRequestsQueue();
void audioFilesDestroy(audioFilesMap_s* map);
msstd::msMapInsertResult_s<audioFilesMap_s>* audioFilesInsert(msstd::msMapInsertResult_s<audioFilesMap_s>* result, audioFilesMap_s* map, uint32_t handle, fs::FSObject_s* file);
audioFilesIterator_s* audioFilesFind(audioFilesIterator_s* result, audioFilesMap_s* map, const uint32_t* key);
audioFilesIterator_s* audioFilesInsertNode(audioFilesIterator_s* result, audioFilesMap_s* map, bool addLeft, audioFilesNode_s* where, uint32_t handle, fs::FSObject_s* file);
void audioFilesRotateLeft(audioFilesMap_s* map, audioFilesNode_s* where);
void audioFilesRotateRight(audioFilesMap_s* map, audioFilesNode_s* where);
audioFilesIterator_s* audioFilesEraseRange(audioFilesIterator_s* result, audioFilesMap_s* map, audioFilesIterator_s first, audioFilesIterator_s last);
audioFilesIterator_s* audioFilesEraseAt(audioFilesIterator_s* result, audioFilesMap_s* map, audioFilesIterator_s where);
audioRequestNode_s* asyncRequestsErase(audioRequestList_s* list, audioRequestNode_s* where);
audioAsyncRequest_s* asyncRequestsInsert(audioRequestList_s* list, audioRequestNode_s* where, const audioAsyncRequest_s* value);

// Ref<T> as the folded Ref<TSConnection>::operator-> reads it: the object at +4.
struct audioRef_s {
  uint32_t unknown_00;
  Ptr<void> object;
};

// audio_main_std: the folded copies of library code the linker placed in audio_main (the std::string and exception
// functions are declared in lib/fwaudio/fwaudio_std.h).
uint32_t XtsAllocator_char__max_size(const void* self);
audioFilesIterator_s* std__Tree__const_iterator(audioFilesIterator_s* self, audioFilesNode_s* node, audioFilesMap_s* container);
audioFilesIterator_s* std__list__Iterator(audioFilesIterator_s* self, audioFilesNode_s* node, audioFilesMap_s* container);
audioFilesIterator_s* std__Tree__end(audioFilesIterator_s* result, audioFilesMap_s* tree);
void* Ref__operator_arrow(const audioRef_s* self);
void std__allocator_construct_empty(uint32_t* self);

}  // namespace detip::native::audio
