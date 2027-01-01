// audiolistenermanager, native (stage 1 lib/fwaudio/audiolistenermanager.cpp): AudioListenerManager_c, each
// workspace's listeners (the ears sounds are heard with: the camera, or one per player in split screen) in a std::map
// from the listener id to its AudioListener_c, with the lookups the sound sources make: the closest listener to a point,
// a listener's position, reverb and active flag. A listener made here is registered with the workspace's sound source
// manager and unregistered when it goes. The map's library functions are here too, on the shared code of
// fwaudio_std.h; the copies the guest's linker placed in other files (find, lower_bound, operator[], erase, _Init,
// _Tidy, const_iterator::_Inc) are that shared code directly.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include <limits>

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kFarthest = std::numeric_limits<float>::max();  // 0x82161304

constexpr const char* kNullClosestMessage = "AudioListenerManager_c::GetClosestListener - Retrieved NULL pointer from the listeners map.";        // 0x82095908
constexpr const char* kNullClosestPosMessage = "AudioListenerManager_c::GetClosestListenerPos - Retrieved NULL pointer from the listeners map.";  // 0x82095968

// A listener id as the map keys it (signed).
int32_t ListenerKey(uint32_t listener) {
  return static_cast<int32_t>(listener);
}

// Every node of the listener map in order.
template <typename Visit>
void ForEachNode(AudioListenerManager_c* self, Visit visit) {
  audioListenerMap_s* map = &self->listeners;
  for (audioListenerNode_s* node = map->head->left; node != map->head.get(); node = msstd::tree::Next(node)) {
    visit(node);
  }
}

// The walk of GetClosestListener and GetClosestListenerPos: every listener measured from the point by squared
// distance, nearer(node) run for each one nearer than all before it; a warning with message for each null listener.
template <typename Nearer>
void ForNearerListeners(AudioListenerManager_c* self, const ml::mlVec* position, const char* message, Nearer nearer) {
  float best = kFarthest;
  ForEachNode(self, [&](audioListenerNode_s* node) {
    AudioListener_c* listener = node->value;
    if (listener == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, message);
      return;
    }
    const float distance = math::mathVecDistSq(position, &listener->position);
    if (distance < best) {
      best = distance;
      nearer(node);
    }
  });
}

}  // namespace

// AudioListenerManager_c::CreateListener(self, reverbOwner, reverbType, wetDryMix), vtable slot 0x00: a listener under
// the next id (+0x18), through CreateListener(id, reverbOwner, reverbType, wetDryMix) (slot 0x28).
void AudioListenerManager_c__CreateListenerNextId(AudioListenerManager_c* self, int32_t reverbOwner, uint32_t reverbType, float wetDryMix) {
  AudioListenerManager_c__CreateListener(self, self->nextId, reverbOwner, reverbType, wetDryMix);
}
DETIP_NATIVE(sub_82A507F8, AudioListenerManager_c__CreateListenerNextId);

// std::_Tree::_Ubound(map, key): the first node whose key is above the key, the head when none.
audioListenerNode_s* std__Tree_int_AudioListener_cPtr___Ubound(const audioListenerMap_s* map, const int32_t* key) {
  audioListenerNode_s* result = map->head;
  audioListenerNode_s* node = result->parent;
  while (!msstd::tree::IsNil(node)) {
    if (*key < node->key) {
      result = node;
      node = node->left;
    } else {
      node = node->right;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82A50880, std__Tree_int_AudioListener_cPtr___Ubound);

// std::_Distance2(first, last, count): *count raised by the steps from first to last.
void std__Distance2__Tree_int_AudioListener_cPtr_iterator_uint(audioListenerIterator_s first, audioListenerIterator_s last, uint32_t* count) {
  while (first.node != last.node) {
    ++*count;
    first.node = msstd::tree::Next(first.node);
  }
}
DETIP_NATIVE(sub_82A508D8, std__Distance2__Tree_int_AudioListener_cPtr_iterator_uint);

// std::_Tree::upper_bound(result, map, key): the iterator to the first node above the key. Returns result.
audioListenerIterator_s* std__Tree_int_AudioListener_cPtr__upper_bound(audioListenerIterator_s* result, audioListenerMap_s* map, const int32_t* key) {
  *result = {map, std__Tree_int_AudioListener_cPtr___Ubound(map, key)};
  return result;
}
DETIP_NATIVE(sub_82A50950, std__Tree_int_AudioListener_cPtr__upper_bound);

// AudioListenerManager_c::Tick(self), vtable slot 0x2C: every listener ticked.
void AudioListenerManager_c__Tick(AudioListenerManager_c* self) {
  ForEachNode(self, [](audioListenerNode_s* node) { AudioListener_c__Tick(node->value); });
}
DETIP_NATIVE(sub_82A509B0, AudioListenerManager_c__Tick);

// AudioListenerManager_c::GetClosestListener(self, position): the id of the listener nearest the point, -1 without
// one; a warning for each null listener.
int32_t AudioListenerManager_c__GetClosestListener(AudioListenerManager_c* self, const ml::mlVec* position) {
  int32_t closest = kNoListener;
  ForNearerListeners(self, position, kNullClosestMessage, [&](audioListenerNode_s* node) { closest = node->key; });
  return closest;
}
DETIP_NATIVE(sub_82A50A48, AudioListenerManager_c__GetClosestListener);

// AudioListenerManager_c::GetClosestListenerPos(self, position), vtable slot 0x18: the position of the listener nearest
// the point, null without one; a warning for each null listener.
ml::mlVec* AudioListenerManager_c__GetClosestListenerPos(AudioListenerManager_c* self, const ml::mlVec* position) {
  ml::mlVec* closest = nullptr;
  ForNearerListeners(self, position, kNullClosestPosMessage, [&](audioListenerNode_s* node) { closest = &node->value->position; });
  return closest;
}
DETIP_NATIVE(sub_82A50B38, AudioListenerManager_c__GetClosestListenerPos);

// std::_Tree::equal_range(result, map, key): the lower and the upper bound of the key (the upper one found first).
// Returns result.
audioListenerRange_s* std__Tree_int_AudioListener_cPtr__equal_range(audioListenerRange_s* result, audioListenerMap_s* map, const int32_t* key) {
  audioListenerIterator_s upper;
  std__Tree_int_AudioListener_cPtr__upper_bound(&upper, map, key);
  const audioListenerIterator_s lower = {map, msstd::tree::LowerBound(map, *key)};
  *result = {lower, upper};
  return result;
}
DETIP_NATIVE(sub_82A50C20, std__Tree_int_AudioListener_cPtr__equal_range);

// AudioListenerManager_c::FindListener(self, listener): the listener of the id, null for none.
AudioListener_c* AudioListenerManager_c__FindListener(AudioListenerManager_c* self, uint32_t listener) {
  audioListenerMap_s* map = &self->listeners;
  audioListenerNode_s* node = msstd::tree::Find(map, ListenerKey(listener));
  if (node == map->head.get()) {
    return nullptr;
  }
  return node->value;
}
DETIP_NATIVE(sub_82A50C80, AudioListenerManager_c__FindListener);

// AudioListenerManager_c::GetListenerPosition(self, listener), vtable slot 0x14: the listener's position, null for
// none.
ml::mlVec* AudioListenerManager_c__GetListenerPosition(AudioListenerManager_c* self, uint32_t listener) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  return found != nullptr ? &found->position : nullptr;
}
DETIP_NATIVE(sub_82A50D00, AudioListenerManager_c__GetListenerPosition);

// AudioListenerManager_c::SetReverbType(self, listener, type), vtable slot 0x0C.
void AudioListenerManager_c__SetReverbType(AudioListenerManager_c* self, uint32_t listener, uint32_t type) {
  if (AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener)) {
    found->reverbType = type;
  }
}
DETIP_NATIVE(sub_82A50D40, AudioListenerManager_c__SetReverbType);

// AudioListenerManager_c::SetWetDryMix(self, listener, wetDryMix), vtable slot 0x10.
void AudioListenerManager_c__SetWetDryMix(AudioListenerManager_c* self, uint32_t listener, float wetDryMix) {
  if (AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener)) {
    found->wetDryMix = wetDryMix;
  }
}
DETIP_NATIVE(sub_82A50D78, AudioListenerManager_c__SetWetDryMix);

// AudioListenerManager_c::GetListenerReverbOwnerID(self, listener): -1 for no listener.
int32_t AudioListenerManager_c__GetListenerReverbOwnerID(AudioListenerManager_c* self, uint32_t listener) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  return found != nullptr ? found->reverbOwner : kNoListener;
}
DETIP_NATIVE(sub_82A50DB0, AudioListenerManager_c__GetListenerReverbOwnerID);

// AudioListenerManager_c::GetListenerInfo(self, listener): the listener's X3DAUDIO_LISTENER, null for none.
AudioX3DListener_s* AudioListenerManager_c__GetListenerInfo(AudioListenerManager_c* self, uint32_t listener) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  return found != nullptr ? &found->x3d : nullptr;
}
DETIP_NATIVE(sub_82A50DF0, AudioListenerManager_c__GetListenerInfo);

// AudioListenerManager_c::SetActive(self, listener, active), vtable slot 0x1C.
void AudioListenerManager_c__SetActive(AudioListenerManager_c* self, uint32_t listener, bool active) {
  if (AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener)) {
    found->active = active ? 1 : 0;
  }
}
DETIP_NATIVE(sub_82A50E30, AudioListenerManager_c__SetActive);

// AudioListenerManager_c::GetActive(self, listener), vtable slot 0x20: false for no listener.
bool AudioListenerManager_c__GetActive(AudioListenerManager_c* self, uint32_t listener) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  return found != nullptr && found->active != 0;
}
DETIP_NATIVE(sub_82A50E68, AudioListenerManager_c__GetActive);

// AudioListenerManager_c::UpdateListener(self, listener, front, top, position, velocity, reverbType, wetDryMix), vtable
// slot 0x08: the listener moved (its reverb voice updated with the mix and type it had), then its mix and reverb type
// set.
void AudioListenerManager_c__UpdateListener(AudioListenerManager_c* self, uint32_t listener, const ml::mlVec* front, const ml::mlVec* top, const ml::mlVec* position, const ml::mlVec* velocity, uint32_t reverbType, float wetDryMix) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  if (found == nullptr) {
    return;
  }
  AudioListener_c__Update(found, front, top, position, velocity);
  found->wetDryMix = wetDryMix;
  found->reverbType = reverbType;
}
DETIP_NATIVE(sub_82A50EA0, AudioListenerManager_c__UpdateListener);

// AudioListenerManager_c::GetListenerReverbType(self, listener): 0 for no listener.
uint32_t AudioListenerManager_c__GetListenerReverbType(AudioListenerManager_c* self, uint32_t listener) {
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  return found != nullptr ? found->reverbType : 0;
}
DETIP_NATIVE(sub_82A50F00, AudioListenerManager_c__GetListenerReverbType);

// std::_Tree::erase(map, key): every node of the key erased. How many there were.
uint32_t std__Tree_int_AudioListener_cPtr__erase(audioListenerMap_s* map, const int32_t* key) {
  audioListenerRange_s range;
  std__Tree_int_AudioListener_cPtr__equal_range(&range, map, key);
  uint32_t count = 0;
  std__Distance2__Tree_int_AudioListener_cPtr_iterator_uint(range.first, range.second, &count);
  msstd::tree::EraseRange(map, range.first.node, range.second.node);
  return count;
}
DETIP_NATIVE(sub_82A51168, std__Tree_int_AudioListener_cPtr__erase);

// AudioListenerManager_c::~AudioListenerManager_c(self): each listener unregistered from the sound sources (its id read
// before the null test, as the original does), destroyed and erased, then the map freed.
void AudioListenerManager_c__dtor(AudioListenerManager_c* self) {
  self->vtable = nullptr;
  audioListenerMap_s* map = &self->listeners;
  audioListenerNode_s* node = map->head->left;
  while (node != map->head.get()) {
    AudioSoundSourceManager_c__UnregisterListener(self->workspace->sources, node->value->id);
    if (AudioListener_c* listener = node->value) {
      AudioListener_c__dtor(listener);
      AudioSpecialEffect_c__operator_delete(listener);
    }
    node = msstd::tree::EraseNode(map, node);
  }
  msstd::tree::Destroy(map);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A512E8, AudioListenerManager_c__dtor);

// AudioListenerManager_c::DestroyListener(self, listener), vtable slot 0x04: the listener destroyed, erased from the
// map and unregistered from the sound sources; nothing for an unknown id.
void AudioListenerManager_c__DestroyListener(AudioListenerManager_c* self, uint32_t listener) {
  const int32_t key = ListenerKey(listener);
  AudioListener_c* found = AudioListenerManager_c__FindListener(self, listener);
  if (found == nullptr) {
    return;
  }
  AudioListener_c__dtor(found);
  AudioSpecialEffect_c__operator_delete(found);
  std__Tree_int_AudioListener_cPtr__erase(&self->listeners, &key);
  AudioSoundSourceManager_c__UnregisterListener(self->workspace->sources, listener);
}
DETIP_NATIVE(sub_82A513D8, AudioListenerManager_c__DestroyListener);

// AudioListenerManager_c::AudioListenerManager_c(self, workspace): an empty map on the audio system, ids from 0.
// Returns self.
AudioListenerManager_c* AudioListenerManager_c__AudioListenerManager_c(AudioListenerManager_c* self, AudioWorkspace_c* workspace) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  msstd::tree::Construct(&self->listeners);
  self->nextId = 0;
  return self;
}
DETIP_NATIVE(sub_82A51658, AudioListenerManager_c__AudioListenerManager_c);

// AudioListenerManager_c's vector deleting destructor(self, flags), vtable slot 0x24: freed through the audio system
// when flags bit 0 is set. Returns self.
AudioListenerManager_c* AudioListenerManager_c__vector_deleting_dtor(AudioListenerManager_c* self, uint32_t flags) {
  AudioListenerManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A516B8, AudioListenerManager_c__vector_deleting_dtor);

// AudioListenerManager_c::CreateListener(self, listener, reverbOwner, reverbType, wetDryMix), vtable slot 0x28: a
// listener made for the id (its own id as the reverb owner when that is -1), put in the map and registered with the
// sound sources; nothing when the id is taken, an out of memory report when the listener cannot be made. The next id
// moves on by two (Retail quirk: once before the registration and once after). The guest returns the id, or -1 when
// nothing was made; every caller drops it, and the C interface declares this void (fwaudio_pending.h).
void AudioListenerManager_c__CreateListener(AudioListenerManager_c* self, uint32_t listener, int32_t reverbOwner, uint32_t reverbType, float wetDryMix) {
  const int32_t key = ListenerKey(listener);
  audioListenerMap_s* map = &self->listeners;
  if (msstd::tree::Find(map, key) != map->head.get()) {
    return;
  }
  if (reverbOwner == kNoListener) {
    reverbOwner = key;
  }
  auto* made = static_cast<AudioListener_c*>(AudioWavebank_c__operator_new(sizeof(AudioListener_c)));
  if (made != nullptr) {
    made = AudioListener_c__AudioListener_c(made, self->workspace, listener, reverbOwner, reverbType, wetDryMix);
  }
  if (made == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  *msstd::tree::Index(map, key) = made;
  ++self->nextId;
  AudioSoundSourceManager_c__RegisterListener(self->workspace->sources, listener);
  ++self->nextId;
}
DETIP_NATIVE(sub_82A51800, AudioListenerManager_c__CreateListener);

// std::_Tree::insert(result, map, value) of the listener map (and the other int keyed word maps): the pair inserted
// unless its id is there; result is the iterator to the id's node and whether it was inserted. Returns result.
audioListenerInsertResult_s* std__Tree_int_AudioListener_cPtr__insert_value(audioListenerInsertResult_s* result, audioListenerMap_s* map, const audioListenerPair_s* value) {
  *result = msstd::tree::InsertUnique(map, value->id, value->listener);
  return result;
}
DETIP_NATIVE(sub_82A511D0, std__Tree_int_AudioListener_cPtr__insert_value);

// std::_Tree::insert(result, map, where, value) of the listener map (and the other int keyed word maps): the pair
// linked in right at the hint when it belongs there (before the first node, after the last, or just before or after
// the hint's node), else by the plain insert. result is the iterator to the id's node. Returns result.
audioListenerIterator_s* std__Tree_int_AudioListener_cPtr__insert_it_value(audioListenerIterator_s* result, audioListenerMap_s* map, audioListenerIterator_s where, const audioListenerPair_s* value) {
  audioListenerNode_s* head = map->head;
  const int32_t key = value->id;
  const auto insertAt = [&](bool addLeft, audioListenerNode_s* node) {
    *result = {map, msstd::tree::InsertNode(map, addLeft, node, value->id, value->listener)};
    return result;
  };
  // Linked in between two neighbours: right of left when left has no right child, else left of right.
  const auto insertBetween = [&](audioListenerNode_s* left, audioListenerNode_s* right) { return msstd::tree::IsNil(left->right.get()) ? insertAt(false, left) : insertAt(true, right); };

  if (map->size == 0) {
    return insertAt(true, head);
  }
  audioListenerNode_s* node = where.node;
  if (node == head->left.get()) {
    // Before the first node.
    if (key < node->key) {
      return insertAt(true, node);
    }
  } else if (node == head) {
    // After the last node.
    audioListenerNode_s* last = head->right;
    if (last->key < key) {
      return insertAt(false, last);
    }
  } else {
    // Just before the hint.
    if (key < node->key) {
      audioListenerNode_s* previous = msstd::tree::Previous(node);
      if (previous->key < key) {
        return insertBetween(previous, node);
      }
    }
    // Just after the hint.
    if (node->key < key) {
      audioListenerNode_s* next = msstd::tree::Next(node);
      if (next == head || key < next->key) {
        return insertBetween(node, next);
      }
    }
  }
  audioListenerInsertResult_s inserted;
  std__Tree_int_AudioListener_cPtr__insert_value(&inserted, map, value);
  *result = inserted.it;
  return result;
}
DETIP_NATIVE(sub_82A51430, std__Tree_int_AudioListener_cPtr__insert_it_value);

}  // namespace detip::native::fwaudio
