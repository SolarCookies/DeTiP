// audiocategorymanager, native (stage 1 lib/fwaudio/audiocategorymanager.cpp): AudioCategoryManager_c, the singleton
// behind audioCategorySetVolume, audioCategoryDuckVolume and audioCategoryUnDuck: a std::set of AudioCategoryEntry_c
// ordered by name (made the first time a category is named), each ticked until it is at full volume with no ducks,
// then dropped. Stop goes straight to the cue engine (XACT's IXACTEngine::Stop). The set's and the duck vector's library
// functions are here too, on the shared code of fwaudio_std.h.

#include <cstring>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiocategory.h"
#include "lib/fwaudio/fwaudio_pending.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFull = 1.0f;  // 0x82097144

constexpr const char* kStopNoIndexMessage = "AudioCategoryManager_c::Stop: couldn't get index of _category \"%s\"";  // 0x82097168
constexpr const char* kStopFailedMessage = "AudioCategoryManager_c::Stop: could not stop _category \"%s\" %x";       // 0x820971AC

// The singleton (0x82C1130C).
AudioCategoryManager_c*& Instance() {
  static AudioCategoryManager_c* manager = nullptr;
  return manager;
}

// The entry of the category name, made when it is new: a temporary entry named name is looked up and inserted when
// missing, as the original does. use(entry) runs on the set's entry; the temporary is destroyed afterwards.
template <typename Use>
auto WithEntry(AudioCategoryManager_c* self, const char* name, Use use) {
  AudioCategoryEntry_c temp;
  AudioCategoryEntry_c__AudioCategoryEntry_c(&temp);
  msstd::std__basic_string_char__assign_charPtr_uint(&temp.name, name, static_cast<uint32_t>(std::strlen(name)));
  audioCategoryIterator_s found;
  std__Tree_AudioCategoryEntry_c__find(&found, &self->set, &temp);
  if (found.node == self->set.head.get()) {
    msstd::msMapInsertResult_s<audioCategorySet_s> inserted;
    std__Tree_AudioCategoryEntry_c__insert(&inserted, &self->set, &temp);
    std__Tree_AudioCategoryEntry_c__find(&found, &self->set, &temp);
  }
  const auto result = use(&found.node->key);
  DestroyElement(temp);
  return result;
}

// Every entry of the set in order; visit returns false to stop.
template <typename Visit>
void ForEachEntry(AudioCategoryManager_c* self, Visit visit) {
  audioCategoryIterator_s it = {&self->set, self->set.head->left};
  while (it.node != self->set.head.get()) {
    if (!visit(&it.node->key)) {
      return;
    }
    std__Tree_AudioCategoryEntry_c__const_iterator___Inc(&it);
  }
}

}  // namespace

bool KeyLess(const AudioCategoryEntry_c& a, const AudioCategoryEntry_c& b) {
  return msstd::StringCompare(&a.name, &b.name) < 0;
}

void ConstructElement(AudioCategoryEntry_c* at, const AudioCategoryEntry_c& from) {
  AudioCategoryEntry_c__AudioCategoryEntry_c_AudioCategoryEntry_c(at, &from);
}

void DestroyElement(AudioCategoryEntry_c& entry) {
  msstd::vector::Tidy(&entry.ducks);
  msstd::std__basic_string_char___Tidy(&entry.name, true, 0);
}

// AudioCategoryManager_i's scalar deleting destructor(self, flags). Returns self.
AudioCategoryManager_c* AudioCategoryManager_i__scalar_deleting_dtor(AudioCategoryManager_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A59650, AudioCategoryManager_i__scalar_deleting_dtor);

// AudioCategoryManager_c::Release(): the singleton destroyed (its deleting destructor, slot 0x18).
void AudioCategoryManager_c__Release() {
  if (AudioCategoryManager_c* manager = Instance()) {
    AudioCategoryManager_c__vector_deleting_dtor(manager, 1);
  }
  Instance() = nullptr;
}
DETIP_NATIVE(sub_82A59698, AudioCategoryManager_c__Release);

// AudioCategoryManager_c::Stop(self, name, immediate): every sound of the category stopped (with its release unless
// immediate), a warning when the engine does not know it or fails.
void AudioCategoryManager_c__Stop(AudioCategoryManager_c* self, const char* name, bool immediate) {
  (void)self;
  cue::Engine* engine = AudioSystemGlobal()->engine;
  if (engine == nullptr) {
    return;
  }
  const std::optional<uint16_t> index = engine->FindCategory(name);
  if (!index) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStopNoIndexMessage, name);
    return;
  }
  const cue::Result result = AudioSystemGlobal()->engine->StopCategory(*index, immediate);
  if (result != cue::Result::kOk) {
    AudioSystem_c__PrintWarning(AudioSystemGlobal(), kStopFailedMessage, name, static_cast<int32_t>(result));
  }
}
DETIP_NATIVE(sub_82A596E8, AudioCategoryManager_c__Stop);

// std::_Tree::_Rrotate(set, node).
void std__Tree_AudioCategoryEntry_c___Rrotate(audioCategorySet_s* set, audioCategoryNode_s* node) {
  msstd::tree::RotateRight(set, node);
}
DETIP_NATIVE(sub_82A59798, std__Tree_AudioCategoryEntry_c___Rrotate);

// std::_Tree::const_iterator::_Inc(it).
void std__Tree_AudioCategoryEntry_c__const_iterator___Inc(audioCategoryIterator_s* it) {
  it->node = msstd::tree::Next(it->node);
}
DETIP_NATIVE(sub_82A59800, std__Tree_AudioCategoryEntry_c__const_iterator___Inc);

// std::_Tree::const_iterator::_Dec(it).
void std__Tree_AudioCategoryEntry_c__const_iterator___Dec(audioCategoryIterator_s* it) {
  it->node = msstd::tree::Previous(it->node);
}
DETIP_NATIVE(sub_82A59890, std__Tree_AudioCategoryEntry_c__const_iterator___Dec);

// std::_Tree::_Lrotate(set, node).
void std__Tree_AudioCategoryEntry_c___Lrotate(audioCategorySet_s* set, audioCategoryNode_s* node) {
  msstd::tree::RotateLeft(set, node);
}
DETIP_NATIVE(sub_82A59948, std__Tree_AudioCategoryEntry_c___Lrotate);

// std::_Tree::_Buynode(): the set's head.
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Buynode() {
  return msstd::tree::BuyHead<audioCategorySet_s>();
}
DETIP_NATIVE(sub_82A599B0, std__Tree_AudioCategoryEntry_c___Buynode);

// std::_Tree::_Init(set): an empty set, its head linked to itself.
void std__Tree_AudioCategoryEntry_c___Init(audioCategorySet_s* set) {
  msstd::tree::Construct(set);
}
DETIP_NATIVE(sub_82A59A18, std__Tree_AudioCategoryEntry_c___Init);

// AudioCategoryManager_c::ShowVolumes(self): every category's line of the debug display.
void AudioCategoryManager_c__ShowVolumes(AudioCategoryManager_c* self) {
  ForEachEntry(self, [](AudioCategoryEntry_c* entry) {
    AudioCategoryEntry_c__Show(entry);
    return true;
  });
}
DETIP_NATIVE(sub_82A59A70, AudioCategoryManager_c__ShowVolumes);

// stdext::unchecked_uninitialized_copy(first, last, dest) of ducks. The end of the destination.
audioCategoryDuck_s* stdext__unchecked_uninitialized_copy__Vector_const_iterator_audioCategoryDuck_audioCategoryDuckPtr(const audioCategoryDuck_s* first, const audioCategoryDuck_s* last, audioCategoryDuck_s* dest) {
  for (; first != last; ++first, ++dest) {
    std::memcpy(dest, first, sizeof(audioCategoryDuck_s));
  }
  return dest;
}
DETIP_NATIVE(sub_82A59B08, stdext__unchecked_uninitialized_copy__Vector_const_iterator_audioCategoryDuck_audioCategoryDuckPtr);

// AudioCategoryManager_c::ChangeDuckVolume(self, id, volume): the target of the duck of the id, in whichever category
// has it.
void AudioCategoryManager_c__ChangeDuckVolume(AudioCategoryManager_c* self, uint32_t id, float volume) {
  ForEachEntry(self, [&](AudioCategoryEntry_c* entry) { return !AudioCategoryEntry_c__ChangeDuckVolume(entry, id, volume); });
}
DETIP_NATIVE(sub_82A59B68, AudioCategoryManager_c__ChangeDuckVolume);

// AudioCategoryManager_c::UnDuck(self, id, time): the duck of the id lifted over time, in whichever category has it.
void AudioCategoryManager_c__UnDuck(AudioCategoryManager_c* self, uint32_t id, float time) {
  ForEachEntry(self, [&](AudioCategoryEntry_c* entry) { return !AudioCategoryEntry_c__UnDuck(entry, id, time); });
}
DETIP_NATIVE(sub_82A59C28, AudioCategoryManager_c__UnDuck);

// std::_Tree::_Lbound(set, key): the first node not sorting before the key, the head when none.
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Lbound(const audioCategorySet_s* set, const AudioCategoryEntry_c* key) {
  return msstd::tree::LowerBound(set, *key);
}
DETIP_NATIVE(sub_82A59D40, std__Tree_AudioCategoryEntry_c___Lbound);

// std::_Tree::lower_bound(result, set, key). Returns result.
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__lower_bound(audioCategoryIterator_s* result, audioCategorySet_s* set, const AudioCategoryEntry_c* key) {
  *result = {set, std__Tree_AudioCategoryEntry_c___Lbound(set, key)};
  return result;
}
DETIP_NATIVE(sub_82A59D98, std__Tree_AudioCategoryEntry_c__lower_bound);

// std::_Tree::find(result, set, key): the node of the key, the end when none. Returns result.
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__find(audioCategoryIterator_s* result, audioCategorySet_s* set, const AudioCategoryEntry_c* key) {
  audioCategoryIterator_s bound;
  std__Tree_AudioCategoryEntry_c__lower_bound(&bound, set, key);
  if (bound.node == set->head.get() || KeyLess(*key, bound.node->key)) {
    *result = {set, set->head};
  } else {
    *result = bound;
  }
  return result;
}
DETIP_NATIVE(sub_82A59DF8, std__Tree_AudioCategoryEntry_c__find);

// std::vector<audioCategoryDuck>::_Buy(self, count): storage for count ducks. Whether there is storage.
bool std__vector_audioCategoryDuck___Buy(audioCategoryDuckVector_s* self, uint32_t count) {
  return msstd::vector::Buy(self, count, kMaxCategoryDucks);
}
DETIP_NATIVE(sub_82A59EE8, std__vector_audioCategoryDuck___Buy);

// std::vector<audioCategoryDuck>::vector(self, other): a copy. Returns self.
audioCategoryDuckVector_s* std__vector_audioCategoryDuck__vector(audioCategoryDuckVector_s* self, const audioCategoryDuckVector_s* other) {
  if (std__vector_audioCategoryDuck___Buy(self, msstd::vector::Size(other))) {
    self->last = stdext__unchecked_uninitialized_copy__Vector_const_iterator_audioCategoryDuck_audioCategoryDuckPtr(other->first, other->last, self->first);
  }
  return self;
}
DETIP_NATIVE(sub_82A59F80, std__vector_audioCategoryDuck__vector);

// std::_Tree::_Erase(set, node): the subtree freed, right branches first, each entry's ducks and name destroyed.
void std__Tree_AudioCategoryEntry_c___Erase(audioCategorySet_s* set, audioCategoryNode_s* node) {
  msstd::tree::EraseSubtree(set, node);
}
DETIP_NATIVE(sub_82A5A458, std__Tree_AudioCategoryEntry_c___Erase);

// AudioCategoryEntry_c::AudioCategoryEntry_c(self, other): a copy. Returns self.
AudioCategoryEntry_c* AudioCategoryEntry_c__AudioCategoryEntry_c_AudioCategoryEntry_c(AudioCategoryEntry_c* self, const AudioCategoryEntry_c* other) {
  msstd::std__basic_string_char__basic_string_copy(&self->name, &other->name);
  self->target = other->target;
  self->start = other->start;
  self->fadeTime = other->fadeTime;
  self->faded = other->faded;
  self->volume = other->volume;
  self->paused = other->paused;
  std__vector_audioCategoryDuck__vector(&self->ducks, &other->ducks);
  return self;
}
DETIP_NATIVE(sub_82A5A4D8, AudioCategoryEntry_c__AudioCategoryEntry_c_AudioCategoryEntry_c);

// AudioCategoryEntry_c::AudioCategoryEntry_c(self): an unnamed category at full volume with no fade and no ducks.
// Returns self.
AudioCategoryEntry_c* AudioCategoryEntry_c__AudioCategoryEntry_c(AudioCategoryEntry_c* self) {
  msstd::std__basic_string_char__basic_string(&self->name, "");
  self->paused = 0;
  self->target = kFull;
  self->start = kFull;
  self->fadeTime = 0.0f;
  self->faded = 0.0f;
  self->volume = kFull;
  self->ducks.first = nullptr;
  self->ducks.last = nullptr;
  self->ducks.end = nullptr;
  return self;
}
DETIP_NATIVE(sub_82A5A550, AudioCategoryEntry_c__AudioCategoryEntry_c);

// AudioCategoryManager_c::Tick(self, seconds): every category ticked; one that is done (full volume, no ducks) is
// erased.
void AudioCategoryManager_c__Tick(AudioCategoryManager_c* self, float seconds) {
  audioCategoryIterator_s it = {&self->set, self->set.head->left};
  while (it.node != self->set.head.get()) {
    if (!AudioCategoryEntry_c__Tick(&it.node->key, seconds)) {
      std__Tree_AudioCategoryEntry_c__erase_it(&it, &self->set, it);
    } else {
      std__Tree_AudioCategoryEntry_c__const_iterator___Inc(&it);
    }
  }
}
DETIP_NATIVE(sub_82A5A5C0, AudioCategoryManager_c__Tick);

// std::_Tree::clear(set): every node freed and the head linked to itself.
void std__Tree_AudioCategoryEntry_c__clear(audioCategorySet_s* set) {
  msstd::tree::Clear(set);
}
DETIP_NATIVE(sub_82A5A688, std__Tree_AudioCategoryEntry_c__clear);

// std::_Tree::erase(result, set, first, last): [first, last) erased one node at a time, or the whole set cleared when
// the range is all of it. Returns result.
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__erase_it_it(audioCategoryIterator_s* result, audioCategorySet_s* set, audioCategoryIterator_s first, audioCategoryIterator_s last) {
  *result = {set, msstd::tree::EraseRange(set, first.node, last.node)};
  return result;
}
DETIP_NATIVE(sub_82A5A6E0, std__Tree_AudioCategoryEntry_c__erase_it_it);

// AudioCategoryManager_c::Destroy(self): every category dropped.
void AudioCategoryManager_c__Destroy(AudioCategoryManager_c* self) {
  std__Tree_AudioCategoryEntry_c__clear(&self->set);
}
DETIP_NATIVE(sub_82A5A7C0, AudioCategoryManager_c__Destroy);

// std::_Tree::_Tidy(set): every node erased and the head freed.
void std__Tree_AudioCategoryEntry_c___Tidy(audioCategorySet_s* set) {
  msstd::tree::Destroy(set);
}
DETIP_NATIVE(sub_82A5A7C8, std__Tree_AudioCategoryEntry_c___Tidy);

// std::_Tree::_Buynode(set, left, parent, right, value, colour): a node holding a copy of the entry.
audioCategoryNode_s* std__Tree_AudioCategoryEntry_c___Buynode_node_AudioCategoryEntry_c_char(audioCategorySet_s* set, audioCategoryNode_s* left, audioCategoryNode_s* parent, audioCategoryNode_s* right, const AudioCategoryEntry_c* value, uint8_t colour) {
  (void)set;
  return msstd::tree::BuyNode<audioCategorySet_s>(left, parent, right, *value, msstd::msNoValue{}, colour);
}
DETIP_NATIVE(sub_82A5A840, std__Tree_AudioCategoryEntry_c___Buynode_node_AudioCategoryEntry_c_char);

// AudioCategoryManager_c::~AudioCategoryManager_c(self): the set freed.
void AudioCategoryManager_c__dtor(AudioCategoryManager_c* self) {
  std__Tree_AudioCategoryEntry_c___Tidy(&self->set);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A5AAD8, AudioCategoryManager_c__dtor);

// std::_Tree::insert(result, set, value): the entry inserted unless one of its name exists; result is the iterator to
// the entry and whether it was inserted. Returns result.
msstd::msMapInsertResult_s<audioCategorySet_s>* std__Tree_AudioCategoryEntry_c__insert(msstd::msMapInsertResult_s<audioCategorySet_s>* result, audioCategorySet_s* set, const AudioCategoryEntry_c* value) {
  *result = msstd::tree::InsertUnique(set, *value, msstd::msNoValue{});
  return result;
}
DETIP_NATIVE(sub_82A5AB20, std__Tree_AudioCategoryEntry_c__insert);

// AudioCategoryManager_c::AudioCategoryManager_c(self): an empty set. Retail quirk: the next duck id is left as the
// allocator returned it (the game's allocator clears its blocks). Returns self.
AudioCategoryManager_c* AudioCategoryManager_c__AudioCategoryManager_c(AudioCategoryManager_c* self) {
  self->vtable = nullptr;
  std__Tree_AudioCategoryEntry_c___Init(&self->set);
  std__Tree_AudioCategoryEntry_c__clear(&self->set);
  return self;
}
DETIP_NATIVE(sub_82A5AC18, AudioCategoryManager_c__AudioCategoryManager_c);

// AudioCategoryManager_c's vector deleting destructor(self, flags): freed through the audio system when flags bit 0 is
// set. Returns self.
AudioCategoryManager_c* AudioCategoryManager_c__vector_deleting_dtor(AudioCategoryManager_c* self, uint32_t flags) {
  AudioCategoryManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A5AC70, AudioCategoryManager_c__vector_deleting_dtor);

// AudioCategoryManager_c::Instance(): the singleton, made on first use; an out of memory report when the allocation
// fails.
AudioCategoryManager_c* AudioCategoryManager_c__Instance() {
  if (Instance() != nullptr) {
    return Instance();
  }
  auto* manager = static_cast<AudioCategoryManager_c*>(FwAllocator::Allocate(sizeof(AudioCategoryManager_c)));
  if (manager != nullptr) {
    manager = AudioCategoryManager_c__AudioCategoryManager_c(manager);
  }
  Instance() = manager;
  if (manager != nullptr) {
    return manager;
  }
  AudioSystem_c__OutOfMemory(AudioSystemGlobal(), 0);
  return Instance();
}
DETIP_NATIVE(sub_82A5ACD8, AudioCategoryManager_c__Instance);

// AudioCategoryManager_c::SetVolume(self, name, volume, time): the category fades from its current volume to volume
// over time.
void AudioCategoryManager_c__SetVolume(AudioCategoryManager_c* self, const char* name, float volume, float time) {
  WithEntry(self, name, [&](AudioCategoryEntry_c* entry) {
    entry->start = entry->volume;
    entry->target = volume;
    entry->fadeTime = time;
    entry->faded = 0.0f;
    return 0;
  });
}
DETIP_NATIVE(sub_82A5AD60, AudioCategoryManager_c__SetVolume);

// AudioCategoryManager_c::DuckVolume(self, name, volume, time): the category ducked toward volume over time under a new
// duck id. The id.
uint32_t AudioCategoryManager_c__DuckVolume(AudioCategoryManager_c* self, const char* name, float volume, float time) {
  return WithEntry(self, name, [&](AudioCategoryEntry_c* entry) {
    const uint32_t id = self->nextDuckId++;
    return AudioCategoryEntry_c__DuckVolume(entry, false, id, volume, time);
  });
}
DETIP_NATIVE(sub_82A5AEA8, AudioCategoryManager_c__DuckVolume);

// AudioCategoryManager_c::Pause(self, name, time): the category ducked to silence over time by a duck that pauses it
// once silent. The duck id (audioCategoryUnDuck resumes it).
uint32_t AudioCategoryManager_c__Pause(AudioCategoryManager_c* self, const char* name, float time) {
  return WithEntry(self, name, [&](AudioCategoryEntry_c* entry) {
    const uint32_t id = self->nextDuckId++;
    return AudioCategoryEntry_c__DuckVolume(entry, true, id, 0.0f, time);
  });
}
DETIP_NATIVE(sub_82A5AFF8, AudioCategoryManager_c__Pause);

// std::_Tree::erase(result, set, where): the entry's node unlinked and freed with its ducks and name; result is the
// iterator after it. Returns result.
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c__erase_it(audioCategoryIterator_s* result, audioCategorySet_s* set, audioCategoryIterator_s where) {
  *result = {set, msstd::tree::EraseNode(set, where.node)};
  return result;
}
DETIP_NATIVE(sub_82A5A038, std__Tree_AudioCategoryEntry_c__erase_it);

// std::_Tree::_Insert(result, set, addLeft, where, value): a node for a copy of the entry linked in at where. Returns
// result.
audioCategoryIterator_s* std__Tree_AudioCategoryEntry_c___Insert(audioCategoryIterator_s* result, audioCategorySet_s* set, bool addLeft, audioCategoryNode_s* where, const AudioCategoryEntry_c* value) {
  if (set->size >= kMaxCategoryEntries) {
    msstd::RaiseLengthError(msstd::kMapTooLongText);
  }
  *result = {set, msstd::tree::InsertNode(set, addLeft, where, *value, msstd::msNoValue{})};
  return result;
}
DETIP_NATIVE(sub_82A5A8B0, std__Tree_AudioCategoryEntry_c___Insert);

}  // namespace detip::native::fwaudio
