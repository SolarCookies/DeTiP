#pragma once

// entity_avatar_pinata_slotmachine_support, native: what the slot machine's files share: the list the reels show, the
// selected item, the owner's callback asked or told, this box's gift slot, the tag stats the lists read, and the list
// steps the original inlines.

#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_pending.h"
#include "game/live/live_session/live_session_send.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::slotmachine {

using avatar::avatarInst_s;
using Inst = entityAvatarPinataSlotMachineInst_s;
using Item = entityAvatarPinataSlotMachineItem_s;
using Icon = entityAvatarPinataSlotMachineIcon_s;

// The owner's queries and notices the machine sends through its callback that have no answer of their own.
inline constexpr uint32_t kQueryNone = 65;      // a confirmation's empty query
inline constexpr int32_t kDisplayGift = 1831;   // the gift shop's display type
inline constexpr uint32_t kNoGiftSlot = 9;      // the gift slot of a box with none
inline constexpr uint32_t kGiftSlots = 9;

// The colour displacement name of each accessory colour (0x82BA6670).
inline constexpr uint32_t kAccessoryColours = 14;
inline constexpr const char* kColourNames[kAccessoryColours] = {"Default", "Red", "Orange", "Yellow", "Brown", "Pink", "Purple", "Green", "LGreen", "Blue", "LBlue", "Violet", "Black", "White"};

// The tags and kinds the lists name.
inline constexpr int32_t kTagCrateSlot = 172;
inline constexpr int32_t kAccessoryColoursLocked = 14;  // an accessory label (colour) below this is one of the first colours
inline constexpr int32_t kKindAccessory = 4;
inline constexpr int32_t kKindCrate = 10;
inline constexpr int32_t kKindHouse = 19;

// A tag's stats opened (meLoadStats) and its data, and the unit let go again (its use count lowered, as the original
// inlines it). The original reads the data and lowers the count at guest address 0 on without a unit.
inline stats::statsManagerUnit_s* StatsOpen(int32_t tag) {
  return stats::meLoadStats(tag);
}

// The record of the tag's kind (StatsData<Kind>, the common part by default): a kind 37 tag's unlock value (its
// gameLevel's low half), an accessory's position, a house block's special building flag and a seed's weed flag.
template <typename Kind = stats::statsCommon_s>
inline const Kind* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? stats::StatsAs<Kind>(unit->common.get()) : nullptr;
}

inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// The list the reels show now, null for none.
inline ds::dsList2_s* ShownList(Inst* part) {
  switch (part->list) {
    case 0:
      return &part->classes;
    case 1:
      return &part->positions;
    case 2:
      return &part->items;
    default:
      return nullptr;
  }
}

// A list's item at an index, and its first and its end.
inline Item* ItemAt(const ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<Item*>(list->base.get() + index * list->blockSize);
}

inline Item* FirstItem(const ds::dsList2_s* list) {
  return reinterpret_cast<Item*>(list->base.get());
}

inline Item* EndItem(const ds::dsList2_s* list) {
  return reinterpret_cast<Item*>(list->top.get());
}

// A list emptied in place (its count and top), as the original inlines it.
inline void EmptyList(ds::dsList2_s* list) {
  list->listSize = 0;
  list->top = list->base;
}

// The owner's query `id` about `data` (the callback's answer), `otherwise` without a callback.
inline uint32_t Query(avatarInst_s* machine, uint32_t id, void* data, uint32_t otherwise) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack == nullptr) {
    return otherwise;
  }
  return static_cast<uint32_t>(callBack(machine, id, data, part->owner));
}

// The owner told about the selected item, as the original calls it: the owner read before the selection is.
inline void NotifySelected(avatarInst_s* machine, uint32_t id) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack == nullptr) {
    return;
  }
  void* owner = part->owner;
  Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  callBack(machine, id, item, owner);
}

// The selection set from a saved index of four columns (row and column by a division toward zero).
inline void SelectIndex(Inst* part, int32_t index) {
  const int32_t row = index / 4;
  part->row = static_cast<uint32_t>(row);
  part->column = static_cast<uint32_t>(index - row * 4);
}

// This box's session key as the inlined liveUserGroupGetSessionKey reads it: -1 when not signed in.
inline int32_t SessionKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupGetMember(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0u);
  }
  return static_cast<int8_t>(key);
}

// The gift slot of a session key: its index among the nine gift keys, 9 when it has none.
inline uint32_t GiftSlotOf(int32_t key) {
  const uint8_t* keys = garden::gardenMainGetPlayerKeys();
  uint32_t slot = 0;
  for (; slot < kGiftSlots; ++slot) {
    if (static_cast<int8_t>(keys[slot]) == key) {
      break;
    }
  }
  return slot;
}

inline uint32_t GiftSlot() {
  return GiftSlotOf(SessionKey());
}

using live::IsClient;

inline bool JustForFun() {
  return player::playerInstGetJustForFunFlag() != 0;
}

// The xui object of the scene `id` opened for this machine, its xui classes looked up once (native only; the
// original inlines it in the display's and the reels' openings; entity_avatar_pinata_slotmachine_display.cpp).
void* OpenSceneElement(avatarInst_s* machine, ui::uiXuiSystem_s* xui, uint32_t id, const char16_t* className);

// The reel cursor scrolled to the selection's column, when it shows another: its JournalCursor wanted (state 1) over
// that column's reel at full size, moving there rather than at once. The original leaves the reel's byte offset in the
// cursor in the argument the JournalCursor does not read.
inline void ScrollCursor(avatarInst_s* machine) {
  constexpr double kScale = 1.0;  // 0x8215C734
  constexpr uint32_t kState = 1;
  constexpr uint32_t kReelsWord = 120;  // the reels' word index in the cursor
  Inst* part = SlotMachineOf(machine);
  void* cursor = part->cursor;
  if (cursor == nullptr) {
    return;
  }
  const uint32_t column = part->column;
  uint32_t* shown = ui::uiSlotMachineCursorGetColumn(cursor);
  if (column == *shown) {
    return;
  }
  *shown = column;
  const uint32_t reelOffset = (column + kReelsWord) << 2;
  ui::JournalCursor__SetWantedOnControl(ui::uiSlotMachineCursorGetJournalCursor(cursor), kState, ui::uiSlotMachineCursorGetReel(cursor, column), reelOffset, 0u, kScale);
}

}  // namespace detip::native::entity::slotmachine
