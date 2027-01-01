#pragma once

// What the three asset kinds of a custom variant say (docs/native_fabric_variants.md 2), read from their JSON: a pattern
// (the species' parts as greyscale pictures), a palette (a colour for each part) and a requirement (what a pinata eats to
// become the variant, or which of the game's own looks it takes the place of). Reading never fails: a field that is missing
// or of another type takes its default, as it did in the old build. variant_assets.h declares the kinds and checks them.
//
// Any thread.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::modding::variants {

// How a slot's modifier reads its picture.
enum class ModifierMode : uint8_t { kMask, kColour, kFull };

// Something a patterned slot does besides showing its parts' colours.
struct Modifier {
  ModifierMode mode = ModifierMode::kMask;
  std::string texture;  // empty for kFull
  float amount = 1.0f;
};

// A slot's modifiers, each only when added: it glows, it is metal, or it shows the pinata's own eyes and mouth.
struct SlotModifiers {
  std::optional<Modifier> emissive;
  std::optional<Modifier> metallic;
  std::optional<Modifier> features;
};

// One of the three, as the files name it.
struct ModifierKind {
  std::string_view field;      // "emissive", and "emissive_type", "emissive_texture", "emissive_amount" beside it
  std::string_view label;
  std::string_view help;
  std::string_view enum_name;  // of its modes, under tip
  std::optional<Modifier> SlotModifiers::*member;
  std::vector<std::pair<std::string, ModifierMode>> modes;  // the first is what a missing or unknown name means
  bool has_amount = false;
  float most = 0.0f;  // the amount is held at this, 0 for no limit
};
const std::vector<ModifierKind>& ModifierKinds();

struct Pattern {
  std::string path;
  std::string pinata;  // the species by its short name ("rabbit")
  std::string model;   // without aid_model_ ("pinata_actor_animal_rabbitnew_default")
  // The Texture asset over each of the model's colour texture slots, in the file's order.
  std::vector<std::pair<std::string, std::string>> slots;
  std::map<std::string, SlotModifiers> modifiers;  // by slot
  bool keep_game_glow = false;
};

struct Palette {
  std::string path;
  std::string pattern;
  std::map<uint8_t, uint32_t> colours;                // 0xRRGGBB by grey
  std::map<std::string, std::string> exposed_values;  // JSON text by the property's key ("Mod/Patch/Component/property")
};

// The look a requirement gives: a variant of its own, or one in the place of a look of the game's.
enum class Replaces : uint8_t { kNew, kWild, kResident, kVariant1, kVariant2, kVariant3 };
const std::vector<std::pair<std::string, int64_t>>& ReplacesNames();

// What of the game leaves a variant alone, as a visitor and as a resident.
enum class Immunity : uint8_t { kFights = 1, kSickness = 2, kRuffians = 4, kDastardos = 8 };
const std::vector<std::pair<std::string, int64_t>>& ImmunityNames();

// The wildcard a variant is, by how a player's own profile can come by that kind of its species.
enum class WildcardKind : uint8_t {
  kNone,
  kBred,    // the kind any romance can give
  kPaired,  // the one of the other two that a romance of two wildcards gives in this profile
  kTraded,  // the one it never gives in it
};
const std::vector<std::pair<std::string, int64_t>>& WildcardKindNames();

// What a variant is beside its colours (docs/native_fabric_variants.md 17); nothing for one that says nothing of it.
struct VariantTraits {
  std::string material;                                  // a material asset, worn in the place of a pattern and a palette
  std::string name;                                      // its own name, "{species}" standing for its species'
  std::vector<std::pair<std::string, std::string>> names;  // the same in other languages, by their codes
  float scale = 1.0f;
  float price = 1.0f;
  uint8_t immune = 0;  // Immunity bits
  WildcardKind wildcard = WildcardKind::kNone;
  bool famous = false;
  bool resident = false;
  int32_t for_each_garden = 0;  // how many of each species a garden may ever have, 0 for no limit
};

struct Requirement {
  std::string path;
  std::string pinata;
  std::vector<std::string> pinatas;  // more species, or "all"
  bool given = false;                // no meal makes it: a world's visitors or a script do
  VariantTraits traits;
  Replaces replaces = Replaces::kNew;
  std::string item;           // a tag's full name ("Sweet_bad"), or in older files its short one ("sunflower")
  bool replace_item = false;  // for kVariant1 to kVariant3: the item takes the place of the game's
  bool add_to_diet = false;
  bool fed_only = false;
  std::string pattern;
  std::string palette;
  std::optional<uint32_t> velvet;  // 0xRRGGBB, none for the game's own
};

// Whether a requirement of the look names an item the pinata eats.
bool HasItem(Replaces look);
// The word in `pinatas` for every species.
inline constexpr std::string_view kEverySpecies = "all";

// The assets of these JSON texts; a text that is not an object reads as an empty asset.
Pattern ReadPattern(std::string_view path, std::string_view json);
Palette ReadPalette(std::string_view path, std::string_view json);
Requirement ReadRequirement(std::string_view path, std::string_view json);
VariantTraits ReadTraits(const nlohmann::json& json);
// What a name in a list of an enum's stands for, without case; none for a word that is not in it.
std::optional<int64_t> NamedValue(const std::vector<std::pair<std::string, int64_t>>& names, std::string_view text);
// A variant's size and price are held in these.
inline constexpr float kLeastScale = 0.25f;
inline constexpr float kMostScale = 3.0f;
inline constexpr float kMostPrice = 1000.0f;

// The pieces the checks look at one by one.
nlohmann::json ParseObject(std::string_view json);  // null when it is not an object
std::string TextField(const nlohmann::json& json, std::string_view key);
bool FlagField(const nlohmann::json& json, std::string_view key);
std::optional<float> NumberField(const nlohmann::json& json, std::string_view key);
// A list field's texts in the file's order; what is no text is left out.
std::vector<std::string> TextList(const nlohmann::json& json, std::string_view key);
// A map field's entries in the file's order: [key, value] pairs, a value that is not text as empty.
std::vector<std::pair<std::string, std::string>> TextEntries(const nlohmann::json& json, std::string_view key);
std::optional<uint8_t> GreyOf(std::string_view key);      // "0" to "255" and nothing else
std::optional<uint32_t> ColourOf(std::string_view text);  // "#RRGGBB" as 0xRRGGBB

// Asset paths, species and slot names compare without case.
std::string Lowered(std::string_view text);

// A palette's colour for each of the 256 greys, RGBA8 with red in the low byte: each grey takes the colour of the nearest
// one the pattern uses (`greys`, ascending), and a used grey the palette has no colour for is black.
std::array<uint32_t, 256> PaletteRow(const std::vector<uint8_t>& greys, const std::map<uint8_t, uint32_t>& colours);

}  // namespace detip::native::modding::variants
