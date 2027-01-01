#include "game/modding/materials/material_asset.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>

#include "game/modding/variants/variant_read.h"

namespace detip::native::modding::materials {

namespace {

constexpr std::string_view kModelMaterial = "TiP/ModelMaterial";
constexpr std::string_view kGraphMaterial = "TiP/Material";
constexpr std::string_view kTexturePrefix = "aid_texture_";
constexpr std::string_view kModelPrefix = "aid_model_";

std::string Prefixed(std::string_view prefix, std::string_view name) {
  return name.starts_with("aid_") ? std::string(name) : std::string(prefix) + std::string(name);
}

// A colour the material has switched on; none when it is off or is no colour.
std::optional<uint32_t> SwitchedColour(const nlohmann::json& values, std::string_view name, std::vector<std::string>& problems) {
  if (!variants::FlagField(values, name)) {
    return std::nullopt;
  }
  const std::string field = std::format("{}_colour", name);
  const std::string text = variants::TextField(values, field);
  const std::optional<uint32_t> colour = variants::ColourOf(text);
  if (!colour) {
    problems.push_back(std::format("{} is \"#RRGGBB\", not \"{}\"", field, text));
  }
  return colour;
}

// A colour a coat names; `fallback` when it names none or what it names is no colour.
std::array<float, 3> CoatColour(const nlohmann::json& values, std::string_view field, const std::array<float, 3>& fallback, std::vector<std::string>& problems) {
  if (!values.contains(field)) {
    return fallback;
  }
  const std::string text = variants::TextField(values, field);
  const std::optional<uint32_t> colour = variants::ColourOf(text);
  if (!colour) {
    problems.push_back(std::format("a coat's {} is \"#RRGGBB\", not \"{}\"", field, text));
    return fallback;
  }
  return {float(*colour >> 16 & 0xFF) / 255.0f, float(*colour >> 8 & 0xFF) / 255.0f, float(*colour & 0xFF) / 255.0f};
}

// An amount of a coat, from none to `most`; `fallback` when the file does not say.
float CoatAmount(const nlohmann::json& values, std::string_view field, float fallback, float most, std::vector<std::string>& problems) {
  const auto found = values.find(field);
  if (found == values.end()) {
    return fallback;
  }
  if (!found->is_number()) {
    problems.push_back(std::format("a coat's {} is a number from 0 to {}", field, most));
    return fallback;
  }
  return std::clamp(found->get<float>(), 0.0f, most);
}

// The texture names a coat lists.
std::vector<std::string> CoatSlots(const nlohmann::json& values, std::string_view field, std::vector<std::string>& problems) {
  std::vector<std::string> slots;
  const auto found = values.find(field);
  if (found == values.end()) {
    return slots;
  }
  for (const nlohmann::json& slot : *found) {
    if (slot.is_string()) {
      slots.push_back(slot.get<std::string>());
    } else {
      problems.push_back(std::format("a coat's {} are names of the model's texture slots", field));
    }
  }
  return slots;
}

// Which of the parts it names a coat covers.
render::models::CoatParts CoatPartsOf(const nlohmann::json& values, std::vector<std::string>& problems) {
  const auto found = values.find("parts");
  if (found == values.end() || *found == "all") {
    return render::models::CoatParts::kAll;
  }
  if (*found != "hide") {
    problems.push_back("a coat's parts are \"all\" or \"hide\", a pinata's fur and skin without its eyes and mouth");
  }
  return render::models::CoatParts::kHide;
}

constexpr float kMostGlow = 8.0f;

std::vector<render::models::Coat> ReadCoats(const nlohmann::json& values, std::vector<std::string>& problems) {
  std::vector<render::models::Coat> coats;
  const auto found = values.find("coats");
  if (found == values.end()) {
    return coats;
  }
  if (!found->is_array()) {
    problems.push_back("coats is a list");
    return coats;
  }
  for (const nlohmann::json& entry : *found) {
    if (!entry.is_object()) {
      problems.push_back("a coat is a table of its values");
      continue;
    }
    render::models::Coat coat;
    coat.slots = CoatSlots(entry, "slots", problems);
    coat.except = CoatSlots(entry, "except", problems);
    coat.parts = CoatPartsOf(entry, problems);
    coat.colour = CoatColour(entry, "colour", coat.colour, problems);
    coat.bare = CoatAmount(entry, "bare", coat.bare, 1.0f, problems);
    coat.picture = CoatAmount(entry, "picture", coat.picture, 1.0f, problems);
    coat.relief = CoatAmount(entry, "relief", coat.relief, 1.0f, problems);
    coat.metal = CoatAmount(entry, "metal", coat.metal, 1.0f, problems);
    coat.shine = CoatAmount(entry, "shine", coat.shine, 1.0f, problems);
    coat.hold = CoatAmount(entry, "hold", coat.hold, 1.0f, problems);
    coat.glow = CoatColour(entry, "glow_colour", coat.colour, problems);
    const float glow = CoatAmount(entry, "glow", 0.0f, kMostGlow, problems);
    for (float& channel : coat.glow) {
      channel *= glow;
    }
    coats.push_back(std::move(coat));
  }
  return coats;
}

}  // namespace

std::optional<Material> ReadMaterial(std::string_view path, std::string_view type, const nlohmann::json& values, std::vector<std::string>& problems) {
  if (type == kGraphMaterial) {
    problems.push_back("graph materials are not drawn yet, so what wears it keeps its own looks");
    return std::nullopt;
  }
  if (type != kModelMaterial) {
    problems.push_back(std::format("the game has no material type \"{}\"", type));
    return std::nullopt;
  }
  Material material{.path = std::string(path)};
  material.textures = variants::TextEntries(values, "textures");
  material.game_textures = variants::TextEntries(values, "game_textures");
  for (auto* const textures : {&material.textures, &material.game_textures}) {
    std::erase_if(*textures, [](const auto& entry) { return entry.second.empty(); });
  }
  material.tint = SwitchedColour(values, "tint", problems);
  material.multiply = SwitchedColour(values, "multiply", problems);
  if (const auto grayscale = values.find("grayscale"); grayscale != values.end() && grayscale->is_number()) {
    material.grayscale = std::clamp(grayscale->get<float>(), 0.0f, 1.0f);
  }
  material.coats = ReadCoats(values, problems);
  return material;
}

GameTextureName GameTextureNameOf(std::string_view text) {
  const size_t at = text.find('/');
  if (at == std::string_view::npos) {
    return {.asset = Prefixed(kTexturePrefix, text)};
  }
  return {.asset = Prefixed(kModelPrefix, text.substr(0, at)), .slot = std::string(text.substr(at + 1))};
}

std::optional<int32_t> SlotNumberOf(std::string_view slot) {
  int32_t number = 0;
  if (!slot.starts_with('#')) {
    return std::nullopt;
  }
  const auto [end, error] = std::from_chars(slot.data() + 1, slot.data() + slot.size(), number);
  return error == std::errc() && end == slot.data() + slot.size() && number > 0 ? std::optional(number - 1) : std::nullopt;
}

}  // namespace detip::native::modding::materials
