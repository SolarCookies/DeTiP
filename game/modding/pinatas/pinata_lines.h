#pragma once

// The words of a requirement a mod wrote (docs/native_fabric_pinatas.md 5.4). The game shows a line for each test of a
// species' requirement, from a text asset with a line for each: "GardenContainsTagGroup__1" is the second test of that kind.
// A mod's requirement has other tests than its base's, so it needs lines of its own. Each is, in this order:
//
//   1. the step's own "text", in the player's language when the mod translates it;
//   2. the line of one of the game's species that asks for the very same;
//   3. the line of one that asks for the same with another number, with the number changed. Only between two numbers above
//      one, as the words around a one are others; a level reads the same with any.
//
// A test on a mod's home has none of these. It says "There is a Lamp Home in the garden.", in English in every language.
//
// A line without words stays empty in the game's list, which the author is told.

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"

namespace detip::native::modding::pinatas {

// Where a line's words come from.
struct LineSource {
  std::string key;     // the line's key in the text asset
  std::string text;    // the step's own words
  std::string where;   // their key for translating (fabric/content/localisation.h)
  std::string asset;   // the game's text asset and line, when there are no own words
  std::string line;
  int64_t from = 0;    // the number in the game's line and the one to put there
  int64_t to = 0;

  bool HasWords() const { return !text.empty() || !asset.empty(); }
};

// The lines of a program made of `steps` (ProgramOfSteps), for each of its tests that shows one. `where` is the key of the
// steps for translating them.
std::vector<LineSource> LinesOf(const nlohmann::json& steps, const nlohmann::json& program, const std::string& where);

// Whether the game shows the lines of a requirement, by the game's name for it ("enter").
bool ShowsLines(std::string_view requirement);

// The lines of the tests on a home's own tag group (OwnGroupOf) in a program of the game's that was given that home.
std::vector<LineSource> HomeLinesOf(const nlohmann::json& program, std::string_view homeGroup);

// What a species of the game is called in a language ("Whirlm"), empty when that is not to be had.
std::string GameNameIn(std::string_view language, int32_t species);

// The lines in a language, as a text asset has them. Those without words in it are left out.
std::vector<assets::TextLine> WordsOf(const std::vector<LineSource>& lines, std::string_view language);

}  // namespace detip::native::modding::pinatas
