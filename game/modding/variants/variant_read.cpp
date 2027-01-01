#include "game/modding/variants/variant_read.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>

namespace detip::native::modding::variants {

namespace {

std::optional<Modifier> ReadModifier(const nlohmann::json& slot, const ModifierKind& kind) {
  if (!FlagField(slot, kind.field)) {
    return std::nullopt;
  }
  const std::string field(kind.field);
  const std::string name = TextField(slot, field + "_type");
  const auto mode = std::ranges::find_if(kind.modes, [&](const auto& entry) { return Lowered(entry.first) == Lowered(name); });
  Modifier modifier;
  modifier.mode = mode != kind.modes.end() ? mode->second : kind.modes.front().second;
  modifier.texture = modifier.mode != ModifierMode::kFull ? TextField(slot, field + "_texture") : std::string();
  if (kind.has_amount) {
    modifier.amount = std::max(NumberField(slot, field + "_amount").value_or(1.0f), 0.0f);
    modifier.amount = kind.most > 0.0f ? std::min(modifier.amount, kind.most) : modifier.amount;
  }
  return modifier;
}

std::map<std::string, SlotModifiers> ReadModifiers(const nlohmann::json& pattern) {
  std::map<std::string, SlotModifiers> modifiers;
  const auto found = pattern.find("modifiers");
  if (found == pattern.end() || !found->is_array()) {
    return modifiers;
  }
  for (const nlohmann::json& pair : *found) {
    if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_object()) {
      continue;
    }
    SlotModifiers slot;
    for (const ModifierKind& kind : ModifierKinds()) {
      slot.*kind.member = ReadModifier(pair[1], kind);
    }
    if (slot.emissive || slot.metallic || slot.features) {
      modifiers[pair[0].get<std::string>()] = std::move(slot);
    }
  }
  return modifiers;
}

}  // namespace

const std::vector<ModifierKind>& ModifierKinds() {
  static const std::vector<ModifierKind> kinds = {
      {.field = "emissive", .label = "Emissive", .help = "Makes the slot glow in the dark, in its parts' palette colours or a picture's own", .enum_name = "PatternEmissive", .member = &SlotModifiers::emissive, .modes = {{"Mask", ModifierMode::kMask}, {"Colour", ModifierMode::kColour}}, .has_amount = true},
      {.field = "metallic", .label = "Metallic", .help = "Makes the slot metal: the game's chrome reflected, tinted by each part's palette colour", .enum_name = "PatternMetallic", .member = &SlotModifiers::metallic, .modes = {{"Mask", ModifierMode::kMask}, {"Full", ModifierMode::kFull}}, .has_amount = true, .most = 1.0f},
      {.field = "features", .label = "Features", .help = "Keeps the pinata's eyes and mouth, or anything else that is not its body, out of the pattern", .enum_name = "PatternFeatures", .member = &SlotModifiers::features, .modes = {{"Mask", ModifierMode::kMask}, {"Colour", ModifierMode::kColour}}},
  };
  return kinds;
}

const std::vector<std::pair<std::string, int64_t>>& ReplacesNames() {
  static const std::vector<std::pair<std::string, int64_t>> names = {{"New", 0}, {"Wild", 1}, {"Resident", 2}, {"Variant1", 3}, {"Variant2", 4}, {"Variant3", 5}};
  return names;
}

const std::vector<std::pair<std::string, int64_t>>& ImmunityNames() {
  static const std::vector<std::pair<std::string, int64_t>> names = {{"None", 0}, {"Fights", 1}, {"Sickness", 2}, {"Ruffians", 4}, {"Dastardos", 8}};
  return names;
}

const std::vector<std::pair<std::string, int64_t>>& WildcardKindNames() {
  static const std::vector<std::pair<std::string, int64_t>> names = {{"None", 0}, {"Bred", 1}, {"Paired", 2}, {"Traded", 3}};
  return names;
}

bool HasItem(Replaces look) {
  return look == Replaces::kNew || look >= Replaces::kVariant1;
}

nlohmann::json ParseObject(std::string_view text) {
  nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
  return json.is_object() ? json : nlohmann::json();
}

std::string TextField(const nlohmann::json& json, std::string_view key) {
  const auto found = json.find(key);
  return found != json.end() && found->is_string() ? found->get<std::string>() : std::string();
}

bool FlagField(const nlohmann::json& json, std::string_view key) {
  const auto found = json.find(key);
  return found != json.end() && found->is_boolean() && found->get<bool>();
}

std::optional<float> NumberField(const nlohmann::json& json, std::string_view key) {
  const auto found = json.find(key);
  return found != json.end() && found->is_number() ? std::optional(found->get<float>()) : std::nullopt;
}

std::vector<std::string> TextList(const nlohmann::json& json, std::string_view key) {
  std::vector<std::string> texts;
  const auto found = json.find(key);
  if (found != json.end() && found->is_array()) {
    for (const nlohmann::json& text : *found) {
      if (text.is_string()) {
        texts.push_back(text.get<std::string>());
      }
    }
  }
  return texts;
}

std::vector<std::pair<std::string, std::string>> TextEntries(const nlohmann::json& json, std::string_view key) {
  std::vector<std::pair<std::string, std::string>> entries;
  const auto found = json.find(key);
  if (found == json.end() || !found->is_array()) {
    return entries;
  }
  for (const nlohmann::json& pair : *found) {
    if (pair.is_array() && pair.size() == 2 && pair[0].is_string()) {
      entries.emplace_back(pair[0].get<std::string>(), pair[1].is_string() ? pair[1].get<std::string>() : std::string());
    }
  }
  return entries;
}

std::optional<uint8_t> GreyOf(std::string_view key) {
  unsigned value = 0;
  const char* const end = key.data() + key.size();
  const auto [stop, error] = std::from_chars(key.data(), end, value);
  return !key.empty() && error == std::errc() && stop == end && value <= 255 ? std::optional(static_cast<uint8_t>(value)) : std::nullopt;
}

std::optional<uint32_t> ColourOf(std::string_view text) {
  if (text.size() != 7 || text[0] != '#') {
    return std::nullopt;
  }
  uint32_t colour = 0;
  const char* const end = text.data() + text.size();
  const auto [stop, error] = std::from_chars(text.data() + 1, end, colour, 16);
  return error == std::errc() && stop == end ? std::optional(colour) : std::nullopt;
}

std::string Lowered(std::string_view text) {
  std::string lower(text);
  std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lower;
}

Pattern ReadPattern(std::string_view path, std::string_view text) {
  const nlohmann::json json = ParseObject(text);
  return {.path = std::string(path), .pinata = TextField(json, "pinata"), .model = TextField(json, "model"), .slots = TextEntries(json, "slots"), .modifiers = ReadModifiers(json), .keep_game_glow = FlagField(json, "keep_game_glow")};
}

Palette ReadPalette(std::string_view path, std::string_view text) {
  const nlohmann::json json = ParseObject(text);
  Palette palette{.path = std::string(path), .pattern = TextField(json, "pattern")};
  for (const auto& [key, value] : TextEntries(json, "colours")) {
    const std::optional<uint8_t> grey = GreyOf(key);
    const std::optional<uint32_t> colour = ColourOf(value);
    if (grey && colour) {
      palette.colours[*grey] = *colour;
    }
  }
  for (auto& [key, value] : TextEntries(json, "exposed_values")) {
    palette.exposed_values[key] = value;
  }
  return palette;
}

std::optional<int64_t> NamedValue(const std::vector<std::pair<std::string, int64_t>>& names, std::string_view text) {
  const auto found = std::ranges::find_if(names, [&](const auto& entry) { return Lowered(entry.first) == Lowered(text); });
  return found != names.end() ? std::optional(found->second) : std::nullopt;
}

VariantTraits ReadTraits(const nlohmann::json& json) {
  VariantTraits traits{.material = TextField(json, "material"), .name = TextField(json, "name"), .names = TextEntries(json, "names")};
  traits.scale = std::clamp(NumberField(json, "scale").value_or(1.0f), kLeastScale, kMostScale);
  traits.price = std::clamp(NumberField(json, "price").value_or(1.0f), 0.0f, kMostPrice);
  for (const std::string& immunity : TextList(json, "immune")) {
    traits.immune |= static_cast<uint8_t>(NamedValue(ImmunityNames(), immunity).value_or(0));
  }
  traits.wildcard = static_cast<WildcardKind>(NamedValue(WildcardKindNames(), TextField(json, "wildcard")).value_or(0));
  traits.famous = FlagField(json, "famous");
  traits.resident = FlagField(json, "resident");
  traits.for_each_garden = std::max(static_cast<int32_t>(NumberField(json, "for_each_garden").value_or(0.0f)), 0);
  return traits;
}

Requirement ReadRequirement(std::string_view path, std::string_view text) {
  const nlohmann::json json = ParseObject(text);
  Requirement requirement{.path = std::string(path), .pinata = TextField(json, "pinata"), .pinatas = TextList(json, "pinatas"), .given = FlagField(json, "given"), .traits = ReadTraits(json)};
  const std::string replaces = Lowered(TextField(json, "replaces"));
  for (const auto& [name, value] : ReplacesNames()) {
    if (Lowered(name) == replaces) {
      requirement.replaces = static_cast<Replaces>(value);
    }
  }
  requirement.item = TextField(json, "item");
  requirement.replace_item = FlagField(json, "replace_item");
  requirement.add_to_diet = FlagField(json, "add_to_diet");
  requirement.fed_only = FlagField(json, "fed_only");
  requirement.pattern = TextField(json, "pattern");
  requirement.palette = TextField(json, "palette");
  requirement.velvet = FlagField(json, "own_velvet") ? ColourOf(TextField(json, "velvet")) : std::nullopt;
  return requirement;
}

std::array<uint32_t, 256> PaletteRow(const std::vector<uint8_t>& greys, const std::map<uint8_t, uint32_t>& colours) {
  std::array<uint32_t, 256> row;
  row.fill(0xFFFFFFFFu);
  if (greys.empty()) {
    return row;
  }
  for (int grey = 0; grey < 256; ++grey) {
    const uint8_t nearest = *std::ranges::min_element(greys, {}, [&](uint8_t used) { return std::abs(int{used} - grey); });
    const auto colour = colours.find(nearest);
    const uint32_t rgb = colour != colours.end() ? colour->second : 0;
    row[grey] = 0xFF000000u | (rgb & 0xFF) << 16 | (rgb & 0xFF00) | (rgb >> 16 & 0xFF);
  }
  return row;
}

}  // namespace detip::native::modding::variants
