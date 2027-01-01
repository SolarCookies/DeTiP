#pragma once

// ui_game, native: the ui's global game state (stage 1 game/ui/ui_game.cpp): the can do sets, the counters the menus
// and scenes hold to keep the player from doing things, and the pause menu's flags. Their own header so the pending
// headers of the scenes that use them can include it alone.

#include <cstddef>
#include <cstdint>

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The can do sets (g_uiGameCanDoSets, 0x83DC23E8)
// ---------------------------------------------------------------------------------------------------------------------

// A can do set (248 bytes): 61 signed counters, each a count of the holds of one reason, then the count of every hold
// of the set. Counters are named by their byte offset in the set (kCanDo*), as every caller of the original adds them
// to the set's address; uiGameCanDoSetCount maps an offset to its counter.
inline constexpr uint32_t kCanDoCounters = 61;
struct uiGameCanDoSet_s {
  int32_t counts[kCanDoCounters];  // +0x00 by offset / 4
  int32_t holdCount;               // +0xF4 every hold of the set
};

// The byte offset of the hold count, which the callers pass like any counter's.
inline constexpr uint32_t kCanDoTotal = offsetof(uiGameCanDoSet_s, holdCount);

// The sets: the first is the garden's, the second a sub garden's (a second player's); currentSet picks the one the
// queries read, and the holds of other values count nowhere.
inline constexpr uint32_t kCanDoSets = 2;
struct uiGameCanDoSets_s {
  uiGameCanDoSet_s sets[kCanDoSets];  // +0x000
  int32_t currentSet;                 // +0x1F0
};

// ---------------------------------------------------------------------------------------------------------------------
// The pause menu's flags (0x83DC35C4)
// ---------------------------------------------------------------------------------------------------------------------

// The pause menu's three words: the options were changed, the loading border opens, and the game quits once saved.
struct uiPauseMenuFlags_s {
  int32_t optionsChanged;     // 0x83DC35C4
  int32_t openLoadingBorder;  // 0x83DC35C8
  int32_t quitAfterSave;      // 0x83DC35CC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiGameCanDoSet_s) == 248 && sizeof(uiGameCanDoSets_s) == 500 && kCanDoTotal == 244);
#endif

}  // namespace detip::native::ui
