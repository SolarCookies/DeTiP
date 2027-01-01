// items_check: the item asset of mods (docs/native_fabric_items.md) through the fabric and the game's own asset system,
// beside an install's, without a window. It links the game library whole with the link stubs, as mod_tags_check does.
//
// - each file broken in one way is refused with its reason, and the rest of its mod loads;
// - a fruit without a base: a tag of its own that behaves as itself, a record with its own values and what fruits share, the
//   body and the pictures it asks for, its texts in two languages;
// - it is in the tag groups fruits are in and in those it asks for, where the game looks;
// - what one costs the garden, and that its shop row is there from its level on;
// - a toy without a base; a sweet without one, which does nothing to who eats it, and one from a base, which is as its base in
//   what it leaves out and in what the game's code knows it by;
// - a home without a base and one with: each with its site, which the shop has, and the tag groups of who lives there;
// - an old mod's class below TiP/Item: a tag of its own with the class's item as its base, sold as its catalog says.
//
// Usage: items_check [<install content folder>]. Exits 0 when every check holds, 1 when any fails, 77 (skipped, for ctest)
// when the folder holds no install.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <stb_image_write.h>

#include "assets/asset_made.h"
#include "assets/assets.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/asset/asset.h"
#include "game/asset/asset_pending.h"
#include "game/budget/budget.h"
#include "game/ds/ds_bitarray.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/loc/loc_types.h"
#include "game/modding/items/item_asset.h"
#include "game/modding/items/item_register.h"
#include "game/modding/names/names.h"
#include "game/modding/things/shop_rows.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/home_sites.h"
#include "game/tags/sweet_tags.h"
#include "game/tags/tags.h"
#include "game/thread/thread.h"
#include "platform/platform.h"

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace asset = native::asset;
namespace assets = native::assets;
namespace fabric = native::fabric;
namespace items = native::modding::items;
namespace modding = native::modding;
namespace platform = native::platform;
namespace support = native::support;
namespace tags = native::tags;
using json = nlohmann::json;

constexpr int kSkipped = 77;
constexpr int32_t kFruitMarker = 331;  // a fruit's record is its tag less this
constexpr int32_t kApple = 333;
constexpr int32_t kBlackberry = 346;

int gFailures = 0;

void Check(bool holds, std::string_view what) {
  if (!holds) {
    ++gFailures;
    std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
  }
}

void Write(const fs::path& file, std::string_view text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

void WritePicture(const fs::path& file) {
  constexpr int kSide = 8;
  const std::vector<uint8_t> rgba(kSide * kSide * 4, 200);
  fs::create_directories(file.parent_path());
  std::ofstream stream(file, std::ios::binary);
  const auto write = [](void* to, void* bytes, int size) { static_cast<std::ofstream*>(to)->write(static_cast<const char*>(bytes), size); };
  stbi_write_png_to_func(write, &stream, kSide, kSide, 4, rgba.data(), kSide * 4);
}

// An item file that must not load: what it has beside a good tag and base, and a part of the reason.
struct Broken {
  const char* name;
  const char* fields;
  const char* reason;
};
constexpr Broken kBroken[] = {
    {"NoTag", R"({"tag": ""})", "an item is named after its class"},
    {"NoClass", R"({"tag": "Froot_glow"})", "an item is named after its class"},
    {"OddTag", R"({"tag": "Fruit_glow berry"})", "an item is named after its class"},
    {"Animal", R"({"tag": "Animal_berry"})", "an item is named after its class"},
    {"MisspeltBase", R"({"base": "aple"})", "Did you mean \"apple\"?"},
    {"OtherClass", R"({"base": "worm"})", "is no fruit of the game"},
    {"NeedsBase", R"({"tag": "Vegetable_lone", "base": "", "texts": {"name": "Lone"}, "model": "turnip"})", "it has no \"base\""},
    {"NoModel", R"({"base": "", "texts": {"name": "Lone"}})", "it has no \"model\""},
    {"NoName", R"({"base": "", "model": "apple"})", "it has no \"name\""},
    {"SiteAlone", R"({"tag": "HouseBlock_lone", "base": "worm"})", "the site of a home is made with the home"},
    {"HomeModel", R"({"tag": "Home_own", "base": "worm", "model": "Demo/NoModel"})", "a home can't have a Model asset yet"},
    {"BadPrice", R"({"value": {"price": -1}})", "value \"price\": -1"},
    {"BadShop", R"({"shop": {"level": "high"}})", "shop \"level\""},
    {"NoShop", R"({"shop": {"levl": 2}})", "shop \"levl\""},
    {"TwoPrices", R"({"value": {"buy_rate": 2}, "shop": {"price": 50}})", "both say what a shop asks"},
    {"BadBudget", R"({"budget": {"cost": -4}})", "budget \"cost\""},
    {"BadSize", R"({"size": 9.0})", "size 9.0 is not from"},
    {"BadGroups", R"({"groups": {"add": [1]}})", "groups \"add\" is not a list"},
    {"NoStat", R"({"stats": {"avatarCommon.common.gameLevl": 1}})", "Did you mean \"avatarCommon.common.gameLevel\"?"},
};

// A fruit without a base.
constexpr const char* kGlowberry = R"({
  "asset": "item", "tag": "Fruit_glowberry", "model": "blackberry",
  "texts": {"name": "Glowberry", "info": "It shines."}, "icon": "Demo/Icon",
  "value": {"price": 40, "buy_rate": 4, "level": 5}, "size": 1.5,
  "textures": [["berry_256_Static_256", "Demo/Icon"]],
  "shop": {"level": 5}, "budget": {"cost": 60, "drawing": 7}, "groups": {"add": ["reqs_berry"]},
  "stats": {"timers.rotTime": 900.0}
})";

void WriteMods(const fs::path& mods) {
  const fs::path content = mods / "Demo" / "content";
  Write(mods / "Demo" / "mod.toml", "name = \"Demo\"\nversion = \"1.0.0\"\n");
  Write(content / "Icon.json", R"({"asset": "texture"})");
  WritePicture(content / "Icon.png");
  Write(content / "Glowberry.json", kGlowberry);
  Write(content / "Plainapple.json", R"({"asset": "item", "tag": "Fruit_plainapple", "base": "apple"})");
  Write(content / "Hopper.json", R"({"asset": "item", "tag": "ZZToy_hopper", "model": "sparocket", "texts": {"name": "Hopper"}})");
  Write(content / "Pepper.json", R"({"asset": "item", "tag": "Sweet_pepper", "base": "bad", "texts": {"name": "Pepper Drop"}})");
  Write(content / "Drop.json", R"({"asset": "item", "tag": "Sweet_drop", "model": "happy", "texts": {"name": "Fizz Drop"}, "stats": {"sleep.effectValue": 1}})");
  Write(content / "Bodiless.json", R"({"asset": "item", "tag": "Fruit_bodiless", "model": "Demo/NoModel", "texts": {"name": "Bodiless"}})");
  Write(content / "Lamp.json", R"({"asset": "item", "tag": "Home_lamp", "model": "worm", "texts": {"name": "Lamp Home", "info": "Never dark."}, "icon": "Demo/Icon", "value": {"price": 300, "level": 4}, "shop": {"level": 4}})");
  Write(content / "Den.json", R"({"asset": "item", "tag": "Home_den", "base": "fox"})");
  Write(content / "ZTwice.json", R"({"asset": "item", "tag": "Fruit_GlowBerry", "base": "apple"})");
  Write(content / "Melon.json", R"({"asset": "class", "parent": "TiP/Item", "defaults": {"tag": "Fruit_apple"}})");
  Write(content / "Stall.json", R"({"asset": "shop_catalog", "name": "Stall", "items": [{"avatar": "Demo/Melon", "name": "Water Melon", "unlock_level": 3, "price": 90}]})");
  Write(mods / "Demo" / "localisation" / "french.json", R"({"language": "french", "texts": {"Demo/Glowberry:texts.name": {"source": "Glowberry", "text": "Baie Luisante"}}})");
  for (const Broken& broken : kBroken) {
    json file = {{"asset", "item"}, {"tag", "Fruit_broken"}, {"base", "apple"}};
    file.update(json::parse(broken.fields));
    Write(content / "Broken" / (std::string(broken.name) + ".json"), file.dump());
  }
}

bool Said(std::string_view path, std::string_view text) {
  return std::ranges::any_of(fabric::Problems(), [&](const fabric::Problem& problem) { return problem.asset == path && problem.text.contains(text); });
}

void CheckRefused(const std::vector<tags::ModTag>& added) {
  for (const Broken& broken : kBroken) {
    const std::string path = std::string("Demo/Broken/") + broken.name;
    Check(Said(path, broken.reason), std::format("{} says \"{}\"", path, broken.reason));
  }
  Check(Said("Demo/ZTwice", "a mod names each fruit once"), "a second fruit of the same name is refused");
  Check(added.size() == 11, std::format("the eight good items, the sites of two and the old class have a tag, {} are there", added.size()));
}

json ReadJson(const std::string& name) {
  std::string why;
  const json file = json::parse(assets::ReadAsset(name, &why).Text(), nullptr, false);
  Check(file.is_object(), std::format("{} is a json: {}", name, why));
  return file.is_object() ? file : json::object();
}

// The paths two values differ in.
void Differences(const json& a, const json& b, const std::string& where, std::set<std::string>& paths) {
  for (const json& step : json::diff(a, b)) {
    paths.insert(where + step["path"].get<std::string>());
  }
}

bool Opens(const std::string& name) {
  uint8_t aid[8];
  asset::statsCommonGetStatsAidFromTag(name.c_str(), aid);
  uint64_t number = 0;
  for (const uint8_t byte : aid) {
    number = number << 8 | byte;
  }
  int32_t error = 0;
  assets::Asset_s* const opened = asset::assetDbExists(aid) != 0 ? assets::Open(number, &error) : nullptr;
  const bool ok = opened != nullptr && error == 0;
  if (opened != nullptr) {
    assets::Close(opened);
  }
  return ok;
}

// The tags the good files are given.
struct Made {
  int32_t glow = tags::kNoTag;
  int32_t plain = tags::kNoTag;
  int32_t toy = tags::kNoTag;
  int32_t sweet = tags::kNoTag;
  int32_t drop = tags::kNoTag;
  int32_t old = tags::kNoTag;
  int32_t bodiless = tags::kNoTag;
  int32_t lamp = tags::kNoTag;
  int32_t den = tags::kNoTag;
};

std::string StatsOf(const std::string& kind, int32_t tag) {
  return std::format("aid_statspinata_pinata_{}_{}", kind, tags::Token(tag));
}

std::string StatsOfGameFruit(int32_t tag) {
  return std::format("aid_statspinata_pinata_avatar_fruit_{}", tag - kFruitMarker);
}

// A fruit without a base is itself everywhere: its own values, the body it asks for and what fruits share.
void CheckLone(const Made& made) {
  Check(tags::BehaviourTag(made.glow) == made.glow && tags::Info(made.glow).base == tags::kNoTag, "without a base it behaves as itself");
  const std::string stats = StatsOf("avatar_fruit", made.glow);
  const json glow = ReadJson(stats)["record"];
  const json berry = ReadJson(StatsOfGameFruit(kBlackberry))["record"];
  const json& common = glow["avatarCommon"]["common"];
  Check(Opens(stats), "the game's loader reads its record");
  Check(common["ownTag"] == made.glow, "its record has its own tag");
  Check(common["pricing"]["price"] == 40 && common["pricing"]["buyRate"] == 4.0 && common["gameLevel"] == 5 && glow["timers"]["rotTime"] == 900.0, "its own values are in it");
  Check(std::abs(common["drawnScale"].get<double>() - berry["avatarCommon"]["common"]["drawnScale"].get<double>() * 1.5) < 1e-4, "it is half as large again as its model");
  Check(common["icon"].get<std::string>().starts_with("aid_texture_mod_"), "its icon is the mod's picture");
  Check(common["actionAbilities"] == "aid_action_pinata_abilities_avatarfruit" && common["actionInterface"] == "aid_action_pinata_interface_avatarfruit", "it can be done with what fruits can");
  const std::string token = tags::Token(made.glow);
  Check(common["assetModel"] == token && Opens(std::format("aid_model_pinata_avatar_fruit_{}_default", token)), "it has a model of its own, which the game's loader reads");
  Check(!Said("Demo/Glowberry", ""), "nothing is said of a file that has everything");
  for (const auto& [path, value] : glow.flatten().items()) {
    Check(!value.is_string() || !value.get<std::string>().contains("apple"), std::format("{} is not the apple's", path));
  }
}

// What an item with a base leaves out is the base's.
void CheckBased(const Made& made) {
  Check(tags::BehaviourTag(made.plain) == kApple, "with a base it behaves as that");
  std::set<std::string> paths;
  Differences(ReadJson(StatsOfGameFruit(kApple))["record"], ReadJson(StatsOf("avatar_fruit", made.plain))["record"], {}, paths);
  paths.erase("/avatarCommon/common/ownTag");
  for (const std::string& path : paths) {
    Check(false, std::format("an item that asks for nothing differs from its base in {}", path));
  }
}

void CheckSweets(const Made& made) {
  Check(Opens(StatsOf("avatar_sweet", made.sweet)) && tags::Info(made.sweet).base == tags::Find("tip:Sweet_bad"), "a sweet from a base is read");
  Check(tags::IsBadSweet(made.sweet) && !tags::IsGolfSweet(made.sweet), "one from the bad sweet is a bad sweet to the game");
  Check(Opens(StatsOf("avatar_sweet", made.drop)) && !tags::IsBadSweet(made.drop) && !tags::IsGolfSweet(made.drop), "one without a base is read, and an ordinary sweet to the game");
  Check(tags::SweetLike(made.sweet) == tags::kSweetBad && tags::SweetLike(made.drop) == made.drop && tags::SweetLike(made.plain) == made.plain, "a diet that names one sweet takes one made from it, and nothing else for it");
  const json drop = ReadJson(StatsOf("avatar_sweet", made.drop))["record"];
  const json happy = ReadJson(std::format("aid_statspinata_pinata_avatar_sweet_{}", tags::Find("tip:Sweet_happy") - tags::Find("tip:Sweet_aaaaaa")))["record"];
  Check(drop["avatarCommon"]["common"]["assetModel"] == "happy" && drop["avatarCommon"]["common"]["drawnScale"] == happy["avatarCommon"]["common"]["drawnScale"], "it has the body of its model");
  Check(drop["avatarCommon"]["common"]["excludeFromJournal"] == 0 && drop["avatarCommon"]["common"]["objectStrength"] == 1, "it takes after the sweets the player knows, not after the makers' tests");
  for (const auto& [name, effect] : drop.items()) {
    if (effect.is_object() && effect.contains("effectValue")) {
      Check(effect["effectValue"] == (name == "sleep" ? 1 : 0), std::format("it does nothing its file does not ask for: {}", name));
    }
  }
}

void CheckToy(const Made& made) {
  const std::string stats = StatsOf("avatar_zztoy", made.toy);
  const json toy = ReadJson(stats)["record"];
  Check(Opens(stats) && tags::BehaviourTag(made.toy) == made.toy, "a toy without a base is read and behaves as itself");
  Check(toy["avatarCommon"]["common"]["assetModel"] == "sparocket" && toy["avatarCommon"]["common"]["ownTag"] == made.toy, "it has the body of its model");
  Check(Said("Demo/Hopper", "\"price\" is not there") && Said("Demo/Hopper", "no \"info\"") && Said("Demo/Hopper", "\"icon\""), "its author is told what it lacks");
}

// The mod's own model can't be made (models_check has those that can): the game still gets a body it can draw.
void CheckBodiless(const Made& made) {
  const std::string stats = StatsOf("avatar_fruit", made.bodiless);
  const json common = ReadJson(stats)["record"]["avatarCommon"]["common"];
  const json first = ReadJson(StatsOfGameFruit(kFruitMarker + 1))["record"]["avatarCommon"]["common"];
  Check(Said("Demo/Bodiless", "it has that of Fruit_acorn") && Said("Demo/Bodiless", "Demo/NoModel"), "its author is told that its model can't be made");
  Check(Opens(stats) && common["assetModel"] == first["assetModel"] && common["drawnScale"] == first["drawnScale"], "it has the body of the first fruit");
}

// An old mod's class below TiP/Item.
void CheckOld(const Made& made) {
  const json common = ReadJson(StatsOf("avatar_fruit", made.old))["record"]["avatarCommon"]["common"];
  Check(tags::Info(made.old).base == kApple && common["ownTag"] == made.old, "an old class is a tag of its own with its item as the base");
  const json apple = ReadJson(StatsOfGameFruit(kApple))["record"]["avatarCommon"]["common"]["pricing"];
  const double asked = common["pricing"]["price"].get<double>() * common["pricing"]["buyRate"].get<double>();
  Check(common["pricing"]["price"] == apple["price"] && std::abs(asked - 90.0) < 0.01, "a shop asks what its catalog says, and it is worth what its base is");
  Check(common["assetModel"] == "apple", "its body is its base's");
}

bool IsInGroup(const char* group, int32_t tag) {
  uint8_t aid[8];
  asset::statsCommonGetStatsAidFromTag((std::string(tags::kGroupPrefix) + group).c_str(), aid);
  const support::supportPinataTagGroup_Unit_s* const unit = support::supportPinataTagGroupOpenAssetEx(aid, 1u);
  return unit != nullptr && support::supportPinataTagGroupIsTagInGroup(tag, &unit->tagGroup, 0xFFFFFFFFu) != 0;
}

void CheckGroups(const Made& made) {
  for (const char* const group : {"reqs_fruit", "reqs_fruitall", "reqs_fruitandveg", "reqs_berry"}) {
    Check(IsInGroup(group, made.glow), std::format("the fruit without a base is in {}", group));
  }
  Check(!IsInGroup("reqs_nuts", made.glow) && !IsInGroup("reqs_vegall", made.glow), "and in none it has no part in");
  Check(IsInGroup("reqs_fruitall", made.plain) && IsInGroup("reqs_fruitall", made.old) && !IsInGroup("reqs_berry", made.plain), "one with a base is in its base's");
  Check(IsInGroup("basic_avatar_sweet_default", made.drop) && !IsInGroup("basic_avatar_sweet_bad", made.drop), "who eats sweets eats the one without a base");
}

// A home and its site.
void CheckHomes(const Made& made) {
  const int32_t wormHome = tags::Find("tip:Home_worm");
  const int32_t foxHome = tags::Find("tip:Home_fox");
  const int32_t wormSite = tags::Find("tip:HouseBlock_worm");
  Check(tags::HomeOfSite(wormSite) == wormHome && tags::SiteOfHome(wormHome) == wormSite && tags::SiteOfHome(kApple) == tags::kNoTag, "a site of the game's becomes its home");
  const int32_t site = tags::SiteOfHome(made.lamp);
  Check(site == tags::Find("demo:HouseBlock_lamp") && site != tags::kNoTag && tags::HomeOfSite(site) == made.lamp, "a home has a site of its own, and each finds the other");
  Check(tags::BehaviourTag(made.lamp) == made.lamp && tags::BehaviourTag(site) == wormSite, "without a base it behaves as itself, and its site as that of its body");
  const std::string stats = StatsOf("avatar_home", made.lamp);
  const json lamp = ReadJson(stats)["record"];
  const json worm = ReadJson("aid_statspinata_pinata_avatar_home_133")["record"];
  const std::string token = tags::Token(made.lamp);
  Check(Opens(stats) && Opens(StatsOf("avatar_houseblock", site)) && Opens(StatsOf("avatar_home", made.den)), "the game's loader reads the records of homes and sites");
  Check(lamp["viewInteriorAid"] == worm["viewInteriorAid"] && lamp["avatarCommon"]["common"]["assetModel"] == "worm" && lamp["avatarCommon"]["common"]["pricing"]["price"] == 300, "it has the inside of its body and its own price");
  Check(lamp["avatarCommon"]["common"]["actionInterface"] == worm["avatarCommon"]["common"]["actionInterface"], "it can be done with what homes can");
  Check(ReadJson(StatsOf("avatar_houseblock", site))["record"]["avatarCommon"]["common"]["icon"] == lamp["avatarCommon"]["common"]["icon"], "its site shows its icon");
  Check(lamp["usersAid"] == "aid_taggroup_pinata_home_" + token && Opens(lamp["usersAid"]), "a tag group has those who live in it");
  Check(IsInGroup(("basic_avatar_home_" + token).c_str(), made.lamp), "a tag group stands for it alone");
  Check(tags::Info(made.den).base == foxHome && !IsInGroup("basic_avatar_home_fox", made.den) && IsInGroup("basic_avatar_home_fox", foxHome), "a home with a base is no home of those who live in that");
  Check(modding::things::IsSoldAt(site, 4) && !modding::things::IsSoldAt(site, 3) && !modding::things::IsSoldAt(made.lamp, 100), "the shop has the site, from the home's level on");
  Check(Said("Demo/Den", "Willy Builder does not sell it") && !Said("Demo/Lamp", ""), "the author of one nobody sells is told");
}

void CheckCosts(const Made& made) {
  std::vector<uint32_t> costs(static_cast<size_t>(tags::End()), 0);
  costs[kApple] = 10;
  costs[kApple + 1] = 30;
  costs[kBlackberry] = 50;
  native::budget::AddModItemCosts(costs);
  const auto costOf = [&costs](int32_t tag) { return costs[static_cast<size_t>(tag)]; };
  Check(costOf(made.glow) == 60, "an item costs what its file says");
  Check(costOf(made.plain) == 10 && costOf(made.old) == 10, "or what its base does");
  Check(costOf(made.toy) == 0, "and nothing when no toy costs anything");
}

void CheckShopRows(const Made& made) {
  Check(!modding::things::IsSoldAt(made.glow, 4) && modding::things::IsSoldAt(made.glow, 5), "it is sold from its level on");
  Check(!modding::things::IsSoldAt(made.old, 2) && modding::things::IsSoldAt(made.old, 3), "an old class is sold from its catalog's level on");
  Check(!modding::things::IsSoldAt(made.plain, 100) && !modding::things::IsSoldAt(made.toy, 100), "one that says nothing of shops is in none");
}

std::string Line(const assets::Bundle_s* bundle, std::string_view name, const std::string& key) {
  for (uint32_t i = 1; i <= assets::BundleGetNumAssets(bundle); ++i) {
    if (assets::BundleGetAssetName(bundle, i) != name) {
      continue;
    }
    const auto* const texts = static_cast<const native::loc::locText_s*>(assets::BundleGetAssetData(bundle, i));
    for (const native::loc::locTextLine_s& line : texts->lines) {
      if (line.key == key) {
        return {line.text.begin(), line.text.end()};  // the checks' words are plain
      }
    }
  }
  return {};
}

void CheckTexts(const Made& made, const char* bundlePath, std::string_view name) {
  int32_t error = 0;
  assets::Bundle_s* const bundle = assets::TextsOpen(bundlePath, &error);
  const auto textsOf = [](int32_t tag) { return "aid_loctext_pinata_text_avatar_fruit_" + tags::Token(tag); };
  Check(Line(bundle, textsOf(made.glow), "fruit__name") == name, std::format("its name is {}", name));
  Check(Line(bundle, textsOf(made.glow), "fruit__info") == "It shines.", "its page has its words");
  const std::string apple = std::format("aid_loctext_pinata_text_avatar_fruit_{}", kApple - kFruitMarker);
  Check(!Line(bundle, apple, "fruit__name").empty() && Line(bundle, textsOf(made.plain), "fruit__name") == Line(bundle, apple, "fruit__name"), "one without a name has its base's");
  Check(Line(bundle, textsOf(made.old), "fruit__name") == "Water Melon", "an old class has the name it is sold by");
  Check(Line(bundle, "aid_loctext_pinata_text_avatar_houseblock_" + tags::Token(tags::SiteOfHome(made.lamp)), "houseblock__name") == "Lamp Home", "a site is called as its home");
  Check(Line(bundle, "aid_loctext_pinata_text_avatar_zztoy_" + tags::Token(made.toy), "zztoy__name") == "Hopper", "a toy has its name");
  assets::BundleClose(bundle);
}

const char* NoFileName(uint32_t, const uint8_t*) { return ""; }

// The boot's pieces the asset databases stand on.
void Boot() {
  platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  asset::assetDbGetAssetMemory();
  asset::assetManWorkspace_s* const manager = asset::assetManGetWorkspace();
  manager->isPurging = 0;
  manager->openCallback = nullptr;
  manager->tick = 1;
  asset::assetSectionInit();
  asset::assetDbDebugAdd("packed\\", 0, NoFileName, 0, 0, 0, 1);
}

void PrintProblems() {
  for (const fabric::Problem& problem : fabric::Problems()) {
    if (!problem.asset.starts_with("Demo/Broken/")) {
      std::printf("  %s\n", fabric::Describe(problem).c_str());
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path content = argc > 1 ? fs::path(argv[1]) : fs::path();
  if (content.empty() || !fs::exists(content / "index.csv")) {
    std::printf("items_check: skipped (no install in %s)\n", content.string().c_str());
    return kSkipped;
  }
  const fs::path own = fs::absolute(argv[0]).parent_path();
  platform::PlatformOptions options;
  options.files.contentRoot = content;
  options.files.saveRoot = own / "items_check_saves";  // never the player's
  options.openAudio = false;
  options.logFile = own / "items_check.log";
  if (!platform::Init(options)) {
    return 1;
  }
  assets::ServiceOptions service;
  service.content = platform::ContentRoot();
  service.missing = assets::MissingAssets::kReport;
  assets::ServiceInit(service);

  const fs::path mods = own / "items_check_mods";
  std::error_code ignored;
  fs::remove_all(mods, ignored);
  WriteMods(mods);
  native::support::meQuickSortTagClassData(native::support::supportPinataTagClassGetTables()->data, 0, native::support::kTagClassCount - 1);  // as modding::Start does
  items::DeclareItems();
  native::modding::names::Declare();
  Check(fabric::Start({.mods_dir = mods, .game_version = {}}), "the mod loads");
  std::vector<tags::ModTag> added;
  items::AddTags(added);
  CheckRefused(added);
  Check(std::ranges::none_of(fabric::Problems(), [](const fabric::Problem& problem) { return problem.mod.empty(); }), "the game's own declarations are good");
  std::string error;
  Check(tags::Freeze(added, &error), "the registry takes the items: " + error);
  items::MakeAssets();
  assets::CloseMade();
  PrintProblems();

  Boot();
  const Made made{.glow = tags::Find("demo:Fruit_glowberry"), .plain = tags::Find("demo:Fruit_plainapple"), .toy = tags::Find("demo:ZZToy_hopper"), .sweet = tags::Find("demo:Sweet_pepper"), .drop = tags::Find("demo:Sweet_drop"), .old = tags::Find("demo:Fruit_Melon"), .bodiless = tags::Find("demo:Fruit_bodiless"), .lamp = tags::Find("demo:Home_lamp"), .den = tags::Find("demo:Home_den")};
  const bool all = made.glow != tags::kNoTag && made.plain != tags::kNoTag && made.toy != tags::kNoTag && made.sweet != tags::kNoTag && made.drop != tags::kNoTag && made.old != tags::kNoTag && made.bodiless != tags::kNoTag && made.lamp != tags::kNoTag && made.den != tags::kNoTag;
  Check(all, "every good item has its tag");
  if (all) {
    CheckLone(made);
    CheckBased(made);
    CheckSweets(made);
    CheckToy(made);
    CheckOld(made);
    CheckBodiless(made);
    CheckGroups(made);
    CheckHomes(made);
    CheckCosts(made);
    CheckShopRows(made);
    CheckTexts(made, "GAME:\\beta\\bundles\\englishus.bnl", "Glowberry");
    CheckTexts(made, "GAME:\\beta\\bundles\\french.bnl", "Baie Luisante");
  }

  fabric::Stop();
  assets::ServiceShutdown();
  platform::LogCloseFile();
  platform::Shutdown();
  if (gFailures != 0) {
    std::printf("items_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("items_check: every check holds\n");
  return 0;
}
