#pragma once

// audiosystem, native: AudioSystem_c, the root of fwaudio (audiosystem.cpp), and the library code the guest's linker
// placed with it (audiosystem_std.cpp), the functions each marked with its guest symbol where it is defined. Sound
// handles and tokens are uint32_t (-1 none), workspace ids the game's (int32_t where a function gives -1 for none),
// volumes linear, times seconds.
//
// The functions other groups call are declared where they were first needed and defined in audiosystem.cpp with those
// signatures: fwaudio_pending.h (the C interface's), listener_pending.h, dsp_pending.h, bank_pending.h, source_pending.h,
// path_pending.h, submix_pending.h, cueinstance_pending.h and sourcemanager_pending.h, the field accessors and the debug
// switches among them. This header declares the rest.

#include <cstdint>

#include "core/native.h"
#include "cue/cue_engine.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/bank_pending.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/cueinfo_types.h"
#include "lib/fwaudio/cueinstance_pending.h"
#include "lib/fwaudio/dsp_pending.h"
#include "lib/fwaudio/fwaudio_pending.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_pending.h"
#include "lib/fwaudio/path_pending.h"
#include "lib/fwaudio/source_pending.h"
#include "lib/fwaudio/sourcemanager_pending.h"
#include "lib/fwaudio/submix_pending.h"
#include "lib/fwaudio/system_pending.h"
#include "lib/linkedlist/linkedlist.h"

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// The notification queue and XACT's file I/O pair

// One of the notification queue's pooled entries (40 bytes on the guest, at 0x82C07160): its link in the queue, the
// cue engine's notification copied in and whether it is in use.
struct AudioNotificationEntry_s {
  linkedlist::linkedlist link;
  cue::Notification notification;  // +0x08: the guest's 29 bytes of XACT_NOTIFICATION
  uint8_t inUse = 0;               // +0x25
};

// The entries of the pool, handed out round robin.
inline constexpr uint32_t kNotificationPoolEntries = 1024;

// The overlapped read record XACT hands its file callbacks (XOVERLAPPED): the bytes moved (-1 while the read is
// pending) and the read's offset.
struct AudioXactOverlapped_s {
  uint32_t internal;
  uint32_t transferred;  // +0x04
  uint32_t offset;       // +0x08
  uint32_t offsetHigh;   // +0x0C
  uint32_t event;        // +0x10
};

// The cue maps' iterators and nodes, and the global variable map's.
using audioCueInfoIterator_s = msstd::msMapIterator_s<audioCueInfoMap_s>;
using audioGlobalVariableNode_s = audioGlobalVariableMap_s::Node;
using audioGlobalVariableIterator_s = msstd::msMapIterator_s<audioGlobalVariableMap_s>;
using audioGlobalVariableInsertResult_s = msstd::msMapInsertResult_s<audioGlobalVariableMap_s>;

// ---------------------------------------------------------------------------------------------------------------------
// audiosystem.cpp: AudioSystem_c, the C callbacks it hands the engine and the message tags

AudioSystem_c* AudioSystem_i__scalar_deleting_dtor(AudioSystem_c* self, uint32_t flags);
AudioSystem_c* AudioSystem_c__AudioSystem_c(AudioSystem_c* self);
void AudioSystem_c__dtor(AudioSystem_c* self);
AudioSystem_c* AudioSystem_c__scalar_deleting_dtor(AudioSystem_c* self, uint32_t flags);
void AudioSystem_c__InitXACT(AudioSystem_c* self, const void* settings, uint32_t size, uint32_t bank);
void AudioSystem_c__InitXAudio(AudioSystem_c* self, uint32_t submixStages, uint32_t reverbVoiceFlags, int32_t debugLevel);
void AudioSystem_c__ShutDownXACT(AudioSystem_c* self);
void AudioSystem_c__Unload(AudioSystem_c* self, uint32_t bank);
void AudioSystem_c__Destroy(AudioSystem_c* self);
void AudioSystem_c__RegisterCueInfo(AudioSystem_c* self, const AudioCueEntry_s* entry);
AudioCueInstance_c* AudioSystem_c__GetCueInstanceByXACTCue(AudioSystem_c* self, cue::CueId cue);
uint32_t AudioSystem_c__GetFirstCueID(AudioSystem_c* self);
uint32_t AudioSystem_c__GetRandomCueID(AudioSystem_c* self);
uint32_t AudioSystem_c__GetNextCueID(AudioSystem_c* self, uint32_t token);
bool AudioSystem_c__CuesAreFromSameFamily(AudioSystem_c* self, uint32_t a, uint32_t b);
bool AudioSystem_c__IsCueAttachedToSlider(AudioSystem_c* self, uint32_t token, uint32_t slider);
int32_t AudioSystem_c__GetSoundChannelNum(AudioSystem_c* self, uint32_t token);
void AudioSystem_c__SetDebugLevel(AudioSystem_c* self, int32_t level);
void AudioSystem_c__SetGlobalDistanceScalar(AudioSystem_c* self, float scalar);
void AudioSystem_c__SetGlobalWorkspace(AudioSystem_c* self, int32_t workspace);
void AudioSystem_c__SetErrorSeverityAssertLevel(AudioSystem_c* self, uint32_t level);
void AudioSystem_c__RegisterNotification(AudioSystem_c* self, cue::NotificationType type);
void AudioSystem_c__UnregisterNotification(AudioSystem_c* self, cue::NotificationType type);
void AudioSystem_c__RegisterNotifications(AudioSystem_c* self);
void AudioSystem_c__UnregisterNotifications(AudioSystem_c* self);
void AudioSystem_c__ProcessCueNotification(AudioSystem_c* self, const cue::Notification* notification);
void AudioSystem_c__ClearAllAudioEvents(AudioSystem_c* self);
void AudioSystem_c__GetAudioEvents(AudioSystem_c* self, audioEventVector_s* out);
void AudioSystem_c__GlobalVariableSetValue(AudioSystem_c* self, const char* name, float value);
void AudioSystem_c__DisplayDebugInfo(AudioSystem_c* self);
void AudioSystem_c__ShowGlobalVariables(AudioSystem_c* self);
void AudioSystem_c__ShowSpeakerConfig();
void AudioSystem_c__ShowResources(AudioSystem_c* self);
void AudioSystem_c__PrintPlayingCues(AudioSystem_c* self);
void AudioSystem_c__PrintCueList(AudioSystem_c* self);
void AudioSystem_c__ShowPerfData(AudioSystem_c* self);
void audioSystemNotificationCallback(const cue::Notification* notification);
void audioSystemReadComplete(uint32_t file, uint32_t bytes, void* request);
int32_t audioSystemReadFile(void* file, void* buffer, uint32_t size, uint32_t* read, void* overlapped);
int32_t audioSystemOverlappedResult(void* file, void* overlapped, uint32_t* transferred, int32_t wait);
int32_t dynamic_initializer_for_MessageInfoTag();
int32_t dynamic_initializer_for_MessageWarningTag();
int32_t dynamic_initializer_for_MessageErrorTag();
void dynamic_atexit_destructor_for_MessageInfoTag();
void dynamic_atexit_destructor_for_MessageWarningTag();
void dynamic_atexit_destructor_for_MessageErrorTag();

// ---------------------------------------------------------------------------------------------------------------------
// audiosystem_std.cpp: the global variable map's tree code and the cue info map's _Advance

void std__Tree_string_float__const_iterator___Dec(audioGlobalVariableIterator_s* it);
void std__Tree_string_float__const_iterator___Inc(audioGlobalVariableIterator_s* it);
void std__Tree_string_float___Lrotate(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node);
void std__Tree_string_float___Rrotate(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node);
audioGlobalVariableNode_s* std__Tree_string_float___Buynode();
void std__Tree_int_map_int_AudioPathManager_c_NodeInfoPtrPtr___Init(audioGlobalVariableMap_s* map);
audioGlobalVariableNode_s* std__Tree_string_float___Lbound(const audioGlobalVariableMap_s* map, const msstd::msString_s* key);
audioGlobalVariableIterator_s* std__Tree_string_float__lower_bound(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, const msstd::msString_s* key);
audioGlobalVariableIterator_s* std__Tree_string_float__find(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, const msstd::msString_s* key);
void std__Tree_string_float___Erase(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* node);
void std__Tree_string_float__clear(audioGlobalVariableMap_s* map);
audioGlobalVariableIterator_s* std__Tree_string_float__erase_it_it(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s first, audioGlobalVariableIterator_s last);
audioGlobalVariableNode_s* std__Tree_string_float___Buynode_node_value_char(audioGlobalVariableMap_s* map, audioGlobalVariableNode_s* left, audioGlobalVariableNode_s* parent, audioGlobalVariableNode_s* right, const audioGlobalVariablePair_s* value, uint8_t colour);
audioGlobalVariableIterator_s* std__Tree_string_float__erase_it(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s where);
void std__Tree_string_float___Tidy(audioGlobalVariableMap_s* map);
audioGlobalVariableIterator_s* std__Tree_string_float___Insert(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, bool addLeft, audioGlobalVariableNode_s* where, const audioGlobalVariablePair_s* value);
audioGlobalVariableInsertResult_s* std__Tree_string_float__insert_value(audioGlobalVariableInsertResult_s* result, audioGlobalVariableMap_s* map, const audioGlobalVariablePair_s* value);
audioGlobalVariableIterator_s* std__Tree_string_float__insert_it_value(audioGlobalVariableIterator_s* result, audioGlobalVariableMap_s* map, audioGlobalVariableIterator_s where, const audioGlobalVariablePair_s* value);
float* std__map_string_float__operator_index(audioGlobalVariableMap_s* map, const msstd::msString_s* key);
void std__Advance__Tree_uint_AudioCueInfo_cPtr_const_iterator_int(audioCueInfoIterator_s* it, int32_t count);

// ---------------------------------------------------------------------------------------------------------------------
// The library code of the cue maps the linker placed here: one copy of each, folded for every std::map of words
// (the three cue maps among them), so templates over those maps.

// std::_Tree::find(result, map, key): the key's node, the end when none. Returns result.
template <typename Map>
msstd::msMapIterator_s<Map>* std__Tree_uint_uint__find(msstd::msMapIterator_s<Map>* result, Map* map, const typename Map::Key* key) {
  *result = {map, msstd::tree::Find(map, *key)};
  return result;
}
DETIP_NATIVE(sub_82A4B500, std__Tree_uint_uint__find);

// std::_Tree::_Buynode(): the map's head.
template <typename Map>
typename Map::Node* std__Tree_uint_AudioCueInfo_cPtr___Buynode() {
  return msstd::tree::BuyHead<Map>();
}
DETIP_NATIVE(sub_82A63AC0, std__Tree_uint_AudioCueInfo_cPtr___Buynode);

// std::_Tree::_Init(map): an empty map, its head linked to itself.
template <typename Map>
void std__Tree__Tmap_traits_int_AudioPathManager_c_NodeInfo_map__Init(Map* map) {
  msstd::tree::Construct(map);
}
DETIP_NATIVE(sub_82A63CA8, std__Tree__Tmap_traits_int_AudioPathManager_c_NodeInfo_map__Init);

}  // namespace detip::native::fwaudio

namespace detip::native::msstd {

// audiosystem_std.cpp: std::string's compare, operator< and appends (append_string_uint and operator+ are declared in
// source_pending.h, append_charPtr_uint in bank_pending.h).
int32_t std__char_traits_char__compare(const char* a, const char* b, uint32_t count);
int32_t std__basic_string_char__compare(const msString_s* self, uint32_t offset, uint32_t count, const char* text, uint32_t length);
bool std__operator__char_string(const msString_s* a, const msString_s* b);

}  // namespace detip::native::msstd
