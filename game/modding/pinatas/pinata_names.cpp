#include "game/modding/pinatas/pinata_names.h"

#include <algorithm>
#include <array>
#include <format>

#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::pinatas {

namespace {

// The species the game has only one of, whose code depends on that.
struct OnlyOne {
  int32_t tag;
  const char* name;
};
constexpr std::array kOnlyOnes = {OnlyOne{29, "Choclodocus"}, OnlyOne{32, "Dragonache"}, OnlyOne{131, "butterfly that evolves"}};

}  // namespace

int32_t GameSpeciesOf(const things::ThingClass& animals, std::string_view field, std::string_view name, std::string* why) {
  const int32_t found = things::GameTagNamed(animals.tagClass, name);
  if (found == tags::kNoTag) {
    *why = things::IsModsName(name) ? std::format("{} \"{}\" is a mod's species: one has to start from the game's", field, name)
                                    : std::format("{} \"{}\" is no species of the game{}", field, name, things::DidYouMean(things::WithoutPrefix(name, animals.tagPrefix), things::GameNamesOf(animals.tagClass)));
    return tags::kNoTag;
  }
  if (const auto only = std::ranges::find(kOnlyOnes, found, &OnlyOne::tag); only != kOnlyOnes.end()) {
    *why = std::format("{} \"{}\" can't be used: the game has only one {} and its code depends on that", field, name, only->name);
  } else if (!things::HasRecord(found)) {
    *why = std::format("{} \"{}\" can't be used: the game has its name but no such pinata", field, name);
  } else if (support::supportPinataAnimalGetBaseTag(found) != found) {
    *why = std::format("{} \"{}\" can't be used: it shares another species' values. Use \"{}\"", field, name, things::Lowered(support::supportPinataTagGetShortestName(support::supportPinataAnimalGetBaseTag(found))));
  } else if (tags::IsSour(found)) {
    *why = std::format("{} \"{}\" can't be used yet: it is a sour pinata", field, name);
  } else {
    return found;
  }
  return tags::kNoTag;
}

}  // namespace detip::native::modding::pinatas
