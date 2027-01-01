#include "game/modding/variants/variant_species.h"

#include <algorithm>

#include "game/modding/modding_species.h"
#include "game/tags/tags.h"

namespace detip::native::modding::variants {

namespace {

bool IsForEvery(const Requirement& requirement) {
  return std::ranges::any_of(requirement.pinatas, [](const std::string& name) { return Lowered(name) == kEverySpecies; });
}

}  // namespace

std::vector<int32_t> SpeciesOf(const Requirement& requirement, std::vector<std::string>* unknown) {
  std::vector<int32_t> species;
  if (IsForEvery(requirement)) {
    for (uint32_t i = 0; i < tags::SpeciesCount(); ++i) {
      species.push_back(tags::SpeciesTag(i));
    }
    return species;
  }
  const auto add = [&](const std::string& name) {
    const int32_t tag = SpeciesTagOf(name);
    if (tag == tags::kNoTag) {
      if (unknown != nullptr) {
        unknown->push_back(name);
      }
    } else if (!std::ranges::contains(species, tag)) {
      species.push_back(tag);
    }
  };
  if (!requirement.pinata.empty()) {
    add(requirement.pinata);
  }
  std::ranges::for_each(requirement.pinatas, add);
  return species;
}

bool IsFor(const Requirement& requirement, int32_t species) {
  return std::ranges::contains(SpeciesOf(requirement), species);
}

}  // namespace detip::native::modding::variants
