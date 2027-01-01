// cheats, native only: the cheats' settings and reading them (cheats.h).

#include "game/cheats/cheats.h"

#include <array>
#include <format>

#include "game/cheats/cheats_groups.h"
#include "game/settings/settings.h"

namespace detip::native::cheats {

namespace {

constexpr CheatInfo kCheats[] = {
    {Cheat::kUnlockShops, "unlock_shops", "Unlock All Shops", "Every shop on the village ring opens, whatever the player's level. The shopkeepers' own stats stay as they are."},
    {Cheat::kUnlockShopItems, "unlock_shop_items", "Unlock All Shop Items", "Every item a shop sells is for sale, whatever its unlock level and triggers. What the player has unlocked stays as it is."},
    {Cheat::kUnlimitedCoins, "unlimited_coins", "Unlimited Coins", "Buying costs nothing and every price is affordable, while what the player earns still comes in."},
    {Cheat::kPimpMyTools, "pimp_my_tools", "Pimp My Tools", "The best watering can, shovel head and handle, and every packet. Kept like a purchase when turned off."},
    {Cheat::kNoCutscenes, "no_cutscenes", "No Cutscenes", "Cutscenes end before they start, and what waits on them goes on. The journal's replays still play."},
    {Cheat::kNoAttractMovie, "no_attract_movie", "No Title Screen Movie", "The title screen stays put however long it is left, never playing its attract movies."},
    {Cheat::kImmunePinatas, "immune_pinatas", "Immune Pinatas", "No pinata falls ill. The doctor still cures one that already is."},
    {Cheat::kNoFights, "no_fights", "No Fights", "No pinata starts a fight, and none sets out to."},
    {Cheat::kAlwaysVisit, "always_visit", "Always Visit", "Every species' appear and visit requirements are met, so any species can come to the garden."},
    {Cheat::kAlwaysReside, "always_reside", "Always Reside", "Every species' resident requirement is met."},
    {Cheat::kAlwaysRomanceable, "always_romanceable", "Always Romanceable", "Every species' romance requirements are met. The rest of a romance is the game's as ever."},
    {Cheat::kUndoableVariants, "undoable_variants", "Undoable Variants", "A variant that eats milk turns back to its own colours, and can then become a variant again."},
    {Cheat::kAlwaysTrap, "always_trap", "Always Trap Pinatas", "A trap always holds the pinata that walks into it, and the pinata never escapes."},
    {Cheat::kNoRuffians, "no_ruffians", "No Ruffians", "The ruffians stop coming to the garden, and the ones there leave."},
    {Cheat::kNoPesters, "no_pesters", "No Pesters", "Professor Pester never comes and leaves if he is there, and no sour pinata comes to the garden."},
    {Cheat::kAlwaysHappy, "always_happy", "Always Happy", "Every pinata's happiness reads full. Turned off, the real happiness is back at once."},
    {Cheat::kNoPipPopups, "no_pip_popups", "No Pip Popups", "The pips the game opens by itself to tell something never show. Pips that ask something still do."},
    {Cheat::kIgnoreAlerts, "ignore_alerts", "Ignore Alerts", "Alerts that only tell end as they are made, kept in the player log. Mail and romance alerts stay."},
    {Cheat::kQuietLevelUp, "quiet_level_up", "Quiet Level Up", "Experience points set the clock at once, with no filling, flashing or sound."},
    {Cheat::kFullGarden, "full_garden", "Full Sized Garden", "The garden grows to its largest size at once. It stays that size when turned off, as the save keeps it."},
    {Cheat::kAllTotems, "all_totems", "All Totems", "The totem pole wears all twelve heads. The heads the player earned stay theirs; the rest come off when turned off."},
    {Cheat::kBanBoard, "ban_board", "Unlock the Ban Board", "Every species the ban board can hold is on it, ready to ban, without romancing it first."},
    {Cheat::kSkipRomanceMaze, "skip_romance_maze", "Skip the Romance Maze", "A romance goes straight to its dance after the flirt, the maze counted as won."},
    {Cheat::kNoGardenLimits, "no_garden_limits", "No Garden Limits", "For stress tests: the garden budget lets everything in and the visitor limit holds no visitor back. What came in stays when turned off."},
    {Cheat::kNoClip, "no_clip", "No Clip", "With nothing in hand the cursor can leave the garden and roam the whole map. Not a free camera."},
    {Cheat::kWalkThroughWalls, "walk_through_walls", "Walk Through Walls", "Pinatas and the town's people walk through fences, walls and gates. Fences stand as they were when turned off."},
    {Cheat::kKeepPackedPictures, "keep_packed_pictures", "Keep Packed Pictures", "A picture with a pinata or an item packed in it stays in the pictures folder after it is unpacked, to be used again."},
};
static_assert(std::size(kCheats) == static_cast<size_t>(Cheat::kCount), "every cheat has its setting");

// Each cheat's setting, found once: the settings are made once and never move.
const settings::Setting* SettingOf(Cheat cheat) {
  static const std::array<const settings::Setting*, std::size(kCheats)> found = [] {
    std::array<const settings::Setting*, std::size(kCheats)> made{};
    for (const CheatInfo& info : kCheats) {
      made[static_cast<size_t>(info.cheat)] = settings::settingsFind(std::format("{}.{}", settings::kCheatsSection, info.key));
    }
    return made;
  }();
  return found[static_cast<size_t>(cheat)];
}

}  // namespace

std::span<const CheatInfo> cheatsAll() {
  return kCheats;
}

bool cheatsOn(Cheat cheat) {
  const settings::Setting* setting = SettingOf(cheat);
  return setting != nullptr && setting->Value() == "true";
}

void cheatsGardenTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain == nullptr) {
    return;
  }
  cheatsShopsGardenTick(gardenMain);
  cheatsPlayerGardenTick(gardenMain);
  cheatsCutscenesGardenTick(gardenMain);
  cheatsPinatasGardenTick(gardenMain);
  cheatsUiGardenTick(gardenMain);
  cheatsGardenGardenTick(gardenMain);
  cheatsMovementGardenTick(gardenMain);
}

}  // namespace detip::native::cheats
