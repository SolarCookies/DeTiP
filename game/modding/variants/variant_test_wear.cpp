#include "game/modding/variants/variant_test_wear.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/avatar/avatar.h"
#include "game/modding/modding.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_species.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"
#include "platform/platform_process.h"

namespace detip::native::modding::variants {

namespace {

constexpr std::string_view kNone = "none:";

std::vector<std::string> Split(std::string_view list) {
  std::vector<std::string> parts;
  while (!list.empty()) {
    const size_t comma = list.find(',');
    parts.emplace_back(list.substr(0, comma));
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  return parts;
}

// The species' tag by its short name ("rabbit"), a mod's species as well as the game's; 0 for none.
int32_t SpeciesTag(const std::string& pinata) {
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t tag = tags::SpeciesTag(species);
    if (Lowered(support::supportPinataTagGetShortestName(tag)) == Lowered(pinata)) {
      return tag;
    }
  }
  return 0;
}

// The looks to give out, by species.
using Wardrobe = std::map<int32_t, std::vector<ShownLook>>;

Wardrobe MakeWardrobe(std::string_view option) {
  Wardrobe wardrobe;
  const VariantAssets& assets = LoadedVariantAssets();
  for (const std::string& entry : Split(option)) {
    if (entry.starts_with(kNone)) {
      wardrobe[SpeciesTag(entry.substr(kNone.size()))].push_back({});
      continue;
    }
    const size_t at = entry.find('@');
    const Requirement* const requirement = assets.FindRequirement(entry.substr(0, at));
    if (requirement == nullptr) {
      platform::LogWarn("variants: {} {}: no mod has that variant", kWearVariantOption, entry);
      continue;
    }
    const std::vector<int32_t> covered = SpeciesOf(*requirement);
    platform::LogInfo("variants: {}: {} species wear {}", kWearVariantOption, covered.size(), entry);
    for (const int32_t species : covered) {
      wardrobe[species].push_back({requirement, at != std::string::npos ? std::strtof(entry.c_str() + at + 1, nullptr) : 1.0f});
    }
  }
  return wardrobe;
}

// What the option asks for, empty without it.
std::string AskedFor() {
  const std::vector<std::string> arguments = platform::CommandLine();
  const auto option = std::ranges::find(arguments, kWearVariantOption);
  return option != arguments.end() && std::next(option) != arguments.end() ? *std::next(option) : std::string();
}

}  // namespace

ShownLook VariantTestWear(const avatar::avatarInst_s* inst, int32_t tag) {
  static const std::string option = AskedFor();
  if (option.empty()) {
    return {};
  }
  static const Wardrobe wardrobe = MakeWardrobe(option);
  const auto found = wardrobe.find(tag);
  if (found == wardrobe.end()) {
    return {};
  }
  return found->second[static_cast<size_t>(inst->objectInstance._id.complete.id) % found->second.size()];
}

}  // namespace detip::native::modding::variants
