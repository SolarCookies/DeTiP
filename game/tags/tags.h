#pragma once

// tags, native only: the pinata tag registry (docs/native_tags.md). A pinata tag (supportPinataTag_e) is an int32_t id
// the game code uses; its identity is its key, `namespace:name` with a single colon: `tip:Animal_whirlm` for the base
// game, `modname:item` for a mod. The base game keeps its ids 1 to 2,259 and 2,260 stays the sentinel the original
// uses for "none"; mod tags are numbered from 2,261 in the order of their keys, so the same set of mods gives the same
// ids whatever order they load in. The registry is frozen before any game code runs and never changes after.
//
// Everything that keeps a slot a tag or a species is sized from End() and SpeciesCount() at start, and walks a class
// through ClassTags(). Saves, replays and the network name tags by key (tags_save.h, Hash()).

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::tags {

// The original's kTagCount: the base ids are below it, and it is no tag (the sentinel "none" of the shops, the gift
// tag, the auto groups' end). Mod ids start after it.
inline constexpr int32_t kBaseEnd = 2260;
inline constexpr int32_t kSentinel = kBaseEnd;
inline constexpr int32_t kFirstModTag = kBaseEnd + 1;
// Ids stay below this: the create messages and the sessions' messages keep a tag in 12 bits (net::TagEntry), which leaves
// 1,835 ids for the mods' tags.
inline constexpr int32_t kMaxEnd = 4096;

// The null tag (supportPinataTag_Null) and Find's answer for a key that names no tag.
inline constexpr int32_t kNullTag = 1;
inline constexpr int32_t kNoTag = 0;

// The base game's species: the Animal class's tags 3 to 168.
inline constexpr int32_t kBaseSpeciesFirstTag = 3;
inline constexpr uint32_t kBaseSpeciesCount = 166;

// The base game's namespace, which no mod may take.
inline constexpr std::string_view kBaseNamespace = "tip";

// The limits of a key's parts (docs/native_tags.md 3.1).
inline constexpr size_t kMaxNamespaceChars = 32;
inline constexpr size_t kMaxNameChars = 64;

// A mod as the registry names it (filled by the mod loader, stage 4).
struct ModInfo {
  std::string name;     // its namespace
  std::string version;  // as its manifest gives it
};

// Which part of the world a species comes from: the main garden's, or one of the two desert and snow areas (whose
// species the original names with zz1 and zz2).
enum class Region : uint8_t { kMain, kPinarctic, kDessertDesert };

// The tag groups a mod species is in, by the part of a group's name after "aid_taggroup_pinata_" (kGroupPrefix), lower case.
struct GroupChoice {
  bool likeBase = true;                  // every group the game puts its base in
  std::vector<std::string> add = {};     // these as well
  std::vector<std::string> remove = {};  // but never these

  bool Joins(std::string_view group, bool hasBase) const;
  bool Leaves(std::string_view group) const;
};
inline constexpr std::string_view kGroupPrefix = "aid_taggroup_pinata_";

// What the registry knows of a tag.
struct TagInfo {
  std::string key;               // "tip:Animal_whirlm"
  int32_t tagClass = 0;          // supportPinataTagClass_e as supportPinataTagClassify answers (kTagClassNone for the null and marker tags)
  int32_t species = -1;          // its index among the species (class Animal), -1 for none
  const ModInfo* mod = nullptr;  // null for the base game
  int32_t place = -1;            // its place in ClassTags of its class, -1 for a marker or null tag
  int32_t base = kNoTag;         // a mod tag's: the game's tag it is modelled on, kNoTag for none
  bool sour = false;             // a sour pinata (IsSour)
  Region region = Region::kMain;
  std::string token;             // a mod tag's: what the assets made for it are named with (Token)
  GroupChoice groups = {};       // a mod species'
};

// A mod tag handed to Freeze by the mod loader: its key, the class its data names, and for one modelled on a tag of the
// game (docs/native_fabric_pinatas.md 5.5) that tag. The loader fills sour and region from the base when the mod's data
// does not say.
struct ModTag {
  std::string key;
  int32_t tagClass = 0;
  const ModInfo* mod = nullptr;
  int32_t base = kNoTag;
  bool sour = false;
  Region region = Region::kMain;
  GroupChoice groups = {};
};

// A key split into its two parts. Refused, with the reason in *error, unless it is exactly one colon between a
// namespace (1 to 32 of a to z, 0 to 9 and _, starting with a letter) and a name (1 to 64 of letters, digits and _).
bool ParseKey(std::string_view key, std::string_view* nameSpace, std::string_view* name, std::string* error);

// A table of every tag: the base game's and the given mod tags', numbered as the design says. The registry is one of
// these; the unit test makes its own.
class Table {
 public:
  // The base game's tags only.
  Table();

  // The base game's tags and the mod tags, numbered from kFirstModTag by key. False, with the reason in *error and the
  // table left as the base game's, when a key is refused, uses the base namespace or is given twice, when a base is
  // no tag of the game of the same class, or when there are more tags than ids (kMaxEnd).
  bool Build(std::span<const ModTag> modTags, std::string* error);

  int32_t End() const { return static_cast<int32_t>(infos_.size()); }
  uint32_t Count() const { return count_; }
  bool IsTag(int32_t tag) const { return tag >= kNullTag && tag < End() && tag != kSentinel; }
  int32_t Find(std::string_view key) const;
  const TagInfo& Info(int32_t tag) const;
  uint32_t SpeciesCount() const { return static_cast<uint32_t>(speciesTags_.size()); }
  int32_t SpeciesTag(uint32_t species) const { return speciesTags_[species]; }
  std::span<const int32_t> ClassTags(int32_t tagClass) const;
  uint32_t Hash() const { return hash_; }

 private:
  void BuildBase();
  void Index();

  std::vector<TagInfo> infos_;                    // by id; 0 and kSentinel hold an empty info
  std::vector<int32_t> byKey_;                    // every tag's id, sorted by key
  std::vector<int32_t> speciesTags_;
  std::vector<std::vector<int32_t>> classTags_;  // by class: the base run, then the mod tags in id order
  uint32_t count_ = 0;
  uint32_t hash_ = 0;
};

// The registry. Base only until Freeze; frozen by the first game call at the latest.

// The mod tags taken in, once, before any game code runs (stage 4's mod loader). False with the reason when refused.
bool Freeze(std::span<const ModTag> modTags, std::string* error);

// One past the last id (2,260 with no mods, then the sentinel is also the end).
int32_t End();
// The number of tags (ids 1 to End() - 1 but the sentinel).
uint32_t Count();
// A tag id of the registry: 1 to End() - 1, never the sentinel.
bool IsTag(int32_t tag);
// The id of a key, kNoTag when there is none.
int32_t Find(std::string_view key);
// What the registry knows of a tag; an empty info (no key) for an id that is no tag.
const TagInfo& Info(int32_t tag);
// The species: 166 plus the mods' animals. A species index is a tag's place in ClassTags of the Animal class.
uint32_t SpeciesCount();
int32_t SpeciesTag(uint32_t species);
// A tag's species index, -1 when it is no species.
int32_t SpeciesOf(int32_t tag);
// A class's tags in id order: the base run between its marker tags, then its mod tags.
std::span<const int32_t> ClassTags(int32_t tagClass);
// Only the mod tags of a class, in id order: what a loop over a class's base run goes on with.
std::span<const int32_t> ClassModTags(int32_t tagClass);

// The part of a mod tag's key after the colon ("Animal_glowworm"), empty for an id that is no tag. It lives as long as
// the program, as the game's own names do.
const char* Name(int32_t tag);
// A mod tag's token: its short name in lower case, an x and the eight hex digits of its key's hash
// ("glowwormx1a2b3c4d"), the same whatever other mods there are. Empty for a tag of the game.
const std::string& Token(int32_t tag);

// The mod tag a name stands for, whatever its case, kNoTag for none: its whole key ("demopinata:Animal_glowworm"), its
// class's prefix with its token ("animal_glowwormx1a2b3c4d", as the names of the assets made for it end), or its name
// alone ("Animal_glowworm") when only one mod has it. Tags of the game are not looked at.
int32_t FindModTagByName(std::string_view name);

// ModBaseOf(tag): BehaviourTag's answer for a tag past the game's own.
int32_t ModBaseOf(int32_t tag);

// The tag whose habits the game's code gives this one: a tag of the game is itself, a mod tag the one it is modelled
// on (itself when it has none). For code and tables written for a species by its number. It is not
// supportPinataAnimalGetBaseTag, which says whose counts and awards a pinata earns: a mod species earns its own.
inline int32_t BehaviourTag(int32_t tag) {
  return tag < kBaseEnd ? tag : ModBaseOf(tag);
}

// What find gives for the tag, or for a mod tag without a row of its own, for the tag it is modelled on. find takes a
// tag and answers a pointer, null for no row. The caller falls back to its table's default row after this.
template <typename Find>
auto FindOwnOrBase(int32_t tag, Find&& find) {
  auto row = find(tag);
  return row != nullptr || tag < kBaseEnd ? row : find(ModBaseOf(tag));
}

// A sour pinata's tag: for a tag of the game one whose short name has "pest" in it, as the original tests; for a mod
// tag what its data says, whatever its name.
bool IsSour(int32_t tag);
// Where a species comes from: for a tag of the game by the zz1 or zz2 in its short name, as the original tests; for a
// mod tag what its data says.
Region RegionOf(int32_t tag);
// FNV-1a of every key in id order, and of what else the mods' data says of their tags: what replays and network sessions
// compare.
uint32_t Hash();

}  // namespace detip::native::tags
