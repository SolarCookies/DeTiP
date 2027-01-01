// audiosubmixvoicemanager, native (stage 1 lib/fwaudio/audiosubmixvoicemanager.cpp): AudioSubmixVoiceManager_c, a
// workspace's submix voices in two std::maps by id: the 3D clusters and the other submix voices. 3D sounds near each
// other with the same listener, workspace, channel count and reverb share a cluster; a cue is connected to the voices
// of its ids plus the reverb voice of its listener (IXACTCue::SetVoiceOutputs, the cue engine's SetOutputSends). Each
// update deletes the voices nothing uses any more and updates the rest. AudioCluster_c::Reset and the int keyed maps'
// find (submix.h, a template) are here too.

#include <algorithm>
#include <cstdio>
#include <vector>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/dsp.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/listener.h"
#include "lib/fwaudio/submix.h"
#include "lib/fwaudio/submix_pending.h"
#include "math/math_vec.h"

namespace detip::native::fwaudio {

namespace {

constexpr ml::mlVec kZeroVector = {0.0f, 0.0f, 0.0f};  // 0x82048210, the maths library's zero vector
constexpr int32_t kMaxCueVoices = 3;
constexpr int32_t kPercentDefault = 100;

// The reverb types without a reverb voice of their own (None and Default).
constexpr uint32_t kNoReverbType = 0;
constexpr uint32_t kDefaultReverbType = 1;

constexpr const char* kWorkspaceNotFoundText = "AudioSubmixVoiceManager_c::GetManager : workspace with ID %d not found!";                                       // 0x82098810
constexpr const char* kDebugFormat = "Clusters: %d\nSubmix Voices: %d\n";                                                                                   // 0x82098858
constexpr const char* kResetNullText = "AudioSubmixVoiceManager_c::ResetAllClusters - Retrieved NULL pointer from the clusters map.";                          // 0x82098878
constexpr const char* kAdequateNullText = "AudioSubmixVoiceManager_c::FindAdequateCluster - Retrieved NULL pointer from the clusters map.";                   // 0x820988D8
constexpr const char* kFindClusterNullText = "AudioSubmixVoiceManager_c::FindCluster - Retrieved NULL pointer from the cluster map.";                         // 0x82098938
constexpr const char* kFindVoiceNullText = "AudioSubmixVoiceManager_c::FindSubmixVoice - Retrieved NULL pointer from the submix voices map.";                 // 0x82098990
constexpr const char* kEffectNotFoundText = "AudioSubmixVoiceManager_c::UpdateSubmixVoiceEffect - Could not find the submix voice with ID: %d";               // 0x820989F0
constexpr const char* kVolumeNotFoundText = "AudioSubmixVoiceManager_c::SetSubmixVoiceVolume - Could not find the given submix voice ID.";                    // 0x82098A58
constexpr const char* kVolumeFormat = "AudioSubmixVoiceManager_c::SetSubmixVoiceVolume (0x%x) - Changing volume of submix voice %d to %f.";                   // 0x82098AB8
constexpr const char* kReverbNotFoundText = "AudioSubmixVoiceManager_c::SetSubmixVoiceReverbVolume - Could not find the given submix voice ID.";              // 0x82098B20
constexpr const char* kAddRefNotFoundText = "AudioSubmixVoiceManager_c::AddSubmixVoiceRef - Could not find the given submix voice ID.";                       // 0x82098B88
constexpr const char* kAddRefFormat = "AudioSubmixVoiceManager_c::AddSubmixVoiceRef (0x%x) - Increasing reference of submix voice %d";                       // 0x82098BE8
constexpr const char* kReleaseNotFoundText = "AudioSubmixVoiceManager_c::ReleaseSubmixVoice - Could not find the given submix voice ID.";                     // 0x82098C48
constexpr const char* kReleaseFormat = "AudioSubmixVoiceManager_c::ReleaseSubmixVoice (0x%x) - Decreasing reference of submix voice %d";                     // 0x82098CA8
constexpr const char* kDeleteVoiceFormat = "%s (0x%x) - Deleting unused submix voice %d (0x%x)";                                                             // 0x82098D08
constexpr const char* kUpdateVoiceNullText = "AudioSubmixVoiceManager_c::Update - Retrieved NULL pointer from the submix voices map.";                        // 0x82098D40
constexpr const char* kUpdateName = "AudioSubmixVoiceManager_c::Update";                                                                                    // 0x82098D98
constexpr const char* kDeleteClusterFormat = "%s (0x%x) - Deleting unused cluster %d (0x%x)";                                                                // 0x82098DBC
constexpr const char* kUpdateClusterNullText = "AudioSubmixVoiceManager_c::Update - Retrieved NULL pointer from the clusters map.";                           // 0x82098DF0
constexpr const char* kReverbNullText = "AudioSubmixVoiceManager_c::FindConnectVoices - Retrieved NULL pointer for reverb submix voice.";                     // 0x82098E48
constexpr const char* kConnectNullText = "AudioSubmixVoiceManager_c::FindConnectVoices - Retrieved NULL pointer for submix voice.";                           // 0x82098EA8
constexpr const char* kConnectNotFoundText = "AudioSubmixVoiceManager_c::FindConnectVoices - Submix voice not found.";                                      // 0x82098F00
constexpr const char* kInvalidCueText = "AudioSubmixVoiceManager_c::ConnectCue - Invalid cue pointer.";                                                     // 0x82098F48
constexpr const char* kNoVoicesText = "AudioSubmixVoiceManager_c::ConnectCue - Could not find any submix voices to connect to or trying to connect to too many.";  // 0x82098F88
constexpr const char* kSetOutputsText = "AudioSubmixVoiceManager_c::ConnectCue - IXACTCue::SetVoiceOutput() failed - ErrorCode: %d";                         // 0x82099008
constexpr const char* kCreateFailedText = "AudioSubmixVoiceManager_c::CreateCluster - Failed to create a cluster.";                                         // 0x820990C0
constexpr const char* kCreatedFormat = "%s (0x%x) : Created cluster %d (0x%x)";                                                                              // 0x82099108
constexpr const char* kCreateName = "AudioSubmixVoiceManager_c::CreateCluster";                                                                             // 0x82099130

AudioDSPManager_c* DspManager(const AudioSubmixVoiceManager_c* self) {
  return self->workspace->dsp;
}

// The value under id in one of the manager's maps: null when the map has none, or when the node holds a null (then
// reported).
template <typename Map>
typename Map::Value::element_type* FindInMap(AudioSubmixVoiceManager_c* self, Map* map, int32_t id, const char* nullText) {
  msstd::msMapIterator_s<Map> found;
  std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find(&found, map, &id);
  if (found.node == map->head.get()) {
    return nullptr;
  }
  auto* value = found.node->value.get();
  if (value == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, nullText);
  }
  return value;
}

// The submix voice under id, else the cluster.
AudioSubmixVoice_c* FindVoiceOrCluster(AudioSubmixVoiceManager_c* self, int32_t id) {
  if (AudioSubmixVoice_c* voice = AudioSubmixVoiceManager_c__FindSubmixVoice(self, id)) {
    return voice;
  }
  return AudioSubmixVoiceManager_c__FindCluster(self, id);
}

// The update's pass over one map: a voice nothing uses is deleted and its node erased (the walk stepped on first), any
// other is updated. Retail quirk: a node holding a null is reported and the walk does not step on from it, so it reports
// it forever.
template <typename Map>
void UpdateMap(AudioSubmixVoiceManager_c* self, Map* map, const char* nullText, const char* deleteFormat) {
  typename Map::Node* node = map->head->left;
  while (node != map->head.get()) {
    AudioSubmixVoice_c* voice = node->value.get();
    if (voice == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, nullText);
      continue;
    }
    if (AudioSubmixVoice_c__CanBeDeleted(voice)) {
      if (AudioDebugShowSubmixInfo()) {
        AudioSystem_c__PrintInfo(self->system, deleteFormat, kUpdateName, AddressText(self), node->key, AddressText(voice));
      }
      voice->vtable->deletingDtor(voice, 1);
      typename Map::Node* erased = node;
      node = msstd::tree::Next(node);
      msstd::tree::EraseNode(map, erased);
    } else {
      voice->vtable->update(voice);
      node = msstd::tree::Next(node);
    }
  }
}

// The destructor's pass over one map: every voice deleted and its node erased.
template <typename Map>
void DeleteMap(Map* map) {
  typename Map::Node* node = map->head->left;
  while (node != map->head.get()) {
    if (AudioSubmixVoice_c* voice = node->value.get()) {
      voice->vtable->deletingDtor(voice, 1);
    }
    node = msstd::tree::EraseNode(map, node);
  }
}

}  // namespace

// AudioCluster_c::Reset(self): no sources summed, its maximum distance back to 0, the count kept as the last frame's.
void AudioCluster_c__Reset(AudioCluster_c* self) {
  math::mathVecCopy(&kZeroVector, &self->sumPosition);
  self->maxDistance = 0.0f;
  const int32_t count = self->soundCount;
  self->soundCount = 0;
  self->lastSoundCount = count;
}
DETIP_NATIVE(sub_82A5E168, AudioCluster_c__Reset);

// AudioSubmixVoiceManager_c::GetManager(workspace): the submix voice manager of the workspace, or of workspace 0 (with a
// warning) when there is none.
AudioSubmixVoiceManager_c* AudioSubmixVoiceManager_c__GetManager(uint32_t workspace) {
  AudioWorkspace_c* found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), workspace);
  if (found == nullptr) {
    AudioSystem_c__AudioSystemError(AudioSystem_c__Instance(), kWarningLevel, kWorkspaceNotFoundText, static_cast<int32_t>(workspace));
    found = AudioWorkspaceManager_c__FindWorkspace(AudioWorkspaceManager_c__Instance(), 0);
  }
  return found->submixVoices;
}
DETIP_NATIVE(sub_82A5E1C0, AudioSubmixVoiceManager_c__GetManager);

// AudioSubmixVoiceManager_c::DisplayDebugInfo(self, text, size): with the counts switch on, the cluster and voice counts
// printed into text.
void AudioSubmixVoiceManager_c__DisplayDebugInfo(AudioSubmixVoiceManager_c* self, char* text, uint32_t size) {
  if (!AudioDebugShowSubmixCounts()) {
    return;
  }
  std::snprintf(text, size, kDebugFormat, static_cast<int32_t>(self->clusters.size), static_cast<int32_t>(self->voices.size));
}
DETIP_NATIVE(sub_82A5E378, AudioSubmixVoiceManager_c__DisplayDebugInfo);

// AudioSubmixVoiceManager_c::ResetAllClusters(self): every cluster reset for the frame's sources.
void AudioSubmixVoiceManager_c__ResetAllClusters(AudioSubmixVoiceManager_c* self) {
  for (AudioClusterMap_s::Node* node = self->clusters.head->left; node != self->clusters.head.get(); node = msstd::tree::Next(node)) {
    if (AudioCluster_c* cluster = node->value) {
      AudioCluster_c__Reset(cluster);
    } else {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kResetNullText);
    }
  }
}
DETIP_NATIVE(sub_82A5E3B0, AudioSubmixVoiceManager_c__ResetAllClusters);

// AudioSubmixVoiceManager_c::FindAdequateCluster(self, position, listener, workspace, channels, reverbType): the id of a
// cluster a sound at position can join: the same listener, workspace and channel count, the same reverb type unless
// each listener has its reverb voice (AudioSystem_c +0x139; stage 1 tests the switch the wrong way round, the XEX at
// 0x82A5E52C skips the type check when it is set), and position within its radius. -1 for none.
int32_t AudioSubmixVoiceManager_c__FindAdequateCluster(AudioSubmixVoiceManager_c* self, const ml::mlVec* position, int32_t listener, uint32_t workspace, int32_t channels, uint32_t reverbType) {
  const uint8_t listenerReverb = self->system->simpleReverb;
  for (AudioClusterMap_s::Node* node = self->clusters.head->left; node != self->clusters.head.get(); node = msstd::tree::Next(node)) {
    AudioCluster_c* cluster = node->value;
    if (cluster == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kAdequateNullText);
      continue;
    }
    if (listener != cluster->vtable->getListenerId(cluster) || cluster->workspaceId != workspace || cluster->channels != channels) {
      continue;
    }
    if (listenerReverb == 0 && cluster->vtable->getReverbType(cluster) != reverbType) {
      continue;
    }
    const float distanceSq = math::mathVecDistSq(&cluster->centroid, position);
    if (distanceSq < cluster->distanceSqScaled) {
      return node->key;
    }
  }
  return kNoCluster;
}
DETIP_NATIVE(sub_82A5E460, AudioSubmixVoiceManager_c__FindAdequateCluster);

// AudioSubmixVoiceManager_c::FindCluster(self, id): null for none.
AudioCluster_c* AudioSubmixVoiceManager_c__FindCluster(AudioSubmixVoiceManager_c* self, int32_t id) {
  return FindInMap(self, &self->clusters, id, kFindClusterNullText);
}
DETIP_NATIVE(sub_82A5E5B0, AudioSubmixVoiceManager_c__FindCluster);

// AudioSubmixVoiceManager_c::FindSubmixVoice(self, id): null for none.
AudioSubmixVoice_c* AudioSubmixVoiceManager_c__FindSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id) {
  return FindInMap(self, &self->voices, id, kFindVoiceNullText);
}
DETIP_NATIVE(sub_82A5E650, AudioSubmixVoiceManager_c__FindSubmixVoice);

// AudioSubmixVoiceManager_c::GetClusterPosition(self, id): the cluster's centroid, null for no cluster.
ml::mlVec* AudioSubmixVoiceManager_c__GetClusterPosition(AudioSubmixVoiceManager_c* self, int32_t id) {
  AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id);
  return cluster != nullptr ? &cluster->centroid : nullptr;
}
DETIP_NATIVE(sub_82A5E6F0, AudioSubmixVoiceManager_c__GetClusterPosition);

// AudioSubmixVoiceManager_c::GetClusterRadiusSq(self, id): the squared radius the cluster gathers sounds in (its scaled
// squared distance to the listener), 0 for no cluster.
float AudioSubmixVoiceManager_c__GetClusterRadiusSq(AudioSubmixVoiceManager_c* self, int32_t id) {
  float radiusSq = 0.0f;
  if (AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id)) {
    radiusSq = cluster->distanceSqScaled;
  }
  return radiusSq;
}
DETIP_NATIVE(sub_82A5E730, AudioSubmixVoiceManager_c__GetClusterRadiusSq);

// AudioSubmixVoiceManager_c::GetClusterOcclusionInfo(self, id, obstructed): the cluster's occlusion level, and whether it
// is obstructed into *obstructed. 0, *obstructed untouched, for no cluster.
float AudioSubmixVoiceManager_c__GetClusterOcclusionInfo(AudioSubmixVoiceManager_c* self, int32_t id, bool* obstructed) {
  float level = 0.0f;
  if (AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id)) {
    const uint8_t flag = cluster->obstructed;
    level = cluster->occlusionLevel;
    *obstructed = flag != 0;
  }
  return level;
}
DETIP_NATIVE(sub_82A5E770, AudioSubmixVoiceManager_c__GetClusterOcclusionInfo);

// AudioSubmixVoiceManager_c::SetSubmixVoiceListener(self, id, listener): the submix voice's listener (its slot 0x40).
void AudioSubmixVoiceManager_c__SetSubmixVoiceListener(AudioSubmixVoiceManager_c* self, int32_t id, int32_t listener) {
  if (AudioSubmixVoice_c* voice = AudioSubmixVoiceManager_c__FindSubmixVoice(self, id)) {
    voice->vtable->setListenerId(voice, listener);
  }
}
DETIP_NATIVE(sub_82A5E7C8, AudioSubmixVoiceManager_c__SetSubmixVoiceListener);

// AudioSubmixVoiceManager_c::SetClusterInfo(self, id, position, maxDistance, listener): one more source of the cluster,
// its maximum distance (slot 0x38) and listener (slot 0x40).
void AudioSubmixVoiceManager_c__SetClusterInfo(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* position, float maxDistance, int32_t listener) {
  AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id);
  if (cluster == nullptr) {
    return;
  }
  AudioCluster_c__AddToSumPosition(cluster, position);
  cluster->vtable->setMaxDistance(cluster, maxDistance);
  cluster->vtable->setListenerId(cluster, listener);
}
DETIP_NATIVE(sub_82A5E810, AudioSubmixVoiceManager_c__SetClusterInfo);

// AudioSubmixVoiceManager_c::SetClusterInfo(self, id, position, maxDistance, listener, workspace): the same, with the
// workspace whose distance scalar the cluster uses.
void AudioSubmixVoiceManager_c__SetClusterInfoWorkspace(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* position, float maxDistance, int32_t listener, uint32_t workspace) {
  AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id);
  if (cluster == nullptr) {
    return;
  }
  AudioCluster_c__AddToSumPosition(cluster, position);
  cluster->vtable->setMaxDistance(cluster, maxDistance);
  cluster->vtable->setListenerId(cluster, listener);
  cluster->workspaceId = workspace;
}
DETIP_NATIVE(sub_82A5E880, AudioSubmixVoiceManager_c__SetClusterInfoWorkspace);

// AudioSubmixVoiceManager_c::SetClusterAdvancedInfo(self, id, velocity, front, top, cone, radius): the cluster's
// velocity, orientation and cone, and its multichannel emitter radius (slot 0x3C).
void AudioSubmixVoiceManager_c__SetClusterAdvancedInfo(AudioSubmixVoiceManager_c* self, int32_t id, const ml::mlVec* velocity, const ml::mlVec* front, const ml::mlVec* top, const cue::X3DCone* cone, float radius) {
  AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id);
  if (cluster == nullptr) {
    return;
  }
  cluster->velocity = *velocity;
  cluster->front = *front;
  cluster->top = *top;
  cluster->cone = *cone;
  cluster->vtable->setMultiChannelEmitterRadius(cluster, radius);
}
DETIP_NATIVE(sub_82A5E8F8, AudioSubmixVoiceManager_c__SetClusterAdvancedInfo);

// AudioSubmixVoiceManager_c::GetClusterSoundsNum(self, id): how many sources the cluster had last frame, 0 for none.
int32_t AudioSubmixVoiceManager_c__GetClusterSoundsNum(AudioSubmixVoiceManager_c* self, int32_t id) {
  AudioCluster_c* cluster = AudioSubmixVoiceManager_c__FindCluster(self, id);
  return cluster != nullptr ? cluster->lastSoundCount : 0;
}
DETIP_NATIVE(sub_82A5E9A8, AudioSubmixVoiceManager_c__GetClusterSoundsNum);

// AudioSubmixVoiceManager_c::ForceUpdateSubmixVoice(self, id): the submix voice updated now (slot 0x04).
void AudioSubmixVoiceManager_c__ForceUpdateSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id) {
  if (AudioSubmixVoice_c* voice = AudioSubmixVoiceManager_c__FindSubmixVoice(self, id)) {
    voice->vtable->update(voice);
  }
}
DETIP_NATIVE(sub_82A5E9E8, AudioSubmixVoiceManager_c__ForceUpdateSubmixVoice);

// AudioSubmixVoiceManager_c::UpdateSubmixVoiceEffect(self, id, effect, param, value): one parameter of one of the
// workspace's DSP effects set on a voice or cluster.
void AudioSubmixVoiceManager_c__UpdateSubmixVoiceEffect(AudioSubmixVoiceManager_c* self, int32_t id, uint32_t effect, uint32_t param, float value) {
  AudioSubmixVoice_c* voice = FindVoiceOrCluster(self, id);
  if (voice == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kEffectNotFoundText, id);
    return;
  }
  AudioDSPManager_c__UpdateEffect(DspManager(self), effect, static_cast<int32_t>(param), voice->voice, false, value);
}
DETIP_NATIVE(sub_82A5EA20, AudioSubmixVoiceManager_c__UpdateSubmixVoiceEffect);

// AudioSubmixVoiceManager_c::SetSubmixVoiceVolume(self, id, volume): a voice's or cluster's volume (slot 0x44).
void AudioSubmixVoiceManager_c__SetSubmixVoiceVolume(AudioSubmixVoiceManager_c* self, int32_t id, float volume) {
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kVolumeFormat, AddressText(self), id, static_cast<double>(volume));
  }
  AudioSubmixVoice_c* voice = FindVoiceOrCluster(self, id);
  if (voice == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kVolumeNotFoundText);
    return;
  }
  voice->vtable->setVolume(voice, volume);
}
DETIP_NATIVE(sub_82A5EAB0, AudioSubmixVoiceManager_c__SetSubmixVoiceVolume);

// AudioSubmixVoiceManager_c::SetSubmixVoiceReverbVolume(self, id, volume): a voice's or cluster's reverb volume (slot
// 0x48).
void AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume(AudioSubmixVoiceManager_c* self, int32_t id, float volume) {
  AudioSubmixVoice_c* voice = FindVoiceOrCluster(self, id);
  if (voice == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kReverbNotFoundText);
    return;
  }
  voice->vtable->setReverbVolume(voice, volume);
}
DETIP_NATIVE(sub_82A5EB78, AudioSubmixVoiceManager_c__SetSubmixVoiceReverbVolume);

// AudioSubmixVoiceManager_c::AddSubmixVoiceRef(self, id): one more reference of a voice or cluster.
void AudioSubmixVoiceManager_c__AddSubmixVoiceRef(AudioSubmixVoiceManager_c* self, int32_t id) {
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kAddRefFormat, AddressText(self), id);
  }
  AudioSubmixVoice_c* voice = FindVoiceOrCluster(self, id);
  if (voice == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kAddRefNotFoundText);
    return;
  }
  AudioSubmixVoice_c__AddRef(voice);
}
DETIP_NATIVE(sub_82A5EC08, AudioSubmixVoiceManager_c__AddSubmixVoiceRef);

// AudioSubmixVoiceManager_c::ReleaseSubmixVoice(self, id): one reference fewer of a voice or cluster.
void AudioSubmixVoiceManager_c__ReleaseSubmixVoice(AudioSubmixVoiceManager_c* self, int32_t id) {
  if (AudioDebugShowSubmixInfo()) {
    AudioSystem_c__PrintInfo(self->system, kReleaseFormat, AddressText(self), id);
  }
  AudioSubmixVoice_c* voice = FindVoiceOrCluster(self, id);
  if (voice == nullptr) {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kReleaseNotFoundText);
    return;
  }
  AudioSubmixVoice_c__Release(voice);
}
DETIP_NATIVE(sub_82A5ECA8, AudioSubmixVoiceManager_c__ReleaseSubmixVoice);

// AudioSubmixVoiceManager_c::IsSubmixVoiceValid(self, id): whether id names a submix voice or a cluster.
bool AudioSubmixVoiceManager_c__IsSubmixVoiceValid(AudioSubmixVoiceManager_c* self, int32_t id) {
  return FindVoiceOrCluster(self, id) != nullptr;
}
DETIP_NATIVE(sub_82A5ED48, AudioSubmixVoiceManager_c__IsSubmixVoiceValid);

// AudioSubmixVoiceManager_c::Update(self): the clusters, then the other voices, deleted once unused, else updated.
void AudioSubmixVoiceManager_c__Update(AudioSubmixVoiceManager_c* self) {
  UpdateMap(self, &self->clusters, kUpdateClusterNullText, kDeleteClusterFormat);
  UpdateMap(self, &self->voices, kUpdateVoiceNullText, kDeleteVoiceFormat);
}
DETIP_NATIVE(sub_82A5EDA0, AudioSubmixVoiceManager_c__Update);

// AudioSubmixVoiceManager_c::~AudioSubmixVoiceManager_c(self): every cluster and voice deleted, the maps freed.
void AudioSubmixVoiceManager_c__dtor(AudioSubmixVoiceManager_c* self) {
  DeleteMap(&self->clusters);
  DeleteMap(&self->voices);
  msstd::tree::Destroy(&self->voices);
  msstd::tree::Destroy(&self->clusters);
}
DETIP_NATIVE(sub_82A5F020, AudioSubmixVoiceManager_c__dtor);

// AudioSubmixVoiceManager_c::AudioSubmixVoiceManager_c(self, workspace): empty maps, the levels at 0, the speaker
// percentages at 100 and no special effect, the values every cluster's voice is made with. Returns self.
AudioSubmixVoiceManager_c* AudioSubmixVoiceManager_c__AudioSubmixVoiceManager_c(AudioSubmixVoiceManager_c* self, AudioWorkspace_c* workspace) {
  self->system = AudioSystem_c__Instance();
  self->workspace = workspace;
  msstd::tree::Construct(&self->clusters);
  msstd::tree::Construct(&self->voices);
  self->nextClusterId = 0;
  std::fill(std::begin(self->levels), std::end(self->levels), 0);
  self->effect.angle = 0;
  std::fill(std::begin(self->percents), std::end(self->percents), kPercentDefault);
  self->effect.duration = 0.0f;
  self->effect.kind = -1;
  self->effect.unknown_08 = 0xFFFFFFFFu;
  self->effect.speaker = 0xFFFFFFFFu;
  return self;
}
DETIP_NATIVE(sub_82A5F190, AudioSubmixVoiceManager_c__AudioSubmixVoiceManager_c);

// AudioSubmixVoiceManager_c::FindConnectVoices(self, ids, listener, reverbType, voices): the voices a cue sends to,
// pushed on voices: each id's submix voice or cluster (null, the mastering voice, for -2), then the reverb voice: the
// listener's when each listener has its own (none for no listener), else one of the reverb type (types 0 and 1 have
// none).
void AudioSubmixVoiceManager_c__FindConnectVoices(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, AudioSubmixVoicePtrVector_s* voices) {
  for (const uint32_t* it = ids->first; it != ids->last.get(); ++it) {
    int32_t id = static_cast<int32_t>(*it);
    if (id == kMasterVoiceId) {
      msstd::vector::PushBack(voices, Ptr<AudioSubmixVoice_c>(nullptr), kMaxVectorWords);
      continue;
    }
    AudioSubmixVoice_c* voice;
    msstd::msMapIterator_s<AudioSubmixVoiceMap_s> found;
    std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find(&found, &self->voices, &id);
    if (found.node != self->voices.head.get()) {
      voice = found.node->value;
    } else {
      msstd::msMapIterator_s<AudioClusterMap_s> cluster;
      std__Tree_int_vector_AudioSoundSourceManager_c_SoundInfoPtrPtr__find(&cluster, &self->clusters, &id);
      if (cluster.node == self->clusters.head.get()) {
        AudioSystem_c__AudioSystemError(self->system, kInfoLevel, kConnectNotFoundText);
        continue;
      }
      voice = cluster.node->value;
    }
    if (voice == nullptr) {
      AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kConnectNullText);
      continue;
    }
    msstd::vector::PushBack(voices, Ptr<AudioSubmixVoice_c>(voice), kMaxVectorWords);
  }
  AudioSubmixVoiceReverb_c* reverb;
  if (self->system->simpleReverb != 0) {
    if (listener == kNoListener) {
      return;
    }
    reverb = AudioDSPManager_c__GetReverbVoicePtr(DspManager(self), listener);
  } else {
    if (reverbType == kNoReverbType || reverbType == kDefaultReverbType) {
      return;
    }
    reverb = AudioDSPManager_c__GetReverbVoicePtrEx(DspManager(self), static_cast<int32_t>(reverbType));
  }
  if (reverb != nullptr) {
    msstd::vector::PushBack(voices, Ptr<AudioSubmixVoice_c>(reverb), kMaxVectorWords);
  } else {
    AudioSystem_c__AudioSystemError(self->system, kWarningLevel, kReverbNullText);
  }
}
DETIP_NATIVE(sub_82A5F238, AudioSubmixVoiceManager_c__FindConnectVoices);

// AudioSubmixVoiceManager_c::ConnectCue(self, cue, ids, listener, reverbType, channels, volume): a cue routed into its
// voices (one to three), each through a map of the cue's channels to the same channels at volume, unless it is stopping
// or stopped; it is paused while its routes change. True once connected. XACT's GetState could fail (reported with
// "IXACTCue::GetState() failed", 0x82099068); the cue engine's State cannot. A null voice (id -2, the mastering voice)
// is routed to the master bus: the guest read its voice from address 0x14.
bool AudioSubmixVoiceManager_c__ConnectCue(AudioSubmixVoiceManager_c* self, cue::CueId cue, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, float volume) {
  if (!cue) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kInvalidCueText);
    return false;
  }
  AudioSubmixVoicePtrVector_s voices{};
  AudioSubmixVoiceManager_c__FindConnectVoices(self, ids, listener, reverbType, &voices);
  bool connected = false;
  const int32_t count = voices.first ? static_cast<int32_t>(msstd::vector::Size(&voices)) : 0;
  if (count == 0 || count > kMaxCueVoices) {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kNoVoicesText);
    msstd::vector::Tidy(&voices);
    return false;
  }

  std::vector<platform::audio::Send> outputs;
  for (int32_t i = 0; i < count; ++i) {
    const AudioSubmixVoice_c* voice = voices.first[i];
    platform::audio::Send send;
    send.bus = voice != nullptr ? voice->voice : platform::audio::MasterBus();
    send.inputs = static_cast<uint32_t>(std::max(channels, 0));
    send.outputs = platform::audio::BusChannels(send.bus);
    const uint32_t mapped = std::min({send.inputs, send.outputs, platform::audio::kMaxChannels});
    for (uint32_t channel = 0; channel < mapped; ++channel) {
      send.At(channel, channel) = volume;
    }
    outputs.push_back(send);
  }
  cue::Engine* engine = AudioSystemGlobal()->engine;
  const uint32_t state = engine->State(cue);
  if ((state & cue::kStateStopping) == 0 && (state & cue::kStateStopped) == 0) {
    engine->Pause(cue, true);
    const cue::Result result = engine->SetOutputSends(cue, outputs);
    if (result != cue::Result::kOk) {
      AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kSetOutputsText, static_cast<int32_t>(result));
    } else {
      connected = true;
    }
    engine->Pause(cue, false);
  }
  msstd::vector::Tidy(&voices);
  return connected;
}
DETIP_NATIVE(sub_82A5F428, AudioSubmixVoiceManager_c__ConnectCue);

// AudioSubmixVoiceManager_c::CreateCluster(self, ids, listener, reverbType, channels, flags, effectChain): a new cluster
// with its bus (its Create, slot 0x2C, with the manager's levels, percentages and effect), sending to the voices of
// ids, of the reverb type (slot 0x30), entered under the next id. The id, or -1 when it could not be made. Each call
// uses an id up, made or not; a cluster whose Create failed is left allocated.
int32_t AudioSubmixVoiceManager_c__CreateCluster(AudioSubmixVoiceManager_c* self, const AudioDSPEffectIdVector_s* ids, int32_t listener, uint32_t reverbType, int32_t channels, uint32_t flags, uint32_t effectChain) {
  AudioCluster_c* cluster = nullptr;
  if (void* memory = AudioWavebank_c__operator_new(static_cast<uint32_t>(sizeof(AudioCluster_c)))) {
    cluster = AudioCluster_c__AudioCluster_c(static_cast<AudioCluster_c*>(memory), self->workspace);
  }
  if (cluster == nullptr) {
    AudioSystem_c__OutOfMemory(self->system, 0);
    return kNoCluster;
  }
  AudioSubmixVoicePtrVector_s voices{};
  AudioSubmixVoiceManager_c__FindConnectVoices(self, ids, listener, reverbType, &voices);
  int32_t id = kNoCluster;
  if (cluster->vtable->create(cluster, &voices, channels, flags, static_cast<int32_t>(effectChain), self->levels, self->percents, &self->effect)) {
    cluster->vtable->setReverbType(cluster, reverbType);
    id = self->nextClusterId;
    *msstd::tree::Index(&self->clusters, id) = cluster;
    if (AudioDebugShowSubmixInfo()) {
      AudioSystem_c__PrintInfo(self->system, kCreatedFormat, kCreateName, AddressText(self), id, AddressText(cluster));
    }
  } else {
    AudioSystem_c__AudioSystemError(self->system, kErrorLevel, kCreateFailedText);
  }
  ++self->nextClusterId;
  msstd::vector::Tidy(&voices);
  return id;
}
DETIP_NATIVE(sub_82A5F650, AudioSubmixVoiceManager_c__CreateCluster);

// The manager's size, for the workspace to allocate one (listener_pending.h; not a stage 1 function).
uint32_t AudioSubmixVoiceManager_c__SizeOf() {
  return static_cast<uint32_t>(sizeof(AudioSubmixVoiceManager_c));
}

}  // namespace detip::native::fwaudio
