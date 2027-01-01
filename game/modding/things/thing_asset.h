#pragma once

// What the assets of a mod's new things have in common (docs/native_fabric_pinatas.md 5.9): a pinata and an item are each a tag
// of their own with a record, a body, words and an icon, made from one of the game's or from what its class shares. The kinds
// (pinatas/pinata_asset.h, items/item_asset.h) read these fields and add their own.
//
// The checks are of one file alone, each putting a line in `problems` for what keeps the file from loading. What a file names
// of other assets and mods is looked up when the thing is made (thing_maker.h).

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/modding/things/thing_class.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

using Lines = std::vector<std::string>;

struct Thing {
  std::string path;
  std::string mod;
  std::string tag;                              // its name in the registry, "Animal_glowworm"
  int32_t tagClass = kClassAnimal;
  int32_t base = tags::kNoTag;                  // the game's it starts from, kNoTag for none
  int32_t model = tags::kNoTag;                 // the one whose body it has, kNoTag for its base's or a model of the mod's
  std::string ownModel;                         // a Model asset of the mod's own (models/models.h), empty for none
  std::map<std::string, std::string> texts;     // by the game's keys ("name"), those the file gives
  std::string icon;                             // a Texture asset
  std::optional<int64_t> price;                 // what is left out is the base's or the class's
  std::optional<double> buyRate;
  std::optional<int64_t> level;
  double size = 1.0;
  std::map<std::string, std::string> textures;  // the model's slots with their Texture assets
  tags::GroupChoice groups;
  std::map<std::string, nlohmann::json> stats;  // by path (thing_record.h)
};

// What a kind of asset calls its things, and which of the game's one can start from: `find` gives the tag a field names,
// kNoTag with the reason in *why.
struct ThingKind {
  std::string_view word;  // "species"
  int32_t (*find)(const ThingClass& thingClass, std::string_view field, std::string_view name, std::string* why);
};

// A number of a field that holds them by name ("value"), or a list of them.
struct ValueField {
  std::string_view name;
  int64_t least = 0;
  int64_t most = 0;
  bool whole = true;
  size_t count = 1;
};
inline constexpr int64_t kMostCoins = 1000000;
inline constexpr int64_t kMostLevel = 100;
inline constexpr ValueField kPriceField{.name = "price", .most = kMostCoins};
inline constexpr ValueField kBuyRateField{.name = "buy_rate", .most = 100, .whole = false};
inline constexpr ValueField kLevelField{.name = "level", .most = kMostLevel};

// The parts of a file. One that is not there, or of another type, is null or empty.
const nlohmann::json& FieldOf(const nlohmann::json& asset, std::string_view name);
std::string TextOf(const nlohmann::json& asset, std::string_view name);
// Its name in its texts.
std::string NameOf(const nlohmann::json& asset);

bool IsNumberIn(const nlohmann::json& value, int64_t least, int64_t most);
bool IsListOfNames(const nlohmann::json& value);
// Whether a field that holds an object is there; anything but an object is a problem.
bool HasObject(const nlohmann::json& asset, std::string_view name, Lines& problems);

// Whether a tag is a class's prefix and a name the assets made for it can end in, 1 to 20 letters and digits.
inline constexpr size_t kLongestName = 20;
bool IsTagName(std::string_view tag, std::string_view prefix);

// Its base is the game's, its model the game's or an asset's path (looked up when it is made), and without a base what no two
// of the game's things share is in the file.
void CheckBase(const nlohmann::json& asset, const ThingClass& thingClass, const ThingKind& kind, Lines& problems);
// The numbers a field such as "value" holds by name.
void CheckValues(const nlohmann::json& asset, std::string_view name, std::span<const ValueField> fields, Lines& problems);
void CheckSize(const nlohmann::json& asset, Lines& problems);
void CheckGroups(const nlohmann::json& asset, Lines& problems);
void CheckStats(const nlohmann::json& asset, const ThingClass& thingClass, Lines& problems);

// What an author is told of a file that loads: it is called as its base is.
void WarnOfNames(const nlohmann::json& asset, Lines& warnings);
// And that it has no icon and no base to have one from.
void WarnOfIcon(const nlohmann::json& asset, Lines& warnings);

// Reads a file that passed its checks into `thing`.
void ReadThing(const fabric::content::GameAsset& asset, const nlohmann::json& file, const ThingClass& thingClass, const ThingKind& kind, Thing& thing);

// The declarations of the fields.
fabric::content::AssetFieldDecl TextField(std::string name, std::string of, std::string label, std::string help);
fabric::content::AssetFieldDecl FreeField(std::string name, std::string label, std::string help);
fabric::content::AssetFieldDecl StructField(std::string name, std::string of, std::string label, std::string help);
fabric::content::PropertyDecl WordsField(std::string name, std::string help);
fabric::content::AssetFieldDecl IconField();
fabric::content::AssetFieldDecl SizeField();
fabric::content::AssetFieldDecl TexturesField();
fabric::content::AssetFieldDecl GroupsField();
fabric::content::AssetFieldDecl StatsField();

}  // namespace detip::native::modding::things
