#pragma once

// ui_game_shop_unlockables, native: what the unlockables files share (the manager, its net sync, its tables and trigger
// lists; stage 1 ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_types.h has the same helpers): a
// player's manager, the manager's trigger lists and entries, the just for fun mode, and the allocation the original
// makes.

#include <cstdint>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/ui/ui_game/ui_game_shop_types.h"

namespace detip::native::ui::unlockables {

// A player's unlockables manager (its profile's), null without a player or profile.
//
// Retail quirk: the original reads a player's profile without testing the player (a missing host reads guest address
// 7792); natively a missing player has no manager.
inline uiGameShopUnlockablesManagerInst_s* ManagerOfPlayer(const player::playerInst_s* player) {
  if (player == nullptr) {
    return nullptr;
  }
  const player::profileInst_s* const profile = player->profile;
  return profile != nullptr ? profile->unlockables.get() : nullptr;
}

// The manager's trigger list of index (0 to 7; list index + 1).
inline uiGameShopUnlockablesTriggerList_s* TriggerListOf(const uiGameShopUnlockablesManagerInst_s* manager, uint32_t index) {
  return manager->triggers[index];
}

// The rows waiting on a trigger list, as its blocks.
inline Ptr<uiGameShopUnlockablesRow_s>* TriggerElements(const uiGameShopUnlockablesTriggerList_s* triggers) {
  return reinterpret_cast<Ptr<uiGameShopUnlockablesRow_s>*>(triggers->list.base.get());
}

inline Ptr<uiGameShopUnlockablesRow_s>* TriggerElementsEnd(const uiGameShopUnlockablesTriggerList_s* triggers) {
  return reinterpret_cast<Ptr<uiGameShopUnlockablesRow_s>*>(triggers->list.top.get());
}

// The block of a list of unlocked entries at index, by its block size (as the original indexes it).
inline uiGameShopUnlockedEntry_s* EntryAt(const ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<uiGameShopUnlockedEntry_s*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
}

// The first unlocked entry of tag in the manager's list, walked by address, null when none.
//
// Retail quirk: the original walks the list of a missing manager at guest address 8; natively a missing manager has
// no entries.
inline uiGameShopUnlockedEntry_s* FindUnlockedEntry(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag) {
  if (manager == nullptr) {
    return nullptr;
  }
  const uint8_t* const top = manager->unlocked.top;
  for (uint8_t* block = manager->unlocked.base; block < top; block += sizeof(uiGameShopUnlockedEntry_s)) {
    uiGameShopUnlockedEntry_s* const entry = reinterpret_cast<uiGameShopUnlockedEntry_s*>(block);
    if (entry->tag == tag) {
      return entry;
    }
  }
  return nullptr;
}

// slw: a shift of 32 or more gives 0.
inline uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 32u) != 0 ? 0u : value << (amount & 31u);
}

// The just for fun mode runs (the players' workspace +52).
inline bool JustForFun() {
  return player::playerInstGetJustForFunFlag() != 0;
}

// glMemAlloc with no trim, then its size asked for, the answer unused (the original calls glMemGetAllocSize, or
// inlines it as RtlSizeHeap on the block's home arena).
inline void* Alloc(uint32_t size) {
  void* const block = gl::glMemAlloc(size);
  gl::glMemGetAllocSize(block);
  return block;
}

}  // namespace detip::native::ui::unlockables
