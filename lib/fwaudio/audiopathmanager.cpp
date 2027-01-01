// audiopathmanager, native (stage 1 lib/fwaudio/audiopathmanager.cpp): AudioPathManager_c, each workspace's audio paths
// (the lines AudioSoundSource3DLine_c sources follow: rivers, fences) in a std::map from id to AudioPath_c, and the
// project's description of them: per path a node group (a map of node id to node), a link group (a vector of links
// joining two node ids) and a limiter (the path's two ends). CreateAvailablePaths orders each group's nodes along its
// links (ProcessPath), makes the path from them, then frees the nodes, links and limiters.
//
// The linker also placed here the workspace lookups of the listener and path managers, the start map ProcessPath uses
// (std::map<int, vector const_iterator> on operator new) and copies of the int keyed word maps' library code, folded
// for every such map in fwaudio: each is a marked function on the shared code of fwaudio_std.h, taking the word map
// type of listener_types.h. The manager's own maps are typed and use the shared code directly.
//
// The file's twelve OVERDRIVEFX initializers are in fwaudio_overdrive_limits.cpp.

#include "core/native.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/path.h"

namespace detip::native::fwaudio {

namespace {

constexpr const char* kNoListenerWorkspaceMessage = "AudioListenerManager_c::GetManager : workspace with ID %d not found!";                       // 0x820958C0
constexpr const char* kNoPathWorkspaceMessage = "AudioPathManager_c::GetManager : workspace with ID %d not found!";                               // 0x8209A230
constexpr const char* kNoPathMessage = "AudioPathManager_c::GetAudioPath - Could not find the path with ID: %d.";                                  // 0x8209A278
constexpr const char* kPathExistsMessage = "AudioPathManager_c::CreateAudioPath - Another path with ID %d aready exists.";                         // 0x8209A480
constexpr const char* kNoPathToDestroyMessage = "AudioPathManager_c::DestroyAudioPath - Could not find an audio path with ID %d.";                // 0x8209A408
constexpr const char* kNullPathVariableMessage = "AudioPathManager_c::GetVariableValue - Audio path pointer cannot be NULL.";                     // 0x8209A3B8
constexpr const char* kNoPathVariableMessage = "AudioPathManager_c::GetVariableValue - Could not find an audio path with ID %d.";                 // 0x8209A368
constexpr const char* kNullPathNodeMessage = "AudioPathManager_c::AddAudioNodeSimple - Audio path pointer cannot be NULL.";                       // 0x8209A318
constexpr const char* kNoPathNodeMessage = "AudioPathManager_c::AddAudioNodeSimple - Could not find an audio path with ID %d.";                   // 0x8209A2C0
constexpr const char* kInvalidNodeMessage = "AudioPathManager_c::ProcessPath - Cannot create path because the node info is invalid.";             // 0x8209A4D0
constexpr const char* kIncompatibleMessage = "AudioPathManager_c::ProcessPath - Cannot create path with %d nodes and %d links (incompatible numbers).";  // 0x8209A528
constexpr const char* kInvalidLinkMessage = "AudioPathManager_c::ProcessPath - Cannot create path because the link info is invalid.";             // 0x8209A590
constexpr const char* kNullNodeGroupMessage = "AudioPathManager_c::CreateAvailablePaths - NodeInfoMap pointer cannot be NULL.";                   // 0x8209A5E8
constexpr const char* kNullLinkGroupMessage = "AudioPathManager_c::CreateAvailablePaths - LinkInfoVector pointer cannot be NULL.";                // 0x8209A638
constexpr const char* kNoLinkGroupMessage = "AudioPathManager_c::CreateAvailablePaths - Could not find corresponding link group for node group %d.";  // 0x8209A690

// The largest counts operator new[] is asked for as they are; past them it is asked for 0xFFFFFFFF bytes.
constexpr uint32_t kMaxOrderCount = 0x3FFFFFFF;  // node ids
constexpr uint32_t kMaxPointCount = 0x0FFFFFFF;  // points
constexpr uint32_t kTooMany = 0xFFFFFFFFu;

// The workspace of the id; with a warning, workspace 0 for an unknown id.
AudioWorkspace_c* WorkspaceOf(uint32_t workspace, const char* message) {
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), workspace);
  if (found == nullptr) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, message, static_cast<int32_t>(workspace));
    found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), 0);
  }
  return found;
}

// The node of the key in a map, null at the end.
template <typename Map>
typename Map::Node* FindNode(Map* map, int32_t key) {
  typename Map::Node* node = msstd::tree::Find(map, key);
  return node == map->head.get() ? nullptr : node;
}

// The value of a key in a manager's map, or for a missing key a new value from make() entered under the key (an out of
// memory report when it could not be made, and null).
template <typename Map, typename Make>
auto FindOrMake(AudioPathManager_c* self, Map* map, int32_t key, Make make) -> decltype(make()) {
  if (typename Map::Node* node = FindNode(map, key)) {
    return node->value;
  }
  auto* made = make();
  if (made == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return nullptr;
  }
  *msstd::tree::Index(map, key) = made;
  return made;
}

// Every node of a map visited in order, each erased after the walk has stepped past it.
template <typename Map, typename Visit>
void EraseEach(Map* map, Visit visit) {
  typename Map::Node* node = map->head->left;
  while (node != map->head.get()) {
    visit(node);
    typename Map::Node* erased = node;
    node = msstd::tree::Next(node);
    msstd::tree::EraseNode(map, erased);
  }
}

}  // namespace

// std::_Tree::_Buynode(map, left, parent, right, value, colour) of the int keyed word maps: a node of the system's
// allocator holding a copy of the pair.
audioIntWordNode_s* std___Tree_std__Tmap_traits_int_AudioSubmixVoice_c____Buynode(audioIntWordMap_s* map, audioIntWordNode_s* left, audioIntWordNode_s* parent, audioIntWordNode_s* right, const audioPathWordPair_s* value, uint8_t colour) {
  (void)map;
  return msstd::tree::BuyNode<audioIntWordMap_s>(left, parent, right, value->key, value->value, colour);
}
DETIP_NATIVE(sub_82A4AE38, std___Tree_std__Tmap_traits_int_AudioSubmixVoice_c____Buynode);

// AudioListenerManager_i's scalar deleting destructor(self, flags): freed with the game's operator delete when flags bit
// 0 is set. Returns self.
AudioListenerManager_c* AudioListenerManager_i__scalar_deleting_dtor(AudioListenerManager_c* self, uint32_t flags) {
  self->vtable = nullptr;
  if ((flags & 1) != 0) {
    native::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A50740, AudioListenerManager_i__scalar_deleting_dtor);

// AudioListenerManager_c::GetManager(workspace): the workspace's listener manager (workspace 0's, with a warning, for an
// unknown id).
AudioListenerManager_c* AudioListenerManager_c__GetManager(uint32_t workspace) {
  return WorkspaceOf(workspace, kNoListenerWorkspaceMessage)->listeners;
}
DETIP_NATIVE(sub_82A50788, AudioListenerManager_c__GetManager);

// AudioPathManager_c::GetManager(workspace): the workspace's path manager (workspace 0's, with a warning, for an unknown
// id).
AudioPathManager_c* AudioPathManager_c__GetManager(uint32_t workspace) {
  return WorkspaceOf(workspace, kNoPathWorkspaceMessage)->paths;
}
DETIP_NATIVE(sub_82A636B0, AudioPathManager_c__GetManager);

// std::_Tree::_Rrotate(map, node) of the start map.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Rrotate(audioPathStartMap_s* map, audioPathStartNode_s* node) {
  msstd::tree::RotateRight(map, node);
}
DETIP_NATIVE(sub_82A63720, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Rrotate);

// std::_Tree::const_iterator::_Dec(it) of the start map.
void std__Tree_int_AudioListener_cPtr__const_iterator___Dec(audioPathStartIterator_s* it) {
  it->node = msstd::tree::Previous(it->node);
}
DETIP_NATIVE(sub_82A637E8, std__Tree_int_AudioListener_cPtr__const_iterator___Dec);

// std::_Allocate(count): count start map nodes from the game's operator new; bad_alloc raised when the guest's bytes
// would pass 4 GB.
audioPathStartNode_s* std__Allocate__Tree_nod_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__Node(uint32_t count) {
  if (count != 0 && 0xFFFFFFFFu / count < kPathStartNodeGuestBytes) {
    msstd::msException_s error;
    error.text = nullptr;
    error.vtable = msstd::BadAllocFuncs();
    msstd::stdext__exception___Raise(&error);
  }
  return static_cast<audioPathStartNode_s*>(native::Allocate(count * sizeof(audioPathStartNode_s)));
}
DETIP_NATIVE(sub_82A638A0, std__Allocate__Tree_nod_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__Node);

// std::_Tree::_Lbound(map, key) of the int keyed word maps: the first node whose key is not below the key, the head when
// none.
audioIntWordNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lbound(const audioIntWordMap_s* map, const int32_t* key) {
  return msstd::tree::LowerBound(map, *key);
}
DETIP_NATIVE(sub_82A63980, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lbound);

// std::_Tree::_Lbound(map, key) of the start map.
audioPathStartNode_s* std__Tree_int_LinkInfo___Lbound(const audioPathStartMap_s* map, const int32_t* key) {
  return msstd::tree::LowerBound(map, *key);
}
DETIP_NATIVE(sub_82A639D8, std__Tree_int_LinkInfo___Lbound);

// std::_Tree::const_iterator::_Inc(it) of the start map.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__const_iterator___Inc(audioPathStartIterator_s* it) {
  it->node = msstd::tree::Next(it->node);
}
DETIP_NATIVE(sub_82A63A30, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__const_iterator___Inc);

// std::_Tree::_Lrotate(map, node) of the start map.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lrotate(audioPathStartMap_s* map, audioPathStartNode_s* node) {
  msstd::tree::RotateLeft(map, node);
}
DETIP_NATIVE(sub_82A63B80, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lrotate);

// std::_Tree::lower_bound(result, map, key) of the int keyed word maps. Returns result.
audioIntWordIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__lower_bound(audioIntWordIterator_s* result, audioIntWordMap_s* map, const int32_t* key) {
  *result = {map, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Lbound(map, key)};
  return result;
}
DETIP_NATIVE(sub_82A63BE8, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__lower_bound);

// std::_Tree::lower_bound(result, map, key) of the start map. Returns result.
audioPathStartIterator_s* std__Tree_int_LinkInfo__lower_bound(audioPathStartIterator_s* result, audioPathStartMap_s* map, const int32_t* key) {
  *result = {map, std__Tree_int_LinkInfo___Lbound(map, key)};
  return result;
}
DETIP_NATIVE(sub_82A63C48, std__Tree_int_LinkInfo__lower_bound);

// std::_Tree::_Buynode() of the start map: its head, a black node with null links. Retail quirk: the node is not tested
// for null before its links and colour are stored.
audioPathStartNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode() {
  audioPathStartNode_s* node = std__Allocate__Tree_nod_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__Node(1);
  node->left = nullptr;
  node->parent = nullptr;
  node->right = nullptr;
  node->isNil = 0;
  node->colour = msstd::kBlack;
  return node;
}
DETIP_NATIVE(sub_82A63D00, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode);

// std::_Tree::_Buynode(map, left, parent, right, value, colour) of the start map: a node holding a copy of the pair.
audioPathStartNode_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode_node_it_char(audioPathStartMap_s* map, audioPathStartNode_s* left, audioPathStartNode_s* parent, audioPathStartNode_s* right, const audioPathStartPair_s* value, uint8_t colour) {
  (void)map;
  audioPathStartNode_s* node = std__Allocate__Tree_nod_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__Node(1);
  if (node != nullptr) {
    node->left = left;
    node->parent = parent;
    node->right = right;
    node->key = value->key;
    node->value = value->link;
    node->colour = colour;
    node->isNil = 0;
  }
  return node;
}
DETIP_NATIVE(sub_82A63D60, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode_node_it_char);

// std::_Tree::_Erase(map, node) of the start map: the subtree freed with the game's operator delete, right branches
// first.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Erase(audioPathStartMap_s* map, audioPathStartNode_s* node) {
  msstd::tree::EraseSubtree(map, node);
}
DETIP_NATIVE(sub_82A63DD0, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Erase);

// std::_Tree::_Init(map) of the start map: an empty map, its head linked to itself.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Init(audioPathStartMap_s* map) {
  audioPathStartNode_s* head = std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Buynode();
  map->head = head;
  head->isNil = 1;
  map->head->parent = map->head;
  map->head->left = map->head;
  map->head->right = map->head;
  map->size = 0;
}
DETIP_NATIVE(sub_82A63EC8, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Init);

// std::_Tree::clear(map) of the start map: every node freed and the head linked to itself.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__clear(audioPathStartMap_s* map) {
  msstd::tree::Clear(map);
}
DETIP_NATIVE(sub_82A63F20, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__clear);

// AudioPathManager_c::GetAudioPath(self, id): the path of the id, null (with a warning) for none.
AudioPath_c* AudioPathManager_c__GetAudioPath(AudioPathManager_c* self, int32_t id) {
  audioPathMap_s::Node* node = FindNode(&self->paths, id);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNoPathMessage, id);
    return nullptr;
  }
  return node->value;
}
DETIP_NATIVE(sub_82A64010, AudioPathManager_c__GetAudioPath);

// std::_Tree::_Tidy(map) of the int keyed word maps: every node erased and the head freed through the system's
// allocator.
void std__Tree_uint_int___Tidy(audioIntWordMap_s* map) {
  msstd::tree::Destroy(map);
}
DETIP_NATIVE(sub_82A64F10, std__Tree_uint_int___Tidy);

// std::_Tree::_Tidy(map) of the start map: every node erased and the head freed with the game's operator delete.
void std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Tidy(audioPathStartMap_s* map) {
  msstd::tree::Destroy(map);
}
DETIP_NATIVE(sub_82A653A8, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Tidy);

// AudioPathManager_c::~AudioPathManager_c(self): every path destroyed, then the four maps freed, last first. (The node
// groups, link groups and limiters left in their maps are not freed.)
void AudioPathManager_c__dtor(AudioPathManager_c* self) {
  self->vtable = nullptr;
  AudioPathManager_c__DestroyAllAudioPaths(self);
  msstd::tree::Destroy(&self->limiters);
  msstd::tree::Destroy(&self->linkGroups);
  msstd::tree::Destroy(&self->nodeGroups);
  msstd::tree::Destroy(&self->paths);
  self->vtable = nullptr;
}
DETIP_NATIVE(sub_82A65410, AudioPathManager_c__dtor);

// AudioPathManager_c::AudioPathManager_c(self, workspace): four empty maps on the audio system. Returns self.
AudioPathManager_c* AudioPathManager_c__AudioPathManager_c(AudioPathManager_c* self, AudioWorkspace_c* workspace) {
  self->vtable = nullptr;
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  msstd::tree::Construct(&self->paths);
  msstd::tree::Construct(&self->nodeGroups);
  msstd::tree::Construct(&self->linkGroups);
  msstd::tree::Construct(&self->limiters);
  return self;
}
DETIP_NATIVE(sub_82A65568, AudioPathManager_c__AudioPathManager_c);

// AudioPathManager_c's scalar deleting destructor(self, flags), vtable slot 0x24: freed through the audio system when
// flags bit 0 is set. Returns self.
AudioPathManager_c* AudioPathManager_c__scalar_deleting_dtor(AudioPathManager_c* self, uint32_t flags) {
  AudioPathManager_c__dtor(self);
  if ((flags & 1) != 0 && self != nullptr) {
    FwAllocator::Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A655D8, AudioPathManager_c__scalar_deleting_dtor);

// The manager's size, for the workspace to allocate one (native only).
uint32_t AudioPathManager_c__SizeOf() {
  return sizeof(AudioPathManager_c);
}

// AudioPathManager_c::CreateAudioPath(self, id, type, behaviour, points, count, limiter), vtable slot 0x00: a new path
// under the id, built from its points (and the limiter's ends) when given, else only given its type and behaviour.
// Whether it was made: an id in use is reported at the info level (as the original does), a path that cannot be
// allocated as out of memory.
bool AudioPathManager_c__CreateAudioPath(AudioPathManager_c* self, int32_t id, int32_t type, int32_t behaviour, const audioPathPoint_s* points, int32_t count, const AudioPathLimiter_s* limiter) {
  if (FindNode(&self->paths, id) != nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kInfoLevel, kPathExistsMessage, id);
    return false;
  }
  auto* path = static_cast<AudioPath_c*>(AudioWavebank_c__operator_new(sizeof(AudioPath_c)));
  if (path != nullptr) {
    path = AudioPath_c__AudioPath_c(path);
  }
  if (path == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return false;
  }
  if (points != nullptr) {
    AudioPath_c__Init(path, points, count, type, behaviour, limiter != nullptr ? limiter->ends : nullptr);
  } else {
    AudioPath_c__SetType(path, type);
    AudioPath_c__SetBehaviour(path, behaviour);
  }
  *msstd::tree::Index(&self->paths, id) = path;
  return true;
}
DETIP_NATIVE(sub_82A65640, AudioPathManager_c__CreateAudioPath);

// AudioPathManager_c::DestroyAudioPath(self, id), vtable slot 0x04: the path deleted, or left to delete itself when line
// sources still follow it, and its entry erased. An unknown id is a warning.
void AudioPathManager_c__DestroyAudioPath(AudioPathManager_c* self, int32_t id) {
  audioPathMap_s::Node* node = FindNode(&self->paths, id);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNoPathToDestroyMessage, id);
    return;
  }
  AudioPath_c* path = node->value;
  if (path->refCount == 0) {
    AudioPath_c__vector_deleting_dtor(path, 1);
  } else {
    path->ownsItself = 1;
  }
  msstd::tree::EraseNode(&self->paths, node);
}
DETIP_NATIVE(sub_82A64D70, AudioPathManager_c__DestroyAudioPath);

// AudioPathManager_c::DestroyAllAudioPaths(self), vtable slot 0x1C: every path deleted (followed or not) and erased.
void AudioPathManager_c__DestroyAllAudioPaths(AudioPathManager_c* self) {
  EraseEach(&self->paths, [](audioPathMap_s::Node* node) {
    if (AudioPath_c* path = node->value) {
      AudioPath_c__vector_deleting_dtor(path, 1);
    }
  });
}
DETIP_NATIVE(sub_82A64E48, AudioPathManager_c__DestroyAllAudioPaths);

// AudioPathManager_c::GetVariableValue(self, id, position), vtable slot 0x20: the variable the path of the id gives for
// a listener at the position; 0 with a warning for an unknown id or a null path.
float AudioPathManager_c__GetVariableValue(AudioPathManager_c* self, int32_t id, const ml::mlVec* position) {
  audioPathMap_s::Node* node = FindNode(&self->paths, id);
  if (node == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNoPathVariableMessage, id);
    return 0.0f;
  }
  AudioPath_c* path = node->value;
  if (path == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullPathVariableMessage);
    return 0.0f;
  }
  return AudioPath_c__GetVarValue(path, position);
}
DETIP_NATIVE(sub_82A64188, AudioPathManager_c__GetVariableValue);

// AudioPathManager_c::AddAudioNodeSimple(self, id, node, value), vtable slot 0x08: one more node on the end of the path
// of the id; a warning for an unknown id or a null path.
void AudioPathManager_c__AddAudioNodeSimple(AudioPathManager_c* self, int32_t id, const ml::mlVec* node, float value) {
  audioPathMap_s::Node* entry = FindNode(&self->paths, id);
  if (entry == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNoPathNodeMessage, id);
    return;
  }
  AudioPath_c* path = entry->value;
  if (path == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullPathNodeMessage);
    return;
  }
  AudioPath_c__AddNode(path, node, value);
}
DETIP_NATIVE(sub_82A640B0, AudioPathManager_c__AddAudioNodeSimple);

// AudioPathManager_c::AddAudioNode(self, position, behaviour, unused, nodeId, pathId, value), vtable slot 0x0C: a node
// (its position, the path's behaviour and its value) entered under the node id in the path's node group, the group
// made on the path's first node. (The unused argument is dropped natively.)
void AudioPathManager_c__AddAudioNode(AudioPathManager_c* self, const ml::mlVec* position, int32_t behaviour, int32_t nodeId, int32_t pathId, float value) {
  audioPathNodeInfoMap_s* nodes = FindOrMake(self, &self->nodeGroups, pathId, [] {
    auto* group = static_cast<audioPathNodeInfoMap_s*>(native::Allocate(sizeof(audioPathNodeInfoMap_s)));
    if (group != nullptr) {
      msstd::tree::Construct(group);
    }
    return group;
  });
  if (nodes == nullptr) {
    return;
  }
  auto* made = static_cast<AudioPathNodeInfo_s*>(native::Allocate(sizeof(AudioPathNodeInfo_s)));
  if (made == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  made->behaviour = behaviour;
  made->position = *position;
  made->value = value;
  *msstd::tree::Index(nodes, nodeId) = made;
}
DETIP_NATIVE(sub_82A65760, AudioPathManager_c__AddAudioNode);

// AudioPathManager_c::AddAudioLink(self, id, from, to), vtable slot 0x10: a link joining two node ids appended to the
// path's link group, the group made on the path's first link.
void AudioPathManager_c__AddAudioLink(AudioPathManager_c* self, int32_t id, int32_t from, int32_t to) {
  audioPathLinkVector_s* links = FindOrMake(self, &self->linkGroups, id, [] {
    auto* group = static_cast<audioPathLinkVector_s*>(native::Allocate(sizeof(audioPathLinkVector_s)));
    if (group != nullptr) {
      group->first = nullptr;
      group->last = nullptr;
      group->end = nullptr;
    }
    return group;
  });
  if (links == nullptr) {
    return;
  }
  auto* link = static_cast<AudioPathLinkInfo_s*>(native::Allocate(sizeof(AudioPathLinkInfo_s)));
  if (link == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  link->from = from;
  link->to = to;
  const Ptr<AudioPathLinkInfo_s> element = link;
  msstd::vector::PushBack(links, element, kMaxVectorWords);
}
DETIP_NATIVE(sub_82A65898, AudioPathManager_c__AddAudioLink);

// AudioPathManager_c::AddAudioPathLimiter(self, position, type, unused, id), vtable slot 0x14: the path's limiter made
// with its first end, or given its second. (The unused argument is dropped natively.) Retail quirk: a new limiter's
// second position is left as the allocator gave it until the second end comes.
void AudioPathManager_c__AddAudioPathLimiter(AudioPathManager_c* self, const ml::mlVec* position, int32_t type, int32_t id) {
  if (audioPathLimiterMap_s::Node* node = FindNode(&self->limiters, id)) {
    AudioPathLimiter_s* limiter = node->value;
    limiter->ends[1].position = *position;
    limiter->ends[1].type = type;
    return;
  }
  auto* limiter = static_cast<AudioPathLimiter_s*>(native::Allocate(sizeof(AudioPathLimiter_s)));
  if (limiter == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return;
  }
  limiter->ends[0].position = *position;
  limiter->ends[0].type = type;
  limiter->ends[1].type = -1;
  *msstd::tree::Index(&self->limiters, id) = limiter;
}
DETIP_NATIVE(sub_82A659B0, AudioPathManager_c__AddAudioPathLimiter);

// std::map<int, T*>::operator[](map, key) of the int keyed word maps: the value of the key, a null one entered first
// when it is missing.
Ptr<void>* std__map_int_AudioPathManager_c_NodeInfoPtr__operator_index(audioIntWordMap_s* map, const int32_t* key) {
  return msstd::tree::Index(map, *key);
}
DETIP_NATIVE(sub_82A51720, std__map_int_AudioPathManager_c_NodeInfoPtr__operator_index);

// std::_Tree::find(result, map, key) of the start map: the node of the key, the end when none. Returns result.
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__find(audioPathStartIterator_s* result, audioPathStartMap_s* map, const int32_t* key) {
  audioPathStartIterator_s bound;
  std__Tree_int_LinkInfo__lower_bound(&bound, map, key);
  if (bound.node == map->head.get() || *key < bound.node->key) {
    *result = {map, map->head};
  } else {
    *result = bound;
  }
  return result;
}
DETIP_NATIVE(sub_82A63E30, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__find);

// std::_Tree::erase(result, map, where) of the int keyed word maps: the node unlinked and freed through the system's
// allocator; result is the iterator after it. Returns result.
audioIntWordIterator_s* std__Tree_int_AudioCluster_cPtr__erase(audioIntWordIterator_s* result, audioIntWordMap_s* map, audioIntWordIterator_s where) {
  *result = {map, msstd::tree::EraseNode(map, where.node)};
  return result;
}
DETIP_NATIVE(sub_82A64268, std__Tree_int_AudioCluster_cPtr__erase);

// std::_Tree::erase(result, map, first, last) of the int keyed word maps: [first, last) erased one node at a time, or
// the whole map cleared when the range is all of it. Returns result.
audioIntWordIterator_s* std__Tree_uint_int__erase(audioIntWordIterator_s* result, audioIntWordMap_s* map, audioIntWordIterator_s first, audioIntWordIterator_s last) {
  *result = {map, msstd::tree::EraseRange(map, first.node, last.node)};
  return result;
}
DETIP_NATIVE(sub_82A64670, std__Tree_uint_int__erase);

// std::_Tree::_Insert(result, map, addLeft, where, value) of the start map: a node for a copy of the pair linked in at
// where. Returns result.
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Insert(audioPathStartIterator_s* result, audioPathStartMap_s* map, bool addLeft, audioPathStartNode_s* where, const audioPathStartPair_s* value) {
  if (map->size >= kMaxPathStarts) {
    msstd::RaiseLengthError(msstd::kMapTooLongText);
  }
  *result = {map, msstd::tree::InsertNode(map, addLeft, where, value->key, value->link)};
  return result;
}
DETIP_NATIVE(sub_82A64750, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Insert);

// std::_Tree::erase(result, map, where) of the start map: the node unlinked and freed with the game's operator delete;
// result is the iterator after it. Returns result.
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s where) {
  *result = {map, msstd::tree::EraseNode(map, where.node)};
  return result;
}
DETIP_NATIVE(sub_82A64978, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it);

// std::_Tree::insert(result, map, value) of the start map: the pair inserted unless its key is there; result is the
// iterator to the key's node and whether it was inserted. Returns result.
audioPathStartInsertResult_s* std__Tree_int_AudioCluster_cPtr__insert_value(audioPathStartInsertResult_s* result, audioPathStartMap_s* map, const audioPathStartPair_s* value) {
  *result = msstd::tree::InsertUnique(map, value->key, value->link);
  return result;
}
DETIP_NATIVE(sub_82A64F88, std__Tree_int_AudioCluster_cPtr__insert_value);

// std::_Tree::erase(result, map, first, last) of the start map. Returns result.
audioPathStartIterator_s* std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it_it(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s first, audioPathStartIterator_s last) {
  *result = {map, msstd::tree::EraseRange(map, first.node, last.node)};
  return result;
}
DETIP_NATIVE(sub_82A650A0, std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__erase_it_it);

// std::_Tree::insert(result, map, where, value) of the start map: the pair linked in right at the hint when it belongs
// there (before the first node, after the last, or just before or after the hint's node), else by the plain insert.
// result is the iterator to the key's node. Returns result.
audioPathStartIterator_s* std__Tree_int_AudioCluster_cPtr__insert_it_value(audioPathStartIterator_s* result, audioPathStartMap_s* map, audioPathStartIterator_s where, const audioPathStartPair_s* value) {
  audioPathStartNode_s* head = map->head;
  const int32_t key = value->key;
  const auto insertAt = [&](bool addLeft, audioPathStartNode_s* node) { return std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Insert(result, map, addLeft, node, value); };
  // Linked in between two neighbours: right of left when left has no right child, else left of right.
  const auto insertBetween = [&](audioPathStartNode_s* left, audioPathStartNode_s* right) { return msstd::tree::IsNil(left->right.get()) ? insertAt(false, left) : insertAt(true, right); };

  if (map->size == 0) {
    return insertAt(true, head);
  }
  audioPathStartNode_s* node = where.node;
  if (node == head->left.get()) {
    // Before the first node.
    if (key < node->key) {
      return insertAt(true, node);
    }
  } else if (node == head) {
    // After the last node.
    audioPathStartNode_s* last = head->right;
    if (last->key < key) {
      return insertAt(false, last);
    }
  } else {
    // Just before the hint.
    if (key < node->key) {
      audioPathStartIterator_s previous = {map, node};
      std__Tree_int_AudioListener_cPtr__const_iterator___Dec(&previous);
      if (previous.node->key < key) {
        return insertBetween(previous.node, node);
      }
    }
    // Just after the hint.
    if (node->key < key) {
      audioPathStartIterator_s next = {map, node};
      std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__const_iterator___Inc(&next);
      if (next.node == head || key < next.node->key) {
        return insertBetween(node, next.node);
      }
    }
  }
  audioPathStartInsertResult_s inserted;
  std__Tree_int_AudioCluster_cPtr__insert_value(&inserted, map, value);
  *result = inserted.it;
  return result;
}
DETIP_NATIVE(sub_82A65180, std__Tree_int_AudioCluster_cPtr__insert_it_value);

// std::map<int, vector const_iterator>::operator[](map, key) of the start map: the value of the key, a null iterator
// entered first (through the hinted insert) when it is missing.
audioPathLinkIterator_s* std__map_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__operator_index(audioPathStartMap_s* map, const int32_t* key) {
  audioPathStartIterator_s it;
  std__Tree_int_LinkInfo__lower_bound(&it, map, key);
  if (it.node == map->head.get() || *key < it.node->key) {
    const audioPathStartPair_s pair = {*key, {}};
    audioPathStartIterator_s inserted;
    std__Tree_int_AudioCluster_cPtr__insert_it_value(&inserted, map, it, &pair);
    it = inserted;
  }
  return &it.node->value;
}
DETIP_NATIVE(sub_82A65478, std__map_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__operator_index);

namespace {

// The closed path's node order: from the first link's two nodes, each next node is the other end of a link (not the
// one used last) that touches the node before it. False (with an error) when a node has no link onward. Retail quirk: a
// group of one node and one link still writes the second id, past the end of the order.
bool OrderClosedPath(AudioPathManager_c* self, int32_t* order, audioPathLinkVector_s* links, uint32_t count) {
  Ptr<AudioPathLinkInfo_s>* used = links->first;
  const AudioPathLinkInfo_s* first = *used;
  int32_t last = first->to;
  order[0] = first->from;
  order[1] = last;
  uint32_t index = 2;
  if (static_cast<int32_t>(count) == 2) {
    return true;
  }
  for (;;) {
    bool found = false;
    for (Ptr<AudioPathLinkInfo_s>* scan = links->first; scan != links->last.get(); ++scan) {
      if (scan == used) {
        continue;
      }
      const AudioPathLinkInfo_s* link = *scan;
      if (link->from == last) {
        last = link->to;
        found = true;
      } else if (link->to == last) {
        last = link->from;
        found = true;
      }
      if (found) {
        order[index] = last;
        used = scan;
        ++index;
        break;
      }
    }
    if (!found) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kInvalidLinkMessage);
      return false;
    }
    if (index == count) {
      return true;
    }
  }
}

// Retail quirk: the open path's order ends in a loop whose counter never moves (2 against the node count), so an open
// path of more than two nodes hangs the original. So does this; the counter is volatile to keep the loop a real one.
void HangOnOpenPath(uint32_t count) {
  volatile int32_t index = 2;
  while (index != static_cast<int32_t>(count)) {
  }
}

// The open path's node order, from a map of each link's first node to its link (or to the link vector's end when two
// links start at it): the lowest node whose link is its own starts the path. Retail quirk: the start's link is read
// from the slot past the link vector's end, and the rest of the order is never filled: the original then loops forever
// (HangOnOpenPath), as every open path here has more than two nodes. False (with an error) when no start is found.
bool OrderOpenPath(AudioPathManager_c* self, int32_t* order, audioPathLinkVector_s* links, uint32_t count) {
  audioPathStartMap_s starts;
  std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Init(&starts);
  for (Ptr<AudioPathLinkInfo_s>* scan = links->first; scan != links->last.get(); ++scan) {
    AudioPathLinkInfo_s* link = *scan;
    audioPathStartIterator_s found;
    std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__find(&found, &starts, &link->from);
    const bool seen = found.node != starts.head.get();
    audioPathLinkIterator_s* value = std__map_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__operator_index(&starts, &link->from);
    if (seen) {
      *value = {links, links->last};
    } else {
      *value = {links, scan};
    }
  }

  Ptr<AudioPathLinkInfo_s>* const linksEnd = links->last;
  int32_t start = -1;
  bool unique = false;
  audioPathStartIterator_s it = {&starts, starts.head->left};
  while (it.node != starts.head.get()) {
    start = it.node->key;
    if (it.node->value.element.get() != links->last.get()) {
      unique = true;
      break;
    }
    std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr__const_iterator___Inc(&it);
  }

  bool ok = true;
  if (!unique) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kInvalidLinkMessage);
    ok = false;
  } else {
    const AudioPathLinkInfo_s* link = *linksEnd;
    int32_t next = link->from;
    if (start == next) {
      next = link->to;
    }
    order[0] = start;
    order[1] = next;
    if (static_cast<int32_t>(count) != 2) {
      HangOnOpenPath(count);
    }
  }
  std__Tree_int__Vector_const_iterator_AudioPathManager_c_LinkInfoPtr___Tidy(&starts);
  return ok;
}

}  // namespace

// AudioPathManager_c::ProcessPath(self, id, nodes, links, limiter): the path of the id made (CreateAudioPath) from its
// node group and link group: a closed path when there are as many links as nodes, an open one with one link fewer. The
// node ids are put in order along the links, then each node's position and value copied into an array of points (a
// node id missing from the group is an error and leaves its point as allocated), the path's behaviour taken from the
// last node found. Other counts, a broken chain or no memory are errors and make no path.
void AudioPathManager_c__ProcessPath(AudioPathManager_c* self, int32_t id, audioPathNodeInfoMap_s* nodes, audioPathLinkVector_s* links, const AudioPathLimiter_s* limiter) {
  const uint32_t count = nodes->size;
  const int32_t linkCount = static_cast<int32_t>(msstd::vector::Size(links));
  int32_t type = -1;
  bool ok = true;
  auto* order = static_cast<int32_t*>(native::Allocate(count > kMaxOrderCount ? kTooMany : count * static_cast<uint32_t>(sizeof(int32_t))));
  if (order == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    ok = false;
  } else if (linkCount == static_cast<int32_t>(count)) {
    type = kPathTypeLooped;
    ok = OrderClosedPath(self, order, links, count);
  } else if (linkCount == static_cast<int32_t>(count) - 1) {
    type = kPathTypeOpen;
    if (linkCount > 1) {
      ok = OrderOpenPath(self, order, links, count);
    } else {
      // One link: its two nodes.
      const AudioPathLinkInfo_s* link = links->first[0];
      order[0] = link->from;
      order[1] = link->to;
    }
  } else {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kIncompatibleMessage, static_cast<int32_t>(count), linkCount);
    ok = false;
  }

  if (ok) {
    auto* points = static_cast<audioPathPoint_s*>(native::Allocate(count > kMaxPointCount ? kTooMany : count * static_cast<uint32_t>(sizeof(audioPathPoint_s))));
    if (points == nullptr) {
      AudioSystem_c__OutOfMemory(self->system, 0);
    } else {
      int32_t behaviour = -1;
      if (static_cast<int32_t>(count) > 0) {
        for (uint32_t index = 0; index < count; ++index) {
          audioPathNodeInfoMap_s::Node* node = FindNode(nodes, order[index]);
          if (node == nullptr) {
            AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kInvalidNodeMessage);
            continue;
          }
          const AudioPathNodeInfo_s* info = node->value;
          points[index].position = info->position;
          points[index].value = info->value;
          behaviour = info->behaviour;
        }
      }
      AudioPathManager_c__CreateAudioPath(self, id, type, behaviour, points, static_cast<int32_t>(count), limiter);
      native::Free(points);
    }
  }
  native::Free(order);
}
DETIP_NATIVE(sub_82A65AA8, AudioPathManager_c__ProcessPath);

// AudioPathManager_c::CreateAvailablePaths(self), vtable slot 0x18: a path made (ProcessPath) for each node group, from
// its nodes, the link group of the same id and its limiter (none without one); a null group or a missing link group is
// an error. Then the three maps emptied: every node, link and limiter freed and every entry erased (the node groups'
// maps and the link groups' vectors themselves are not freed).
void AudioPathManager_c__CreateAvailablePaths(AudioPathManager_c* self) {
  for (audioPathNodeGroupMap_s::Node* group = self->nodeGroups.head->left; group != self->nodeGroups.head.get(); group = msstd::tree::Next(group)) {
    const int32_t id = group->key;
    audioPathNodeInfoMap_s* nodes = group->value;
    if (nodes == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullNodeGroupMessage);
      continue;
    }
    audioPathLinkGroupMap_s::Node* linkGroup = FindNode(&self->linkGroups, id);
    if (linkGroup == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNoLinkGroupMessage, id);
      continue;
    }
    audioPathLinkVector_s* links = linkGroup->value;
    if (links == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kNullLinkGroupMessage);
      continue;
    }
    audioPathLimiterMap_s::Node* limiter = FindNode(&self->limiters, id);
    AudioPathManager_c__ProcessPath(self, id, nodes, links, limiter != nullptr ? limiter->value.get() : nullptr);
  }

  // Each node group: its nodes freed and erased, then the group's entry erased.
  EraseEach(&self->nodeGroups, [](audioPathNodeGroupMap_s::Node* group) {
    if (audioPathNodeInfoMap_s* nodes = group->value) {
      EraseEach(nodes, [](audioPathNodeInfoMap_s::Node* node) { native::Free(node->value.get()); });
    }
  });

  // Each link group: its links freed and erased, then the group's entry erased.
  EraseEach(&self->linkGroups, [](audioPathLinkGroupMap_s::Node* group) {
    if (audioPathLinkVector_s* links = group->value) {
      Ptr<AudioPathLinkInfo_s>* it = links->first;
      while (it != links->last.get()) {
        native::Free(it->get());
        it = msstd::vector::Erase(links, it);
      }
    }
  });

  // Each limiter freed and its entry erased.
  EraseEach(&self->limiters, [](audioPathLimiterMap_s::Node* node) { native::Free(node->value.get()); });
}
DETIP_NATIVE(sub_82A66088, AudioPathManager_c__CreateAvailablePaths);

}  // namespace detip::native::fwaudio
