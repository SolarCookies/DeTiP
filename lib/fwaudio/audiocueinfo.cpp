// audiocueinfo, native (stage 1 lib/fwaudio/audiocueinfo.cpp): AudioCueInfo_c, what fwaudio knows of a cue of the cue
// list: its names and sound bank, the wave banks it plays from (requested, marked used and checked loaded before it
// plays), its 3D settings and distance culling, its slider variables and the categories it ducks. The C entries
// audioCuePrepare and audioCuePlay, which every cue the game plays goes through, are here too, as are the library
// functions of its vectors the guest's linker placed in this file.
//
// IXACTSoundBank::GetCueIndex is the lookup of the cue's name in the engine's sound bank (Project::soundBanks, the
// bank's engineBank index, as audiosoundbank.cpp finds the bank itself).

#include <bit>
#include <cstring>
#include <utility>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "lib/fwaudio/bank.h"
#include "lib/fwaudio/cueinfo.h"
#include "lib/fwaudio/cueinfo_pending.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/path.h"
#include "lib/fwaudio/source_pending.h"
#include "lib/hash/elfhash.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFullVolume = 1.0f;  // 0x820959FC
constexpr float kNoDelay = 0.0f;     // 0x82000AC0: the delay a cue is prepared with

constexpr uint32_t kNoToken = 0xFFFFFFFFu;
constexpr int32_t kNoCue = -1;
constexpr int32_t kNoPath = -1;
constexpr int32_t kNoSource = -1;
constexpr int32_t kNoInstanceLimit = -1;
constexpr int32_t kRecordNoInstanceLimit = 255;
constexpr uint32_t kNoBankId = 0xFFFFFFFFu;
constexpr uint32_t kNoConnectionInfo = 0xFFFFFFFFu;

// The sound source types audioCuePrepare makes (AudioSoundSourceManager_c::CreateSoundSource).
constexpr uint32_t kSource3DPoint = 0;
constexpr uint32_t kSource3DLine = 1;

constexpr const char* kEmptyText = "";                                                                                                  // 0x820A0E08
constexpr const char* kUnknownName = "???";                                                                                             // 0x8215A990
constexpr const char* kNoCueIndexText = "AudioCueInfo_c::AudioCueInfo_c: couldn't get an index for cue \"%s\" in soundbank \"%s\"!";  // 0x82095BE0
constexpr const char* kPrepareNoWorkspaceText = "audioCuePrepare: can't prepare cue, workspace %d it does not exist!";                 // 0x82095A38
constexpr const char* kPrepareNoCueText = "audioCuePrepare: can't prepare cue 0x%08x, it does not exist!";                             // 0x82095A7C
constexpr const char* kPrepareNoWavebanksText = "audioCuePrepare: could not create cue %s, wavebanks are not available!";              // 0x82095AC0
constexpr const char* kPrepare3DText = "audioCuePrepare: failed to play sound in 3D.";                                                  // 0x82095B08
constexpr const char* kPrepareNoPathText = "audioCuePrepare: could not find path %d";                                                   // 0x82095B38
constexpr const char* kPlayNoWorkspaceText = "audioCuePlay: can't play cue 0x%08x, workspace %d it does not exist!";                   // 0x82095B60
constexpr const char* kPlayNoCueText = "audioCuePlay: can't play cue 0x%08x, it does not exist!";                                      // 0x82095BA8

// The audio system singleton (the guest's 0x82C07158).
AudioSystem_c* System() {
  return AudioSystemGlobal();
}

// The system's out of memory report, as a vector that could not reserve its room makes it.
void OutOfMemory() {
  AudioSystem_c__OutOfMemory(AudioSystem_c__Instance(), 0);
}

// std::string's empty construction (_Tidy(false, 0)) and its destruction (_Tidy(true, 0)).
void StringConstruct(msstd::msString_s* string) {
  msstd::std__basic_string_char___Tidy(string, false, 0);
}

void StringDestroy(msstd::msString_s* string) {
  msstd::std__basic_string_char___Tidy(string, true, 0);
}

// std::string::assign(text, strlen(text)).
void AssignText(msstd::msString_s* string, const char* text) {
  msstd::std__basic_string_char__assign_charPtr_uint(string, text, static_cast<uint32_t>(std::strlen(text)));
}

// A vector emptied as its constructor leaves it: no storage.
template <typename Vector>
void VectorConstructEmpty(Vector* vector) {
  vector->first = nullptr;
  vector->last = nullptr;
  vector->end = nullptr;
}

// The wave bank of the cue at index; the vector is read anew for each, as the original does.
AudioWavebank_c* BankAt(const AudioCueInfo_c* self, uint32_t index) {
  return self->wavebanks.first.get()[index];
}

// Every wave bank of the cue present and accepted by accept(bank): false at the first that is missing or refused.
template <typename Accept>
bool AllBanks(const AudioCueInfo_c* self, Accept accept) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->wavebanks); ++index) {
    const AudioWavebank_c* bank = BankAt(self, index);
    if (bank == nullptr || !accept(bank)) {
      return false;
    }
  }
  return true;
}

// IXACTSoundBank::GetCueIndex(name): the cue's index in the engine's sound bank of the bank, kNoEngineIndex when the
// bank does not know it. The guest calls through the bank's XACT object without checking it; natively a bank with no
// engine bank knows no cue.
uint16_t EngineCueIndex(const AudioSoundbank_c* bank, const char* name) {
  const cue::Engine* engine = System()->engine;
  if (engine == nullptr || bank->engineBank == kNoEngineBank) {
    return kNoEngineIndex;
  }
  const cue::SoundBank& soundBank = engine->project().soundBanks[bank->engineBank];
  const auto found = soundBank.cueByName.find(name);
  return found == soundBank.cueByName.end() ? kNoEngineIndex : found->second;
}

// The cue's slider variables from count names: each name kept as a string and its hash as a word. Both vectors are
// reserved first; without the room the system reports running out of memory.
void AddSliders(AudioCueInfo_c* self, uint32_t count, const Ptr<const char>* names) {
  std__vector_AudioSubmixVoice_cPtr__reserve(&self->sliders, count);
  std__vector_string__reserve(&self->sliderNames, count);
  if (msstd::vector::Capacity(&self->sliders) < count || msstd::vector::Capacity(&self->sliderNames) < count) {
    OutOfMemory();
    return;
  }
  for (uint32_t index = 0; index < count; ++index) {
    msstd::msString_s text;
    msstd::std__basic_string_char__basic_string(&text, names[index]);
    std__vector_string__push_back(&self->sliderNames, &text);
    StringDestroy(&text);
    const uint32_t hash = hash::hashElfHashCaseInsensitive(names[index]);
    std__vector_int__push_back(&self->sliders, &hash);
  }
}

// The cue's distance curve from count points (distance, setting pairs), after the reserve.
void AddPoints(AudioCueInfo_c* self, uint32_t count, const float* points) {
  if (msstd::vector::Capacity(&self->distanceCurve) < count) {
    OutOfMemory();
    return;
  }
  for (uint32_t index = 0; index < count; ++index) {
    const DistanceCurvePoint_s point{points[index * 2], points[index * 2 + 1]};
    std__vector_DistanceCurvePoint__push_back(&self->distanceCurve, &point);
  }
}

// The cue's ducks from count records, each made an AudioDuck and pushed.
void AddDucks(AudioCueInfo_c* self, uint32_t count, const audioDatabaseDuck_s* ducks) {
  std__vector_AudioDuck__reserve(&self->ducks, count);
  if (msstd::vector::Capacity(&self->ducks) < count) {
    OutOfMemory();
    return;
  }
  for (uint32_t index = 0; index < count; ++index) {
    AudioDuck_s duck;
    AudioDuck__AudioDuck_AudioDatabaseDuck(&duck, &ducks[index]);
    std__vector_AudioDuck__push_back(&self->ducks, &duck);
    StringDestroy(&duck.category);
  }
}

// reserve(count) of the vectors of objects: past max raises; with less room than count, new storage, the elements
// moved there (move(first, last, storage)), the old ones destroyed (destroy(first, last)) and the old storage freed.
template <typename Vector, typename Move, typename Destroy>
void ReserveObjects(Vector* self, uint32_t count, uint32_t max, Move move, Destroy destroy) {
  using T = typename Vector::Value;
  if (count > max) {
    msstd::RaiseLengthError(msstd::kVectorTooLongText);
  }
  if (!(msstd::vector::Capacity(self) < count)) {
    return;
  }
  T* storage = static_cast<T*>(Vector::Allocator::Allocate(count * static_cast<uint32_t>(sizeof(T))));
  move(self->first.get(), self->last.get(), storage);
  const uint32_t size = msstd::vector::Size(self);
  if (self->first) {
    destroy(self->first.get(), self->last.get());
    Vector::Allocator::Free(self->first.get());
  }
  self->first = storage;
  self->end = storage + count;
  self->last = storage + size;
}

// _Tidy() of the vectors of objects: the elements destroyed (destroy(first, last)), the storage freed, the vector
// emptied.
template <typename Vector, typename Destroy>
void TidyObjects(Vector* self, Destroy destroy) {
  if (self->first) {
    destroy(self->first.get(), self->last.get());
    Vector::Allocator::Free(self->first.get());
  }
  VectorConstructEmpty(self);
}

// insert(result, self, where, value) of the vectors of objects: insertN(self, where, 1, value), then the iterator to
// the inserted element (its index kept across a move of the storage). Returns result.
template <typename Vector, typename InsertN>
msstd::msVectorIterator_s<Vector>* InsertObject(msstd::msVectorIterator_s<Vector>* result, Vector* self, typename Vector::Value* where, const typename Vector::Value* value, InsertN insertN) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  insertN(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}

// A game object's part as the sources and the game's position callback take it: the C entries carry it as a pointer.
uint32_t ObjectPart(void* objectData) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objectData));
}

// A missing cue: the system's fallback cue (+0x54, -1 for none) played in 2D instead, unless it is the missing one.
void PlayFallback(uint32_t token) {
  if (token == kNoToken) {
    return;
  }
  const int32_t fallback = System()->fallbackCue;
  if (fallback != kNoCue && token != static_cast<uint32_t>(fallback)) {
    audio::audioPlay2d(static_cast<uint32_t>(fallback), 0);
  }
}

// The sound source manager of the workspace, asked again for each call as the original does.
AudioSoundSourceManager_c* Sources(uint32_t workspace) {
  return AudioSoundSourceManager_c__GetManager(workspace);
}

}  // namespace

// std::_Ptr_cat(first, last) of words: the iterator category tag, an empty struct. The guest returns the byte below
// the stack pointer where the tag would sit, whatever is there; natively it is 0.
uint8_t std___Ptr_cat_int_int() {
  return 0;
}
DETIP_NATIVE(sub_82A51A20, std___Ptr_cat_int_int);

// AudioCueInfo_c::AreWavebanksReady(self): every wave bank of the cue present and prepared.
bool AudioCueInfo_c__AreWavebanksReady(const AudioCueInfo_c* self) {
  return AllBanks(self, [](const AudioWavebank_c* bank) { return bank->state == AudioWavebankState::kPrepared; });
}
DETIP_NATIVE(sub_82A51A28, AudioCueInfo_c__AreWavebanksReady);

// AudioCueInfo_c::AreWavebanksAvailable(self): every wave bank of the cue present and not failed.
bool AudioCueInfo_c__AreWavebanksAvailable(const AudioCueInfo_c* self) {
  return AllBanks(self, [](const AudioWavebank_c* bank) { return bank->state != AudioWavebankState::kFailed; });
}
DETIP_NATIVE(sub_82A51AD0, AudioCueInfo_c__AreWavebanksAvailable);

// AudioCueInfo_c::RequestWavebanks(self): every wave bank of the cue required and in use (its idle time 0).
void AudioCueInfo_c__RequestWavebanks(AudioCueInfo_c* self) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->wavebanks); ++index) {
    AudioWavebank_c* bank = BankAt(self, index);
    bank->idleTime = 0.0f;
    bank->required = kWavebankRequired;
  }
}
DETIP_NATIVE(sub_82A51B78, AudioCueInfo_c__RequestWavebanks);

// AudioCueInfo_c::MarkWavebanksAsUsed(self): every wave bank of the cue in use (its idle time 0).
void AudioCueInfo_c__MarkWavebanksAsUsed(AudioCueInfo_c* self) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->wavebanks); ++index) {
    BankAt(self, index)->idleTime = 0.0f;
  }
}
DETIP_NATIVE(sub_82A51BF0, AudioCueInfo_c__MarkWavebanksAsUsed);

// AudioCueInfo_c::IsWavebankRequired(self, bank): whether the cue plays from the bank.
bool AudioCueInfo_c__IsWavebankRequired(const AudioCueInfo_c* self, const AudioWavebank_c* bank) {
  for (uint32_t index = 0; index < msstd::vector::Size(&self->wavebanks); ++index) {
    if (BankAt(self, index) == bank) {
      return true;
    }
  }
  return false;
}
DETIP_NATIVE(sub_82A51C60, AudioCueInfo_c__IsWavebankRequired);

// AudioDuck::AudioDuck(self, other): a copy. Returns self.
AudioDuck_s* AudioDuck__AudioDuck_AudioDuck(AudioDuck_s* self, const AudioDuck_s* other) {
  msstd::std__basic_string_char__basic_string_copy(&self->category, &other->category);
  self->volume = other->volume;
  self->fadeIn = other->fadeIn;
  self->fadeOut = other->fadeOut;
  return self;
}
DETIP_NATIVE(sub_82A52238, AudioDuck__AudioDuck_AudioDuck);

// AudioDuck::AudioDuck(self): no category, full volume, no fades. Returns self.
AudioDuck_s* AudioDuck__AudioDuck(AudioDuck_s* self) {
  msstd::std__basic_string_char__basic_string(&self->category, kEmptyText);
  self->volume = kFullVolume;
  self->fadeIn = 0.0f;
  self->fadeOut = 0.0f;
  return self;
}
DETIP_NATIVE(sub_82A52328, AudioDuck__AudioDuck);

AudioDuck_s& AudioDuck_s::operator=(const AudioDuck_s& other) {
  return *AudioDuck__operator_assign(this, &other);
}

// audioCuePrepare(token, position, object, objectData, path, slider, unused, workspace, sliderValue): the cue made
// ready to play in the workspace, unless it is culled by distance or its wave banks are not there. With no position,
// object or path it is prepared on a multi channel source; otherwise on a new fire and forget 3D source (a line source
// on a path) placed at the position given, at the path's centre, or at the game object's (from the game's callback),
// owned by the object. The slider is set when given. The cue's sound handle, or 0. A missing cue plays the system's
// fallback cue.
//
// Retail quirk: a 3D prepare that fails gives -1, not 0, so its warning and the source's destruction never happen and
// -1 comes back as the cue (its slider set too); the multi channel path gives -1 the same way.
uint32_t audioCuePrepare(uint32_t token, const ml::mlVec* position, void* object, void* objectData, int32_t path, const char* slider, uint32_t unused, uint32_t workspace, float sliderValue) {
  (void)unused;
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), workspace);
  if (found == nullptr) {
    // Retail quirk: the message's one %d gets the token.
    AudioSystem_c__PrintWarning(System(), kPrepareNoWorkspaceText, token, workspace);
    return 0;
  }
  AudioCueInfo_c* info = AudioSystem_c__GetCue(System(), token);
  if (info == nullptr) {
    AudioSystem_c__PrintWarning(System(), kPrepareNoCueText, token);
    PlayFallback(token);
    return 0;
  }
  const uint32_t part = ObjectPart(objectData);
  if (!AudioCueInfo_c__CullByDistance(info, position, object, part, found)) {
    return 0;
  }
  if (!AudioCueInfo_c__AreWavebanksAvailable(info)) {
    AudioSystem_c__PrintWarning(System(), kPrepareNoWavebanksText, msstd::StringData(&info->name));
    return 0;
  }
  uint32_t cue = 0;
  if (position == nullptr && object == nullptr && path == kNoPath) {
    cue = AudioSoundSourceManager_c__PrepareSoundMulti(Sources(workspace), token, 0, kNoDelay, 0);
  } else {
    ml::mlVec place{};
    if (position != nullptr) {
      math::mathVecCopy(position, &place);
    } else if (object == nullptr || path != kNoPath) {
      AudioPath_c* audioPath = AudioPathManager_c__GetAudioPath(AudioPathManager_c__GetManager(workspace), path);
      if (audioPath == nullptr) {
        AudioSystem_c__PrintWarning(System(), kPrepareNoPathText, path);
        return 0;
      }
      math::mathVecCopy(&audioPath->centre, &place);
    } else {
      AudioSystem_c__GameObjectCallback(System())(object, part, &place, nullptr, nullptr, nullptr);
    }
    const int32_t source = AudioSoundSourceManager_c__CreateSoundSource(Sources(workspace), path != kNoPath ? kSource3DLine : kSource3DPoint);
    if (source != kNoSource) {
      const uint32_t effectChain = found->effectChain;
      AudioSoundSourceManager_c__SetSoundSourceProperties(Sources(workspace), source, &place, 0, path, effectChain, kNoConnectionInfo);
      AudioSoundSourceManager_c__SetSoundSourceFireAndForgetFlag(Sources(workspace), source, true);
      AudioSoundSourceManager_c__SetSoundSourceOwnerGameObject(Sources(workspace), source, object, part);
      cue = AudioSoundSourceManager_c__PrepareSound(Sources(workspace), source, token, 0, kNoDelay, 0);
      if (cue == 0) {
        AudioSystem_c__PrintWarning(System(), kPrepare3DText);
        AudioSoundSourceManager_c__DestroySoundSource(Sources(workspace), source);
      }
    }
  }
  if (slider != nullptr && cue != 0) {
    audio::audioCueSetSliderValue(cue, slider, sliderValue);
  }
  return cue;
}
DETIP_NATIVE(sub_82A51CE0, audioCuePrepare);

// audioCuePlay(token, position, object, objectData, path, slider, unused, workspace, sliderValue): audioCuePrepare,
// then the prepared cue played. A missing workspace or cue is a warning, and a missing cue plays the fallback cue. The
// playing cue's handle, or 0; callers keep it to stop the sound later.
uint32_t audioCuePlay(uint32_t token, const ml::mlVec* position, void* object, void* objectData, int32_t path, const char* slider, uint32_t unused, uint32_t workspace, float sliderValue) {
  if (AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), workspace) == nullptr) {
    AudioSystem_c__PrintWarning(System(), kPlayNoWorkspaceText, token, workspace);
    return 0;
  }
  if (AudioSystem_c__GetCue(System(), token) == nullptr) {
    AudioSystem_c__PrintWarning(System(), kPlayNoCueText, token);
    PlayFallback(token);
    return 0;
  }
  const uint32_t cue = audioCuePrepare(token, position, object, objectData, path, slider, unused, workspace, sliderValue);
  if (cue == 0) {
    return 0;
  }
  return audio::audioCuePlayPrepared(cue);
}
DETIP_NATIVE(sub_82A52098, audioCuePlay);

// std::_Destroy_range<std::string>(first, last): each string freed.
void std__Destroy_range_string(msstd::msString_s* first, msstd::msString_s* last) {
  for (; first != last; ++first) {
    StringDestroy(first);
  }
}
DETIP_NATIVE(sub_82A52B20, std__Destroy_range_string);

// std::_Destroy_range<AudioDuck>(first, last): each duck's category name freed.
void std__Destroy_range_AudioDuck(AudioDuck_s* first, AudioDuck_s* last) {
  for (; first != last; ++first) {
    StringDestroy(&first->category);
  }
}
DETIP_NATIVE(sub_82A52B78, std__Destroy_range_AudioDuck);

// AudioDuck::operator=(self, other): the category name assigned, then the three floats copied. Returns self.
AudioDuck_s* AudioDuck__operator_assign(AudioDuck_s* self, const AudioDuck_s* other) {
  msstd::std__basic_string_char__assign_basic_string_uint_uint(&self->category, &other->category, 0, msstd::kNpos);
  self->volume = other->volume;
  self->fadeIn = other->fadeIn;
  self->fadeOut = other->fadeOut;
  return self;
}
DETIP_NATIVE(sub_82A52BD0, AudioDuck__operator_assign);

// std::vector<std::string>::_Tidy(self): the strings freed, the storage freed and the vector emptied.
void std__vector_string___Tidy(audioCueStringVector_s* self) {
  TidyObjects(self, std__Destroy_range_string);
}
DETIP_NATIVE(sub_82A52F08, std__vector_string___Tidy);

// std::vector<AudioDuck>::_Tidy(self): the ducks freed, the storage freed and the vector emptied.
void std__vector_AudioDuck___Tidy(audioCueDuckVector_s* self) {
  TidyObjects(self, std__Destroy_range_AudioDuck);
}
DETIP_NATIVE(sub_82A53008, std__vector_AudioDuck___Tidy);

// std::vector<std::string>::_Buy(self, count): storage for count strings. Whether there is storage.
bool std__vector_string___Buy(audioCueStringVector_s* self, uint32_t count) {
  return msstd::vector::Buy(self, count, kMaxCueStrings);
}
DETIP_NATIVE(sub_82A52A88, std__vector_string___Buy);

// std::vector<AudioDuck>::_Buy(self, count): storage for count ducks. Whether there is storage.
bool std__vector_AudioDuck___Buy(audioCueDuckVector_s* self, uint32_t count) {
  return msstd::vector::Buy(self, count, kMaxCueDucks);
}
DETIP_NATIVE(sub_82A52F70, std__vector_AudioDuck___Buy);

// std::vector<std::string>::_Ufill(self, where, count, value): count copies of the string made at where. Their end.
msstd::msString_s* std__vector_string___Ufill(audioCueStringVector_s* self, msstd::msString_s* where, uint32_t count, const msstd::msString_s* value) {
  (void)self;
  for (uint32_t index = 0; index < count; ++index) {
    msstd::std__basic_string_char__basic_string_copy(&where[index], value);
  }
  return where + count;
}
DETIP_NATIVE(sub_82A532D0, std__vector_string___Ufill);

// std::vector<AudioDuck>::_Ufill(self, where, count, value): count copies of the duck made at where. Their end.
AudioDuck_s* std__vector_AudioDuck___Ufill(audioCueDuckVector_s* self, AudioDuck_s* where, uint32_t count, const AudioDuck_s* value) {
  (void)self;
  for (uint32_t index = 0; index < count; ++index) {
    AudioDuck__AudioDuck_AudioDuck(&where[index], value);
  }
  return where + count;
}
DETIP_NATIVE(sub_82A53328, std__vector_AudioDuck___Ufill);

// stdext::_Unchecked_uninitialized_move<AudioDuck>(first, last, dest): copies of the ducks of [first, last) made at
// dest. The end of the copies.
AudioDuck_s* stdext___Unchecked_uninitialized_move_AudioDuck(const AudioDuck_s* first, const AudioDuck_s* last, AudioDuck_s* dest) {
  for (; first != last; ++first, ++dest) {
    AudioDuck__AudioDuck_AudioDuck(dest, first);
  }
  return dest;
}
DETIP_NATIVE(sub_82A533E0, stdext___Unchecked_uninitialized_move_AudioDuck);

// std::_Uninit_move<std::string*>(first, last, dest): each string of [first, last) moved to dest, an empty string made
// there and swapped with it (the source is left empty). The end of the moved strings.
msstd::msString_s* std___Uninit_move_stringPtr(msstd::msString_s* first, msstd::msString_s* last, msstd::msString_s* dest) {
  for (; first != last; ++first, ++dest) {
    StringConstruct(dest);
    msstd::std__basic_string_char__swap(dest, first);
  }
  return dest;
}
DETIP_NATIVE(sub_82A53108, std___Uninit_move_stringPtr);

// stdext::_Unchecked_move_backward<std::string*>(first, last, dest): [first, last) moved to end at dest, the last
// string first, by swaps. The start of the moved range.
msstd::msString_s* stdext___Unchecked_move_backward_stringPtr(msstd::msString_s* first, msstd::msString_s* last, msstd::msString_s* dest) {
  while (last != first) {
    --last;
    --dest;
    msstd::std__basic_string_char__swap(dest, last);
  }
  return dest;
}
DETIP_NATIVE(sub_82A534E0, stdext___Unchecked_move_backward_stringPtr);

// stdext::_Unchecked_move_backward<AudioDuck*>(first, last, dest): [first, last) assigned to end at dest, the last duck
// first. The start of the moved range.
AudioDuck_s* stdext___Unchecked_move_backward_AudioDuckPtr(const AudioDuck_s* first, const AudioDuck_s* last, AudioDuck_s* dest) {
  while (last != first) {
    --last;
    --dest;
    AudioDuck__operator_assign(dest, last);
  }
  return dest;
}
DETIP_NATIVE(sub_82A53538, stdext___Unchecked_move_backward_AudioDuckPtr);

// std::vector<std::string>::vector(self, count): count empty strings. Returns self.
audioCueStringVector_s* std__vector_string__vector(audioCueStringVector_s* self, uint32_t count) {
  msstd::msString_s empty;
  StringConstruct(&empty);
  if (std__vector_string___Buy(self, count)) {
    self->last = std__vector_string___Ufill(self, self->first, count, &empty);
  }
  StringDestroy(&empty);
  return self;
}
DETIP_NATIVE(sub_82A53590, std__vector_string__vector);

// std::vector<AudioDuck>::vector(self, count): count default ducks. Returns self.
audioCueDuckVector_s* std__vector_AudioDuck__vector(audioCueDuckVector_s* self, uint32_t count) {
  AudioDuck_s duck;
  AudioDuck__AudioDuck(&duck);
  if (std__vector_AudioDuck___Buy(self, count)) {
    self->last = std__vector_AudioDuck___Ufill(self, self->first, count, &duck);
  }
  StringDestroy(&duck.category);
  return self;
}
DETIP_NATIVE(sub_82A53720, std__vector_AudioDuck__vector);

// AudioCueInfo_c::~AudioCueInfo_c(self): its ducks, strings and vectors freed, the last member first. The distance
// curve and the wave banks go through the guest's one _Tidy of every word vector (std::vector<int>::_Tidy, dsp.h), as
// the slider hashes do; natively the shared code for their element types.
void AudioCueInfo_c__dtor(AudioCueInfo_c* self) {
  std__vector_AudioDuck___Tidy(&self->ducks);
  StringDestroy(&self->interactiveVariable);
  std__vector_int___Tidy(&self->sliders);
  std__vector_string___Tidy(&self->sliderNames);
  msstd::vector::Tidy(&self->distanceCurve);
  StringDestroy(&self->category);
  msstd::vector::Tidy(&self->wavebanks);
  StringDestroy(&self->bankName);
  StringDestroy(&self->markerName);
  StringDestroy(&self->name);
}
DETIP_NATIVE(sub_82A53440, AudioCueInfo_c__dtor);

// std::vector<DistanceCurvePoint>::insert(result, self, where, value): one point inserted before where. Returns result,
// the iterator to it.
msstd::msVectorIterator_s<audioCueCurveVector_s>* std__vector_DistanceCurvePoint__insert(msstd::msVectorIterator_s<audioCueCurveVector_s>* result, audioCueCurveVector_s* self, DistanceCurvePoint_s* where, const DistanceCurvePoint_s* value) {
  return InsertObject(result, self, where, value, std__vector_DistanceCurvePoint___Insert_n);
}
DETIP_NATIVE(sub_82A52E28, std__vector_DistanceCurvePoint__insert);

// std::vector<std::string>::insert(result, self, where, value): one string inserted before where. Returns result, the
// iterator to it.
msstd::msVectorIterator_s<audioCueStringVector_s>* std__vector_string__insert(msstd::msVectorIterator_s<audioCueStringVector_s>* result, audioCueStringVector_s* self, msstd::msString_s* where, const msstd::msString_s* value) {
  return InsertObject(result, self, where, value, std__vector_string___Insert_n);
}
DETIP_NATIVE(sub_82A53EE8, std__vector_string__insert);

// std::vector<AudioDuck>::insert(result, self, where, value): one duck inserted before where. Returns result, the
// iterator to it.
msstd::msVectorIterator_s<audioCueDuckVector_s>* std__vector_AudioDuck__insert(msstd::msVectorIterator_s<audioCueDuckVector_s>* result, audioCueDuckVector_s* self, AudioDuck_s* where, const AudioDuck_s* value) {
  return InsertObject(result, self, where, value, std__vector_AudioDuck___Insert_n);
}
DETIP_NATIVE(sub_82A53FC8, std__vector_AudioDuck__insert);

// std::vector<DistanceCurvePoint>::push_back(self, value): the point appended, through insert at the end when the
// storage is full.
void std__vector_DistanceCurvePoint__push_back(audioCueCurveVector_s* self, const DistanceCurvePoint_s* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioCueCurveVector_s> inserted;
  std__vector_DistanceCurvePoint__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A53220, std__vector_DistanceCurvePoint__push_back);

// std::vector<std::string>::push_back(self, value): a copy of the string appended, through insert at the end when the
// storage is full.
void std__vector_string__push_back(audioCueStringVector_s* self, const msstd::msString_s* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    msstd::std__basic_string_char__basic_string_copy(self->last, value);
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioCueStringVector_s> inserted;
  std__vector_string__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A540A8, std__vector_string__push_back);

// std::vector<AudioDuck>::push_back(self, value): a copy of the duck appended, through insert at the end when the
// storage is full.
void std__vector_AudioDuck__push_back(audioCueDuckVector_s* self, const AudioDuck_s* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    AudioDuck__AudioDuck_AudioDuck(self->last, value);
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioCueDuckVector_s> inserted;
  std__vector_AudioDuck__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A54168, std__vector_AudioDuck__push_back);

}  // namespace detip::native::fwaudio

namespace detip::native::msstd {

// std::basic_string<char>::swap(self, other): the two strings' buffers (the characters, or the pointer to them), sizes
// and capacities exchanged.
void std__basic_string_char__swap(msString_s* self, msString_s* other) {
  char buffer[kStringSmallBuffer];
  std::memcpy(buffer, self->buffer, kStringSmallBuffer);
  std::memcpy(self->buffer, other->buffer, kStringSmallBuffer);
  std::memcpy(other->buffer, buffer, kStringSmallBuffer);
  std::swap(self->size, other->size);
  std::swap(self->reserved, other->reserved);
}
DETIP_NATIVE(sub_82A52290, std__basic_string_char__swap);

}  // namespace detip::native::msstd

namespace detip::native::fwaudio {

// AudioDuck::AudioDuck(self, duck): an AudioDuck from a cue record's duck: its three floats, then its category name
// when it has one. Returns self.
AudioDuck_s* AudioDuck__AudioDuck_AudioDatabaseDuck(AudioDuck_s* self, const audioDatabaseDuck_s* duck) {
  StringConstruct(&self->category);
  self->volume = duck->volume;
  self->fadeIn = duck->fadeIn;
  self->fadeOut = duck->fadeOut;
  if (duck->category) {
    AssignText(&self->category, duck->category);
  }
  return self;
}
DETIP_NATIVE(sub_82A52380, AudioDuck__AudioDuck_AudioDatabaseDuck);

// std::vector<std::string>::reserve(self, count): storage for at least count strings, the strings moved over by swaps.
void std__vector_string__reserve(audioCueStringVector_s* self, uint32_t count) {
  ReserveObjects(self, count, kMaxCueStrings, std___Uninit_move_stringPtr, std__Destroy_range_string);
}
DETIP_NATIVE(sub_82A53618, std__vector_string__reserve);

// std::vector<AudioDuck>::reserve(self, count): storage for at least count ducks, the ducks copied over and the old
// ones destroyed.
void std__vector_AudioDuck__reserve(audioCueDuckVector_s* self, uint32_t count) {
  ReserveObjects(self, count, kMaxCueDucks, stdext___Unchecked_uninitialized_move_AudioDuck, std__Destroy_range_AudioDuck);
}
DETIP_NATIVE(sub_82A53788, std__vector_AudioDuck__reserve);

// std::vector<DistanceCurvePoint>::reserve(self, count): storage for at least count points, the points copied over.
void std__vector_DistanceCurvePoint__reserve(audioCueCurveVector_s* self, uint32_t count) {
  const auto copy = [](const DistanceCurvePoint_s* first, const DistanceCurvePoint_s* last, DistanceCurvePoint_s* dest) {
    for (; first != last; ++first, ++dest) {
      *dest = *first;
    }
  };
  ReserveObjects(self, count, kMaxCurvePoints, copy, [](DistanceCurvePoint_s*, DistanceCurvePoint_s*) {});
}
DETIP_NATIVE(sub_82A52C30, std__vector_DistanceCurvePoint__reserve);

// std::vector<DistanceCurvePoint>::_Insert_n(self, where, count, value): count copies of the point inserted before
// where.
void std__vector_DistanceCurvePoint___Insert_n(audioCueCurveVector_s* self, DistanceCurvePoint_s* where, uint32_t count, const DistanceCurvePoint_s* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxCurvePoints);
}
DETIP_NATIVE(sub_82A52718, std__vector_DistanceCurvePoint___Insert_n);

// std::vector<std::string>::_Insert_n(self, where, count, value): count copies of the string inserted before where.
void std__vector_string___Insert_n(audioCueStringVector_s* self, msstd::msString_s* where, uint32_t count, const msstd::msString_s* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxCueStrings);
}
DETIP_NATIVE(sub_82A538A0, std__vector_string___Insert_n);

// std::vector<AudioDuck>::_Insert_n(self, where, count, value): count copies of the duck inserted before where.
void std__vector_AudioDuck___Insert_n(audioCueDuckVector_s* self, AudioDuck_s* where, uint32_t count, const AudioDuck_s* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxCueDucks);
}
DETIP_NATIVE(sub_82A53BA8, std__vector_AudioDuck___Insert_n);

// AudioCueInfo_c::CullByDistance(self, position, object, part, workspace): whether the cue may play at the position (or
// the game object's, from the game's callback): culling off, nowhere given, a cue flagged never culled, or within the
// cue's maximum distance (scaled by the workspace's) of the closest listener. False out of range (a NaN distance
// included) or with no listener.
bool AudioCueInfo_c__CullByDistance(const AudioCueInfo_c* self, const ml::mlVec* position, void* object, uint32_t part, const AudioWorkspace_c* workspace) {
  AudioSystem_c* system = System();
  if (system->cullByDistance == 0) {
    return true;
  }
  if (position == nullptr && object == nullptr) {
    return true;
  }
  if ((self->flags & kNeverCulledFlags) != 0) {
    return true;
  }
  ml::mlVec where{0.0f, 0.0f, 0.0f};
  if (position != nullptr) {
    math::mathVecCopy(position, &where);
  } else {
    AudioSystem_c__GameObjectCallback(system)(object, part, &where, nullptr, nullptr, nullptr);
  }
  AudioListenerManager_c* listeners = AudioListenerManager_c__GetManager(workspace->id);
  const ml::mlVec* listener = AudioListenerManager_c__GetClosestListenerPos(listeners, &where);
  const float range = self->maxDistance * workspace->distanceScalar;
  if (listener == nullptr) {
    return false;
  }
  return math::mathVecDistSq(listener, &where) <= range * range;
}
DETIP_NATIVE(sub_82A51908, AudioCueInfo_c__CullByDistance);

// AudioCueInfo_c::IsSliderPresent(self, slider): whether the cue has the slider variable of the hash (std::find over
// its slider hashes).
bool AudioCueInfo_c__IsSliderPresent(const AudioCueInfo_c* self, uint32_t slider) {
  const uint32_t* end = self->sliders.last;
  const uint32_t* found = self->sliders.first;
  while (found != end && *found != slider) {
    ++found;
  }
  return found != self->sliders.last.get();
}
DETIP_NATIVE(sub_82A521A0, AudioCueInfo_c__IsSliderPresent);

// AudioCueInfo_c::AudioCueInfo_c(self, entry): a cue the game describes itself: its names and their hashes (the token
// and bank id), its settings, slider variables, distance curve and ducks. Returns self. The sound bank (+0x40), the
// engine index (+0x64) and the minimum distance (+0xA4) are left as the memory had them, as on the guest.
AudioCueInfo_c* AudioCueInfo_c__AudioCueInfo_c_AudioCueEntry(AudioCueInfo_c* self, const AudioCueEntry_s* entry) {
  self->token = kNoToken;
  self->owner = entry->owner;
  StringConstruct(&self->name);
  StringConstruct(&self->markerName);
  self->bankId = kNoBankId;
  StringConstruct(&self->bankName);
  VectorConstructEmpty(&self->wavebanks);
  StringConstruct(&self->category);
  self->instanceLimit = entry->instanceLimit == kRecordNoInstanceLimit ? kNoInstanceLimit : entry->instanceLimit;
  self->priority = entry->priority;
  self->channels = entry->channels;
  self->maxDistance = entry->maxDistance;
  VectorConstructEmpty(&self->distanceCurve);
  std__vector_string__vector(&self->sliderNames, 0);
  const uint32_t noSlider = 0;
  std__vector_AudioWavebank_cPtr___Construct_n(&self->sliders, 0, &noSlider);
  self->interactive = entry->interactive;
  self->interactiveValue = entry->interactiveValue;
  StringConstruct(&self->interactiveVariable);
  self->emitterClass = 0;
  self->loudness = entry->loudness;
  std::memcpy(self->levels, entry->levels, sizeof(self->levels));
  std::memcpy(self->percents, entry->percents, sizeof(self->percents));
  self->specialEffect = entry->specialEffect;
  VectorConstructEmpty(&self->ducks);
  self->unknown_160 = 0.0f;
  self->unknown_164 = 0.0f;

  if (entry->name) {
    AssignText(&self->name, entry->name);
    self->token = hash::hashElfHashCaseInsensitive(entry->name);
  }
  if (entry->markerName) {
    AssignText(&self->markerName, entry->markerName);
  }
  if (entry->bankName) {
    AssignText(&self->bankName, entry->bankName);
    self->bankId = hash::hashElfHashCaseInsensitive(entry->bankName);
  }
  if (entry->category) {
    AssignText(&self->category, entry->category);
  }
  if (entry->interactiveVariable) {
    AssignText(&self->interactiveVariable, entry->interactiveVariable);
  }

  AddSliders(self, entry->slidersNum, entry->sliders);
  if (entry->distCurvePointsNum != 0) {
    std__vector_DistanceCurvePoint__reserve(&self->distanceCurve, entry->distCurvePointsNum);
    AddPoints(self, entry->distCurvePointsNum, entry->distCurvePoints);
  }
  AddDucks(self, entry->numDucks, entry->ducks);
  return self;
}
DETIP_NATIVE(sub_82A54228, AudioCueInfo_c__AudioCueInfo_c_AudioCueEntry);

// AudioCueInfo_c::AudioCueInfo_c(self, cue, bank, owner): a cue of a sound bank from its project record: its names,
// its index in the engine's sound bank (a warning when the bank does not know it), its settings, the wave banks it
// plays from (by id), slider variables, distance curve and ducks. Returns self. The two floats at +0x160 are left as
// the memory had them, as on the guest.
AudioCueInfo_c* AudioCueInfo_c__AudioCueInfo_c_audioDatabaseCue_AudioSoundbank_c_int(AudioCueInfo_c* self, const audioDatabaseCue_s* cue, AudioSoundbank_c* bank, uint32_t owner) {
  self->owner = owner;
  self->token = cue->id;
  StringConstruct(&self->name);
  StringConstruct(&self->markerName);
  self->soundbank = bank;
  self->bankId = bank->id;
  StringConstruct(&self->bankName);
  self->engineIndex = kNoEngineIndex;
  const Ptr<AudioWavebank_c> noBank = nullptr;
  std__vector_AudioWavebank_cPtr___Construct_n(&self->wavebanks, 0, &noBank);
  self->flags = cue->flags;
  StringConstruct(&self->category);
  self->instanceLimit = cue->loopCount == kRecordNoInstanceLimit ? kNoInstanceLimit : static_cast<int32_t>(cue->loopCount);
  self->priority = cue->priority;
  self->channels = cue->channelNum;
  self->minDistance = cue->minDist;
  self->maxDistance = cue->maxDist;
  VectorConstructEmpty(&self->distanceCurve);
  std__vector_string__vector(&self->sliderNames, 0);
  const uint32_t noSlider = 0;
  std__vector_AudioWavebank_cPtr___Construct_n(&self->sliders, 0, &noSlider);
  self->interactive = cue->interactive;
  self->interactiveValue = cue->interactiveValue;
  StringConstruct(&self->interactiveVariable);
  self->loudness = cue->loudness;
  self->emitterClass = std::bit_cast<uint32_t>(cue->radius);
  std::memcpy(self->levels, cue->speakerBleed, sizeof(self->levels));
  std::memcpy(self->percents, cue->channelVolumes, sizeof(self->percents));
  std::memcpy(&self->specialEffect, cue->specialEffect, sizeof(self->specialEffect));
  std__vector_AudioDuck__vector(&self->ducks, 0);

  if (cue->name) {
    AssignText(&self->markerName, cue->name);
    self->engineIndex = EngineCueIndex(self->soundbank, cue->name);
  }
  if (cue->idString) {
    AssignText(&self->name, cue->idString);
  }
  if (self->engineIndex == kNoEngineIndex) {
    const char* name = cue->name ? cue->name.get() : kUnknownName;
    AudioSystem_c__PrintWarning(System(), kNoCueIndexText, name, msstd::StringData(&bank->name));
  }
  if (msstd::StringData(&bank->name) != nullptr) {
    AssignText(&self->bankName, msstd::StringData(&bank->name));
  }
  if (cue->category) {
    AssignText(&self->category, cue->category);
  }
  if (cue->interactiveVar) {
    AssignText(&self->interactiveVariable, cue->interactiveVar);
  }

  std__vector_AudioSubmixVoice_cPtr__reserve(&self->wavebanks, cue->numRequiredWavebanks);
  if (msstd::vector::Capacity(&self->wavebanks) < cue->numRequiredWavebanks) {
    OutOfMemory();
  } else {
    for (uint32_t slot = 0; slot < cue->numRequiredWavebanks; ++slot) {
      const Ptr<AudioWavebank_c> wavebank = AudioWavebankManager_c__GetWavebankById(AudioWavebankManager_c__Instance(), cue->requiredWavebanks[slot]);
      std__vector_int__push_back(&self->wavebanks, &wavebank);
    }
  }

  AddSliders(self, cue->slidersNum, cue->sliders);
  std__vector_DistanceCurvePoint__reserve(&self->distanceCurve, cue->distCurvePointsNum);
  AddPoints(self, cue->distCurvePointsNum, cue->distCurvePoints);
  AddDucks(self, cue->numDucks, static_cast<const audioDatabaseDuck_s*>(cue->ducks.get()));
  return self;
}
DETIP_NATIVE(sub_82A546F0, AudioCueInfo_c__AudioCueInfo_c_audioDatabaseCue_AudioSoundbank_c_int);

// ---------------------------------------------------------------------------------------------------------------------
// AudioCueInfo_c's fields (native only, no guest symbol)

uint32_t AudioCueInfo_c__Flags(const AudioCueInfo_c* self) {
  return self->flags;
}

const msstd::msString_s* AudioCueInfo_c__Name(const AudioCueInfo_c* self) {
  return &self->name;
}

const msstd::msString_s* AudioCueInfo_c__MarkerName(const AudioCueInfo_c* self) {
  return &self->markerName;
}

uint32_t AudioCueInfo_c__BankId(const AudioCueInfo_c* self) {
  return self->bankId;
}

const msstd::msString_s* AudioCueInfo_c__BankName(const AudioCueInfo_c* self) {
  return &self->bankName;
}

uint32_t AudioCueInfo_c__Priority(const AudioCueInfo_c* self) {
  return self->priority;
}

int32_t AudioCueInfo_c__Channels(const AudioCueInfo_c* self) {
  return self->channels;
}

float AudioCueInfo_c__MaxDistance(const AudioCueInfo_c* self) {
  return self->maxDistance;
}

bool AudioCueInfo_c__ReusesInstance(const AudioCueInfo_c* self) {
  return self->interactive != 0;
}

int32_t AudioCueInfo_c__Loudness(const AudioCueInfo_c* self) {
  return self->loudness;
}

int32_t AudioCueInfo_c__EmitterClass(const AudioCueInfo_c* self) {
  return static_cast<int32_t>(self->emitterClass);
}

uint32_t AudioCueInfo_c__Token(const AudioCueInfo_c* self) {
  return self->token;
}

AudioSoundbank_c* AudioCueInfo_c__Soundbank(const AudioCueInfo_c* self) {
  return self->soundbank;
}

uint16_t AudioCueInfo_c__CueIndex(const AudioCueInfo_c* self) {
  return self->engineIndex;
}

float AudioCueInfo_c__MinDistance(const AudioCueInfo_c* self) {
  return self->minDistance;
}

const cue::X3DDistanceCurvePoint* AudioCueInfo_c__DistanceCurvePoints(const AudioCueInfo_c* self) {
  return self->distanceCurve.first;
}

uint32_t AudioCueInfo_c__DistanceCurvePointCount(const AudioCueInfo_c* self) {
  return msstd::vector::Size(&self->distanceCurve);
}

float AudioCueInfo_c__InteractiveValue(const AudioCueInfo_c* self) {
  return self->interactiveValue;
}

const msstd::msString_s* AudioCueInfo_c__InteractiveVariable(const AudioCueInfo_c* self) {
  return &self->interactiveVariable;
}

const int32_t* AudioCueInfo_c__Levels(const AudioCueInfo_c* self) {
  return self->levels;
}

const int32_t* AudioCueInfo_c__Percents(const AudioCueInfo_c* self) {
  return self->percents;
}

const AudioSpecialEffectDesc_s* AudioCueInfo_c__SpecialEffect(const AudioCueInfo_c* self) {
  return &self->specialEffect;
}

uint32_t AudioCueInfo_c__DuckCount(const AudioCueInfo_c* self) {
  return msstd::vector::Size(&self->ducks);
}

const char* AudioCueInfo_c__DuckCategory(const AudioCueInfo_c* self, uint32_t index) {
  return msstd::StringData(&self->ducks.first.get()[index].category);
}

float AudioCueInfo_c__DuckVolume(const AudioCueInfo_c* self, uint32_t index) {
  return self->ducks.first.get()[index].volume;
}

float AudioCueInfo_c__DuckFadeIn(const AudioCueInfo_c* self, uint32_t index) {
  return self->ducks.first.get()[index].fadeIn;
}

float AudioCueInfo_c__DuckFadeOut(const AudioCueInfo_c* self, uint32_t index) {
  return self->ducks.first.get()[index].fadeOut;
}

int32_t AudioCueInfo_c__InstanceLimit(const AudioCueInfo_c* self) {
  return self->instanceLimit;
}

}  // namespace detip::native::fwaudio
