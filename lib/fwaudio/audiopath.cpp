// audiopath, native (stage 1 lib/fwaudio/audiopath.cpp): AudioPath_c, a line of nodes a sound moves along (a river, a
// fence). Each update the sound is put at the point of the path nearest the listener: the closest node is found, then
// the segment to its neighbour the listener projects onto, and the point is that projection. A path can also follow
// the listener's height between its two ends and give a variable (0 to 1 along it, or between the values of its first
// two nodes) for the game to drive a cue with. The node and value vectors' library functions are here too, on the
// shared code of fwaudio_std.h, with the shared vector _Xlen and fwaudio's operator delete the linker placed here.
//
// The path's debug display draws through the game's debug draw callbacks while fwaudio's path switch is on; the XEX
// never turns it on.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "core/native.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/path.h"
#include "lib/fwaudio/path_pending.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr float kNoEnd = -1.0f;          // 0x8209D398
constexpr float kEndUnsetValue = -2.0f;  // 0x8209D39C
constexpr float kFarthest = std::numeric_limits<float>::max();  // 0x82161304

constexpr const char* kSetTypeMessage = "AudioPath_c::SetType - Node with different type was found.";                           // 0x8209D3A0
constexpr const char* kSetBehaviourMessage = "AudioPath_c::SetBehaviour - Node with different behaviour was found.";            // 0x8209D3E0
constexpr const char* kNotVariableMessage = "AudioPath_c::GetVarValue - The path does not control a variable.";                 // 0x8209D450
constexpr const char* kNullNodesMessage = "AudioPath_c::Init - Node array cannot be NULL.";                                       // 0x8209D498
constexpr const char* kTooFewNodesMessage = "AudioPath_c::Init - Cannot define a path with less than two points.";               // 0x8209D4C8

ml::mlVec* Node(AudioPath_c* self, int32_t index) {
  return &self->nodes.first[index];
}

// The centre made the average of the nodes again: the sum scaled by one over their count.
void UpdateCentre(AudioPath_c* self) {
  const float scale = 1.0f / static_cast<float>(msstd::vector::Size(&self->nodes));
  math::mathVecScale(&self->sum, &self->centre, scale);
}

// The variable past an end of a type.
float EndValue(int32_t type) {
  if (type == kPathEndUnset) {
    return kEndUnsetValue;
  }
  return type == kPathEndOne ? 1.0f : 0.0f;
}

// The sound placed on a segment from the current node: the segment scaled by t, from the node.
void PlaceOnSegment(AudioPath_c* self, const ml::mlVec* segment, ml::mlVec* out, int32_t current, float t) {
  math::mathVecScale(segment, out, t);
  math::mathVecAdd(Node(self, current), out, out);
}

// The sound placed on the current node, with no segment.
void PlaceOnNode(AudioPath_c* self, ml::mlVec* out, int32_t current) {
  *out = *Node(self, current);
  self->other = kNoPathNode;
}

// The distance of the listener from a segment's line: the offset's squared length less its part along the segment.
float LineDistance(float along, float inverseLengthSq, float offsetLengthSq) {
  return std::sqrt(std::max(0.0f, offsetLengthSq - along * along * inverseLengthSq));
}

}  // namespace

// std::vector::_Xlen(): the std::length_error "vector<T> too long" raised (it stops the program natively).
void std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Xlen() {
  msstd::RaiseLengthError(msstd::kVectorTooLongText);
}
DETIP_NATIVE(sub_82A59E88, std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Xlen);

// fwaudio's operator delete(block) (IDA: AudioSpecialEffect_c::operator delete): the audio system's free callback,
// nothing for null.
void AudioSpecialEffect_c__operator_delete(void* block) {
  if (block == nullptr) {
    return;
  }
  FwAllocator::Free(block);
}
DETIP_NATIVE(sub_82A70240, AudioSpecialEffect_c__operator_delete);

// AudioPath_c::SetType(self, type): set once; a node of another type afterwards is a warning.
void AudioPath_c__SetType(AudioPath_c* self, int32_t type) {
  if (self->type == type) {
    return;
  }
  if (self->type == -1) {
    self->type = type;
    return;
  }
  AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kSetTypeMessage);
}
DETIP_NATIVE(sub_82A704B0, AudioPath_c__SetType);

// AudioPath_c::SetBehaviour(self, behaviour): set once; a node of another behaviour afterwards is a warning.
void AudioPath_c__SetBehaviour(AudioPath_c* self, int32_t behaviour) {
  if (self->behaviour == behaviour) {
    return;
  }
  if (self->behaviour == -1) {
    self->behaviour = behaviour;
    return;
  }
  AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kSetBehaviourMessage);
}
DETIP_NATIVE(sub_82A704E0, AudioPath_c__SetBehaviour);

// AudioPath_c::CalcPositionVar(self, position, from, to): how far the position is along from to `to`, 0 to 1 (the
// projection of the position on the line, clamped; unscaled for a segment of no length), kept as the path's variable.
float AudioPath_c__CalcPositionVar(AudioPath_c* self, const ml::mlVec* position, const ml::mlVec* from, const ml::mlVec* to) {
  ml::mlVec offset;
  ml::mlVec span;
  math::mathVecSub(position, from, &offset);
  math::mathVecSub(to, from, &span);
  const float along = math::mathVecDot(&offset, &span);
  const float lengthSq = math::mathVecDot(&span, &span);
  float value = along;
  if (value < 0.0f) {
    value = 0.0f;
  } else if (value > lengthSq) {
    value = lengthSq;
  }
  if (lengthSq != 0.0f) {
    value /= lengthSq;
  }
  self->value = value;
  return value;
}
DETIP_NATIVE(sub_82A70510, AudioPath_c__CalcPositionVar);

// AudioPath_c::FindClosestNode(self, position): the index of the node nearest the position, -1 for none.
int32_t AudioPath_c__FindClosestNode(AudioPath_c* self, const ml::mlVec* position) {
  int32_t closest = kNoPathNode;
  float best = kFarthest;
  for (int32_t index = 0; index < static_cast<int32_t>(msstd::vector::Size(&self->nodes)); ++index) {
    ml::mlVec offset;
    math::mathVecSub(Node(self, index), position, &offset);
    const float distance = math::mathVecLength(&offset);
    if (distance < best) {
      best = distance;
      closest = index;
    }
  }
  return closest;
}
DETIP_NATIVE(sub_82A705B0, AudioPath_c__FindClosestNode);

// AudioPath_c::TwoSegmentChoice(self, position, out, current, previous, next): the sound placed on whichever of the two
// segments from the current node the listener projects onto, the nearer line when both; on the node for neither.
void AudioPath_c__TwoSegmentChoice(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out, int32_t current, int32_t previous, int32_t next) {
  ml::mlVec offset;
  ml::mlVec toNext;
  ml::mlVec toPrevious;
  math::mathVecSub(position, Node(self, current), &offset);
  const float offsetLengthSq = math::mathVecLengthSq(&offset);

  math::mathVecSub(Node(self, next), Node(self, current), &toNext);
  const float nextLengthSq = math::mathVecLengthSq(&toNext);
  const float nextAlong = math::mathVecDot(&offset, &toNext);
  const float nextInverse = 1.0f / nextLengthSq;
  const float nextT = nextInverse * nextAlong;
  const float nextDistance = LineDistance(nextAlong, nextInverse, offsetLengthSq);

  math::mathVecSub(Node(self, previous), Node(self, current), &toPrevious);
  const float previousLengthSq = math::mathVecLengthSq(&toPrevious);
  const float previousAlong = math::mathVecDot(&offset, &toPrevious);
  const float previousInverse = 1.0f / previousLengthSq;
  const float previousT = previousInverse * previousAlong;

  bool towardNext = false;
  if (nextT > 0.0f) {
    towardNext = !(previousT > 0.0f) || nextDistance < LineDistance(previousAlong, previousInverse, offsetLengthSq);
  } else if (!(previousT > 0.0f)) {
    PlaceOnNode(self, out, current);
    return;
  }
  if (towardNext) {
    self->other = next;
    PlaceOnSegment(self, &toNext, out, current, nextT);
  } else {
    self->other = previous;
    PlaceOnSegment(self, &toPrevious, out, current, previousT);
  }
}
DETIP_NATIVE(sub_82A70668, AudioPath_c__TwoSegmentChoice);

// AudioPath_c::SegmentMove(self, position, out, current, other): the sound placed on the segment from the current node
// to the other, where the listener projects onto it; on the node when it projects behind it. Retail quirk: the
// projection is not clamped at the far end, so it can run past the other node.
void AudioPath_c__SegmentMove(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out, int32_t current, int32_t other) {
  ml::mlVec offset;
  ml::mlVec segment;
  math::mathVecSub(position, Node(self, current), &offset);
  math::mathVecSub(Node(self, other), Node(self, current), &segment);
  const float lengthSq = math::mathVecLengthSq(&segment);
  const float along = math::mathVecDot(&offset, &segment);
  const float t = along / lengthSq;
  self->other = other;
  if (t > 0.0f) {
    PlaceOnSegment(self, &segment, out, current, t);
  } else {
    PlaceOnNode(self, out, current);
  }
}
DETIP_NATIVE(sub_82A708D0, AudioPath_c__SegmentMove);

// AudioPath_c::FindCurrentSegment(self, position, out): the segments either side of the closest node (wrapping round a
// looped path) chosen between, or the one there is.
void AudioPath_c__FindCurrentSegment(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out) {
  const int32_t count = static_cast<int32_t>(msstd::vector::Size(&self->nodes));
  const int32_t current = self->closest;
  int32_t previous = current - 1;
  if (previous < 0 && self->type == kPathTypeLooped) {
    previous = count - 1;
  }
  int32_t next = current + 1;
  if (next == count) {
    next = self->type == kPathTypeLooped ? 0 : kNoPathNode;
  }
  if (previous != kNoPathNode) {
    if (next != kNoPathNode) {
      AudioPath_c__TwoSegmentChoice(self, position, out, current, previous, next);
    } else {
      AudioPath_c__SegmentMove(self, position, out, current, previous);
    }
  } else if (next != kNoPathNode) {
    AudioPath_c__SegmentMove(self, position, out, current, next);
  }
}
DETIP_NATIVE(sub_82A71060, AudioPath_c__FindCurrentSegment);

// stdext::_Unchecked_move_backward(first, last, dest) of vec3d: the range copied from the back to end at dest. The start
// of the destination.
ml::mlVec* stdext___Unchecked_move_backward_vec3dPtr(const ml::mlVec* first, const ml::mlVec* last, ml::mlVec* dest) {
  while (last != first) {
    --last;
    --dest;
    *dest = *last;
  }
  return dest;
}
DETIP_NATIVE(sub_82A710E8, stdext___Unchecked_move_backward_vec3dPtr);

// stdext::_Unchecked_uninitialized_move(first, last, dest) of vec3d: each copied to dest. The end of the destination.
ml::mlVec* stdext___Unchecked_uninitialized_move__Vector_iterator_vec3d_vec3dPtr(const ml::mlVec* first, const ml::mlVec* last, ml::mlVec* dest) {
  for (; first != last; ++first, ++dest) {
    *dest = *first;
  }
  return dest;
}
DETIP_NATIVE(sub_82A71140, stdext___Unchecked_uninitialized_move__Vector_iterator_vec3d_vec3dPtr);

// AudioPath_c::GetPosition(self, position, out): where the sound on the path goes for a listener at the position. A path
// that follows the height first moves every node to the listener's height while it is between the ends; nothing for no
// position.
void AudioPath_c__GetPosition(AudioPath_c* self, const ml::mlVec* position, ml::mlVec* out) {
  if (position == nullptr) {
    return;
  }
  if (self->behaviour == kPathBehaviourHeight || self->behaviour == kPathBehaviourVariableAndHeight) {
    self->belowLow = 0;
    self->aboveHigh = 0;
    bool between = true;
    if (self->lowValue != kNoEnd && position->y < self->lowEnd.y) {
      between = false;
      self->belowLow = 1;
    }
    if (self->highValue != kNoEnd && position->y > self->highEnd.y) {
      between = false;
      self->aboveHigh = 1;
    }
    if (between) {
      const float previous = self->centre.y;
      self->centre.y = position->y;
      for (ml::mlVec* node = self->nodes.first; node != self->nodes.last.get(); ++node) {
        const float relative = node->y - previous;
        node->y = relative + self->centre.y;
      }
    }
  }
  const int32_t closest = AudioPath_c__FindClosestNode(self, position);
  if (self->closest != closest) {
    self->closest = closest;
    self->other = kNoPathNode;
  }
  if (self->other == kNoPathNode) {
    AudioPath_c__FindCurrentSegment(self, position, out);
  } else {
    AudioPath_c__SegmentMove(self, position, out, self->closest, self->other);
  }
  AudioPath_c__DisplayDebugInfo(self, position, out);
}
DETIP_NATIVE(sub_82A71198, AudioPath_c__GetPosition);

// AudioPath_c::GetVarValue(self, position): the variable the path gives for a listener at the position. Between the
// first two nodes' values by the projection on them; or 0 to 1 from the centre to the nearest point, the end's value
// when the listener is past an end (an unset end's -2 read as -1); 0 with a warning for a path that drives no variable.
float AudioPath_c__GetVarValue(AudioPath_c* self, const ml::mlVec* position) {
  const int32_t behaviour = self->behaviour;
  if (behaviour == kPathBehaviourFirstTwoValues) {
    const ml::mlVec* first = Node(self, 0);
    const ml::mlVec* second = Node(self, 1);
    const float firstValue = self->values.first[0];
    const float secondValue = self->values.first[1];
    float value;
    if (firstValue > secondValue) {
      const float t = AudioPath_c__CalcPositionVar(self, position, second, first);
      value = secondValue + t * (firstValue - secondValue);
    } else {
      const float t = AudioPath_c__CalcPositionVar(self, position, first, second);
      value = firstValue + t * (secondValue - firstValue);
    }
    AudioPath_c__DisplayDebugInfo(self, nullptr, nullptr);
    return value;
  }
  if (behaviour < kPathBehaviourFirstTwoValues || behaviour > kPathBehaviourVariableAndHeight) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNotVariableMessage);
    return 0.0f;
  }
  ml::mlVec nearest;
  AudioPath_c__GetPosition(self, position, &nearest);
  if (self->belowLow == 0 && self->aboveHigh == 0) {
    return AudioPath_c__CalcPositionVar(self, position, &self->centre, &nearest);
  }
  float value = self->belowLow != 0 ? self->lowValue : self->highValue;
  if (value == kEndUnsetValue) {
    value = kNoEnd;
  }
  self->value = value;
  return value;
}
DETIP_NATIVE(sub_82A71328, AudioPath_c__GetVarValue);

// AudioPath_c::~AudioPath_c(self): the value and node vectors freed.
void AudioPath_c__dtor(AudioPath_c* self) {
  self->vtable = nullptr;
  msstd::vector::Tidy(&self->values);
  msstd::vector::Tidy(&self->nodes);
}
DETIP_NATIVE(sub_82A714F8, AudioPath_c__dtor);

// AudioPath_c's vector deleting destructor(self, flags), vtable slot 0x00: freed through the audio system when flags bit
// 0 is set. Returns self.
AudioPath_c* AudioPath_c__vector_deleting_dtor(AudioPath_c* self, uint32_t flags) {
  AudioPath_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A71540, AudioPath_c__vector_deleting_dtor);

// std::vector<vec3d>::reserve(self, count): new storage of the audio system's allocator for count nodes, the nodes moved
// there and the old storage freed; nothing when it already holds count. _Xlen past the largest count.
void std__vector_vec3d__reserve(audioPathNodeVector_s* self, uint32_t count) {
  if (count > kMaxPathNodes) {
    std__vector_AudioSoundSourceManager_c_ListenerInfoPtr___Xlen();
  }
  if (!(msstd::vector::Capacity(self) < count)) {
    return;
  }
  auto* storage = static_cast<ml::mlVec*>(FwAllocator::Allocate(count * static_cast<uint32_t>(sizeof(ml::mlVec))));
  stdext___Unchecked_uninitialized_move__Vector_iterator_vec3d_vec3dPtr(self->first, self->last, storage);
  const uint32_t size = msstd::vector::Size(self);
  if (self->first) {
    FwAllocator::Free(self->first.get());
  }
  self->first = storage;
  self->end = storage + count;
  self->last = storage + size;
}
DETIP_NATIVE(sub_82A71938, std__vector_vec3d__reserve);

// std::vector<vec3d>::insert(result, self, where, value): one node inserted before where. The result is the iterator to
// it. Returns result.
msstd::msVectorIterator_s<audioPathNodeVector_s>* std__vector_vec3d__insert(msstd::msVectorIterator_s<audioPathNodeVector_s>* result, audioPathNodeVector_s* self, ml::mlVec* where, const ml::mlVec* value) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  std__vector_vec3d___Insert_n(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}
DETIP_NATIVE(sub_82A71A40, std__vector_vec3d__insert);

// std::vector<vec3d>::push_back(self, value): the node appended, through insert at the end when the storage is full.
void std__vector_vec3d__push_back(audioPathNodeVector_s* self, const ml::mlVec* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioPathNodeVector_s> inserted;
  std__vector_vec3d__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A71E30, std__vector_vec3d__push_back);

// std::vector<float>::insert(result, self, where, value): one value inserted before where. The result is the iterator to
// it. Returns result.
msstd::msVectorIterator_s<audioPathValueVector_s>* std__vector_float__insert(msstd::msVectorIterator_s<audioPathValueVector_s>* result, audioPathValueVector_s* self, float* where, const float* value) {
  const uint32_t offset = msstd::vector::Size(self) != 0 ? static_cast<uint32_t>(where - self->first.get()) : 0;
  std__vector_float___Insert_n(self, where, 1, value);
  *result = {self, self->first.get() + offset};
  return result;
}
DETIP_NATIVE(sub_82A71EE8, std__vector_float__insert);

// The line sources' count on the path (+0x7C) and whether it deletes itself on its last release (+0x80), for the sound
// sources (native only).
uint32_t AudioPath_c__RefCount(const AudioPath_c* self) {
  return self->refCount;
}

void AudioPath_c__SetRefCount(AudioPath_c* self, uint32_t count) {
  self->refCount = count;
}

bool AudioPath_c__OwnsItself(const AudioPath_c* self) {
  return self->ownsItself != 0;
}

// AudioPath_c::AudioPath_c(self): an empty path on the audio system, its type and behaviour unset, no ends, no closest
// node and nobody following it. Returns self.
AudioPath_c* AudioPath_c__AudioPath_c(AudioPath_c* self) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  self->type = -1;
  self->behaviour = -1;
  self->nodes.first = nullptr;
  self->nodes.last = nullptr;
  self->nodes.end = nullptr;
  self->values.first = nullptr;
  self->values.last = nullptr;
  self->values.end = nullptr;
  self->value = 0.0f;
  self->lowValue = kNoEnd;
  self->other = kNoPathNode;
  self->highValue = kNoEnd;
  self->closest = kNoPathNode;
  self->belowLow = 0;
  self->aboveHigh = 0;
  self->refCount = 0;
  self->ownsItself = 0;
  math::mathVecSet(&self->sum, 0.0f, 0.0f, 0.0f);
  math::mathVecSet(&self->centre, 0.0f, 0.0f, 0.0f);
  math::mathVecSet(&self->lowEnd, 0.0f, 0.0f, 0.0f);
  math::mathVecSet(&self->highEnd, 0.0f, 0.0f, 0.0f);
  return self;
}
DETIP_NATIVE(sub_82A71FC8, AudioPath_c__AudioPath_c);

// std::vector<float>::push_back(self, value): the value appended, through insert at the end when the storage is full.
void std__vector_float__push_back(audioPathValueVector_s* self, const float* value) {
  if (self->first && msstd::vector::Size(self) < msstd::vector::Capacity(self)) {
    *self->last = *value;
    ++self->last;
    return;
  }
  msstd::msVectorIterator_s<audioPathValueVector_s> inserted;
  std__vector_float__insert(&inserted, self, self->last, value);
}
DETIP_NATIVE(sub_82A720C0, std__vector_float__push_back);

// AudioPath_c::Init(self, nodes, count, type, behaviour, ends): the path built from count points (each a position and
// its value, the position added to the sum) and, when given, its two ends sorted by height. False, with a message at
// the info level (as the original reports these), for no points or fewer than two.
bool AudioPath_c__Init(AudioPath_c* self, const audioPathPoint_s* nodes, int32_t count, int32_t type, int32_t behaviour, const audioPathEnd_s* ends) {
  if (nodes == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kInfoLevel, kNullNodesMessage);
    return false;
  }
  if (count < 2) {
    AudioSystem_c__AudioSystemError(self->system, kInfoLevel, kTooFewNodesMessage);
    return false;
  }
  std__vector_vec3d__reserve(&self->nodes, static_cast<uint32_t>(count));
  self->type = type;
  self->behaviour = behaviour;
  for (int32_t left = count; left > 0; --left, ++nodes) {
    std__vector_vec3d__push_back(&self->nodes, &nodes->position);
    std__vector_float__push_back(&self->values, &nodes->value);
    math::mathVecAdd(&nodes->position, &self->sum, &self->sum);
  }
  UpdateCentre(self);
  if (ends != nullptr) {
    const bool swapped = ends[0].position.y > ends[1].position.y;
    const audioPathEnd_s* low = swapped ? &ends[1] : &ends[0];
    const audioPathEnd_s* high = swapped ? &ends[0] : &ends[1];
    self->lowEnd = low->position;
    self->highEnd = high->position;
    self->lowValue = EndValue(low->type);
    self->highValue = EndValue(high->type);
  }
  return true;
}
DETIP_NATIVE(sub_82A72160, AudioPath_c__Init);

// AudioPath_c::AddNode(self, node, value): one more node on the end of the path, and the centre moved to suit.
void AudioPath_c__AddNode(AudioPath_c* self, const ml::mlVec* node, float value) {
  std__vector_vec3d__push_back(&self->nodes, node);
  std__vector_float__push_back(&self->values, &value);
  math::mathVecAdd(node, &self->sum, &self->sum);
  UpdateCentre(self);
}
DETIP_NATIVE(sub_82A72380, AudioPath_c__AddNode);

// std::vector<float>::_Insert_n(self, where, count, value): count copies of the value inserted before where.
void std__vector_float___Insert_n(audioPathValueVector_s* self, float* where, uint32_t count, const float* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxPathValues);
}
DETIP_NATIVE(sub_82A71B20, std__vector_float___Insert_n);

// std::vector<vec3d>::_Insert_n(self, where, count, value): count copies of the node inserted before where.
void std__vector_vec3d___Insert_n(audioPathNodeVector_s* self, ml::mlVec* where, uint32_t count, const ml::mlVec* value) {
  msstd::vector::InsertN(self, where, count, *value, kMaxPathNodes);
}
DETIP_NATIVE(sub_82A715A8, std__vector_vec3d___Insert_n);

namespace {

constexpr float kTextScale = 0.6f;    // 0x82B9CD0C, the audio system's debug text scale
constexpr float kNodeRadius = 15.0f;  // 0x8200840C
constexpr float kOutRadius = 10.0f;   // 0x820363D8

constexpr const char* kNodeLabelFormat = "Node ID: %d";                // 0x8209D440
constexpr const char* kCentroidLabelFormat = "Centroid\nVar value: %f";  // 0x8209D428
constexpr uint32_t kLabelBytes = 1024;

struct Colour {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  uint8_t alpha;
};

constexpr Colour kNodeColour = {255, 255, 255, 128};
constexpr Colour kSegmentColour = {0, 0, 255, 255};
constexpr Colour kLabelColour = {0, 255, 0, 255};
constexpr Colour kOutColour = {0, 0, 144, 255};
constexpr Colour kListenerColour = {255, 0, 255, 255};

// The path's debug draw record and label text, handed to the game's draw callbacks. Like the original's record in its
// frame, each draw changes only the fields it sets.
class PathDisplay {
 public:
  explicit PathDisplay(AudioPath_c* path) : path_(path) {}

  // A sphere of the radius round a point.
  void Sphere(const ml::mlVec* point, float radius, Colour colour) {
    draw_.radius = radius;
    SetColour(colour);
    draw_.point = *point;
    draw_.kind = kPathDrawSphere;
    AudioSystem_c__DrawDebugShape(path_->system, &draw_);
  }

  // A line from `from` to `to`.
  void Line(const ml::mlVec* from, const ml::mlVec* to, Colour colour) {
    SetColour(colour);
    draw_.point = *from;
    draw_.lineEnd = *to;
    draw_.kind = kPathDrawLine;
    AudioSystem_c__DrawDebugShape(path_->system, &draw_);
  }

  // A line from a node to the listener's position, a unit lower.
  void LineToListener(const ml::mlVec* from, const ml::mlVec* listener, Colour colour) {
    SetColour(colour);
    draw_.point = *from;
    draw_.lineEnd = *listener;
    draw_.lineEnd.y = listener->y - 1.0f;
    draw_.kind = kPathDrawLine;
    AudioSystem_c__DrawDebugShape(path_->system, &draw_);
  }

  // A node's index as a label at its position.
  void NodeLabel(const ml::mlVec* point, int32_t index) {
    PlaceLabel(point);
    std::snprintf(label_, kLabelBytes, kNodeLabelFormat, index);
    DrawLabel();
  }

  // The path's variable as the centre's label.
  void CentreLabel(const ml::mlVec* point, float value) {
    PlaceLabel(point);
    std::snprintf(label_, kLabelBytes, kCentroidLabelFormat, static_cast<double>(value));
    DrawLabel();
  }

 private:
  void PlaceLabel(const ml::mlVec* point) {
    draw_.textScale = kTextScale;
    SetColour(kLabelColour);
    draw_.point = *point;
  }

  void DrawLabel() {
    draw_.text = label_;
    AudioSystem_c__DrawDebugText(path_->system, &draw_);
  }

  void SetColour(Colour colour) {
    draw_.colour[0] = colour.red;
    draw_.colour[1] = colour.green;
    draw_.colour[2] = colour.blue;
    draw_.colour[3] = colour.alpha;
  }

  AudioPath_c* path_;
  audioPathDebugDraw_s draw_ = {};
  char label_[kLabelBytes] = {};
};

}  // namespace

// AudioPath_c::DisplayDebugInfo(self, position, out): while the path display is on, each node drawn as a sphere with its
// index, each segment as a line (and the closing one of a looped path), the centre as a sphere labelled with the path's
// variable, the sound's position as a sphere for a path that drives a variable, and a line from the node closest to the
// listener to the listener, a unit lower.
void AudioPath_c__DisplayDebugInfo(AudioPath_c* self, const ml::mlVec* position, const ml::mlVec* out) {
  if (!AudioDebugShowPaths()) {
    return;
  }
  PathDisplay display(self);
  const uint32_t count = msstd::vector::Size(&self->nodes);
  const int32_t last = static_cast<int32_t>(count) - 1;

  for (int32_t i = 0; i < last; ++i) {
    display.Sphere(Node(self, i), kNodeRadius, kNodeColour);
    display.Line(Node(self, i), Node(self, i + 1), kSegmentColour);
    display.NodeLabel(Node(self, i), i);
  }

  if (self->type == kPathTypeLooped) {
    display.Line(Node(self, 0), Node(self, static_cast<int32_t>(count) - 1), kSegmentColour);
  }

  display.Sphere(Node(self, last), kNodeRadius, kNodeColour);
  display.NodeLabel(Node(self, last), last);

  display.Sphere(&self->centre, kNodeRadius, kNodeColour);
  display.CentreLabel(&self->centre, self->value);

  if (self->behaviour != 0 && self->behaviour != kPathBehaviourHeight && out != nullptr) {
    display.Sphere(out, kOutRadius, kOutColour);
  }

  if (position != nullptr && self->closest != kNoPathNode) {
    display.LineToListener(Node(self, self->closest), position, kListenerColour);
  }
}
DETIP_NATIVE(sub_82A70A50, AudioPath_c__DisplayDebugInfo);

}  // namespace detip::native::fwaudio
