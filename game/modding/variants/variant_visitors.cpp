#include "game/modding/variants/variant_visitors.h"

#include <map>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/avatar/avatar_types.h"
#include "game/modding/modding_species.h"
#include "game/modding/pinatas/pinata_parts.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_species.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

constexpr const char* kSavePart = "custom_variants_given";

// How many the garden was given, by the variant's path in lower case and the species' row, so a mod's species is found again
// whatever other mods there are.
std::map<std::pair<std::string, std::string>, int32_t> gGiven;
std::optional<std::string> gCrateVariant;  // VariantForCrate's, none outside one

std::pair<std::string, std::string> KeyOf(std::string_view variant, int32_t species) {
  return {Lowered(variant), SpeciesRowOf(species)};
}

std::string Save() {
  nlohmann::json list = nlohmann::json::array();
  for (const auto& [key, count] : gGiven) {
    list.push_back({{"variant", key.first}, {"species", key.second}, {"count", count}});
  }
  return list.empty() ? std::string() : list.dump();
}

void Restore(std::string_view text) {
  gGiven.clear();
  const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);
  for (const nlohmann::json& entry : list.is_array() ? list : nlohmann::json::array()) {
    const std::string variant = entry.is_object() ? TextField(entry, "variant") : std::string();
    const auto count = static_cast<int32_t>(entry.is_object() ? NumberField(entry, "count").value_or(0.0f) : 0.0f);
    if (variant.empty() || count <= 0) {
      platform::LogWarn("variants: an entry of the save's given variants names none and is dropped");
      continue;
    }
    gGiven[{Lowered(variant), TextField(entry, "species")}] = count;
  }
}

}  // namespace

void VariantVisitorsDeclare() {
  fabric::content::DeclareWorldSavePart({.name = kSavePart, .save = Save, .restore = Restore});
}

bool VariantAllowed(std::string_view variant, int32_t species) {
  const Requirement* const requirement = LoadedVariantAssets().FindRequirement(variant);
  if (requirement == nullptr || !IsFor(*requirement, species)) {
    return false;
  }
  const auto given = gGiven.find(KeyOf(variant, species));
  return requirement->traits.for_each_garden == 0 || given == gGiven.end() || given->second < requirement->traits.for_each_garden;
}

bool VariantGiveTo(avatar::avatarInst_s* pinata, std::string_view variant) {
  const Requirement* const requirement = LoadedVariantAssets().FindRequirement(variant);
  if (pinata == nullptr || requirement == nullptr || !IsFor(*requirement, pinata->_pinata.tag)) {
    return false;
  }
  return VariantPutOnGiven(pinata, *requirement);
}

void VariantCaught(const avatar::avatarInst_s* pinata) {
  if (const Requirement* const requirement = VariantWornBy(pinata); requirement != nullptr) {
    const int32_t count = ++gGiven[KeyOf(requirement->path, pinata->_pinata.tag)];
    platform::LogInfo("variants: a {} was caught as {}, number {} of this garden", support::supportPinataTagName(pinata->_pinata.tag), requirement->path, count);
  }
}

bool VariantFreed(std::string_view variant, std::string_view species) {
  const auto given = gGiven.find({Lowered(variant), std::string(species)});
  if (given == gGiven.end()) {
    return false;
  }
  if (--given->second <= 0) {
    gGiven.erase(given);
  }
  return true;
}

VariantForCrate::VariantForCrate(std::optional<std::string> variant) {
  gCrateVariant = std::move(variant);
}

VariantForCrate::~VariantForCrate() {
  gCrateVariant.reset();
}

void VariantOfCrate(avatar::avatarInst_s* pinata) {
  if (!gCrateVariant) {
    return;
  }
  pinatas::GiveMissingParts(pinata);
  if (!gCrateVariant->empty() && VariantGiveTo(pinata, *gCrateVariant)) {
    VariantCaught(pinata);
  }
}

}  // namespace detip::native::modding::variants
