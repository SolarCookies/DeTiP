#pragma once

// audiocategory_types, native: fwaudio's sound categories (stage 1 lib/fwaudio/audiocategory.cpp and
// audiocategorymanager.cpp). An AudioCategoryEntry_c is one XACT category (music, effects, speech) as fwaudio drives
// it: a volume fading from a start to a target over a time, and ducks, each lowering the category toward its own
// volume over its own time. AudioCategoryManager_c keeps the entries in a std::set ordered by name, made the first
// time a category is named.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"

namespace detip::native::fwaudio {

// audioCategoryDuck (24).
struct audioCategoryDuck_s {
  uint32_t id;
  float target;
  float start;
  float time;
  float faded;
  uint8_t pauses;  // pause the category once fully ducked
  uint8_t pad_15[3];
};

using audioCategoryDuckVector_s = msstd::msVector_s<audioCategoryDuck_s, FwAllocator>;

// The most ducks a vector holds (max_size).
inline constexpr uint32_t kMaxCategoryDucks = 0x0AAAAAAA;

// AudioCategoryEntry_c (68).
struct AudioCategoryEntry_c {
  msstd::msString_s name;
  float target;                      // +0x1C
  float start;                       // +0x20
  float fadeTime;                    // +0x24
  float faded;                       // +0x28
  float volume;                      // +0x2C: the volume XACT has
  uint8_t paused;                    // +0x30
  uint8_t pad_31[3];
  audioCategoryDuckVector_s ducks;   // +0x34
};

// The set of entries ordered by name (a node holds the entry, then its colour and the byte set on the head).
using audioCategorySet_s = msstd::msMap_s<AudioCategoryEntry_c, msstd::msNoValue, FwAllocator>;
using audioCategoryNode_s = audioCategorySet_s::Node;
using audioCategoryIterator_s = msstd::msMapIterator_s<audioCategorySet_s>;

// The most entries the set holds (max_size).
inline constexpr uint32_t kMaxCategoryEntries = 0x03C3C3C2;

// AudioCategoryManager_c (20).
struct AudioCategoryManager_c {
  Ptr<const void> vtable;
  audioCategorySet_s set;  // +0x04
  uint32_t nextDuckId;     // +0x10
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioCategoryDuck_s) == 24 && sizeof(AudioCategoryEntry_c) == 68 && sizeof(AudioCategoryManager_c) == 20);
#endif

// The set's element functions the shared tree code calls: an entry is ordered by its name, copied with its copy
// constructor and destroyed with its ducks and name.
bool KeyLess(const AudioCategoryEntry_c& a, const AudioCategoryEntry_c& b);
void ConstructElement(AudioCategoryEntry_c* at, const AudioCategoryEntry_c& from);
void DestroyElement(AudioCategoryEntry_c& entry);

}  // namespace detip::native::fwaudio
