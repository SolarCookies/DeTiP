#pragma once

// A class of the game's tags as a mod's asset meets it (docs/native_fabric_pinatas.md 5.9): how the assets of its things are
// named, where its records keep what every thing has, and which of a record's values belong to the body and not to the thing.
// It is worked out from the game's own tables, so a class needs no more than its lines in thing_class.cpp's lists, and
// those only when its records hold a body's values in places of their own, or what only one of its things does.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::stats {
struct StatsPart;
}

namespace detip::native::modding::things {

inline constexpr int32_t kClassAnimal = 0;
inline constexpr int32_t kClassCount = 46;

struct ThingClass {
  int32_t tagClass = 0;
  std::string word;                        // what an author is told it is: "pinata", "fruit", "toy"
  std::string kind;                        // its records' kind, and the middle of its assets' names: "avatar_fruit"
  std::string tagPrefix;                   // "Fruit_"
  std::string textPrefix;                  // its lines' keys start with it: "fruit__"
  const stats::StatsPart* part = nullptr;  // its records' values, null for a class that has none
  std::string shared;                      // where a record keeps what all of its object type have: "avatarCommon."
  std::vector<std::string> body;           // the values, and the groups of them, that belong to a body
  std::vector<std::string> scales;         // those of them that are how large it is
  std::vector<std::string> effects;        // what one thing of the class does and another does not: a new one starts without

  // The path of a value every record has: "pricing.price" is "avatarCommon.common.pricing.price".
  std::string Common(std::string_view path) const;
  // The name of one of a thing's assets, by the asset's type and what the thing is named with: "aid_statspinata_pinata_avatar_fruit_2".
  std::string Asset(std::string_view type, std::string_view id) const;
  std::string StatsAsset(std::string_view id) const;
  std::string TextsAsset(std::string_view id) const;
};

const ThingClass& ClassOf(int32_t tagClass);
// The class whose records are of a kind ("avatar_fruit"), and the one whose tags start as this one does ("Fruit_glowberry").
// Null for none.
const ThingClass* ClassOfKind(std::string_view kind);
const ThingClass* ClassOfTagName(std::string_view tag);

// The game's own tags of a class.
std::vector<int32_t> GameTagsOf(int32_t tagClass);
// What a tag's assets are named with: a tag of the game's place in its class ("133"), a mod's token.
std::string AssetIdOf(int32_t tag);
// Its record's asset and its texts', and whether it has a record.
std::string StatsAssetOf(int32_t tag);
std::string TextsAssetOf(int32_t tag);
bool HasRecord(int32_t tag);

}  // namespace detip::native::modding::things
