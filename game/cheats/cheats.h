#pragma once

// cheats, native only: the cheats stage 1 has (src/modding/cheats, the settings under tip.cheats), as native settings in
// the [cheats] section of settings.ini and switches on the PC settings' Cheats page (docs/native_cheats.md).
//
// Every cheat is off by default and read live: it takes effect as it is turned on or off, never writes the save, and
// turned off gives the game's own rules back. Each changes the game at the point stage 1 hooks, natively a call from the
// converted function into the cheat's group, one file a group as stage 1 has them:
//
//   cheats_shops.cpp       Unlock All Shops, Unlock All Shop Items
//   cheats_player.cpp      Unlimited Coins, Pimp My Tools
//   cheats_cutscenes.cpp   No Cutscenes, No Title Screen Movie
//   cheats_pinatas.cpp     Immune Pinatas, No Fights, Always Visit, Always Reside, Always Romanceable, Undoable Variants,
//                          Always Trap, No Ruffians, No Pesters, Always Happy
//   cheats_ui.cpp          No Pip Popups, Ignore Alerts, Quiet Level Up
//   cheats_garden.cpp      Full Sized Garden, All Totems, Unlock the Ban Board, Skip the Romance Maze, No Garden Limits
//   cheats_movement.cpp    No Clip, Walk Through Walls
//
// Keep Packed Pictures is read where a picture is used up (game/photos/photo_release.cpp).
//
// Stage 1's co-op sync (cheats_sync.cpp, the host's cheats holding on every box) is not here: the native program has no
// co-op yet. When it does, cheatsOn is the one place a guest would read the host's values.
//
// The settings are made from cheatsAll (settings.cpp, MakeSettings), so a recorded run keeps them and their changes as it
// keeps every setting (game/replay), and a replay plays with the recording's cheats. The game thread only.

#include <cstdint>
#include <span>
#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::cheats {

// In the Cheats page's order, grouped as stage 1 groups them.
enum class Cheat : uint8_t {
  kUnlockShops,
  kUnlockShopItems,
  kUnlimitedCoins,
  kPimpMyTools,
  kNoCutscenes,
  kNoAttractMovie,
  kImmunePinatas,
  kNoFights,
  kAlwaysVisit,
  kAlwaysReside,
  kAlwaysRomanceable,
  kUndoableVariants,
  kAlwaysTrap,
  kNoRuffians,
  kNoPesters,
  kAlwaysHappy,
  kNoPipPopups,
  kIgnoreAlerts,
  kQuietLevelUp,
  kFullGarden,
  kAllTotems,
  kBanBoard,
  kSkipRomanceMaze,
  kNoGardenLimits,
  kNoClip,
  kWalkThroughWalls,
  kKeepPackedPictures,
  kCount,
};

struct CheatInfo {
  Cheat cheat;
  std::string_view key;    // its key in the [cheats] section, the setting "cheats.<key>"
  std::string_view label;  // as the Cheats page shows it
  std::string_view help;   // the page's help strip while it is focused
};

// Every cheat, in the enum's order.
std::span<const CheatInfo> cheatsAll();

// Whether a cheat is on now (its setting, or the command line's or a replay's value for this run).
bool cheatsOn(Cheat cheat);

// Called each frame of the garden being played (from generator2GeneratorTick, beside the debug options): the cheats
// that keep something up while on (the garden's size, the ban board, the tools) or put the game's back once off. The
// pips No Pip Popups and Ignore Alerts hide end in the ui's tick instead (cheatsUiTick, cheats_ui.h), as the front end
// has pips too.
void cheatsGardenTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::cheats
