#pragma once

// support_pinata_sweet, native: what the sweet, mate mini game, meter, booty, wishing well, pickup and crate files
// share: the session tests, an avatar's juice and pinata avatar part, the message send, the thread's random numbers, a
// sweet's random spin, the match a pinata search is given, the scene in a state, and the live message buffer, game id
// packing and session send the pinata net messages inline.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/app/app_access.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/stats/stats_types.h"
#include "game/table/table.h"
#include "lib/crt/crt.h"

namespace detip::native::support::pinata_sweet {

using live::IsClient;
using live::IsHosting;

using pinatajuice::JuiceOf;

inline pinataavatar::pinataavatarInst_s* PinataAvatarOf(avatar::avatarInst_s* avatar) {
  return entity::avatar_support::PinataAvatarOf(avatar);
}

// The stats data of an avatar's own juice (the pinata avatar part's juice, guest +0x9A4), null without a unit.
inline stats::statsCommon_s* OwnStats(avatar::avatarInst_s* avatar) {
  stats::statsManagerUnit_s* unit = PinataAvatarOf(avatar)->juice.statsUnit;
  return unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr;
}

// The stats data of a juice (its stats unit at +0x30), null without one.
inline stats::statsCommon_s* JuiceStats(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

using avatar::SendMsg;

// The calling thread's random seed stepped once: a float in [1, 2), and in [0, 1).
inline float RandomOneToTwo() {
  return ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
}

using ml::RandomUnit;

// A random spin about x (pitch) and y (yaw) of -4 pi to 4 pi, none about z (roll) (two draws, the first for y).
inline constexpr float kSpinOffset = std::bit_cast<float>(0x41490FDBu);  // 0x821616BC, 4 pi
inline constexpr float kSpinRange = std::bit_cast<float>(0x41C90FDBu);   // 0x821616C0, 8 pi

inline void RandomSpin(supportPinataAvatarSweet_s* sweet) {
  const float first = RandomOneToTwo();
  const float second = RandomOneToTwo();
  sweet->rotation = {(second - 1.0f) * kSpinRange - kSpinOffset, (first - 1.0f) * kSpinRange - kSpinOffset, 0.0f};
}

// The match meFindClose is given, from a class filter and a tag filter: a class other than the class that matches all
// matches pinatas of that class, else a tag other than the null tag matches pinatas of that tag, else everything is
// found. typeOne is set when the class (or the tag's class) is of type 1.
struct FindMatch {
  uint32_t typeOne = 0;
  scene::scenePinataSearchMatchFunc match = nullptr;
  const void* data = nullptr;
};

inline FindMatch FindMatchFor(const int32_t* classFilter, const int32_t* tagFilter) {
  FindMatch found;
  const int32_t tagClass = *classFilter;
  if (tagClass != scene::kScenePinataClassAny) {
    found.typeOne = scene::kScenePinataClassTypes[tagClass] - 1u == 0 ? 1u : 0u;
    found.data = classFilter;
    found.match = scene::meMatchPinataClass;
    return found;
  }
  const int32_t tag = *tagFilter;
  if (tag == scene::kScenePinataTagAny) {
    return found;
  }
  const uint32_t type = scene::scenePinataClassType(supportPinataTagClassify(tag));
  found.typeOne = type - 1u == 0 ? 1u : 0u;
  found.match = scene::meMatchPinataTag;
  found.data = tagFilter;
  return found;
}

using app::appSceneGetSceneInState;

inline app::appScene_s* ActiveScene() {
  return appSceneGetSceneInState(1);
}

// The scene's pinata workspace (+0x4A00).
inline scene::scenePinata_s* PinataOf(app::appScene_s* scene) {
  return scene->game;
}

// A cue's name copied into a 128 byte buffer, zero padded, as the original does before it asks for the cue's token.
inline constexpr uint32_t kCueNameSize = 128;

inline uint32_t CueToken(const char* name) {
  char buffer[kCueNameSize] = {};
  std::memcpy(buffer, name, std::strlen(name));
  return audio::audioCueIdGetToken(buffer);
}

using live::GetDataBuffer;
using live::UnpackLiveMsg;

using live::ReleaseDataBuffer;

// The bits of an object's game id at the start of a message, packed there from the instance.
inline constexpr uint32_t kGameIdBits = 21;

inline void PackGameId(uint8_t* buffer, avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
}

// A pack's size in bits, and the bits its first entry takes.
inline uint32_t PackBits(const live::netPackInst_s* pack) {
  return net::netPackInstGetBits(pack);
}

inline uint32_t FirstEntryBits(const live::netPackInst_s* pack) {
  return net::netPackInstGetFirstEntryBits(pack);
}

// The message sent to each connected member of the running session (the session of key 0), one by one, on channel 6
// or the one given, as most pinata messages are. Nothing while the session is not running (states 2 to 4).
inline constexpr uint32_t kChannelDefault = 6;

using live::SendToSessionMembers;

// The meters' tables (support_pinata_happymeter, support_pinata_sweetnsourmeter). Their Init functions inline
// dsListAdd: a block at the end of *listPtr, the list (header and blocks) reallocated by its growth when it is full.
// Returns the block.
inline uint8_t* MeterListAdd(Ptr<ds::dsList_s>* listPtr) {
  ds::dsList_s* list = *listPtr;
  if (list->top == list->max) {
    const uint32_t used = static_cast<uint32_t>(list->top - list->base);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * static_cast<uint32_t>(list->blockSize) + used;
    list = static_cast<ds::dsList_s*>(gl::glMemRealloc(list, size + static_cast<uint32_t>(ds::kListHeaderSize)));
    *listPtr = list;
    uint8_t* const data = reinterpret_cast<uint8_t*>(list) + ds::kListHeaderSize;
    list->base = data;
    list->max = data + size;
    list->top = data + used;
  }
  uint8_t* const block = list->top;
  ++list->listSize;
  list->top = block + list->blockSize;
  return block;
}

// A meter's table made empty with room for `blocks` blocks of blockSize, growing by as many (the original allocates
// the header and the blocks in one and fills the header inline).
inline ds::dsList_s* MeterListMake(uint16_t blockSize, uint16_t blocks) {
  const uint32_t bytes = static_cast<uint32_t>(blockSize) * blocks;
  ds::dsList_s* const list = static_cast<ds::dsList_s*>(gl::glMemAlloc(static_cast<uint32_t>(ds::kListHeaderSize) + bytes));
  uint8_t* const data = reinterpret_cast<uint8_t*>(list) + ds::kListHeaderSize;
  list->blockSize = blockSize;
  list->allocSize = blocks;
  list->base = data;
  list->top = data;
  list->max = data + bytes;
  list->listSize = 0;
  return list;
}

// The first block of a dsList_s whose first word (signed) is value, null when none is.
inline uint8_t* MeterFindRow(const ds::dsList_s* list, int32_t value) {
  for (uint8_t* row = list->base; row < list->top; row += list->blockSize) {
    int32_t first;
    std::memcpy(&first, row, sizeof(first));
    if (first == value) {
      return row;
    }
  }
  return nullptr;
}

// The block of the tag at key in a meter's sorted table (meBinarySearch with meBinarySearchList), null when the table
// is empty or has no such tag.
inline uint8_t* MeterSearch(const ds::dsList_s* list, int32_t* key) {
  if (!(list->top > list->base)) {
    return nullptr;
  }
  return static_cast<uint8_t*>(ds::meBinarySearch(list, list->base, list->top - list->blockSize, table::meBinarySearchList, key));
}

// A meter's table sorted by tag (qsort with meSortList), when it has any blocks.
inline void MeterSortByTag(ds::dsList_s* list) {
  if (list->top > list->base) {
    crt::qsort(list->base, list->listSize, list->blockSize, table::meSortList);
  }
}

}  // namespace detip::native::support::pinata_sweet
