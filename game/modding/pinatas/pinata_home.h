#pragma once

// Where a species lives (docs/native_fabric_pinatas.md 5.10): the home its residents sleep in and its romances end in, one of
// the game's or a mod's, and the species of the game that lends a romance what goes with a body: the egg, the maze, the dance.

#include <cstdint>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "game/modding/things/thing_record.h"

namespace detip::native::modding::pinatas {

// The home a file names, by its own name or by that of a species that lives in it. The species may be a mod's, whose file is
// asked in turn. kNoTag with the reason in *why.
int32_t HomeNamed(std::string_view name, std::string* why);

// The game's species whose romance one with the body of `body` has: that one, or the Whirlm for a body that never romances.
int32_t RomanceLender(int32_t body);
// The home of a species of the game.
int32_t GameHomeOf(int32_t species);
// Puts the lender's egg, maze, tune, dance and home into a record.
void TakeRomance(int32_t lender, things::StatsRecord& record);

// The steps of a species that says nothing of them: it goes into its home, and romances when that is in the garden and there is
// room for a young one.
nlohmann::json HomeSteps(int32_t home);
nlohmann::json RomanceSteps(int32_t home);

// The egg a file names, by its own name or by that of the game's species that hatches from it. kNoTag with the reason in *why.
int32_t EggNamed(std::string_view name, std::string* why);

// The game's asset of the maze a species of the game romances in, by its name. Empty with the reason in *why.
std::string MazeOfSpecies(std::string_view name, std::string* why);

// What a home is called, for an author.
std::string HomeName(int32_t home);

}  // namespace detip::native::modding::pinatas
