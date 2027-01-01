// tags_check: the pinata tag registry (docs/native_tags.md 6, the unit test). It builds tables of the base game's tags
// and of made up mod tags (game/tags/tags.h, Table) and checks:
//
// - the base table: End() 2,260, 2,259 tags, the sentinel no tag, 166 species from tag 3, keys and ids both ways for
//   every base tag, classes as supportPinataTagClassify gives them (markers and the null tag of no class), ClassTags of
//   a class its base run;
// - numbering: the same mod tags in every order (all orders of a small set, shuffles of a larger one) give the same
//   ids, sorted by key from 2,261, and the same hash; keys and ids both ways for mod tags, their classes, the mod
//   animals' species after the base ones, ClassTags ending with the class's mod tags;
// - what the registry knows of a tag beyond its key: a base tag's sour flag and region as the original tests its name
//   for them, its place in its class; a mod tag's base, token, sour flag and region as its data gives them, all of them
//   in the hash; a base that is no tag of the game of the same class refused, and more tags than ids;
// - keys refused: a double colon, an upper case namespace, no colon, two colons, an empty part, other characters, the
//   base namespace for a mod, a key given twice; a refused build leaves the table as the base game's.
//
// Usage: tags_check. Exits 0 when every check holds, 1 when any fails.

#include <algorithm>
#include <cstdio>
#include <format>
#include <random>
#include <string>
#include <vector>

#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"

namespace {

namespace tags = detip::native::tags;
namespace support = detip::native::support;

constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHelper = 2;
constexpr int32_t kClassProp = 27;

int gFailures = 0;

void Check(bool condition, const std::string& what) {
  if (!condition) {
    ++gFailures;
    std::printf("FAILED: %s\n", what.c_str());
  }
}

// The class supportPinataTagClassify gives a base tag, by its own binary search over the class data sorted by last tag.
int32_t Classify(int32_t tag) {
  if (tag == tags::kNullTag) {
    return support::kTagClassNone;
  }
  std::vector<std::pair<int32_t, int32_t>> data;
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    data.emplace_back(support::supportPinataTagClassLastTag(tagClass), tagClass);
  }
  std::sort(data.begin(), data.end());
  int32_t low = 0;
  int32_t high = support::kTagClassCount - 1;
  do {
    const int32_t middle = (low + high) >> 1;
    if (data[static_cast<size_t>(middle)].first < tag) {
      low = middle + 1;
    } else if (data[static_cast<size_t>(middle)].first > tag) {
      high = middle - 1;
    } else {
      return support::kTagClassNone;
    }
  } while (low <= high);
  return data[static_cast<size_t>(low)].second;
}

void CheckBase() {
  const tags::Table table;
  Check(table.End() == 2260, std::format("base End() is {}, not 2260", table.End()));
  Check(table.Count() == 2259, std::format("base Count() is {}, not 2259", table.Count()));
  Check(!table.IsTag(tags::kSentinel) && !table.IsTag(0) && table.IsTag(1) && table.IsTag(2259), "base IsTag of 0, 1, 2259 and the sentinel");
  Check(table.SpeciesCount() == tags::kBaseSpeciesCount, std::format("base SpeciesCount() is {}, not 166", table.SpeciesCount()));
  for (uint32_t species = 0; species < table.SpeciesCount(); ++species) {
    const int32_t tag = table.SpeciesTag(species);
    Check(tag == tags::kBaseSpeciesFirstTag + static_cast<int32_t>(species), std::format("species {} is tag {}", species, tag));
    Check(table.Info(tag).species == static_cast<int32_t>(species), std::format("tag {}'s species index", tag));
  }
  Check(table.Info(2).species == -1 && table.Info(169).species == -1 && table.Info(170).species == -1, "the Animal class's markers and the next tag are no species");
  const char* const* names = support::supportPinataTagNames();
  for (int32_t tag = 1; tag < tags::kBaseEnd; ++tag) {
    const std::string key = std::format("tip:{}", names[tag - 1]);
    const tags::TagInfo& info = table.Info(tag);
    Check(info.key == key, std::format("tag {}'s key is {}, not {}", tag, info.key, key));
    Check(table.Find(key) == tag, std::format("{} finds {}, not {}", key, table.Find(key), tag));
    Check(info.tagClass == Classify(tag), std::format("tag {}'s class is {}, classify gives {}", tag, info.tagClass, Classify(tag)));
    Check(info.mod == nullptr, std::format("tag {} has a mod", tag));
  }
  Check(table.Find("tip:Animal_badger") > 0 && table.Info(table.Find("tip:Animal_badger")).tagClass == kClassAnimal, "tip:Animal_badger is an animal");
  Check(table.Find("tip:Nothing_here") == tags::kNoTag && table.Find("Animal_whirlm") == tags::kNoTag, "keys that name no tag find none");
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    const std::span<const int32_t> run = table.ClassTags(tagClass);
    const int32_t first = support::supportPinataTagClassFirstTag(tagClass);
    const int32_t last = support::supportPinataTagClassLastTag(tagClass);
    Check(run.size() == static_cast<size_t>(last - first - 1), std::format("class {} has {} tags, its run {}", tagClass, run.size(), last - first - 1));
    for (size_t i = 0; i < run.size(); ++i) {
      Check(run[i] == first + 1 + static_cast<int32_t>(i), std::format("class {}'s tag {} is {}", tagClass, i, run[i]));
    }
  }
  Check(table.Hash() == tags::Table().Hash(), "two base tables hash the same");
}

std::vector<tags::ModTag> ModTags(const std::vector<tags::ModInfo>& mods) {
  std::vector<tags::ModTag> list = {
      {"mymod:Animal_glowworm", kClassAnimal, &mods[0]}, {"mymod:Prop_lantern", kClassProp, &mods[0]},
      {"another:Animal_aardvark", kClassAnimal, &mods[1]}, {"another:Helper_gnome", kClassHelper, &mods[1]},
      {"another:Animal_zebra", kClassAnimal, &mods[1]}, {"zmod:Prop_arch", kClassProp, &mods[2]},
  };
  return list;
}

void CheckNumbering() {
  const std::vector<tags::ModInfo> mods = {{"mymod", "1.0"}, {"another", "2.1"}, {"zmod", "0.3"}};
  std::vector<tags::ModTag> list = ModTags(mods);
  tags::Table reference;
  std::string error;
  Check(reference.Build(list, &error), "the mod tags build: " + error);
  Check(reference.End() == 2261 + static_cast<int32_t>(list.size()), std::format("End() with {} mod tags is {}", list.size(), reference.End()));
  Check(reference.Count() == 2259 + static_cast<uint32_t>(list.size()), std::format("Count() with mod tags is {}", reference.Count()));
  Check(!reference.IsTag(tags::kSentinel) && reference.IsTag(tags::kFirstModTag), "the sentinel stays no tag, 2261 is one");
  Check(reference.Hash() != tags::Table().Hash(), "mod tags change the hash");

  // Sorted by key: another:Animal_aardvark, another:Animal_zebra, another:Helper_gnome, mymod:Animal_glowworm,
  // mymod:Prop_lantern, zmod:Prop_arch.
  const char* const sorted[] = {"another:Animal_aardvark", "another:Animal_zebra", "another:Helper_gnome", "mymod:Animal_glowworm", "mymod:Prop_lantern", "zmod:Prop_arch"};
  for (int32_t i = 0; i < 6; ++i) {
    const int32_t id = tags::kFirstModTag + i;
    Check(reference.Info(id).key == sorted[i], std::format("id {} is {}, not {}", id, reference.Info(id).key, sorted[i]));
    Check(reference.Find(sorted[i]) == id, std::format("{} finds {}", sorted[i], reference.Find(sorted[i])));
    Check(reference.Info(id).mod != nullptr, std::format("id {} has its mod", id));
  }
  Check(reference.Info(reference.Find("another:Helper_gnome")).tagClass == kClassHelper, "a mod tag's class is the one its data names");
  Check(reference.Find("tip:Animal_badger") == tags::Table().Find("tip:Animal_badger"), "base ids do not move with mods");

  // The species: the base 166, then the mod animals in id order.
  Check(reference.SpeciesCount() == 169, std::format("species with three mod animals: {}", reference.SpeciesCount()));
  Check(reference.SpeciesTag(166) == reference.Find("another:Animal_aardvark") && reference.SpeciesTag(168) == reference.Find("mymod:Animal_glowworm"), "mod species follow the base ones in id order");
  Check(reference.Info(reference.Find("mymod:Animal_glowworm")).species == 168, "a mod animal's species index");
  Check(reference.Info(reference.Find("mymod:Prop_lantern")).species == -1, "a mod prop is no species");
  const std::span<const int32_t> props = reference.ClassTags(kClassProp);
  Check(props.size() == tags::Table().ClassTags(kClassProp).size() + 2 && props.back() == reference.Find("zmod:Prop_arch"), "ClassTags ends with the class's mod tags");

  // Every order of the mod tags gives the same table.
  std::sort(list.begin(), list.end(), [](const tags::ModTag& a, const tags::ModTag& b) { return a.key < b.key; });
  uint32_t orders = 0;
  do {
    tags::Table table;
    std::string orderError;
    Check(table.Build(list, &orderError), "an order builds: " + orderError);
    bool same = table.Hash() == reference.Hash() && table.End() == reference.End();
    for (int32_t id = tags::kFirstModTag; id < reference.End() && same; ++id) {
      same = table.Info(id).key == reference.Info(id).key;
    }
    Check(same, std::format("order {} numbers the mod tags differently", orders));
    ++orders;
  } while (std::next_permutation(list.begin(), list.end(), [](const tags::ModTag& a, const tags::ModTag& b) { return a.key < b.key; }));
  Check(orders == 720, std::format("{} orders tried, not 720", orders));

  // A larger set, shuffled.
  std::vector<tags::ModTag> many;
  for (int32_t i = 0; i < 500; ++i) {
    many.push_back({std::format("stress{}:Prop_item{}", i % 7, i), kClassProp, &mods[0]});
  }
  tags::Table first;
  Check(first.Build(many, &error), "500 stress tags build: " + error);
  std::mt19937 random(1234);
  for (int round = 0; round < 20; ++round) {
    std::shuffle(many.begin(), many.end(), random);
    tags::Table table;
    Check(table.Build(many, &error) && table.Hash() == first.Hash() && table.End() == 2761, std::format("shuffle {} numbers the stress tags differently", round));
  }
}

void CheckInfos() {
  const tags::Table base;
  const char* const* names = support::supportPinataTagNames();
  for (int32_t tag = 1; tag < tags::kBaseEnd; ++tag) {
    const std::string name = names[tag - 1];
    const std::string shortName = name.substr(name.find('_') + 1);
    const tags::TagInfo& info = base.Info(tag);
    const tags::Region region = shortName.find("zz1") != std::string::npos ? tags::Region::kPinarctic : shortName.find("zz2") != std::string::npos ? tags::Region::kDessertDesert : tags::Region::kMain;
    Check(info.sour == (shortName.find("pest") != std::string::npos), std::format("tag {} ({}) is sour: {}", tag, name, info.sour));
    Check(info.region == region, std::format("tag {} ({}) has region {}", tag, name, static_cast<int>(info.region)));
    Check(info.base == tags::kNoTag && info.token.empty(), std::format("tag {} has a base or a token", tag));
    const std::span<const int32_t> run = base.ClassTags(info.tagClass);
    const bool marker = run.empty() || tag < run.front() || tag > run.back();  // or a tag of no class
    Check(marker ? info.place == -1 : run[static_cast<size_t>(info.place)] == tag, std::format("tag {}'s place in class {} is {}", tag, info.tagClass, info.place));
  }

  const tags::ModInfo mod{"mymod", "1.0"};
  const int32_t whirlm = base.Find("tip:Animal_worm");
  const int32_t last = base.ClassTags(kClassAnimal).back();
  Check(whirlm != tags::kNoTag, "tip:Animal_worm is a tag");
  const std::vector<tags::ModTag> list = {{"mymod:Animal_glowworm", kClassAnimal, &mod, whirlm, true, tags::Region::kPinarctic}, {"mymod:Prop_lantern", kClassProp, &mod}};
  tags::Table table;
  std::string error;
  Check(table.Build(list, &error), "a mod tag with a base builds: " + error);
  const tags::TagInfo& worm = table.Info(table.Find("mymod:Animal_glowworm"));
  Check(worm.base == whirlm && worm.sour && worm.region == tags::Region::kPinarctic, "a mod tag's base, sour flag and region are its data's");
  Check(worm.token.size() == 17 && worm.token.starts_with("glowwormx"), std::format("its token is {}", worm.token));
  Check(worm.place == table.Info(last).place + 1, "a mod species comes right after the game's last in its class");
  Check(table.Info(table.Find("mymod:Prop_lantern")).base == tags::kNoTag, "a mod tag without a base has none");
  std::vector<tags::ModTag> changed = list;
  changed[0].base = whirlm + 1;
  tags::Table other;
  Check(other.Build(changed, &error) && other.Hash() != table.Hash(), "the base is part of the hash");
  changed = list;
  changed[0].sour = false;
  Check(other.Build(changed, &error) && other.Hash() != table.Hash(), "the sour flag is part of the hash");
  changed = list;
  changed[0].region = tags::Region::kMain;
  Check(other.Build(changed, &error) && other.Hash() != table.Hash(), "the region is part of the hash");

  // A base must be a tag of the game in the same class.
  for (const int32_t bad : {-5, 2, tags::kSentinel, tags::kFirstModTag, 1000000}) {
    const std::vector<tags::ModTag> refused = {{"mymod:Animal_x", kClassAnimal, &mod, bad}};
    tags::Table fresh;
    std::string reason;
    Check(!fresh.Build(refused, &reason) && !reason.empty() && fresh.End() == tags::kBaseEnd, std::format("base {} is refused", bad));
  }
  const std::vector<tags::ModTag> wrongClass = {{"mymod:Prop_x", kClassProp, &mod, whirlm}};
  Check(!other.Build(wrongClass, &error), "a base of another class is refused");
  std::vector<tags::ModTag> tooMany;
  for (int32_t i = 0; i <= tags::kMaxEnd - tags::kFirstModTag; ++i) {
    tooMany.push_back({std::format("mymod:Prop_item{}", i), kClassProp, &mod});
  }
  Check(!other.Build(tooMany, &error), "more tags than ids are refused");
  tooMany.pop_back();
  Check(other.Build(tooMany, &error) && other.End() == tags::kMaxEnd, "as many tags as ids build");
}

void CheckRefused() {
  const tags::ModInfo mod{"mymod", "1.0"};
  const char* const refused[] = {"mymod::Animal_x", "MyMod:Animal_x", "mymodAnimal_x", "my:mod:Animal_x", ":Animal_x", "mymod:", "", "my mod:Animal_x", "mymod:Animal x", "9mod:Animal_x", "tip:Animal_x"};
  for (const char* key : refused) {
    tags::Table table;
    std::string error;
    const std::vector<tags::ModTag> list = {{key, kClassAnimal, &mod}};
    Check(!table.Build(list, &error) && !error.empty(), std::format("\"{}\" is refused", key));
    Check(table.End() == tags::kBaseEnd && table.Hash() == tags::Table().Hash(), std::format("a refused \"{}\" leaves the base table", key));
  }
  tags::Table table;
  std::string error;
  const std::vector<tags::ModTag> twice = {{"mymod:Animal_x", kClassAnimal, &mod}, {"mymod:Animal_x", kClassAnimal, &mod}};
  Check(!table.Build(twice, &error), "a key given twice is refused");
  std::string_view nameSpace;
  std::string_view name;
  Check(tags::ParseKey("my_mod2:Animal_X9", &nameSpace, &name, &error) && nameSpace == "my_mod2" && name == "Animal_X9", "a good key parses into its parts");
}

}  // namespace

int main() {
  CheckBase();
  CheckNumbering();
  CheckInfos();
  CheckRefused();
  if (gFailures != 0) {
    std::printf("tags_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("tags_check: every check holds\n");
  return 0;
}
