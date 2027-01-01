#include "game/modding/pinatas/pinata_awards.h"

#include <format>
#include <utility>

#include "game/asset/asset_pending.h"
#include "game/modding/pinatas/pinata_lines.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::modding::pinatas {

namespace {

constexpr std::string_view kAwards = "aid_reqspinata_pinata_awards_animal_";
constexpr std::string_view kWords = "awards__animal_";  // the key of an award's words: this, what for and the species
constexpr std::string_view kSpeciesPrefix = "animal_";

// How a line names what the menus then write the name of.
std::string InBrackets(std::string_view tagName) {
  return std::format("[{}]", tagName);
}

// The end of the name of what is made for a species of the game: "_worm".
std::string EndingOf(int32_t species) {
  return std::format("_{}", things::Lowered(support::supportPinataTagName(species)).substr(kSpeciesPrefix.size()));
}

std::string With(std::string text, std::string_view from, std::string_view to) {
  if (from.empty() || to.empty()) {
    return text;
  }
  for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
    text.replace(at, from.size(), to);
  }
  return text;
}

}  // namespace

std::vector<GameAward> AwardsOf(int32_t species) {
  std::vector<GameAward> awards;
  const std::string ending = EndingOf(species);
  for (uint32_t i = 0; i < assets::IndexGetInstalledCount(); ++i) {
    const std::string_view name = assets::IndexGetName(i);
    if (!name.starts_with(kAwards) || !name.ends_with(ending)) {
      continue;
    }
    const std::string_view award = name.substr(kAwards.size(), name.size() - kAwards.size() - ending.size());
    if (const size_t grade = award.find('_'); grade != std::string_view::npos) {
      awards.push_back({.asset = std::string(name), .what = std::string(award.substr(0, grade)), .grade = std::string(award.substr(grade + 1))});
    }
  }
  return awards;
}

std::string AwardAssetOf(const GameAward& award, std::string_view token) {
  return std::format("{}{}_{}_{}", kAwards, award.what, award.grade, token);
}

void AddAwardWords(std::string_view language, int32_t species, std::string_view token, std::string_view name, std::vector<assets::TextLine>& lines) {
  const std::string ending = EndingOf(species);
  const std::string gameName = GameNameIn(language, species);
  const std::string gameTag = InBrackets(support::supportPinataTagName(species));
  const std::string ownTag = InBrackets(std::format("Animal_{}", token));
  std::vector<assets::TextLine> own;
  for (const assets::TextLine& line : lines) {
    if (line.key.starts_with(kWords) && line.key.ends_with(ending)) {
      own.push_back({.key = std::format("{}_{}", line.key.substr(0, line.key.size() - ending.size()), token), .text = With(With(line.text, gameName, name), gameTag, ownTag)});
    }
  }
  lines.insert(lines.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
}

}  // namespace detip::native::modding::pinatas
