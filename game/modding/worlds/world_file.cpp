#include "game/modding/worlds/world_file.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/modding/variants/variant_read.h"

namespace detip::native::modding::worlds {

namespace {

using json = nlohmann::json;
using fabric::content::AssetFieldDecl;
using fabric::content::PropertyType;
using Problems = std::vector<std::string>;

constexpr std::string_view kTitle = "title";
constexpr std::string_view kAbout = "about";
constexpr std::string_view kBackdrop = "backdrop";
constexpr std::string_view kWeather = "weather";
constexpr std::string_view kLight = "light";

struct LightColour {
  std::string_view name;
  std::optional<Colour> WorldLight::*member;
};
constexpr LightColour kLightColours[] = {{"sun", &WorldLight::sun}, {"ambient", &WorldLight::ambient}, {"models", &WorldLight::models}, {"fog", &WorldLight::fog}};
constexpr std::string_view kFogOpacity = "fog_opacity";

constexpr std::string_view kVisitors = "visitors";
constexpr std::string_view kNobodyYet = "nobody_yet";
constexpr std::string_view kEverySpecies = "all";
constexpr int64_t kMostWeight = 1000;

struct NeedName {
  std::string_view name;
  Need need;
};
constexpr NeedName kNeeds[] = {{"master_romancer", Need::kMasterRomancer}, {"variant_1", Need::kVariant1}, {"variant_2", Need::kVariant2}, {"variant_3", Need::kVariant3}};

std::string ReadText(const json& file, std::string_view name, Problems& problems) {
  const auto found = file.find(name);
  if (found == file.end() || found->is_null()) {
    return {};
  }
  if (!found->is_string()) {
    problems.push_back(std::format("{} is text, not {}", name, found->dump()));
    return {};
  }
  return found->get<std::string>();
}

std::optional<Colour> ReadColour(const json& value) {
  const std::optional<uint32_t> rgb = value.is_string() ? variants::ColourOf(value.get<std::string>()) : std::nullopt;
  if (!rgb) {
    return std::nullopt;
  }
  return Colour{static_cast<uint8_t>(*rgb >> 16), static_cast<uint8_t>(*rgb >> 8), static_cast<uint8_t>(*rgb)};
}

void ReadLight(const json& file, WorldLight& light, Problems& problems) {
  const auto found = file.find(kLight);
  if (found == file.end() || found->is_null()) {
    return;
  }
  if (!found->is_object()) {
    problems.push_back(std::format("{} is an object of its colours, not {}", kLight, found->dump()));
    return;
  }
  for (const auto& [name, value] : found->items()) {
    if (name == kFogOpacity) {
      if (value.is_number() && value.get<double>() >= 0.0 && value.get<double>() <= 1.0) {
        light.fogOpacity = value.get<double>();
      } else {
        problems.push_back(std::format("light: {} is a number from 0 to 1, not {}", name, value.dump()));
      }
      continue;
    }
    const LightColour* known = nullptr;
    for (const LightColour& colour : kLightColours) {
      known = colour.name == name ? &colour : known;
    }
    if (known == nullptr) {
      problems.push_back(std::format("light has no \"{}\"", name));
    } else if (light.*known->member = ReadColour(value); !(light.*known->member)) {
      problems.push_back(std::format("light: {} is a colour as \"#FFE0A0\", not {}", name, value.dump()));
    }
  }
}

// A name or a list of them.
std::vector<std::string> ReadNames(const json& entry, std::string_view name, std::string_view where, Problems& problems) {
  const auto found = entry.find(name);
  std::vector<std::string> names;
  if (found == entry.end()) {
    return names;
  }
  for (const json& each : found->is_array() ? *found : json::array({*found})) {
    if (each.is_string()) {
      names.push_back(each.get<std::string>());
    } else {
      problems.push_back(std::format("{}: {} is a name or a list of names, not {}", where, name, each.dump()));
    }
  }
  return names;
}

// One entry; none for one that says no species, as it would let every one in by a slip.
std::optional<WorldVisitor> ReadVisitor(const json& entry, std::string_view where, Problems& problems) {
  if (!entry.is_object() || !entry.contains("species")) {
    problems.push_back(std::format("{} names no species", where));
    return std::nullopt;
  }
  WorldVisitor visitor;
  visitor.species = ReadNames(entry, "species", where, problems);
  if (visitor.species.empty()) {
    return std::nullopt;
  }
  if (std::ranges::contains(visitor.species, kEverySpecies)) {
    visitor.species.clear();
  }
  if (const auto variant = entry.find("variant"); variant != entry.end() && variant->is_string()) {
    visitor.variant = variant->get<std::string>();
  }
  for (const std::string& name : ReadNames(entry, "needs", where, problems)) {
    if (const auto known = std::ranges::find(kNeeds, name, &NeedName::name); known != std::end(kNeeds)) {
      visitor.needs.push_back(known->need);
    } else {
      problems.push_back(std::format("{} needs \"{}\", which is nothing a player can have of a species, so nobody comes by it", where, name));
      return std::nullopt;
    }
  }
  visitor.bait = ReadNames(entry, "bait", where, problems);
  if (const auto weight = entry.find("weight"); weight != entry.end()) {
    if (weight->is_number_integer() && weight->get<int64_t>() >= 0 && weight->get<int64_t>() <= kMostWeight) {
      visitor.weight = weight->get<int64_t>();
    } else {
      problems.push_back(std::format("{}: weight is a whole number from 0 to {}, not {}", where, kMostWeight, weight->dump()));
    }
  }
  return visitor;
}

std::optional<std::vector<WorldVisitor>> ReadVisitors(const json& file, Problems& problems) {
  const auto found = file.find(kVisitors);
  if (found == file.end() || found->is_null()) {
    return std::nullopt;
  }
  std::vector<WorldVisitor> visitors;
  if (!found->is_array()) {
    problems.push_back(std::format("{} is a list, not {}, so nobody comes", kVisitors, found->dump()));
    return visitors;
  }
  for (size_t i = 0; i < found->size(); ++i) {
    if (std::optional<WorldVisitor> visitor = ReadVisitor((*found)[i], std::format("{} {}", kVisitors, i + 1), problems)) {
      visitors.push_back(*std::move(visitor));
    }
  }
  return visitors;
}

AssetFieldDecl TextField(std::string_view name, PropertyType type, std::string label, std::string help) {
  return {.name = std::string(name), .type = {.type = type}, .label = std::move(label), .help = std::move(help)};
}

}  // namespace

void DeclareWorldFile() {
  fabric::content::DeclareWorldFields({
      TextField(kTitle, PropertyType::kText, "Title", "Its name, on its signpost and in the question a player is asked there; the file's own name when left out"),
      TextField(kAbout, PropertyType::kText, "About", "What its signpost says of it"),
      TextField(kBackdrop, PropertyType::kString, "Backdrop", "The scenery round its garden: a Model asset, or a model of the game's by its name (from TiP/Models); the template's when left out"),
      TextField(kWeather, PropertyType::kString, "Weather", "The game's world whose sky and weather it has: TiP/Garden, TiP/Arctic or TiP/Desert; the template's when left out"),
      TextField(kLight, PropertyType::kJson, "Light", "Its colours of light and fog as \"#RRGGBB\" (sun, ambient, models, fog) and fog_opacity from 0 to 1; each the template's when left out"),
      TextField(kVisitors, PropertyType::kJson, "Visitors", "Who comes: a list of species, each with the variant it is, what the player needs for it and the bait that catches it. An empty list for nobody, the template's species when left out"),
      TextField(kNobodyYet, PropertyType::kText, "Nobody Yet", "What a player is told on arriving while nobody of the visitors can come: say what to do about it"),
  });
}

WorldFile ReadWorldFile(std::string_view text, Problems& problems) {
  const json file = json::parse(text, nullptr, false);
  WorldFile world;
  if (!file.is_object()) {
    return world;
  }
  world.title = ReadText(file, kTitle, problems);
  world.about = ReadText(file, kAbout, problems);
  world.backdrop = ReadText(file, kBackdrop, problems);
  world.weather = ReadText(file, kWeather, problems);
  ReadLight(file, world.light, problems);
  world.nobodyYet = ReadText(file, kNobodyYet, problems);
  world.visitors = ReadVisitors(file, problems);
  return world;
}

}  // namespace detip::native::modding::worlds
