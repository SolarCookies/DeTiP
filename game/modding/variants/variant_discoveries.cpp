#include "game/modding/variants/variant_discoveries.h"

#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/modding/variants/variant_read.h"
#include "game/modding/variants/variant_wearers.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

constexpr const char* kSavePart = "variant_discoveries";

std::map<std::string, std::string> gFound;  // the paths as they were found, by the path in lower case

bool Count(std::string_view requirement) {
  return !requirement.empty() && gFound.try_emplace(Lowered(requirement), requirement).second;
}

std::string Save() {
  nlohmann::json list = nlohmann::json::array();
  for (const auto& [key, path] : gFound) {
    list.push_back(path);
  }
  return list.empty() ? std::string() : list.dump();
}

void Restore(std::string_view text) {
  gFound.clear();
  if (text.empty()) {
    for (const std::string& variant : VariantsInSave()) {
      Count(variant);
    }
    return;
  }
  const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);
  for (const nlohmann::json& entry : list.is_array() ? list : nlohmann::json::array()) {
    if (entry.is_string()) {
      Count(entry.get<std::string>());
    }
  }
}

}  // namespace

void VariantDiscoveriesDeclare() {
  fabric::content::DeclareWorldSavePart({.name = kSavePart, .save = Save, .restore = Restore});
}

void VariantDiscover(std::string_view requirement) {
  if (Count(requirement)) {
    platform::LogInfo("variants: discovered {}", requirement);
  }
}

bool VariantDiscovered(std::string_view requirement) {
  return gFound.contains(Lowered(requirement));
}

}  // namespace detip::native::modding::variants
