// audio_main, native (stage 1 game/audio/audio_main.cpp): the game's side of the sound engine: its start up and tick,
// playing cues by their token, restarting a cue, and the memory, file, listener, time and loudness callbacks the
// engine is given, with their counters.
//
// The file callbacks queue their requests on AsyncRequestsQueue, which meProcessAsyncRequests works through each tick,
// and keep the open files in AudioFiles by the engine's handle. Both are the guest's std::list and std::map, kept with
// their layouts (lib/fwaudio/fwaudio_std.h); their functions the compiler made are below. The std::string and exception
// functions the linker placed in this file are in audio_main_std.cpp.
//
// Natively the sound engine reads its wave banks from the install (docs/native_audio.md), so the file callbacks only
// serve what fwaudio still asks of them; they are kept as they are.

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/audio/audio_pending.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/serialise/serialise.h"
#include "math/math_euler.h"
#include "ml/ml_quat_b2.h"

namespace detip::native::audio {

namespace {

constexpr uint32_t kNoCue = 0xFFFFFFFFu;
constexpr uint32_t kPhysicalAlignment = 2048;
constexpr uint32_t kAidPrefixLength = 4;
constexpr const char* kAidPrefix = "aid_";
constexpr uint32_t kMaxListeners = 1;

constexpr const char* kSettingsName = "audioMainSettings";  // 0x82113EEC

// What audioMainInit fills in, read from the XEX as the original loads them.
constexpr float kInitDistanceScale = 1.0f;          // 0x8215C734
constexpr float kInitWavebankTimeOut = 15.0f;       // 0x82109684
constexpr float kInitMaxCueDeferTime = 0.25f;       // 0x8212F904
constexpr uint32_t kInitCues = 20;
constexpr uint16_t kInitDvdPacket = 64;
constexpr uint32_t kInitWavebankMemoryLimit = 0x1800000;  // 24 MiB, lis r7, 0x180
constexpr uint32_t kInitConnectionModel = 2;

// How meProcessAsyncRequests opens a file: GENERIC_READ, OPEN_EXISTING.
constexpr uint32_t kOpenAccess = 0x80000000u;
constexpr uint32_t kOpenExisting = 3;

// The listener callback's constants: 0.0 (0x8215C724) and -1.0 (0x820F5ABC).

// The game object callback the game gives the engine (nullsub_1): nothing.
void NullGameObjectCallback(void* owner, uint32_t part, ml::mlVec* position, ml::mlVec* velocity, ml::mlVec* direction, ml::mlVec* up) {
  (void)owner;
  (void)part;
  (void)position;
  (void)velocity;
  (void)direction;
  (void)up;
}

// strncpy_s(dst, size, src, size - 1): at most size - 1 characters and a terminator.
void CopyName(char* dst, uint32_t size, const char* src) {
  uint32_t i = 0;
  for (; i < size - 1 && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

// The aid of a unit's name, then the unit loaded into the sound engine and closed again. The original passed the wave
// bank folder (xwavebank\, or xwavebankloc\<language>\ for speech); natively fwaudio opens no wave bank files, so
// there is no folder: the cue engine reads the installed banks, the speech bank in the engine's language.
void LoadAudioUnit(void* unit, const char* name) {
  uint8_t aid[8];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  audioLoad(static_cast<const fwaudio::audioDatabaseProject_s*>(unit), nullptr, asset::LoadAid(aid));
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
}

// A request queued at the end of AsyncRequestsQueue.
void QueueRequest(const audioAsyncRequest_s& request) {
  audioRequestList_s* list = asyncRequests();
  asyncRequestsInsert(list, list->head, &request);
}

// The music player playing now: the pushed one, else the base one (null for none).
const entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* MusicPlayer() {
  const entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer();
  return player.pushed ? player.pushed.get() : player.base.get();
}

// The open file of a request's handle in AudioFiles, null when the handle has none.
audioFilesNode_s* FindRequestFile(const audioAsyncRequest_s* request) {
  audioFilesMap_s* files = audioFiles();
  audioFilesIterator_s found;
  audioFilesFind(&found, files, &request->handle);
  return found.node == files->head.get() ? nullptr : found.node;
}

// The storage of the two containers.
audioFilesMap_s* AudioFilesStorage() {
  static audioFilesMap_s* const map = New<audioFilesMap_s>();
  return map;
}

audioRequestList_s* AsyncRequestsStorage() {
  static audioRequestList_s* const list = New<audioRequestList_s>();
  return list;
}

}  // namespace

audioMainSettings_s*& audioMainSettings() {
  static audioMainSettings_s* settings = nullptr;
  return settings;
}

audioMemoryCounters_s* audioMainGetCounters() {
  static audioMemoryCounters_s counters{};
  return &counters;
}

// audioCueId_Serialise(stream, cue): the cue id's hash. Returns 1.
int32_t audioCueId_Serialise(serialise::serialiseStream_s* stream, uint32_t* cue) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, 4);
  serialise::RWInt(stream, cue, "hash");
  return 1;
}
DETIP_NATIVE(sub_821D9DE8, audioCueId_Serialise);

// audioMainInit(): the sound engine set up from the audioMainSettings asset with the game's callbacks, its distance
// scalar set, the default project loaded, then the speech project.
void audioMainInit() {
  fwaudio::audioInitData_s data;
  fwaudio::audioInitData__audioInitData(&data);
  char settingsAid[kAidStringSize];
  game::gameAssetRefGetAidString(kSettingsName, settingsAid);
  audioMainSettings_s* settings = static_cast<audioMainSettings_s*>(asset::assetManOpen(settingsAid));
  data.alloc = meAllocThunk;
  data.free = meFree;
  audioMainSettings() = settings;
  data.distanceScale = kInitDistanceScale;
  data.wavebankTimeOut = kInitWavebankTimeOut;
  data.maxCueDeferTime = kInitMaxCueDeferTime;
  data.wavebankMemoryLimit = kInitWavebankMemoryLimit;
  data.allocAligned = meAllocAligned;
  data.freeAligned = meFreeAligned;
  data.fileOpen = meFileOpenAsync;
  data.fileRead = meFileReadAsync;
  data.fileClose = meFileCloseAsync;
  data.dvdPacketSizeSectors = kInitDvdPacket;
  data.fileTick = meFileTickAsync;
  data.gameObjectCallback = NullGameObjectCallback;
  data.flagDC = 1;
  data.useDistanceSlider = 1;
  data.listenerCallback = meAudioListenerOrientationCallback;
  data.submixVoice3DConnectionModel = kInitConnectionModel;
  data.cullByDistance = 1;
  data.flag9C = 0;
  data.useDoppler = 1;
  data.useReverb = 1;
  data.gameTimeCallback = meAudioGameTimeCallback;
  data.loudnessThreshold = -1;
  data.loudnessCallback = meGetLoudness;
  data.loadWavebanksOnRequest = 1;
  data.maxCuesToPreparePerFrame = kInitCues;
  audioInit(&data);

  audioWorkspaceSetDistanceScalar(0, audioMainGetDistanceScalar());
  char waveBank[kAidStringSize];
  CopyName(waveBank, kAidStringSize, audioMainSettings()->cueListAsset.c_str());
  void* unit = asset::assetManOpen(waveBank);
  if (unit != nullptr) {
    LoadAudioUnit(unit, waveBank);
  }
  meAudioMainLoadSpeechCueList();
}
DETIP_NATIVE(sub_821D9E80, audioMainInit);

float audioMainGetDistanceScalar() {
  return audioMainSettings()->threeD[kSettingsDistanceScalar];
}

const char* audioMainGetWeatherCue(uint32_t which) {
  return audioMainSettings()->weatherCues[which].c_str();
}

// audioMainTick(): a listener for each active camera and none past them (one at most), the file requests worked
// through, and the sound engine ticked by the frame's seconds. Returns 0 (the original leaves audioTick's r3, which the
// loading borders hand back from their handlers).
uint32_t audioMainTick() {
  uint32_t listener = 0;
  for (; listener < cam::camManGetNumberOfActiveCameras(); ++listener) {
    audioListenerCreate(listener, 0);
  }
  for (; listener < kMaxListeners; ++listener) {
    audioListenerDestroy(listener, 0);
  }
  meProcessAsyncRequests();
  audioTick(app::appGetDeltaTick());
  return 0;
}
DETIP_NATIVE(rex_audioMainTick_821DA050, audioMainTick);

// The engine's alloc callback (a branch to meAlloc).
void* meAllocThunk(uint32_t size) {
  return meAlloc(size);
}
DETIP_NATIVE(sub_821DA220, meAllocThunk);

// meAlloc(size): cleared heap memory for the engine, counted. The guest switched the thread's active arena to the
// audio arena for the allocation; the arenas have no host meaning (docs/detip_native.md).
void* meAlloc(uint32_t size) {
  void* block = gl::glMemAllocCleared(size);
  if (block != nullptr) {
    audioMemoryCounters_s* counters = audioMainGetCounters();
    ++counters->heapAllocs;
    counters->heapBytes += gl::glMemGetAllocSize(block);
  }
  return block;
}
DETIP_NATIVE(sub_821DA268, meAlloc);

// audioMainPlayHash(cue, volume): the cue (its token) prepared in 2D and played at the volume. The playing cue, 0 when
// it could not be prepared.
uint32_t audioMainPlayHash(const uint32_t* cue, float volume) {
  const uint32_t prepared = audioPrepare2d(*cue, 0);
  if (prepared == 0) {
    return 0;
  }
  audioCueSetVolume(prepared, volume);
  return audioCuePlayPrepared(prepared);
}
DETIP_NATIVE(sub_821DA0D8, audioMainPlayHash);

// audioMainPlayHashPosDir(cue, pos, dir, volume): the cue prepared in 3D at pos and played at the volume, facing dir
// when one is given. The playing cue, 0 when it could not be prepared.
uint32_t audioMainPlayHashPosDir(const uint32_t* cue, const ml::mlVec* pos, const ml::mlVec* dir, float volume) {
  const uint32_t prepared = audioPrepare3d(*cue, pos, 0);
  if (prepared == 0) {
    return 0;
  }
  audioCueSetVolume(prepared, volume);
  if (dir != nullptr) {
    audioCueSetDirection(prepared, dir);
  }
  return audioCuePlayPrepared(prepared);
}
DETIP_NATIVE(sub_821DA130, audioMainPlayHashPosDir);

// audioMainRestartAudioRef(ref): the cue the ref holds stopped and played again from its token in 2D, the ref set to
// the new cue; whether it plays (0 for a ref without a token).
int32_t audioMainRestartAudioRef(uint32_t* ref) {
  const uint32_t token = audioCueGetToken(*ref);
  if (token == kNoCue) {
    return 0;
  }
  audioCueStop(*ref, 0);
  const uint32_t cue = audioPlay2d(token, 0);
  *ref = cue;
  return cue == kNoCue ? 0 : 1;
}
DETIP_NATIVE(sub_821DA1A8, audioMainRestartAudioRef);

// meAllocAligned(size): physical memory for the engine (2048 aligned, not write combined), counted.
void* meAllocAligned(uint32_t size) {
  void* block = gl::glMemPhysicalAllocNoWriteCombine(size, kPhysicalAlignment);
  if (block != nullptr) {
    ++audioMainGetCounters()->physicalAllocs;
  }
  return block;
}
DETIP_NATIVE(sub_821DA228, meAllocAligned);

// meFree(block): a heap block freed, the counters lowered by it.
void meFree(void* block) {
  if (block == nullptr) {
    return;
  }
  audioMemoryCounters_s* counters = audioMainGetCounters();
  --counters->heapAllocs;
  counters->heapBytes -= gl::glMemGetAllocSize(block);
  gl::glMemFree(block);
}
DETIP_NATIVE(sub_821DA308, meFree);

// meFreeAligned(block): a physical block freed, the counters lowered by it.
void meFreeAligned(void* block) {
  if (block == nullptr) {
    return;
  }
  audioMemoryCounters_s* counters = audioMainGetCounters();
  --counters->physicalAllocs;
  counters->physicalBytes -= platform::PhysicalAllocationSize(block);
  platform::PhysicalFree(block);
}
DETIP_NATIVE(sub_821DA370, meFreeAligned);

// meGetLoudness(loudness): the loudness as a float.
float meGetLoudness(int32_t loudness) {
  return static_cast<float>(loudness);
}
DETIP_NATIVE(sub_821DA3D8, meGetLoudness);

// meAudioListenerOrientationCallback(listener, pos, vel, forward, up, reverbType, reverbAmount): what the engine asks of
// a listener, each output only when given: the position of the listener's camera (or where its focus callback says,
// the race's start position), no velocity, the camera's forward (0, 0, -1) and up (0, -1, 0) turned by its rotation,
// and the music player's mode cue and its value as the reverb type and amount (docs/re/audio.md 2.1; 0 and 0.0 without
// a player). Nothing for a listener without a camera.
//
// The guest indexes the viewed cameras by the listener; the camera manager has one view and the game makes one
// listener, so any other listener reads none here.
void meAudioListenerOrientationCallback(uint32_t listener, ml::mlVec* pos, ml::mlVec* vel, ml::mlVec* forward, ml::mlVec* up, uint32_t* reverbType, float* reverbAmount) {
  const ml::mlVec forwardLocal = {0.0f, 0.0f, -1.0f};
  const ml::mlVec upLocal = {0.0f, -1.0f, 0.0f};
  const cam::camVirt_s* camera = listener < cam::kCamManNumViews ? cam::camManGetWorkspace()->viewedCamera[listener].get() : nullptr;
  if (camera == nullptr) {
    return;
  }
  if (pos != nullptr) {
    const cam::camVirtFocusFunc focus = camera->focusCallback;
    if (focus != nullptr) {
      focus(pos, camera->focusData);
    } else {
      *pos = camera->pos;
    }
  }
  if (vel != nullptr) {
    *vel = {};
  }
  ml::mlQuat quat;
  if ((camera->flags & cam::kCamVirtEuler) != 0) {
    math::mathEulerToQuat(0, camera->rot.p, camera->rot.y, camera->rot.r, &quat);
  } else {
    quat = camera->quat;
  }
  if (forward != nullptr) {
    ml::mlQuatMultVec(&quat, &forwardLocal, forward);
    ml::mlVecMeNormalize(forward);
  }
  if (up != nullptr) {
    ml::mlQuatMultVec(&quat, &upLocal, up);
    ml::mlVecMeNormalize(up);
  }
  if (reverbType != nullptr) {
    const auto* player = MusicPlayer();
    *reverbType = player != nullptr ? player->modeCue : 0;
  }
  if (reverbAmount != nullptr) {
    const auto* player = MusicPlayer();
    *reverbAmount = player != nullptr ? player->modeCueVolume : 0.0f;
  }
}
DETIP_NATIVE(sub_821DA3F0, meAudioListenerOrientationCallback);

// meAudioMainLoadSpeechCueList(): the speech project the settings name (when it is an aid) loaded into the engine. The
// original picked the language's speech wave bank folder, or the English one when the language had none; natively the
// cue engine reads the speech bank of its own language (cue::EngineOptions::language).
void meAudioMainLoadSpeechCueList() {
  char name[kAidStringSize];
  CopyName(name, kAidStringSize, audioMainSettings()->speechCueListAsset.c_str());
  if (std::strncmp(name, kAidPrefix, kAidPrefixLength) != 0) {
    return;
  }
  void* unit = asset::assetManOpen(name);
  if (unit != nullptr) {
    LoadAudioUnit(unit, name);
  }
}
DETIP_NATIVE(sub_821DA5B0, meAudioMainLoadSpeechCueList);

// meFileOpenAsync(path, done, arg): an open request queued.
void meFileOpenAsync(const char* path, fwaudio::audioFileDoneFunc done, void* arg) {
  audioAsyncRequest_s request{};
  request.type = kRequestOpen;
  request.handle = 0xFFFFFFFFu;
  CopyName(request.path, kRequestPathSize, path);
  request.openDone = done;
  request.arg = arg;
  QueueRequest(request);
}
DETIP_NATIVE(sub_821DA698, meFileOpenAsync);

// meFileReadAsync(handle, offset, size, buffer, done, arg): a read request queued.
void meFileReadAsync(uint32_t handle, uint32_t offset, uint32_t size, void* buffer, fwaudio::audioFileDoneFunc done, void* arg) {
  audioAsyncRequest_s request{};
  request.handle = handle;
  request.offset = offset;
  request.size = size;
  request.type = kRequestRead;
  request.buffer = buffer;
  request.readDone = done;
  request.arg = arg;
  QueueRequest(request);
}
DETIP_NATIVE(sub_821DA720, meFileReadAsync);

// meFileReadNow(handle, offset, size, buffer, done, arg): the open file of the handle read from offset into buffer,
// done(handle, bytes, arg) called once it is (meFileWasReadAsync), or at once with 0 bytes when the handle has no file,
// the file failed, or the read cannot start. Retail quirk: a read that cannot start leaks its block.
void meFileReadNow(uint32_t handle, uint32_t offset, uint32_t size, void* buffer, fwaudio::audioFileDoneFunc done, void* arg) {
  audioFilesMap_s* files = audioFiles();
  const uint32_t key = handle;
  audioFilesIterator_s found;
  audioFilesFind(&found, files, &key);
  if (found.node != files->head.get()) {
    fs::FSObject_s* file = found.node->value;
    if (file->handle != platform::kInvalidHandle) {
      auto* block = static_cast<audioReadBlock_s*>(meAlloc(sizeof(audioReadBlock_s)));
      if (block != nullptr) {
        block->done = done;
        block->arg = arg;
        block->handle = handle;
        block->size = size;
        if (fs::fsSetFileOffset(file, static_cast<int32_t>(offset)) == 0) {
          if (fs::fsReadFile(file, buffer, size, meFileWasReadAsync, block) == 0) {
            return;
          }
        }
        done(handle, 0, arg);
        msstd::IteratorTrap();
        return;
      }
    }
  }
  done(handle, 0, arg);
}
DETIP_NATIVE(sub_821DA780, meFileReadNow);

// meFileWasReadAsync(file, error, block): fsReadFile's completion: the engine told the handle and the bytes read (0 on
// an error), the block freed.
void meFileWasReadAsync(fs::FSObject_s* file, int32_t error, void* block) {
  (void)file;
  auto* read = static_cast<audioReadBlock_s*>(block);
  const uint32_t bytes = error == 0 ? read->size : 0;
  read->done(read->handle, bytes, read->arg);
  meFree(block);
}
DETIP_NATIVE(sub_821DA8D8, meFileWasReadAsync);

// meFileCloseAsync(handle): a close request queued.
void meFileCloseAsync(uint32_t handle) {
  audioAsyncRequest_s request{};
  request.handle = handle;
  request.type = kRequestClose;
  QueueRequest(request);
}
DETIP_NATIVE(sub_821DA930, meFileCloseAsync);

// meFileTickAsync(): the file requests worked through and the file system ticked.
void meFileTickAsync() {
  meProcessAsyncRequests();
  fs::fsTick();
}
DETIP_NATIVE(sub_821DA978, meFileTickAsync);

// meProcessAsyncRequests(): every queued file request run in order. An open opens the file for reading, keeps it in
// AudioFiles by its handle and calls back with the handle and size (-1 and 0 when it failed); a read of a file with no
// operation in flight starts (meFileReadNow); a close of such a file closes it and forgets it. A read or close of a busy
// file stays queued for the next tick; any other request, or one for a handle with no file, is dropped.
void meProcessAsyncRequests() {
  audioRequestList_s* list = asyncRequests();
  audioFilesMap_s* files = audioFiles();
  audioMemoryCounters_s* counters = audioMainGetCounters();
  audioRequestNode_s* node = list->head->next;
  while (node != list->head.get()) {
    audioAsyncRequest_s* request = &node->value;
    if (request->type == kRequestOpen) {
      uint32_t size = 0;
      uint32_t handle = 0xFFFFFFFFu;
      fs::FSObject_s* file = nullptr;
      if (fs::fsOpenFile(&file, request->path, kOpenAccess, kOpenExisting) == 0) {
        msstd::msMapInsertResult_s<audioFilesMap_s> inserted;
        audioFilesInsert(&inserted, files, file->handle, file);
        handle = file->handle;
        fs::fsGetFileSize(file, &size);
        ++counters->openFiles;
      }
      request->openDone(handle, size, request->arg);
      node = asyncRequestsErase(list, node);
    } else if (request->type == kRequestRead) {
      audioFilesNode_s* entry = FindRequestFile(request);
      if (entry == nullptr) {
        node = asyncRequestsErase(list, node);
      } else if (entry->value->state != 0) {
        node = node->next;
      } else {
        meFileReadNow(request->handle, request->offset, request->size, request->buffer, request->readDone, request->arg);
        node = asyncRequestsErase(list, node);
      }
    } else if (request->type == kRequestClose) {
      audioFilesNode_s* entry = FindRequestFile(request);
      if (entry == nullptr) {
        node = asyncRequestsErase(list, node);
      } else if (entry->value->state != 0) {
        node = node->next;
      } else {
        // The handle is looked up again before the close, as the original does.
        audioFilesIterator_s found;
        audioFilesFind(&found, files, &request->handle);
        if (found.node != files->head.get()) {
          fs::fsCloseFile(found.node->value);
          audioFilesIterator_s next;
          audioFilesEraseAt(&next, files, found);
          --counters->openFiles;
        }
        node = asyncRequestsErase(list, node);
      }
    } else {
      node = asyncRequestsErase(list, node);
    }
  }
}
DETIP_NATIVE(sub_821DA9A0, meProcessAsyncRequests);

// meAudioGameTimeCallback(time): the game's tick count, the audio's time scale and a rate of 1 given to the engine.
void meAudioGameTimeCallback(fwaudio::audioGameTime_s* time) {
  time->frame = app::appGetGameTicks();
  time->seconds = app::appGetAudioTimeScale();
  time->rate = 1.0f;
}
DETIP_NATIVE(sub_821DAD58, meAudioGameTimeCallback);

audioFilesMap_s* audioFiles() {
  audioFilesMap_s* map = AudioFilesStorage();
  if (!map->head) {
    dynamic_initializer_for_AudioFiles();
  }
  return map;
}

audioRequestList_s* asyncRequests() {
  audioRequestList_s* list = AsyncRequestsStorage();
  if (!list->head) {
    dynamic_initializer_for_AsyncRequestsQueue();
  }
  return list;
}

// AudioFiles.~map(): every node erased, the head freed.
void audioFilesDestroy(audioFilesMap_s* map) {
  msstd::tree::Destroy(map);
}
DETIP_NATIVE(sub_821DAD88, audioFilesDestroy);

// AudioFiles.insert(result, map, value): the (handle, file) pair inserted unless the handle is there already; result is
// the pair's node and whether it was inserted. Returns result.
msstd::msMapInsertResult_s<audioFilesMap_s>* audioFilesInsert(msstd::msMapInsertResult_s<audioFilesMap_s>* result, audioFilesMap_s* map, uint32_t handle, fs::FSObject_s* file) {
  *result = msstd::tree::InsertUnique(map, handle, Ptr<fs::FSObject_s>(file));
  return result;
}
DETIP_NATIVE(sub_821DADF8, audioFilesInsert);

// AudioFiles.find(result, map, key): the iterator of the key's node, or end(). Returns result.
audioFilesIterator_s* audioFilesFind(audioFilesIterator_s* result, audioFilesMap_s* map, const uint32_t* key) {
  *result = {map, msstd::tree::Find(map, *key)};
  return result;
}
DETIP_NATIVE(sub_821DB360, audioFilesFind);

// AsyncRequestsQueue.erase(list, where): the request's node unlinked and freed (none for end()). The node after it.
audioRequestNode_s* asyncRequestsErase(audioRequestList_s* list, audioRequestNode_s* where) {
  return msstd::list::Erase(list, where);
}
DETIP_NATIVE(sub_821DB408, asyncRequestsErase);

// AudioFiles._Insert(result, map, addLeft, where, value): a red node for the value hung under where (on its left when
// addLeft is set), then the tree rebalanced. result is the new node's iterator. Returns result.
audioFilesIterator_s* audioFilesInsertNode(audioFilesIterator_s* result, audioFilesMap_s* map, bool addLeft, audioFilesNode_s* where, uint32_t handle, fs::FSObject_s* file) {
  *result = {map, msstd::tree::InsertNode(map, addLeft, where, handle, Ptr<fs::FSObject_s>(file))};
  return result;
}
DETIP_NATIVE(sub_821DB530, audioFilesInsertNode);

// AudioFiles._Lrotate(map, where): where's right child takes its place, where becoming its left child.
void audioFilesRotateLeft(audioFilesMap_s* map, audioFilesNode_s* where) {
  msstd::tree::RotateLeft(map, where);
}
DETIP_NATIVE(sub_821DB7A8, audioFilesRotateLeft);

// AudioFiles._Rrotate(map, where): where's left child takes its place, where becoming its right child.
void audioFilesRotateRight(audioFilesMap_s* map, audioFilesNode_s* where) {
  msstd::tree::RotateRight(map, where);
}
DETIP_NATIVE(sub_821DB828, audioFilesRotateRight);

// AsyncRequestsQueue._Insert(list, where, value): a node holding a copy of the request linked in before where. The
// copy.
audioAsyncRequest_s* asyncRequestsInsert(audioRequestList_s* list, audioRequestNode_s* where, const audioAsyncRequest_s* value) {
  return &msstd::list::Insert(list, where, *value, msstd::kListMaxSize)->value;
}
DETIP_NATIVE(sub_821DB8A8, asyncRequestsInsert);

// AudioFiles.erase(result, map, first, last): the nodes from first to last erased (all at once when the range is the
// whole map); result is last. Returns result.
audioFilesIterator_s* audioFilesEraseRange(audioFilesIterator_s* result, audioFilesMap_s* map, audioFilesIterator_s first, audioFilesIterator_s last) {
  *result = {map, msstd::tree::EraseRange(map, first.node, last.node)};
  return result;
}
DETIP_NATIVE(sub_821DB988, audioFilesEraseRange);

// AudioFiles.erase(result, map, where): the node at where unlinked and freed and the tree rebalanced; result is the
// iterator after it. Erasing end() raises "invalid map/set<T> iterator". Returns result.
audioFilesIterator_s* audioFilesEraseAt(audioFilesIterator_s* result, audioFilesMap_s* map, audioFilesIterator_s where) {
  *result = {map, msstd::tree::EraseNode(map, where.node)};
  return result;
}
DETIP_NATIVE(sub_821DAF38, audioFilesEraseAt);

// The dynamic initializer of AudioFiles: an empty map, its destructor registered. What atexit gives.
int32_t dynamic_initializer_for_AudioFiles() {
  msstd::tree::Construct(AudioFilesStorage());
  return std::atexit(dynamic_atexit_destructor_for_AudioFiles);
}
DETIP_NATIVE(sub_82B16148, dynamic_initializer_for_AudioFiles);

// The dynamic initializer of AsyncRequestsQueue: an empty list, its destructor registered. What atexit gives.
int32_t dynamic_initializer_for_AsyncRequestsQueue() {
  msstd::list::Construct(AsyncRequestsStorage());
  return std::atexit(dynamic_atexit_destructor_for_AsyncRequestsQueue);
}
DETIP_NATIVE(sub_82B161D8, dynamic_initializer_for_AsyncRequestsQueue);

// The atexit destructor of AudioFiles.
void dynamic_atexit_destructor_for_AudioFiles() {
  audioFilesDestroy(AudioFilesStorage());
}
DETIP_NATIVE(sub_82B1C080, dynamic_atexit_destructor_for_AudioFiles);

// The atexit destructor of AsyncRequestsQueue: every node freed, then the head.
void dynamic_atexit_destructor_for_AsyncRequestsQueue() {
  msstd::list::Destroy(AsyncRequestsStorage());
}
DETIP_NATIVE(sub_82B1C090, dynamic_atexit_destructor_for_AsyncRequestsQueue);

}  // namespace detip::native::audio
