#include "game/modding/variants/variant_assets.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <optional>
#include <utility>

#include "fabric/content/content.h"
#include "fabric/game_api.h"
#include "game/modding/variants/variant_pictures.h"

namespace detip::native::modding::variants {

namespace {

using fabric::content::AssetFieldDecl;
using fabric::content::Container;
using fabric::content::GameAsset;
using fabric::content::PropertyType;
using Lines = std::vector<std::string>;

constexpr std::string_view kTexture = "Texture";
constexpr std::string_view kModifiersStruct = "TiP/PatternModifiers";
// The parts a pattern is made for at most; more still draw, as a palette has a colour for every grey.
constexpr size_t kMostParts = 64;
// How many greys a message lists before it says how many more there are.
constexpr size_t kListedGreys = 12;

VariantAssets gAssets;

// "36, 73 and 4 more".
std::string Listed(const std::vector<uint8_t>& greys) {
  std::string text;
  for (size_t i = 0; i < std::min(greys.size(), kListedGreys); ++i) {
    text += std::format("{}{}", i == 0 ? "" : ", ", greys[i]);
  }
  return greys.size() > kListedGreys ? std::format("{} and {} more", text, greys.size() - kListedGreys) : text;
}

PictureInfo PictureOf(const std::string& texture) {
  std::string why;
  const std::optional<std::filesystem::path> file = fabric::content::TexturePictureOf(texture, &why);
  return file ? PictureInfoOf(*file) : PictureInfo{.error = why};
}

// The greys of all a pattern's pictures, ascending: its parts, which a palette colours alike in every slot.
std::vector<uint8_t> PartsOf(const Pattern& pattern) {
  std::vector<uint8_t> parts;
  for (const auto& [slot, texture] : pattern.slots) {
    const PictureInfo picture = PictureOf(texture);
    parts.insert(parts.end(), picture.greys.begin(), picture.greys.end());
  }
  std::ranges::sort(parts);
  parts.erase(std::ranges::unique(parts).begin(), parts.end());
  return parts;
}

// The checks. A check's problems keep an asset from loading, and it runs before the others are there, so what an asset
// names besides its pictures is only warned about once everything has loaded.

Lines CheckPattern(const std::string& json) {
  const Pattern pattern = ReadPattern({}, json);
  Lines problems;
  if (pattern.pinata.empty()) {
    problems.push_back("it does not say which pinata it is for");
  }
  if (pattern.model.empty()) {
    problems.push_back("it does not name the pinata's model, whose texture slots it is drawn over");
  }
  if (pattern.slots.empty()) {
    problems.push_back("it has no slot: one of the model's texture slots with its picture");
  }
  for (const auto& [slot, texture] : pattern.slots) {
    if (slot.empty()) {
      problems.push_back("a slot has no name");
    } else if (texture.empty()) {
      problems.push_back(std::format("the slot {} has no picture", slot));
    } else if (const PictureInfo picture = PictureOf(texture); !picture.error.empty()) {
      problems.push_back(std::format("the slot {}'s picture cannot be read: {}", slot, picture.error));
    } else if (!picture.grey) {
      problems.push_back(std::format("the slot {}'s picture is not grey: each texel's red, green and blue are one number, a part's", slot));
    }
  }
  for (const auto& [slot, modifiers] : pattern.modifiers) {
    for (const ModifierKind& kind : ModifierKinds()) {
      const std::optional<Modifier>& modifier = modifiers.*kind.member;
      if (!modifier || modifier->mode == ModifierMode::kFull) {
        continue;
      }
      if (modifier->texture.empty()) {
        problems.push_back(std::format("the slot {}'s {} modifier has no texture", slot, kind.label));
      } else if (const PictureInfo picture = PictureOf(modifier->texture); !picture.error.empty()) {
        problems.push_back(std::format("the texture of the slot {}'s {} modifier cannot be read: {}", slot, kind.label, picture.error));
      }
    }
  }
  return problems;
}

void WarnModifiers(const Pattern& pattern, Lines& warnings) {
  for (const auto& [slot, modifiers] : pattern.modifiers) {
    if (std::ranges::none_of(pattern.slots, [&](const auto& entry) { return Lowered(entry.first) == Lowered(slot); })) {
      warnings.push_back(std::format("it has modifiers for the slot {}, which it has no picture for, so they do nothing", slot));
    }
    for (const ModifierKind& kind : ModifierKinds()) {
      const std::optional<Modifier>& modifier = modifiers.*kind.member;
      if (!modifier) {
        continue;
      }
      if (!modifier->texture.empty()) {
        const PictureInfo picture = PictureOf(modifier->texture);
        if (modifier->mode == ModifierMode::kMask && !picture.grey) {
          warnings.push_back(std::format("the slot {}'s {} mask is not grey: only its red is read, white where it applies", slot, kind.label));
        }
        if (modifier->mode == ModifierMode::kColour && picture.opaque) {
          warnings.push_back(std::format("the slot {}'s {} texture has no clear texels, so it covers the slot's whole pattern", slot, kind.label));
        }
      }
      if (kind.has_amount && modifier->amount <= 0.0f) {
        warnings.push_back(std::format("the slot {}'s {} amount is 0, so the modifier does nothing", slot, kind.label));
      }
    }
  }
}

Lines WarnPattern(const std::string& json) {
  const Pattern pattern = ReadPattern({}, json);
  Lines warnings;
  const size_t parts = PartsOf(pattern).size();
  if (parts > kMostParts) {
    warnings.push_back(std::format("its pictures have {} greys: a pattern is made for at most {} parts", parts, kMostParts));
  }
  for (size_t i = 1; i < pattern.slots.size(); ++i) {
    if (PictureOf(pattern.slots[i].second).greys != PictureOf(pattern.slots[0].second).greys) {
      warnings.push_back(std::format("the slot {}'s picture has other greys than {}'s, and a palette colours a grey alike in every slot", pattern.slots[i].first, pattern.slots[0].first));
    }
  }
  WarnModifiers(pattern, warnings);
  return warnings;
}

Lines CheckPalette(const std::string& text) {
  const nlohmann::json json = ParseObject(text);
  Lines problems;
  if (TextField(json, "pattern").empty()) {
    problems.push_back("it does not say which pattern it colours");
  }
  for (const auto& [key, colour] : TextEntries(json, "colours")) {
    if (!GreyOf(key)) {
      problems.push_back(std::format("\"{}\" is not a grey: a colour's key is its grey, 0 to 255", key));
    } else if (!ColourOf(colour)) {
      problems.push_back(std::format("the colour of the grey {} is not \"#RRGGBB\"", key));
    }
  }
  return problems;
}

// A pattern another asset names; none when it did not load.
std::optional<Pattern> LoadedPattern(const std::string& path) {
  const std::optional<GameAsset> asset = fabric::content::FindGameAsset(path);
  return asset ? std::optional(ReadPattern(asset->path, asset->json)) : std::nullopt;
}

Lines WarnPalette(const std::string& json) {
  const Palette palette = ReadPalette({}, json);
  const std::optional<Pattern> pattern = LoadedPattern(palette.pattern);
  if (!pattern) {
    return {std::format("its pattern {} is not loaded", palette.pattern)};
  }
  const std::vector<uint8_t> parts = PartsOf(*pattern);
  std::vector<uint8_t> missing;
  std::vector<uint8_t> extra;
  std::ranges::copy_if(parts, std::back_inserter(missing), [&](uint8_t part) { return !palette.colours.contains(part); });
  for (const auto& [grey, colour] : palette.colours) {
    if (!std::ranges::binary_search(parts, grey)) {
      extra.push_back(grey);
    }
  }
  Lines warnings;
  if (!missing.empty()) {
    warnings.push_back(std::format("it has no colour for the greys {}: they are black", Listed(missing)));
  }
  if (!extra.empty()) {
    warnings.push_back(std::format("it has colours for greys its pattern does not use: {}", Listed(extra)));
  }
  return warnings;
}

Lines CheckRequirement(const std::string& text) {
  const nlohmann::json json = ParseObject(text);
  const Requirement requirement = ReadRequirement({}, text);
  Lines problems;
  if (requirement.pinata.empty() && requirement.pinatas.empty()) {
    problems.push_back("it does not say which pinata becomes the variant");
  }
  if (requirement.replaces == Replaces::kNew && requirement.item.empty() && !requirement.given) {
    problems.push_back("it does not say what the pinata eats to become the variant");
  }
  const bool painted = requirement.traits.material.empty() || !requirement.pattern.empty();  // else its material is its whole look
  if (painted && requirement.pattern.empty()) {
    problems.push_back("it has no pattern to wear");
  }
  if (painted && requirement.palette.empty()) {
    problems.push_back("it has no palette for its pattern");
  }
  if (requirement.replace_item && requirement.item.empty()) {
    problems.push_back("it takes the place of the game's item without saying what the pinata eats");
  }
  if (FlagField(json, "own_velvet") && !requirement.velvet) {
    problems.push_back("its velvet colour is not \"#RRGGBB\"");
  }
  return problems;
}

Lines WarnRequirement(const std::string& json) {
  const Requirement requirement = ReadRequirement({}, json);
  Lines warnings;
  const bool painted = requirement.traits.material.empty() || !requirement.pattern.empty();
  if (!painted) {
    return warnings;  // a material is its whole look, and the materials say themselves what is wrong with one
  }
  if (const std::optional<Pattern> pattern = LoadedPattern(requirement.pattern); !pattern) {
    warnings.push_back(std::format("its pattern {} is not loaded", requirement.pattern));
  } else if (requirement.pinatas.empty() && Lowered(pattern->pinata) != Lowered(requirement.pinata)) {
    warnings.push_back(std::format("its pattern is for {}, not {}", pattern->pinata, requirement.pinata));
  }
  if (const std::optional<GameAsset> palette = fabric::content::FindGameAsset(requirement.palette); !palette) {
    warnings.push_back(std::format("its palette {} is not loaded", requirement.palette));
  } else if (const std::string pattern = ReadPalette({}, palette->json).pattern; Lowered(pattern) != Lowered(requirement.pattern)) {
    warnings.push_back(std::format("its palette colours {}, not its pattern", pattern));
  }
  if (requirement.replaces != Replaces::kNew) {
    Lines replacing;
    for (const GameAsset& asset : fabric::content::GameAssets(kRequirementType)) {
      const Requirement other = ReadRequirement(asset.path, asset.json);
      if (other.replaces == requirement.replaces && Lowered(other.pinata) == Lowered(requirement.pinata)) {
        replacing.push_back(asset.path);
      }
    }
    if (replacing.size() > 1) {
      warnings.push_back(std::format("{} assets take the place of this look: {}, the last loaded, is the one worn", replacing.size(), replacing.back()));
    }
  }
  return warnings;
}

// Whether a requirement changes what the game does: one that a pinata becomes by eating does, one that only takes the
// place of a look does not.
bool RequirementActs(const std::string& json) {
  const Requirement requirement = ReadRequirement({}, json);
  return requirement.replaces == Replaces::kNew || (HasItem(requirement.replaces) && requirement.replace_item);
}

// The declarations. The names, the paths and the defaults are the old build's, which the mods' files hold.

AssetFieldDecl Text(std::string name, std::string help, std::string value = {}) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString}, .value = std::move(value), .help = std::move(help)};
}
AssetFieldDecl Flag(std::string name, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kBool}, .value = false, .help = std::move(help)};
}
AssetFieldDecl Asset(std::string name, std::string_view of, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kAsset, .of = std::string(of)}, .help = std::move(help)};
}
AssetFieldDecl Map(std::string name, PropertyType type, std::string_view of, std::string help) {
  return {.name = std::move(name), .type = {.type = type, .of = std::string(of), .container = Container::kMap}, .help = std::move(help)};
}

AssetFieldDecl List(std::string name, fabric::content::ValueType of, std::string help) {
  of.container = Container::kArray;
  return {.name = std::move(name), .type = std::move(of), .help = std::move(help)};
}

void DeclareModifiers(fabric::Namespace& tip) {
  std::vector<fabric::content::PropertyDecl> fields;
  for (const ModifierKind& kind : ModifierKinds()) {
    const std::string field(kind.field);
    const std::string enum_name(kind.enum_name);
    std::vector<std::pair<std::string, int64_t>> modes;
    for (const auto& [name, mode] : kind.modes) {
      modes.emplace_back(name, static_cast<int64_t>(mode));
    }
    tip.Enum(enum_name, std::move(modes));
    fields.push_back({.name = field, .type = {.type = PropertyType::kBool}, .value = false, .help = std::string(kind.help)});
    fields.push_back({.name = field + "_type", .type = {.type = PropertyType::kEnum, .of = "tip." + enum_name}, .value = kind.modes.front().first, .help = "How its texture is read"});
    fields.push_back({.name = field + "_texture", .type = {.type = PropertyType::kAsset, .of = std::string(kTexture)}, .help = "Laid over the slot as its picture is"});
    if (kind.has_amount) {
      fields.push_back({.name = field + "_amount", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "How strong it is"});
    }
  }
  fabric::content::DeclareStruct({.path = std::string(kModifiersStruct), .help = "What a pattern's slot does besides showing its parts' colours", .fields = std::move(fields)});
}

}  // namespace

const Pattern* VariantAssets::FindPattern(std::string_view path) const {
  const auto found = patterns.find(Lowered(path));
  return found != patterns.end() ? &found->second : nullptr;
}

const Palette* VariantAssets::FindPalette(std::string_view path) const {
  const auto found = palettes.find(Lowered(path));
  return found != palettes.end() ? &found->second : nullptr;
}

const Requirement* VariantAssets::FindRequirement(std::string_view path) const {
  const auto found = std::ranges::find_if(requirements, [&](const Requirement& requirement) { return Lowered(requirement.path) == Lowered(path); });
  return found != requirements.end() ? &*found : nullptr;
}

void VariantAssetsDeclare() {
  using fabric::content::DeclareAssetType;
  fabric::Namespace tip("tip");
  DeclareModifiers(tip);
  tip.Enum("VariantLook", ReplacesNames());
  tip.Enum("VariantImmunity", ImmunityNames());
  tip.Enum("VariantWildcard", WildcardKindNames());
  DeclareAssetType({
      .path = std::string(kPatternType),
      .kind = "pinata_pattern",
      .label = "Pinata Pattern",
      .help = "A species' parts as greyscale pictures over its model's texture slots: each grey is a part, which a palette colours",
      .fields = {
          Text("pinata", "The species it is for"),
          Text("model", "The species' model, whose texture slots its pictures are drawn over"),
          Map("slots", PropertyType::kAsset, kTexture, "Each colour texture slot of the model it patterns, with its picture"),
          Map("modifiers", PropertyType::kStruct, kModifiersStruct, "Each patterned slot's modifiers, by the slot's name"),
          Flag("keep_game_glow", "Whether the model's own glow stays while the pattern is worn"),
          Asset("preview_palette", kPaletteType, "For the old build's editor"),
          Flag("show_animations", "For the old build's editor"),
      },
      .check = CheckPattern,
      .warn = WarnPattern,
      .simulation = false,
  });
  DeclareAssetType({
      .path = std::string(kPaletteType),
      .kind = "pinata_palette",
      .label = "Pinata Palette",
      .help = "A colour for each grey of a pinata pattern: the colours of a variant's parts",
      .fields = {
          Asset("pattern", kPatternType, "The pattern it colours"),
          Map("colours", PropertyType::kString, {}, "A colour, \"#RRGGBB\", for each grey of the pattern; a grey without one is black"),
          Flag("show_animations", "For the old build's editor"),
          Map("exposed_values", PropertyType::kString, {}, "Its values for the exposed properties of its pattern's patches, as JSON"),
      },
      .check = CheckPalette,
      .warn = WarnPalette,
      .simulation = false,
  });
  DeclareAssetType({
      .path = std::string(kRequirementType),
      .kind = "variant_requirement",
      .label = "Variant Requirement",
      .help = "A custom variant of a species: what a resident eats to become it, and the pattern and palette it wears from then on",
      .fields = {
          Text("pinata", "The species that becomes the variant"),
          List("pinatas", {.type = PropertyType::kString}, "More species, or \"all\" for every one"),
          {.name = "replaces", .type = {.type = PropertyType::kEnum, .of = "tip.VariantLook"}, .help = "New for a variant of its own, or the look of the game's it takes the place of"},
          Flag("replace_item", "Whether its item takes the place of the game's, for one of the game's variants"),
          Text("item", "What a resident of the species eats to become it"),
          Flag("given", "Whether no meal makes it: a world's visitors or a script do"),
          Flag("add_to_diet", "Whether the item joins the species' diet"),
          Flag("fed_only", "Whether the species eats the item only when the player feeds it"),
          Asset("material", "Material", "The material it wears, in the place of a pattern and a palette"),
          Asset("pattern", kPatternType, "The pattern it wears"),
          Asset("palette", kPaletteType, "The palette its pattern is coloured with"),
          Flag("own_velvet", "Whether its velvet, the soft paper rim, is tinted in a colour of its own"),
          Text("velvet", "The colour its velvet is tinted with, \"#RRGGBB\"", "#FFFFFF"),
          Text("name", "What a pinata is called from the day it is the variant, \"{species}\" standing for its species"),
          Map("names", PropertyType::kString, {}, "Its name in other languages, by their codes"),
          {.name = "scale", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "Its size against its species'"},
          {.name = "price", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "Its value against what the game makes it"},
          List("immune", {.type = PropertyType::kEnum, .of = "tip.VariantImmunity"}, "What leaves it alone"),
          {.name = "wildcard", .type = {.type = PropertyType::kEnum, .of = "tip.VariantWildcard"}, .help = "The wildcard it is, by how a player's own garden can breed one of its species: never, by any romance, by one of two wildcards, or only by a trade"},
          Flag("famous", "Whether it counts for the achievement Famous Pinata"),
          Flag("resident", "Whether it lives in the garden as soon as it is there, whatever the garden has"),
          {.name = "for_each_garden", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "How many of each species a garden may ever have, 0 for no limit"},
      },
      .check = CheckRequirement,
      .warn = WarnRequirement,
      .affects_simulation = RequirementActs,
  });
}

void VariantAssetsRead() {
  VariantAssets assets;
  for (const GameAsset& asset : fabric::content::GameAssets(kPatternType)) {
    assets.patterns[Lowered(asset.path)] = ReadPattern(asset.path, asset.json);
  }
  for (const GameAsset& asset : fabric::content::GameAssets(kPaletteType)) {
    assets.palettes[Lowered(asset.path)] = ReadPalette(asset.path, asset.json);
  }
  for (const GameAsset& asset : fabric::content::GameAssets(kRequirementType)) {
    assets.requirements.push_back(ReadRequirement(asset.path, asset.json));
  }
  gAssets = std::move(assets);
}

const VariantAssets& LoadedVariantAssets() {
  return gAssets;
}

}  // namespace detip::native::modding::variants
