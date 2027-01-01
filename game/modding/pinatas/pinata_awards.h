#pragma once

// The awards of a mod's species (docs/native_fabric_pinatas.md 15.3). An award of the game is a requirement whose name says
// the rest, "aid_reqspinata_pinata_awards_animal_breed_gold_worm": what for, the grade and the species. A mod's species has
// those of the species it is like, asked about itself. pinata_register.cpp makes them.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_made.h"

namespace detip::native::modding::pinatas {

// The text assets with the words of every animal's awards, which Pip says, and the line over the alert of each.
inline constexpr std::array<std::string_view, 2> kAwardTexts = {"aid_loctext_pinata_text_awards_animalbranch_default", "aid_loctext_pinata_text_ui_alert_subjectline_awardbranch_default"};

struct GameAward {
  std::string asset;
  std::string what;   // "breed"
  std::string grade;  // "gold"
};

// The awards the game has for one of its species.
std::vector<GameAward> AwardsOf(int32_t species);

// The name of the same award for a mod's species, by its token.
std::string AwardAssetOf(const GameAward& award, std::string_view token);

// The words of the awards of a mod's species put among a language's lines: those of the species it is like, about itself
// and with its name in place of that one's. An empty name leaves the names in them as they are.
void AddAwardWords(std::string_view language, int32_t species, std::string_view token, std::string_view name, std::vector<assets::TextLine>& lines);

}  // namespace detip::native::modding::pinatas
