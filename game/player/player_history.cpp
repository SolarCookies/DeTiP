// player_history, native: how often each event happened to a player (stage 1 game/player/player_history.cpp), by event
// id and pinata tag, in a list kept sorted for a binary search.

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_save.h"
#include "lib/crt/crt.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr int32_t kAnyTag = 1;

// The description component a unit is saved into (type 6, version 9): its id, count and tag.
constexpr uint32_t kEventComponentType = 6;
constexpr uint32_t kEventComponentVersion = 9;
constexpr uint32_t kSaveMaskNoHistory = 0x20;
struct descComPlayerEvent_s {
  int32_t id;
  uint32_t count;
  int32_t tag;
};

// The unit of the event list matching search, or null. An empty list is not searched.
playerHistory_Unit_s* FindUnit(const ds::dsList_s* events, playerHistory_Search_s* search) {
  if (events->top.get() <= events->base.get()) {
    return nullptr;
  }
  return static_cast<playerHistory_Unit_s*>(ds::meBinarySearch(events, events->base.get(), events->top.get() - events->blockSize, playerHistory_meBinarySearch, search));
}

}  // namespace

// playerHistoryAddEventEx(history, event, tag, count): count more of the event; a new event is inserted and the list
// sorted again.
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count) {
  playerHistory_Search_s search{static_cast<int32_t>(event), tag};
  playerHistory_Unit_s* found = FindUnit(history->events, &search);
  if (found != nullptr) {
    found->count += count;
    return;
  }
  playerHistory_Unit_s* unit = static_cast<playerHistory_Unit_s*>(ds::dsListInsert(&history->events));
  unit->count = count;
  unit->id = static_cast<int32_t>(event);
  unit->tag = tag;
  const ds::dsList_s* events = history->events;
  if (events->top.get() > events->base.get()) {
    crt::qsort(events->base, events->listSize, events->blockSize, meQuickSort);
  }
}
DETIP_NATIVE(sub_8252BB50, playerHistoryAddEventEx);

// playerHistoryGetEventCount(history, event, tag): how often the event happened (any tag for tag 1).
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag) {
  playerHistory_Search_s search{static_cast<int32_t>(event), tag};
  const playerHistory_Unit_s* found = FindUnit(history->events, &search);
  return found != nullptr ? found->count : 0u;
}
DETIP_NATIVE(sub_8252BC00, playerHistoryGetEventCount);

// meQuickSort(a, b): the sort order of the units, by id then tag.
int32_t meQuickSort(const void* a, const void* b) {
  const playerHistory_Unit_s* first = static_cast<const playerHistory_Unit_s*>(a);
  const playerHistory_Unit_s* second = static_cast<const playerHistory_Unit_s*>(b);
  if (first->id == second->id && first->tag == second->tag) {
    return 0;
  }
  if (first->id < second->id) {
    return -1;
  }
  if (first->id > second->id) {
    return 1;
  }
  return first->tag < second->tag ? -1 : 1;
}
DETIP_NATIVE(sub_8252BC80, meQuickSort);

// playerHistory_meBinarySearch(unit, search): 0 on a match, 1 when the unit sorts after what is searched for, 2 when
// before.
int32_t playerHistory_meBinarySearch(void* unit, void* search) {
  const playerHistory_Unit_s* block = static_cast<const playerHistory_Unit_s*>(unit);
  const playerHistory_Search_s* key = static_cast<const playerHistory_Search_s*>(search);
  const int32_t tag = key->tag;
  const int32_t id = block->id;
  const int32_t eventId = key->eventId;
  if (tag == kAnyTag) {
    if (id == eventId) {
      return 0;
    }
    return id > eventId ? 1 : 2;
  }
  if (id == eventId && block->tag == tag) {
    return 0;
  }
  if (id > eventId) {
    return 1;
  }
  if (eventId > id) {
    return 2;
  }
  return block->tag < tag ? 2 : 1;
}
DETIP_NATIVE(sub_8252BCE0, playerHistory_meBinarySearch);

// meSaveEvents(unit, save): the unit added to the save's description (id, count and tag), unless the save's mask
// leaves the history out. The iteration callback of playerInstSaveToProfile.
void meSaveEvents(void* unit, void* save) {
  const playerSaveEvents_s* context = static_cast<const playerSaveEvents_s*>(save);
  if ((context->mask & kSaveMaskNoHistory) != 0) {
    return;
  }
  uint8_t* component = desc::descComAdd(context->desc, kEventComponentType, kEventComponentVersion);
  if (component == nullptr) {
    return;
  }
  descComPlayerEvent_s* data = reinterpret_cast<descComPlayerEvent_s*>(component + desc::kDescComData);
  const playerHistory_Unit_s* block = static_cast<const playerHistory_Unit_s*>(unit);
  data->id = block->id;
  data->count = block->count;
  data->tag = block->tag;
}
DETIP_NATIVE(sub_8252BD50, meSaveEvents);

// playerHistory_Unit_Serialise(stream, unit): the id, count and tag; only the count's result is kept as the stream's
// success.
int32_t playerHistory_Unit_Serialise(serialiseStream_s* stream, playerHistory_Unit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerHistory_Unit_s));
  serialise::RWIntLeaveSuccess(stream, &unit->id, "id");
  serialise::RWInt(stream, &unit->count, "count");
  serialise::RWTagLeaveSuccess(stream, &unit->tag, "tag");
  return 1;
}
DETIP_NATIVE(sub_8252BDB8, playerHistory_Unit_Serialise);

// playerHistory_Serialise(stream, history): the event list, unit by unit.
int32_t playerHistory_Serialise(serialiseStream_s* stream, playerHistory_s* history) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerHistory_s));
  uint8_t* unit = ds::dsListSerialiseInitX(stream, &history->events, sizeof(playerHistory_Unit_s), "events", 0);
  while (unit != nullptr) {
    playerHistory_Unit_Serialise(stream, reinterpret_cast<playerHistory_Unit_s*>(unit));
    unit = ds::dsListSerialiseLoopX(stream, history->events, unit);
  }
  return 1;
}
DETIP_NATIVE(sub_8252BEE0, playerHistory_Serialise);

}  // namespace detip::native::player
