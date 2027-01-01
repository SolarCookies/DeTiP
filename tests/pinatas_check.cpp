// pinatas_check: the pinata asset of mods (docs/native_fabric_pinatas.md, step 4) through the fabric and the game's own asset
// system, beside an install's, without a window. It links the game library whole with the link stubs, as mod_tags_check
// does.
//
// - each file broken in one way is refused with its reason, and the rest of its mod loads;
// - a species' tag: its key, base, region and tag groups;
// - its record is the base's with the asset's values in it and nothing else changed, and the game's loader reads it;
// - its requirements: the asset's own, and each of the base's asking about the new species where it asked about the base;
// - its texts and the lines of its requirements in two languages;
// - a species with pictures has a model of its own, whose other textures are the base's, and the base's animations;
// - a species without a base has the body of the one it names and what the game's pinatas share, and its author is told what
//   is missing;
// - its egg, its romance maze and its awards: those of another species, an author's own, and the base's;
// - what names something that is not there is said, and the species is as its base in that.
//
// Usage: pinatas_check [<install content folder>]. Exits 0 when every check holds, 1 when any fails, 77 (skipped, for ctest)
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
#include "game/ds/ds_bitarray.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/loc/loc_types.h"
#include "game/modding/items/item_asset.h"
#include "game/modding/items/item_register.h"
#include "game/modding/mazes/mazes.h"
#include "game/modding/names/names.h"
#include "game/modding/pinatas/pinata_awards.h"
#include "game/modding/pinatas/pinata_asset.h"
#include "game/modding/pinatas/pinata_register.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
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
namespace mazes = native::modding::mazes;
namespace pinatas = native::modding::pinatas;
namespace platform = native::platform;
namespace tags = native::tags;
using json = nlohmann::json;

constexpr int kSkipped = 77;
constexpr const char* kBaseStats = "aid_statspinata_pinata_actor_animal_133";
constexpr const char* kCowStats = "aid_statspinata_pinata_actor_animal_22";
constexpr const char* kBaseTexts = "aid_loctext_pinata_text_actor_animal_133";
constexpr const char* kBaseModel = "aid_model_pinata_actor_animal_wormnew_default";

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

// A pinata file that must not load: what it has beside a good tag and base, and a part of the reason.
struct Broken {
  const char* name;
  const char* fields;
  const char* reason;
};
constexpr Broken kBroken[] = {
    {"NoTag", R"({"tag": ""})", "a species is named Animal_"},
    {"OddTag", R"({"tag": "Animal_glow worm"})", "a species is named Animal_"},
    {"LongTag", R"({"tag": "Animal_abcdefghijklmnopqrstu"})", "a species is named Animal_"},
    {"NoModel", R"({"base": "", "texts": {"name": "Lone"}})", "it has no \"model\""},
    {"NoName", R"({"base": "", "model": "worm"})", "it has no \"name\""},
    {"OddModel", R"({"model": "wurm"})", "model \"wurm\" is no species of the game"},
    {"MisspeltBase", R"({"base": "wurm"})", "Did you mean \"worm\"?"},
    {"OnlyOne", R"({"base": "dragon"})", "Dragonache"},
    {"BadPrice", R"({"value": {"price": -1}})", "value \"price\": -1"},
    {"BadValue", R"({"value": {"cost": 1}})", "value \"cost\" is no value"},
    {"BadSize", R"({"size": 9.0})", "size 9.0 is not from"},
    {"NoRequirement", R"({"requirements": {"Visits": []}})", "Did you mean \"Visit\"?"},
    {"NoSteps", R"({"requirements": {"Visit": []}})", "requirements \"Visit\": has no steps"},
    {"NoJoin", R"({"requirements": {"Visit": [{"step": "Level", "count": 2}, {"step": "Level", "count": 3}]}})", "step 2 has no And or Or before it"},
    {"OpenBracket", R"({"requirements": {"Visit": [{"step": "Open"}, {"step": "Level", "count": 2}]}})", "step 1 opens a bracket that isn't closed"},
    {"BadStep", R"({"requirements": {"Visit": [{"step": "Lvl", "count": 2}]}})", "is no kind of step"},
    {"BadDiet", R"({"diet": {"likes": "Seed_daisy"}})", "diet \"likes\" is not a list"},
    {"BadRegion", R"({"region": "Moon"})", "region \"Moon\" is none"},
    {"BadGroups", R"({"groups": {"add": [1]}})", "groups \"add\" is not a list"},
    {"NoStat", R"({"stats": {"actorCommon.common.gameLevl": 1}})", "Did you mean \"actorCommon.common.gameLevel\"?"},
    {"GameStat", R"({"stats": {"actorCommon.common.ownTag": "Animal_worm"}})", "is set by the game"},
    {"WrongStat", R"({"stats": {"actorCommon.common.gameLevel": "high"}})", "is not a whole number"},
};

constexpr const char* kGlowworm = R"({
  "asset": "pinata", "tag": "Animal_glowworm", "base": "worm",
  "texts": {"name": "Glow Whirlm"},
  "icon": "Demo/Icon",
  "value": {"price": 450, "level": 7, "variant_price": [1, 2, 3]},
  "size": 1.5,
  "textures": [["Worm_Main_Xenon", "Demo/Icon"], ["Worm_Mane", "Demo/Icon"]],
  "requirements": {
    "Appear": [{"step": "Level", "count": 7}],
    "Visit": [{"step": "Level", "count": 8}, {"step": "And"}, {"step": "SpeciesCount", "what": "Resident", "tag": "Animal_worm", "count": 1, "text": "Has kept a Whirlm."}],
    "Home": [{"step": "GardenHas", "group": "no_such_group", "count": 1}]
  },
  "diet": {"likes": ["Seed_daisy", "Animal_worm"]},
  "region": "Pinarctic",
  "groups": {"add": ["reqs_bigcatspinataedibleall", "basic_cats"]},
  "stats": {"actorCommon.common.numberSweets": 5, "mateDataSpecials[0].partnerTag": "Animal_nobody"}
})";

// A species without a base.
constexpr const char* kLoneworm = R"({
  "asset": "pinata", "tag": "Animal_loneworm", "model": "worm", "texts": {"name": "Lone Whirlm"}, "value": {"price": 70},
  "requirements": {"Visit": [{"step": "Level", "count": 2}]}, "diet": {"eats": ["Seed_daisy"]}
})";

// A maze with as little as one needs to be won.
constexpr const char* kMaze = R"({
  "asset": "romance_maze", "time_limit": 60, "mate_z": -60, "hearts_needed": [1, 1, 1, 1, 1], "lives_up_to": [2, 3, 4, 5],
  "starts": [{"z": 80}, {"z": 80}, {"z": 80}, {"z": 80}, {"z": 80}], "objects": [{"kind": "Heart", "z": 40}], "blue_base": 0, "blue_per_level": 0
})";

void WriteMods(const fs::path& mods) {
  const fs::path content = mods / "Demo" / "content";
  Write(mods / "Demo" / "mod.toml", "name = \"Demo\"\nversion = \"1.0.0\"\n");
  Write(content / "Icon.json", R"({"asset": "texture"})");
  WritePicture(content / "Icon.png");
  Write(content / "Glowworm.json", kGlowworm);
  Write(content / "Plainworm.json", R"({"asset": "pinata", "tag": "Animal_plainworm", "base": "Animal_worm"})");
  Write(content / "Loneworm.json", kLoneworm);
  Write(content / "Lamp.json", R"({"asset": "item", "tag": "Home_lamp", "model": "worm", "texts": {"name": "Lamp Home"}, "shop": {}})");
  Write(content / "Lodger.json", R"({"asset": "pinata", "tag": "Animal_lodger", "base": "worm", "home": "Home_lamp"})");
  Write(content / "Guest.json", R"({"asset": "pinata", "tag": "Animal_guest", "model": "bee", "texts": {"name": "Guest"}, "home": "demo:Animal_lodger"})");
  Write(content / "Round.json", R"({"asset": "pinata", "tag": "Animal_round", "base": "fox", "home": "demo:Animal_about"})");
  Write(content / "About.json", R"({"asset": "pinata", "tag": "Animal_about", "base": "bee", "home": "demo:Animal_round"})");
  Write(content / "Shed.json", R"({"asset": "pinata", "tag": "Animal_shed", "base": "bee", "home": "Home_beeshed"})");
  Write(content / "Maze.json", kMaze);
  Write(content / "Cowish.json", R"({"asset": "pinata", "tag": "Animal_cowish", "base": "worm", "egg": "Egg_cow", "romance_maze": "cow"})");
  Write(content / "Painted.json", R"({"asset": "pinata", "tag": "Animal_painted", "base": "worm", "egg": "Demo/Icon", "romance_maze": "Demo/Maze"})");
  Write(content / "Mistaken.json", R"({"asset": "pinata", "tag": "Animal_mistaken", "base": "worm", "egg": "Egg_cwo", "romance_maze": "Demo/Icon"})");
  Write(content / "ZTwice.json", R"({"asset": "pinata", "tag": "Animal_GlowWorm", "base": "worm"})");
  Write(mods / "Demo" / "localisation" / "french.json", R"({"language": "french", "texts": {"Demo/Glowworm:texts.name": {"source": "Glow Whirlm", "text": "Ver Luisant"}}})");
  for (const Broken& broken : kBroken) {
    json file = {{"asset", "pinata"}, {"tag", "Animal_broken"}, {"base", "worm"}};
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
  Check(Said("Demo/ZTwice", "a mod names each pinata once"), "a second species of the same name is refused");
  Check(added.size() == 11, std::format("the eleven good species have a tag, {} are there", added.size()));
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

struct Species {
  int32_t worm = tags::kNoTag;
  int32_t glow = tags::kNoTag;
  int32_t plain = tags::kNoTag;
  int32_t lone = tags::kNoTag;
};

void CheckTags(const Species& species) {
  Check(species.glow >= tags::kFirstModTag && species.plain >= tags::kFirstModTag, "the species are in the registry");
  Check(tags::BehaviourTag(species.glow) == species.worm, "it behaves as its base");
  Check(tags::RegionOf(species.glow) == tags::Region::kPinarctic && tags::RegionOf(species.plain) == tags::RegionOf(species.worm), "a region of its own, or the base's");
  Check(tags::Info(species.glow).groups.Joins("reqs_bigcatspinataedibleall", false) && !tags::Info(species.plain).groups.Joins("reqs_bigcatspinataedibleall", false), "a tag group it asks for");
  Check(Said("Demo/Glowworm", "no tag group \"basic_cats\""), "a tag group that is not there is said");
}

void CheckStats(const Species& species) {
  const json base = ReadJson(kBaseStats)["record"];
  const std::string glowName = "aid_statspinata_pinata_actor_animal_" + tags::Token(species.glow);
  const std::string plainName = "aid_statspinata_pinata_actor_animal_" + tags::Token(species.plain);
  const json glow = ReadJson(glowName)["record"];
  const json plain = ReadJson(plainName)["record"];
  std::set<std::string> paths;
  Differences(base, plain, {}, paths);
  const std::set<std::string> own = {"/actorCommon/common/ownTag", "/actorCommon/common/assetFilters/requirementsFilter"};
  std::erase_if(paths, [&own](const std::string& path) { return own.contains(path) || path == "/evolutionTag"; });
  for (const std::string& path : paths) {
    Check(false, std::format("a species that asks for nothing differs from its base in {}", path));
  }
  const json& common = glow["actorCommon"]["common"];
  Check(common["ownTag"] == species.glow && plain["actorCommon"]["common"]["ownTag"] == species.plain, "a record has its own tag");
  Check(common["pricing"]["price"] == 450 && common["gameLevel"] == 7 && common["numberSweets"] == 5 && glow["evolve"]["variant3BasicCost"] == 3, "the asset's values are in it");
  Check(std::abs(common["drawnScale"].get<double>() - base["actorCommon"]["common"]["drawnScale"].get<double>() * 1.5) < 1e-4, "it is half as large again");
  Check(common["icon"].get<std::string>().starts_with("aid_texture_mod_"), "its icon is the mod's picture");
  Check(glow["mateDataSpecials"] == base["mateDataSpecials"] && Said("Demo/Glowworm", "Animal_nobody"), "a tag that is not there is said and the base's stays");
  Check(Opens(glowName) && Opens(plainName), "the game's loader reads the records");
}

void CheckRequirements(const Species& species) {
  const std::string glow = "aid_reqspinata_pinata_actor_animal_" + tags::Token(species.glow) + "_";
  const std::string plain = "aid_reqspinata_pinata_actor_animal_" + tags::Token(species.plain) + "_";
  const std::string base = "aid_reqspinata_pinata_actor_animal_worm_";
  uint32_t made = 0;
  uint32_t asks = 0;
  for (uint32_t i = 0; i < assets::IndexGetInstalledCount(); ++i) {
    const std::string name = assets::IndexGetName(i);
    if (!name.starts_with(base)) {
      continue;
    }
    ++made;
    const std::string requirement = name.substr(base.size());
    Check(Opens(plain + requirement) && Opens(glow + requirement), std::format("the game's loader reads {}", requirement));
    const json theirs = ReadJson(name)["entries"];
    const json ours = ReadJson(plain + requirement)["entries"];
    Check(theirs.size() == ours.size(), std::format("{} has as many tests", requirement));
    for (size_t e = 0; e < ours.size(); ++e) {
      asks += ours[e] != theirs[e] ? 1 : 0;
      Check(ours[e]["test"] == theirs[e]["test"], std::format("{} has the same tests", requirement));
      Check(ours[e].value("test", "") != "SelfIsOfTag" || ours[e]["tag"] != species.worm, std::format("{} does not ask for the base", requirement));
    }
  }
  std::printf("  the base has %u requirements, %u of their tests ask about the new species\n", made, asks);
  Check(made > 10 && asks > 0, "the base's requirements are made for it");
  const json appear = ReadJson(glow + "approach")["entries"];
  Check(appear.size() == 3 && appear[1]["test"] == "PlayerHasAttainedLevel" && appear[1]["level"] == 7, "the asset's own steps are its program");
  const json likes = ReadJson(glow + "likesfood")["entries"];
  Check(likes.size() == 5 && likes[1]["test"] == "TargetIsOfType" && likes[2]["test"] == "Or", "a diet is a program");
  Check(ReadJson(glow + "home")["entries"] == ReadJson(plain + "home")["entries"] && Said("Demo/Glowworm", "no_such_group"), "a requirement with a group that is not there is said and the base's stays");
}

void CheckModel(const Species& species) {
  const std::string token = tags::Token(species.glow);
  const std::string model = "aid_model_pinata_actor_animal_" + token + "_default";
  Check(ReadJson("aid_statspinata_pinata_actor_animal_" + token)["record"]["actorCommon"]["common"]["assetModel"] == token, "a species with pictures has a model of its own");
  Check(!assets::HasAsset("aid_model_pinata_actor_animal_" + tags::Token(species.plain) + "_default"), "one without wears its base's");
  Check(Opens(kBaseModel) && Opens(model), "the game's loader reads the model");
  Check(Said("Demo/Glowworm", "\"Worm_Mane\" is no texture slot"), "a slot the model lacks is said");
  uint32_t base = 0;
  uint32_t own = 0;
  for (uint32_t i = 0; i < assets::IndexGetCount(); ++i) {
    const std::string_view name = assets::IndexGetName(i);
    base += name.contains("_wormnew") && !name.contains('#') && !name.starts_with("aid_loctext_") ? 1 : 0;
    own += name.contains("_" + token) && !name.starts_with("aid_loctext_") && !name.starts_with("aid_reqspinata_") && !name.starts_with("aid_statspinata_") && !name.starts_with("aid_taggroup_") ? 1 : 0;
  }
  std::printf("  %u assets are named after the base's model, %u after the new one\n", base, own);
  Check(own > 0 && own == base, "each asset named after the base's model has a name after the new one");
}

// A species without a base has the body it asks for, the values the game's pinatas share, and nothing that is another's.
void CheckLone(const Species& species) {
  Check(tags::BehaviourTag(species.lone) == species.lone && !tags::IsSour(species.lone) && tags::RegionOf(species.lone) == tags::Region::kMain, "without a base it behaves as itself");
  const std::string token = tags::Token(species.lone);
  const std::string stats = "aid_statspinata_pinata_actor_animal_" + token;
  const json lone = ReadJson(stats)["record"];
  const json worm = ReadJson(kBaseStats)["record"];
  Check(Opens(stats), "the game's loader reads its record");
  Check(lone["actorCommon"]["common"]["assetModel"] == "wormnew" && lone["actorCommon"]["movement"] == worm["actorCommon"]["movement"], "it has the body of its model");
  Check(lone["actorCommon"]["common"]["pricing"]["price"] == 70 && lone["actorCommon"]["common"]["callout"] == "aid_callout_pinata_actor_common", "its own values, and those all pinatas share");
  Check(lone["mateData"] == worm["mateData"] && lone["mateAid"] == worm["mateAid"] && lone["actorCommon"]["common"]["icon"] == "", "it romances as the one whose body it has, and has nobody's icon");
  std::string names;
  for (const auto& [path, value] : lone.flatten().items()) {
    names += value.is_string() && value.get<std::string>().starts_with("aid_") ? "\n  " + path + " " + value.get<std::string>() : std::string();
  }
  std::printf("  the names in a record without a base:%s\n", names.c_str());
  const std::string requirements = "aid_reqspinata_pinata_actor_animal_" + token + "_";
  Check(Opens(requirements + "enter") && Opens(requirements + "eat") && !assets::HasAsset(requirements + "likesfood"), "it has the requirements its file gives and no others");
  Check(ReadJson(requirements + "home")["entries"][1]["tag"] == lone["mateData"]["homeTag"] && ReadJson(requirements + "mate")["entries"][1]["taggroup"] == "aid_taggroup_pinata_basic_avatar_home_worm", "it lives in the home of the one whose body it has, and romances there");
  Check(Opens(requirements + "home") && Opens(requirements + "mate") && Said("Demo/Loneworm", "it shares Home_worm"), "and its author is told");
  for (const std::string_view unsaid : {"Appear", "Resident", "Romance"}) {
    Check(Said("Demo/Loneworm", std::format("requirements \"{}\" is not there", unsaid)), std::format("its author is told of {}", unsaid));
  }
  Check(!Said("Demo/Loneworm", "\"Visit\"") && !Said("Demo/Loneworm", "\"Eat\"") && Said("Demo/Loneworm", "\"icon\""), "and not of what the file has");
}

// Where the species of a mod live.
void CheckHomes(const Species& species) {
  const int32_t lamp = tags::Find("demo:Home_lamp");
  const auto statsOf = [](const char* key) { return ReadJson("aid_statspinata_pinata_actor_animal_" + tags::Token(tags::Find(key)))["record"]; };
  const auto programOf = [](const char* key, const char* requirement) { return ReadJson(std::format("aid_reqspinata_pinata_actor_animal_{}_{}", tags::Token(tags::Find(key)), requirement))["entries"]; };
  const auto asksFor = [](const json& entries, const char* field, const json& value) { return std::ranges::any_of(entries, [&](const json& entry) { return entry.contains(field) && entry[field] == value; }); };
  const std::string group = "aid_taggroup_pinata_basic_avatar_home_" + tags::Token(lamp);
  const json worm = ReadJson(kBaseStats)["record"];
  const json lodger = statsOf("demo:Animal_lodger");
  Check(lodger["mateData"]["homeTag"] == lamp && lodger["mateData"]["eggTag"] == worm["mateData"]["eggTag"], "a home the file names, and the rest of a romance from the base");
  Check(asksFor(programOf("demo:Animal_lodger", "home"), "tag", lamp) && asksFor(programOf("demo:Animal_lodger", "mate"), "taggroup", group), "the base's requirements ask for that home");
  Check(!asksFor(programOf("demo:Animal_lodger", "mate"), "taggroup", "aid_taggroup_pinata_basic_avatar_home_worm"), "and not for the base's");
  const json guest = statsOf("demo:Animal_guest");
  const json bee = ReadJson("aid_statspinata_pinata_actor_animal_7")["record"];
  Check(guest["mateData"]["homeTag"] == lamp && guest["mateData"]["eggTag"] == bee["mateData"]["eggTag"] && guest["actorCommon"]["assetFilters"]["mateHouseScriptAid"] == bee["actorCommon"]["assetFilters"]["mateHouseScriptAid"], "a home shared with another mod's species, the egg and the room of its body");
  Check(asksFor(programOf("demo:Animal_guest", "mate"), "taggroup", group) && asksFor(programOf("demo:Animal_guest", "mate"), "test", "GardenHasEnoughSpace"), "without a base it asks for the home and for room");
  Check(Said("Demo/Round", "It lives in Home_fox") && Said("Demo/About", "lives where this one does"), "two that name each other live with their bases");
  Check(Said("Demo/Shed", "is no home pinatas live in"), "a shed is no home");
  Check(statsOf("demo:Animal_shed")["mateData"]["homeTag"] == bee["mateData"]["homeTag"] && species.lone != tags::kNoTag, "and it lives with its base then");
}

// The eggs and the mazes of the species of a mod.
void CheckRomances() {
  const auto statsOf = [](const char* key) { return ReadJson("aid_statspinata_pinata_actor_animal_" + tags::Token(tags::Find(key)))["record"]; };
  const json worm = ReadJson(kBaseStats)["record"];
  const json cow = ReadJson(kCowStats)["record"];
  const json cowish = statsOf("demo:Animal_cowish");
  Check(cow["mateData"]["eggTag"] != worm["mateData"]["eggTag"] && cow["mateData"]["miniGameData"] != worm["mateData"]["miniGameData"], "a cow has another egg and another maze than a worm");
  Check(cowish["mateData"]["eggTag"] == cow["mateData"]["eggTag"] && cowish["mateData"]["miniGameData"] == cow["mateData"]["miniGameData"], "the egg and the maze of another species");
  Check(cowish["mateData"]["homeTag"] == worm["mateData"]["homeTag"], "and nothing else of that one's");
  const json painted = statsOf("demo:Animal_painted");
  const std::string maze = mazes::MazeAt("demo/maze");
  Check(painted["mateData"]["eggTag"] == worm["mateData"]["eggTag"] && painted["eggTextureAid"].get<std::string>().starts_with("aid_texture_mod_"), "the base's egg with the author's picture");
  Check(!maze.empty() && painted["mateData"]["miniGameData"] == maze && Opens(maze), "the author's own maze, which the game's loader reads");
  const json mistaken = statsOf("demo:Animal_mistaken");
  Check(mistaken["mateData"]["eggTag"] == worm["mateData"]["eggTag"] && mistaken["mateData"]["miniGameData"] == worm["mateData"]["miniGameData"], "without what it names it has its base's");
  Check(Said("Demo/Mistaken", "is no species of the game and no egg") && Said("Demo/Mistaken", "is no Romance Maze asset"), "and its author is told");
}

// Each award of the base is there for the species and asks about it.
void CheckAwards(const Species& species) {
  const std::string token = tags::Token(species.glow);
  const std::vector<pinatas::GameAward> awards = pinatas::AwardsOf(species.worm);
  Check(awards.size() == 8, std::format("a worm has eight awards, {} are there", awards.size()));
  for (const pinatas::GameAward& award : awards) {
    const std::string own = pinatas::AwardAssetOf(award, token);
    Check(Opens(own), std::format("the game's loader reads {}", own));
    const json theirs = ReadJson(award.asset)["entries"];
    const json ours = ReadJson(own)["entries"];
    Check(ours.size() == theirs.size() && ours != theirs, std::format("{} asks about its own species", own));
    Check(std::ranges::none_of(ours, [&species](const json& entry) { return entry.value("tag", 0) == species.worm; }), std::format("{} does not ask about the base", own));
  }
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

// The words of each award and the line over its alert: the base's, about the species.
void CheckAwardTexts(const Species& species, const assets::Bundle_s* bundle, std::string_view name) {
  const std::string token = tags::Token(species.glow);
  for (const pinatas::GameAward& award : pinatas::AwardsOf(species.worm)) {
    for (const std::string_view texts : pinatas::kAwardTexts) {
      const std::string worms = Line(bundle, texts, std::format("awards__animal_{}_worm", award.what));
      const std::string own = Line(bundle, texts, std::format("awards__animal_{}_{}", award.what, token));
      Check(!worms.empty() && !own.empty(), std::format("{} has words for the award {}", texts, award.what));
      Check(!own.contains("[Animal_worm]") && (own != worms || !own.contains("Whirlm")), std::format("the award {} is not the base's: {}", award.what, own));
      Check(own == worms || own.contains(name) || own.contains(std::format("[Animal_{}]", token)), std::format("the award {} names the species: {}", award.what, own));
    }
  }
}

void CheckTexts(const Species& species, const char* bundlePath, std::string_view name) {
  int32_t error = 0;
  assets::Bundle_s* const bundle = assets::TextsOpen(bundlePath, &error);
  const std::string texts = "aid_loctext_pinata_text_actor_animal_" + tags::Token(species.glow);
  Check(Line(bundle, texts, "animal__name") == name, std::format("its name is {}", name));
  Check(!Line(bundle, kBaseTexts, "animal__info").empty() && Line(bundle, texts, "animal__info") == Line(bundle, kBaseTexts, "animal__info"), "what the asset leaves out is the base's");
  Check(Line(bundle, "aid_loctext_pinata_text_actor_animal_" + tags::Token(species.plain), "animal__name") == Line(bundle, kBaseTexts, "animal__name"), "a species without a name has the base's");
  const std::string visit = "aid_loctext_pinata_text_reqspinata_actor_animal_" + tags::Token(species.glow) + "_enter";
  const std::string level = Line(bundle, visit, "PlayerHasAttainedLevel__0");
  std::printf("  the line of level 8: \"%s\"\n", level.c_str());
  Check(level.contains("8"), "a changed requirement's line has its number");
  Check(Line(bundle, visit, "PlayerHasStat__0") == "Has kept a Whirlm.", "a step's own words are its line");
  const auto mateOf = [](int32_t tag) { return "aid_loctext_pinata_text_reqspinata_actor_animal_" + tags::Token(tag) + "_mate"; };
  const int32_t lodger = tags::Find("demo:Animal_lodger");
  const std::string wormMate = "aid_loctext_pinata_text_reqspinata_actor_animal_worm_mate";
  Check(Line(bundle, mateOf(lodger), "GardenContainsTagGroup__0") == "There is a Lamp Home in the garden.", "a romance asks for the mod's home by its name");
  Check(!Line(bundle, wormMate, "GardenHasEnoughSpace__0").empty() && Line(bundle, mateOf(lodger), "GardenHasEnoughSpace__0") == Line(bundle, wormMate, "GardenHasEnoughSpace__0"), "and for the rest in the base's words");
  Check(!Line(bundle, wormMate, "GardenContainsTagGroup__0").empty() && Line(bundle, mateOf(species.lone), "GardenContainsTagGroup__0") == Line(bundle, wormMate, "GardenContainsTagGroup__0"), "one that shares a home of the game's has the game's words for it");
  CheckAwardTexts(species, bundle, name);
  assets::BundleClose(bundle);
}

const char* NoFileName(uint32_t, const uint8_t*) { return ""; }

// The boot's pieces the asset databases stand on.
void Boot() {
  platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  asset::assetDbGetAssetMemory();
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
    std::printf("pinatas_check: skipped (no install in %s)\n", content.string().c_str());
    return kSkipped;
  }
  const fs::path own = fs::absolute(argv[0]).parent_path();
  platform::PlatformOptions options;
  options.files.contentRoot = content;
  options.files.saveRoot = own / "pinatas_check_saves";  // never the player's
  options.openAudio = false;
  options.logFile = own / "pinatas_check.log";
  if (!platform::Init(options)) {
    return 1;
  }
  assets::ServiceOptions service;
  service.content = platform::ContentRoot();
  service.missing = assets::MissingAssets::kReport;
  assets::ServiceInit(service);

  const fs::path mods = own / "pinatas_check_mods";
  std::error_code ignored;
  fs::remove_all(mods, ignored);
  WriteMods(mods);
  native::support::meQuickSortTagClassData(native::support::supportPinataTagClassGetTables()->data, 0, native::support::kTagClassCount - 1);  // as modding::Start does
  items::DeclareItems();
  pinatas::DeclarePinatas();
  native::modding::names::Declare();
  Check(fabric::Start({.mods_dir = mods, .game_version = {}}), "the mod loads");
  std::vector<tags::ModTag> added;
  pinatas::AddTags(added);
  CheckRefused(added);
  Check(std::ranges::none_of(fabric::Problems(), [](const fabric::Problem& problem) { return problem.mod.empty(); }), "the game's own declarations are good");
  items::AddTags(added);
  std::string error;
  Check(tags::Freeze(added, &error), "the registry takes the species: " + error);
  mazes::MakeMazes();  // before the species that name them, as modding_features.cpp has it
  items::MakeAssets();
  pinatas::MakeAssets();
  assets::CloseMade();
  PrintProblems();

  Boot();
  const Species species{.worm = tags::Find("tip:Animal_worm"), .glow = tags::Find("demo:Animal_glowworm"), .plain = tags::Find("demo:Animal_plainworm"), .lone = tags::Find("demo:Animal_loneworm")};
  CheckTags(species);
  if (species.glow != tags::kNoTag && species.plain != tags::kNoTag) {
    CheckStats(species);
    CheckRequirements(species);
    CheckModel(species);
    CheckLone(species);
    CheckHomes(species);
    CheckRomances();
    CheckAwards(species);
    CheckTexts(species, "GAME:\\beta\\bundles\\englishus.bnl", "Glow Whirlm");
    CheckTexts(species, "GAME:\\beta\\bundles\\french.bnl", "Ver Luisant");
  }

  fabric::Stop();
  assets::ServiceShutdown();
  platform::LogCloseFile();
  platform::Shutdown();
  if (gFailures != 0) {
    std::printf("pinatas_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("pinatas_check: every check holds\n");
  return 0;
}
