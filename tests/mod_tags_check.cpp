// mod_tags_check: made up mod tags through the game's own code (docs/native_fabric_pinatas.md, steps 1 to 3). tags_check
// tests the registry alone; this one links the game library whole with the link stubs, freezes the registry with mod
// tags no mod has made, brings up the assets of an install and asks the functions that once read or wrote outside their
// tables, or ran into another tag's place, for such a tag:
//
// - names and classes: every answer for a tag of the game as before; a mod tag's own name, class, sour flag and region,
//   the base's name where files are named by it, and names back to tags;
// - anim table slots: a mod tag's instance in a slot of its own inside its class's list, which was written far past it;
// - auto stats: for each of the 50, a mod tag's count set, read, raised to its end and kept apart from every other tag's,
//   with not one bit of the game's bit arrays changed; saved and loaded with the profile and with the garden, and, for a
//   mod that is gone, carried along;
// - wild card flags: the same on every ask, the random numbers not drawn from;
// - tag groups: a mod species with a base is in its base's, less those it asks to be left out of; one that asks for none
//   of its base's is in those it names alone;
// - the animals a garden remembers: none of a mod's, and no other's place written;
// - the tables by species: a mod species with a base has the base's rows, one without the default ones, and the rows of
//   the game's species stay as they are.
//
// A mod species is only in the game once it has a stats asset, which no mod gives yet, so the check hands the stats
// manager the base's stats for it.
//
// Usage: mod_tags_check [<install content folder>]. Exits 0 when every check holds, 1 when any fails, 77 (skipped, for
// ctest) when the folder holds no install.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "assets/assets.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/desc/desc.h"
#include "game/ds/ds_bitarray.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden_types.h"
#include "game/game/game.h"
#include "game/generator2/generator2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_tables.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/table/table.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "game/thread/thread.h"
#include "platform/platform.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

// The install ctest points the check at (tests/CMakeLists.txt); none when the file is compiled on its own.
#ifndef DETIP_MOD_TAGS_INSTALL
#define DETIP_MOD_TAGS_INSTALL ""
#endif

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace asset = detip::native::asset;
namespace desc = detip::native::desc;
namespace ds = detip::native::ds;
namespace generator2 = detip::native::generator2;
namespace platform = detip::native::platform;
namespace player = detip::native::player;
namespace script = detip::native::pinatascript;
namespace serialise = detip::native::serialise;
namespace stats = detip::native::stats;
namespace support = detip::native::support;
namespace table = detip::native::table;
namespace tags = detip::native::tags;

constexpr int kSkipped = 77;
constexpr int32_t kClassAnimal = 0;
constexpr uint32_t kUnusedReferences = 1000;  // so a stats unit the check made is never freed

// The installed content database as main_ReleaseNotOptBuild registers it.
constexpr const char* kDebugPackedFolder = "packed\\";
constexpr uint32_t kDebugDbIndex = 2;
constexpr uint32_t kDebugDbFlags = 0x6000FF;
constexpr const char* kDefaultAssetRef = "aid_misc_common_gameassetref_default";
constexpr const char* kPinataAssetRef = "aid_misc_pinata_gameassetref_default";

int gFailures = 0;

void Check(bool condition, const std::string& what) {
  if (!condition) {
    ++gFailures;
    std::printf("FAILED: %s\n", what.c_str());
  }
}

// The made up tags: a sour worm from the snow, a second one of the same base, an eagle, an animal without a base, and
// two tags of every class (one modelled on the class's first tag, one on none).
const tags::ModInfo kMod{"demo", "1.0"};

// The group the second worm asks to be left out of, though its base is in it, and the only one the eagle's asks to be in.
constexpr const char* kLeftGroup = "judge_nanaurf";
constexpr const char* kLeftAskedGroup = "reqs_pinataall";  // the same for a group that names no animal and takes them all
constexpr const char* kJoinedGroup = "reqs_bigcatspinataedibleall";

struct ModTags {
  int32_t worm = tags::kNoTag;
  int32_t eagle = tags::kNoTag;
  int32_t frostWorm = tags::kNoTag;
  int32_t slowWorm = tags::kNoTag;
  int32_t cityBird = tags::kNoTag;
  int32_t orphan = tags::kNoTag;
};

std::string ClassKey(int32_t tagClass, bool based) {
  return std::format("demo:Class{}_{}", tagClass, based ? "based" : "orphan");
}

ModTags FreezeModTags() {
  ModTags mods;
  mods.worm = tags::Table().Find("tip:Animal_worm");
  mods.eagle = tags::Table().Find("tip:Animal_eagle");
  std::vector<tags::ModTag> list = {
      {"demo:Animal_frostworm", kClassAnimal, &kMod, mods.worm, true, tags::Region::kPinarctic},
      {.key = "demo:Animal_slowworm", .tagClass = kClassAnimal, .mod = &kMod, .base = mods.worm, .groups = {.remove = {kLeftGroup, kLeftAskedGroup}}},
      {.key = "demo:Animal_citybird", .tagClass = kClassAnimal, .mod = &kMod, .base = mods.eagle, .groups = {.likeBase = false, .add = {kJoinedGroup}}},
      {"demo:Animal_orphan", kClassAnimal, &kMod},
  };
  const tags::Table base;
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    if (const std::span<const int32_t> run = base.ClassTags(tagClass); !run.empty()) {
      list.push_back({ClassKey(tagClass, true), tagClass, &kMod, run.front()});
    }
    list.push_back({ClassKey(tagClass, false), tagClass, &kMod});
  }
  std::string error;
  Check(tags::Freeze(list, &error), "the registry takes the mod tags: " + error);
  mods.frostWorm = tags::Find("demo:Animal_frostworm");
  mods.slowWorm = tags::Find("demo:Animal_slowworm");
  mods.cityBird = tags::Find("demo:Animal_citybird");
  mods.orphan = tags::Find("demo:Animal_orphan");
  Check(mods.worm > 0 && mods.eagle > 0 && mods.frostWorm >= tags::kFirstModTag && mods.orphan >= tags::kFirstModTag, "the tags the checks use are there");
  return mods;
}

char Lower(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

const char* DebugAidAsFileName(uint32_t dbId, const uint8_t* aid) {
  return reinterpret_cast<const char*>(asset::meDebugGetAid(dbId, aid));
}

// The boot's pieces the tables stand on, in main_ReleaseNotOptBuild's order.
void Boot() {
  platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  asset::assetDbGetAssetMemory();
  asset::assetManWorkspace_s* manager = asset::assetManGetWorkspace();
  manager->isPurging = 0;
  manager->openCallback = nullptr;
  manager->tick = 1;
  asset::assetSectionInit();
  asset::assetDbDebugAdd(kDebugPackedFolder, 0, DebugAidAsFileName, 0, kDebugDbIndex, kDebugDbFlags, 1);
  native::game::gameAssetRefRegisterNewAssetRef(kDefaultAssetRef);
  native::game::gameAssetRefRegisterNewAssetRef(kPinataAssetRef);
  char tableName[128];
  Check(native::game::gameAssetRefGetAidString("tableanimweights_multi", tableName) != 0, "the game's names for the tables are there");
  native::obj::objDefInitGameExtensions();
  // What meInitSundry does to the class tables: their search order, and the names lowered as the assets' are.
  support::supportPinataTagClassTables_s* tables = support::supportPinataTagClassGetTables();
  support::meQuickSortTagClassData(tables->data, 0, support::kTagClassCount - 1);
  for (char* name : tables->inlineNames) {
    for (char* c = name; *c != 0; ++c) {
      *c = Lower(*c);
    }
  }
  stats::statsManagerInit();
}

// The base's stats handed to the stats manager for a mod tag, as its own asset will be once a mod brings one.
void GiveStats(int32_t modTag, int32_t base) {
  stats::statsManagerUnit_s* const from = stats::meLoadStats(base);
  Check(from != nullptr, std::format("tag {} has stats", base));
  if (from == nullptr) {
    return;
  }
  auto* const unit = native::New<stats::statsManagerUnit_s>();
  unit->common = from->common;
  unit->tag = modTag;
  unit->refCount = kUnusedReferences;
  stats::statsManagerGetWorkspace()->lookup.get()[modTag] = unit;
}

int32_t TagOfName(const std::string& name) {
  char buffer[256] = {};
  std::snprintf(buffer, sizeof(buffer), "supportPinataTag_%s", name.c_str());
  return support::supportPinataTagGetFromName(buffer);
}

void CheckNames(const ModTags& mods) {
  const char* const* names = support::supportPinataTagNames();
  for (int32_t tag = 1; tag < tags::kBaseEnd; ++tag) {
    const std::string shortest = support::supportPinataTagGetShortestName(tag);
    Check(support::supportPinataTagName(tag) == names[tag - 1], std::format("tag {}'s name is still {}", tag, names[tag - 1]));
    Check(tags::BehaviourTag(tag) == tag && shortest == support::supportPinataTagGetResourceName(tag), std::format("tag {} is its own model", tag));
    if (tag > 1) {
      Check(tags::IsSour(tag) == (shortest.find("pest") != std::string::npos), std::format("tag {} ({}) sour as its name says", tag, shortest));
      Check((tags::RegionOf(tag) == tags::Region::kPinarctic) == (shortest.find("zz1") != std::string::npos) && (tags::RegionOf(tag) == tags::Region::kDessertDesert) == (shortest.find("zz2") != std::string::npos), std::format("tag {} ({}) from where its name says", tag, shortest));
    }
  }
  Check(std::string_view(support::supportPinataTagName(mods.frostWorm)) == "Animal_frostworm", "a mod tag's name");
  Check(std::string_view(support::supportPinataTagGetShortestName(mods.frostWorm)) == "frostworm", "a mod tag's short name");
  Check(std::string_view(support::supportPinataTagGetResourceName(mods.frostWorm)) == "worm", "what the files of a mod tag with a base are named with");
  Check(std::string_view(support::supportPinataTagGetResourceName(mods.orphan)) == "orphan", "and of one without");
  Check(tags::IsSour(mods.frostWorm) && !tags::IsSour(mods.slowWorm) && support::supportPinataTagIsPest(mods.frostWorm) != 0 && support::supportPinataTagIsPest(mods.slowWorm) == 0, "a mod tag is sour as its data says");
  Check(tags::RegionOf(mods.frostWorm) == tags::Region::kPinarctic && tags::RegionOf(mods.slowWorm) == tags::Region::kMain, "a mod tag's region is its data's");
  for (int32_t tag = tags::kFirstModTag; tag < tags::End(); ++tag) {
    Check(support::supportPinataTagClassify(tag) == tags::Info(tag).tagClass, std::format("mod tag {}'s class", tag));
  }
  for (int32_t tag = 1; tag < tags::kBaseEnd; ++tag) {
    Check(support::supportPinataTagClassify(tag) == tags::Info(tag).tagClass, std::format("tag {}'s class is {}, the registry's {}", tag, support::supportPinataTagClassify(tag), tags::Info(tag).tagClass));
  }
  Check(support::supportPinataTagClassifyGetOffsetFromStartOfClass(mods.frostWorm) == support::supportPinataTagClassifyGetOffsetFromStartOfClass(mods.worm), "a mod tag's place in its class is its base's for what is laid out by it");

  Check(TagOfName("Animal_worm") == mods.worm, "a name of the game finds its tag");
  Check(TagOfName("Animal_frostworm") == mods.frostWorm && TagOfName("animal_FROSTWORM") == mods.frostWorm, "a mod tag's name finds it, whatever its case");
  Check(TagOfName("demo:Animal_frostworm") == mods.frostWorm, "its key finds it");
  Check(TagOfName("animal_" + tags::Token(mods.frostWorm)) == mods.frostWorm, "its token finds it");
  Check(TagOfName("Animal_nobody") == tags::kNullTag, "a name nothing has finds the null tag");
}

// A mod tag's slot is inside its class's list and no other tag's; the class's instances live and die there.
void CheckAnimSlots(const ModTags& mods) {
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    const uint32_t count = support::pinata_animal::ClassSlotCount(tagClass);
    std::vector<int32_t> owner(count, tags::kNoTag);
    for (const int32_t tag : tags::ClassTags(tagClass)) {
      const uint32_t slot = support::pinata_animal::ClassSlotOf(tag);
      Check(slot < count, std::format("tag {}'s slot {} is inside its class's {}", tag, slot, count));
      if (slot < count) {
        Check(owner[slot] == tags::kNoTag, std::format("tags {} and {} share slot {}", owner[slot], tag, slot));
        owner[slot] = tag;
      }
    }
  }

  // The game's last species with stats, the nearest neighbour of the first mod species' slot.
  int32_t last = tags::kBaseSpeciesFirstTag + static_cast<int32_t>(tags::kBaseSpeciesCount) - 1;
  while (support::supportPinataTagIsUsable(last) == 0) {
    --last;
  }
  const int32_t held[] = {mods.worm, last, mods.frostWorm, mods.slowWorm, mods.orphan};
  native::anim::animTable_s* tables[std::size(held)] = {};
  support::supportPinataAnimTableClassGroup_s* const group = support::supportPinataAnimTableGetClassGroup(kClassAnimal);
  for (size_t i = 0; i < std::size(held); ++i) {
    tables[i] = support::supportPinataAnimTableGetReference(held[i]);
    Check(tables[i] != nullptr, std::format("tag {} has an anim table", held[i]));
    Check(group->used == i + 1, std::format("{} anim tables are held, not {}", group->used, i + 1));
  }
  for (size_t i = 0; i < std::size(held); ++i) {
    Check(support::supportPinataAnimTableGetReference(held[i]) == tables[i], std::format("tag {} gets its anim table again", held[i]));
    support::supportPinataAnimTableDiscardReference(held[i]);
  }
  for (size_t i = 0; i < std::size(held); ++i) {
    support::supportPinataAnimTableDiscardReference(held[i]);
    Check(group->used == std::size(held) - i - 1, std::format("{} anim tables are left, not {}", group->used, std::size(held) - i - 1));
  }
  Check(group->setUp == 0 && group->instances == nullptr, "the class's list goes with its last table");
}

// A player with only a profile, as far as the stats and their save read one.
player::playerInst_s* MakePlayer() {
  auto* const made = static_cast<player::playerInst_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(player::playerInst_s))));
  made->profile = static_cast<player::profileInst_s*>(native::gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(player::profileInst_s))));
  made->profile->stats = script::pinatascriptPlayerStatInstInit();
  made->profile->stats->arrays[1] = ds::dsBitArrayAlloc(script::pinatascriptPlayerStatGetLayout()->secondBits);
  return made;
}

std::vector<uint8_t> StatBytes(const script::pinatascriptPlayerStatInst_s* playerStats) {
  std::vector<uint8_t> bytes;
  for (const auto& array : playerStats->arrays) {
    bytes.insert(bytes.end(), array->base.get(), array->base.get() + array->numberOfBytes);
  }
  return bytes;
}

uint32_t Largest(uint32_t width) {
  return width < 32 ? (1u << width) - 1 : 0xFFFFFFFFu;
}

// The auto stat marking each tag the journal has an entry for, of any class.
constexpr uint32_t kAutoStatJournalTag = 21;

void CheckAutoStats(const ModTags& mods, player::playerInst_s* local) {
  script::pinatascriptPlayerStatInst_s* const playerStats = local->profile->stats;
  // The game's bits all set, so a stray write or clear shows either way; the second half of the check has them clear.
  for (const int fill : {0xFF, 0x00}) {
    for (const auto& array : playerStats->arrays) {
      std::memset(array->base.get(), fill, array->numberOfBytes);
      script::ModStatsForget(array);
    }
    const std::vector<uint8_t> before = StatBytes(playerStats);
    uint32_t counted = 0;
    for (uint32_t autoStat = 0; autoStat < script::kPinataScriptAutoStatCount; ++autoStat) {
      const int32_t tagClass = script::pinatascriptPlayerStatTableAutoClass(autoStat);
      const std::span<const int32_t> run = tags::ClassTags(tagClass);
      if (run.empty()) {
        continue;
      }
      // Every tag of the game keeps its number.
      for (const int32_t tag : run) {
        if (tag < tags::kBaseEnd) {
          const int32_t species = support::supportPinataAnimalGetBaseTag(tag);
          const uint32_t expected = script::pinatascriptPlayerStatTableAutoBase(autoStat) + static_cast<uint32_t>(species - support::supportPinataTagClassFirstTag(tagClass));
          Check(script::pinatascriptPlayerStatInstGetAutoStat(autoStat, tag) == expected, std::format("auto stat {} of tag {}", autoStat, tag));
        }
      }
      const uint32_t model = script::pinatascriptPlayerStatInstGetAutoStat(autoStat, run.front());
      uint32_t value = 0;
      for (const int32_t tag : tags::ClassModTags(tagClass)) {
        const uint32_t stat = script::pinatascriptPlayerStatInstGetAutoStat(autoStat, tag);
        const uint32_t width = script::pinatascriptPlayerStatGetWidth(stat);
        const std::string name = std::format("auto stat {} of {}", autoStat, tags::Info(tag).key);
        Check(script::IsModStat(stat), name + " is a mod's");
        if (tags::Info(tag).base == run.front() || tags::Info(tag).base == tags::kNoTag) {
          Check(width == script::pinatascriptPlayerStatTableWidth(model) && script::ModStatKind(stat) == script::pinatascriptPlayerStatTableKind(model), name + " is as wide as its model's and of its kind");
        }
        if (width == 0) {
          continue;
        }
        ++counted;
        value = (value + 1) & Largest(width);
        Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == 0, name + " starts at 0");
        script::pinatascriptPlayerStatInstSetStat(playerStats, stat, value, 1u, local);
        Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == value, name + " keeps what is set");
      }
      // Read back after every tag of the class has its own, then each raised to its end.
      value = 0;
      for (const int32_t tag : tags::ClassModTags(tagClass)) {
        const uint32_t stat = script::pinatascriptPlayerStatInstGetAutoStat(autoStat, tag);
        const uint32_t width = script::pinatascriptPlayerStatGetWidth(stat);
        const std::string name = std::format("auto stat {} of {}", autoStat, tags::Info(tag).key);
        if (width == 0) {
          continue;
        }
        value = (value + 1) & Largest(width);
        Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == value, name + " is not another's");
        script::pinatascriptPlayerStatInstSetStat(playerStats, stat, Largest(width) - 1, 1u, local);
        Check(script::pinatascriptPlayerStatInstIncrementStat(playerStats, stat, local) == Largest(width), name + " counts up");
        Check(script::pinatascriptPlayerStatInstIncrementStat(playerStats, stat, local) == Largest(width) && script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == Largest(width), name + " stops at its end");
        script::pinatascriptPlayerStatInstSetStat(playerStats, stat, 0xFFFFFFFFu, 1u, local);
        Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == Largest(width), name + " is cut to its width");
      }
    }
    Check(counted > 100, std::format("{} mod counts tried", counted));
    Check(StatBytes(playerStats) == before, std::format("no bit of the game's stats changed (filled with {:02x})", fill));
  }

  // Whether the journal has a tag is kept for every class, with a base or without.
  for (int32_t tag = tags::kFirstModTag; tag < tags::End(); ++tag) {
    const uint32_t stat = script::pinatascriptPlayerStatInstGetAutoStat(kAutoStatJournalTag, tag);
    const std::string name = std::format("the journal's stat of {}", tags::Info(tag).key);
    Check(script::pinatascriptPlayerStatGetWidth(stat) == 1, name + " is one bit");
    script::pinatascriptPlayerStatInstSetStat(playerStats, stat, 1, 1u, local);
    Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == 1, name + " is kept");
  }

  // A stat of the garden without a garden: 0, and nothing kept.
  const auto garden = playerStats->arrays[1];
  playerStats->arrays[1] = nullptr;
  for (uint32_t autoStat = 0; autoStat < script::kPinataScriptAutoStatCount; ++autoStat) {
    if (const uint32_t stat = script::ModStatOf(autoStat, mods.frostWorm); script::ModStatKind(stat) == 2) {
      script::pinatascriptPlayerStatInstSetStat(playerStats, stat, 1, 1u, local);
      Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == 0, std::format("auto stat {} is 0 without a garden", autoStat));
    }
  }
  playerStats->arrays[1] = garden;

  script::pinatascriptPlayerStatInstClear(playerStats, 1u);
  Check(script::ModStatsOf(playerStats->arrays[0]).Empty() && script::ModStatsOf(playerStats->arrays[1]).Empty(), "clearing the stats clears the mods' too");
}

// An auto stat of the animals kept with the profile (kind 1) and one kept with the garden (kind 2).
uint32_t AnimalAutoStat(uint32_t kind) {
  for (uint32_t autoStat = 0; autoStat < script::kPinataScriptAutoStatCount; ++autoStat) {
    if (script::pinatascriptPlayerStatTableAutoClass(autoStat) == kClassAnimal && script::pinatascriptPlayerStatTableKind(script::pinatascriptPlayerStatTableAutoBase(autoStat) + 1) == kind) {
      return autoStat;
    }
  }
  return script::kPinataScriptAutoStatCount;
}

void CheckProfileSave(const ModTags& mods, player::playerInst_s* local) {
  script::pinatascriptPlayerStatInst_s* const playerStats = local->profile->stats;
  const uint32_t autoStat = AnimalAutoStat(1);
  const uint32_t stat = script::pinatascriptPlayerStatInstGetAutoStat(autoStat, mods.frostWorm);
  const uint32_t value = Largest(script::pinatascriptPlayerStatGetWidth(stat));
  const uint32_t gone = script::pinatascriptPlayerStatTableAutoBase(autoStat);
  script::pinatascriptPlayerStatInstSetStat(playerStats, stat, value, 0u, local);
  script::ModStatsOf(playerStats->arrays[0]).Set("gonemod:Animal_ghost", gone, 5);

  desc::descList_s list{};
  desc::descAddPinatascriptAvatar(local->profile, 0u, &list);
  std::vector<uint8_t> bytes(64, 0xAB);
  tags::AppendProfileSection(bytes, tags::SaveDictionary());

  script::pinatascriptPlayerStatInstClear(playerStats, 1u);
  tags::ProfileModStats().Clear();
  Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == 0, "the count is gone before the load");
  tags::ReadProfileSection(bytes.data(), static_cast<uint32_t>(bytes.size()));
  desc::descExecutePinatascriptAvatar(nullptr, list.components.get(), 0u);
  Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == value, "a mod species' count comes back with the profile");
  Check(script::ModStatsOf(playerStats->arrays[0]).Get("gonemod:Animal_ghost", gone) == 5, "the count of a mod that is gone is kept");

  desc::descList_s again{};
  desc::descAddPinatascriptAvatar(local->profile, 0u, &again);
  std::vector<uint8_t> second(64, 0xAB);
  tags::AppendProfileSection(second, tags::SaveDictionary());
  Check(second == bytes, "and saved again as it was");

  // A profile from before the mods: no count.
  const std::vector<uint8_t> old(64, 0xAB);
  tags::ReadProfileSection(old.data(), static_cast<uint32_t>(old.size()));
  desc::descExecutePinatascriptAvatar(nullptr, list.components.get(), 0u);
  Check(script::ModStatsOf(playerStats->arrays[0]).Empty(), "a profile saved without mods has none of their counts");
}

using Garden = native::entity::scenecontrol::entitySceneControlPinataGardenInst_s;

int32_t SerialiseGarden(serialise::serialiseStream_s* stream, Garden* garden) {
  if (serialise::serialiseStreamRW_Push(stream) == 0) {
    return 0;
  }
  const bool done = serialise::RWStructure(stream, garden, "garden", 6100, 0, native::entity::scenecontrol::entitySceneControlPinataGardenInst_Serialise);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return done ? 1 : 0;
}

std::vector<uint8_t> SaveGarden(Garden* garden) {
  serialise::serialiseStreamWrite_s* const stream = serialise::serialiseStreamWriteCreate();
  Check(SerialiseGarden(&stream->stream, garden) != 0, "the garden's controller is written");
  std::vector<uint8_t> bytes(serialise::serialiseStreamWriteGetSaveDataBytes(&stream->stream));
  serialise::serialiseStreamWriteRetrieveSaveData(&stream->stream, bytes.data());
  serialise::serialiseStreamWriteDestroy(stream);
  return bytes;
}

void LoadGarden(const std::vector<uint8_t>& bytes, Garden* garden) {
  serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes.data(), bytes.size());
  Check(tree != nullptr, "the garden's save is read");
  if (tree == nullptr) {
    return;
  }
  serialise::serialiseStreamRead_s* const stream = serialise::serialiseStreamReadCreate(tree);
  Check(SerialiseGarden(&stream->stream, garden) != 0, "the garden's controller is read");
  serialise::serialiseStreamReadDestroy(stream);
  serialise::serialiseTreeDestroy(tree);
}

void CheckGardenSave(const ModTags& mods, player::playerInst_s* local) {
  script::pinatascriptPlayerStatInst_s* const playerStats = local->profile->stats;
  const uint32_t autoStat = AnimalAutoStat(2);
  Check(autoStat < script::kPinataScriptAutoStatCount, "an auto stat of the animals is kept with the garden");
  if (autoStat >= script::kPinataScriptAutoStatCount) {
    return;
  }
  Garden garden{};
  garden.gardenPlayerStats = playerStats->arrays[1];
  script::ModStatsForget(garden.gardenPlayerStats);
  const std::vector<uint8_t> without = SaveGarden(&garden);

  const uint32_t stat = script::pinatascriptPlayerStatInstGetAutoStat(autoStat, mods.frostWorm);
  const uint32_t value = Largest(script::pinatascriptPlayerStatGetWidth(stat));
  script::pinatascriptPlayerStatInstSetStat(playerStats, stat, value, 0u, local);
  Check(script::ModStatsOf(playerStats->arrays[0]).Empty(), "a garden's count is not in the profile");
  const std::vector<uint8_t> with = SaveGarden(&garden);
  Check(with != without, "a garden with a mod's count saves it");

  script::ModStatsForget(garden.gardenPlayerStats);
  Check(SaveGarden(&garden) == without, "a garden without one is saved as before");
  LoadGarden(with, &garden);
  Check(garden.gardenPlayerStats == playerStats->arrays[1] && script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == value, "the count comes back with the garden");
  LoadGarden(without, &garden);
  Check(script::pinatascriptPlayerStatInstGetStat(playerStats, stat) == 0, "and is none in a garden saved without");
}

void CheckWildcards(player::playerInst_s* local) {
  for (uint32_t index = 0; index < std::size(local->profile->wildcards.flags); ++index) {
    local->profile->wildcards.flags[index] = 0x100 + index;
  }
  const uint32_t seed = *native::ml::mlRndGetGlobalPtr();
  uint32_t wild = 0;
  uint32_t asked = 0;
  for (int32_t tag = tags::kFirstModTag; tag < tags::End(); ++tag) {
    const uint32_t flag = player::playerInstGetSpeciesRomances(local, tag);
    Check(flag <= 1 && flag == player::playerInstGetSpeciesRomances(local, tag) && flag == player::playerInstGetMVPEntered(local, static_cast<uint32_t>(tag)), std::format("mod tag {}'s wild card flag is {} on every ask", tag, flag));
    wild += flag;
    ++asked;
  }
  Check(wild > 0 && wild < asked, std::format("{} of {} mod tags are wild cards", wild, asked));
  Check(*native::ml::mlRndGetGlobalPtr() == seed, "no random number was drawn for them");
  Check(player::playerInstGetSpeciesRomances(local, 3) == 0x100 && player::playerInstGetSpeciesRomances(local, 168) == 0x100 + 165, "the game's species keep their flags");
}

// The data of a tag's row in a table's sorted list, null for none.
template <typename List>
const uint8_t* RowOf(const List& list, int32_t tag) {
  for (uint32_t i = 0; i < list.listSize; ++i) {
    const auto* const entry = reinterpret_cast<const table::tableEntry_s*>(list.base.get() + i * list.blockSize);
    if (entry->tag == tag) {
      return entry->data;
    }
  }
  return nullptr;
}

template <typename List>
bool IsSorted(const List& list) {
  for (uint32_t i = 1; i < list.listSize; ++i) {
    const auto* const entry = reinterpret_cast<const table::tableEntry_s*>(list.base.get() + i * list.blockSize);
    const auto* const previous = reinterpret_cast<const table::tableEntry_s*>(list.base.get() + (i - 1) * list.blockSize);
    if (previous->tag >= entry->tag) {
      return false;
    }
  }
  return true;
}

template <typename List>
void CheckRows(const char* name, const List& list, size_t bytes, const ModTags& mods) {
  const std::pair<int32_t, int32_t> pairs[] = {{mods.frostWorm, mods.worm}, {mods.slowWorm, mods.worm}, {mods.cityBird, mods.eagle}};
  Check(IsSorted(list), std::format("{}'s rows are in order", name));
  for (const auto& [mod, base] : pairs) {
    const uint8_t* const own = RowOf(list, mod);
    const uint8_t* const model = RowOf(list, base);
    Check((own != nullptr) == (model != nullptr), std::format("{}: tag {} has a row as its base {} does", name, mod, base));
    Check(own != model || own == nullptr, std::format("{}: tag {}'s row is its own", name, mod));
    Check(own == nullptr || model == nullptr || std::memcmp(own, model, bytes) == 0, std::format("{}: tag {}'s row is that of its base {}", name, mod, base));
  }
}

void CheckTables(const ModTags& mods) {
  table::tableAnimWeights_s weights{};
  table::tableAnimWeightsInit(&weights);
  CheckRows("anim weights", *weights.list, static_cast<size_t>(weights.numAnimations) * table::kAnimWeightSize, mods);
  Check(table::tableAnimWeightsGetTagIndex(&weights, mods.frostWorm) >= 0 && RowOf(*weights.list, mods.orphan) != nullptr, "every usable mod species has anim weights");

  table::tableJointEffects_s joints{};
  table::tableJointEffectsInit(&joints);
  CheckRows("joint effects", joints.list, static_cast<size_t>(joints.numAnimations) * sizeof(uint32_t), mods);
  Check(table::tableJointEffectsGetTagIndex(&joints, mods.frostWorm) >= 0 && RowOf(joints.list, mods.orphan) != nullptr, "every usable mod species has joint effects");

  table::tableAnimPerches_s perches{};
  table::tableAnimPerchesInit(&perches);
  CheckRows("anim perches", *perches.list, static_cast<size_t>(perches.numAnimations) * sizeof(uint32_t), mods);
  Check(RowOf(*perches.list, mods.cityBird) != nullptr, "a mod eagle can perch");

  table::tableBreakCount_s breaks{};
  table::tableBreakCountInit(&breaks);
  for (int32_t impact = 1; impact <= 10; ++impact) {
    Check(table::tableBreakCountGetBreakAttempts(&breaks, mods.frostWorm, impact) == table::tableBreakCountGetBreakAttempts(&breaks, mods.worm, impact), std::format("impact {} breaks a mod worm as it does a worm", impact));
  }

  support::supportPinataHappyMeterInit();
  support::supportPinataSweetNSourMeterInit();
  for (uint32_t event = 0; event < support::kHappyMeterEvents; ++event) {
    Check(support::supportPinataHappyMeterGetEventValue(mods.frostWorm, event) == support::supportPinataHappyMeterGetEventValue(mods.worm, event), std::format("event {} makes a mod worm as happy as a worm", event));
  }
  Check(support::supportPinataSweetNSourMeterGetEventValue(mods.frostWorm, 0) == support::supportPinataSweetNSourMeterGetEventValue(mods.worm, 0), "a mod worm's sweet and sour meter moves as a worm's");
}

// Whether a group finds animals by asking ("eats this", "every one there is"), itself or through a group in it. Those take a
// species for what it is and not for its base.
bool AsksForAnimals(const uint8_t* aid) {
  const auto* const asset = static_cast<const support::supportPinataTagGroupAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  return asset != nullptr && std::ranges::any_of(asset->items, [](const support::supportPinataTagGroupItem_s& item) {
    using enum support::supportPinataTagGroupTypeId_e;
    switch (item.typeId) {
      case supportPinataTagGroup_RuntimeEatTag:
      case supportPinataTagGroup_RuntimeTagEat:
      case supportPinataTagGroup_RuntimeEatTagProduce:
      case supportPinataTagGroup_RuntimeUseHome:
      case supportPinataTagGroup_RuntimeAllUsableClass:
        return true;
      case supportPinataTagGroup_Asset:
        return AsksForAnimals(item.taggroup);
      default:
        return false;
    }
  });
}

// The tag groups of an install: a mod species is wherever its base is named, with the same flags, except in the group
// that stands for its base alone.
void CheckTagGroups(const ModTags& mods) {
  asset::assetIdArray_s* const list = asset::assetIdArrayAllocX(1000, 0);
  asset::assetDbGetList(list, "aid_taggroup_pinata_*");
  uint32_t joined = 0;
  uint32_t kept = 0;
  for (uint32_t i = 0; i < list->aidList.listSize; ++i) {
    const char* const name = reinterpret_cast<const char*>(list->aidList.base.get() + list->aidList.blockSize * i);
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(name, aid);
    const support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(aid, 1u);
    const bool worm = support::supportPinataTagGroupIsTagInGroup(mods.worm, &group->tagGroup, 0xFFFFFFFFu) != 0;
    const bool mod = support::supportPinataTagGroupIsTagInGroup(mods.slowWorm, &group->tagGroup, 0xFFFFFFFFu) != 0;
    const bool own = std::string_view(name).starts_with("aid_taggroup_pinata_basic_animal_");
    const std::string_view shortName = std::string_view(name).substr(tags::kGroupPrefix.size());
    const bool bird = support::supportPinataTagGroupIsTagInGroup(mods.cityBird, &group->tagGroup, 0xFFFFFFFFu) != 0;
    Check(shortName == kJoinedGroup ? bird : !bird || AsksForAnimals(aid), std::format("the mod eagle is in the one group it wants of those that name animals, {}", name));
    if (shortName == kLeftGroup || shortName == kLeftAskedGroup) {
      Check(worm && !mod, "a mod species is left out of a group it asks to be");
      continue;
    }
    if (own) {
      Check(!mod, std::format("{} is left to its species", name));
      kept += worm ? 1 : 0;
    } else {
      Check(!worm || mod, std::format("{} names the worm and so the mod worm", name));
      joined += worm ? 1 : 0;
    }
  }
  std::printf("  tag groups: %u in all, %u name the worm and take its mod species, %u stand for it alone\n", static_cast<uint32_t>(list->aidList.listSize), joined, kept);
  Check(joined > 0 && kept > 0, "groups of both kinds name the worm");
  asset::assetIdArrayFree(list);
}

// The animals a garden remembers to bring back: a mod species is not among them, and the list the save keeps is as long as
// without mods.
void CheckReturningVisitors(const ModTags& mods) {
  native::scene::scenePinataPeek_s* const peek = native::scene::scenePinataGetPeek();
  peek->speciesIndex.assign(tags::kBaseSpeciesCount, 0u);
  peek->count = 1;
  const generator2::generator2HistorySettings_s settings{.returningAnimalProbability = 1.0f, .maxEntriesPerAnimalClass = 2, .fullClassReplacementProbability = 1.0f, .days = 0, .hours = 0};
  generator2::generator2History_s* const history = generator2::generator2PeekCreate(&settings);
  const std::vector<uint8_t> before(history->animalInfoList.base.get(), history->animalInfoList.top.get());
  generator2::generator2PeekAddAnimal(history, nullptr, mods.slowWorm, u"Slow", 0, 0, 0, 0, 0.0f);
  Check(before.size() == 2 * sizeof(generator2::generator2PeekAnimalInfo_s) && std::memcmp(before.data(), history->animalInfoList.base.get(), before.size()) == 0, "a mod species that leaves is not remembered in another's place");
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path content = argc > 1 ? argv[1] : DETIP_MOD_TAGS_INSTALL;
  if (content.empty() || !fs::exists(content / "index.csv")) {
    std::printf("mod_tags_check: skipped (no install in %s)\n", content.string().c_str());
    return kSkipped;
  }
  platform::PlatformOptions platformOptions;
  platformOptions.files.contentRoot = content;
  platformOptions.files.saveRoot = fs::absolute(argv[0]).parent_path() / "mod_tags_check_saves";  // never the player's
  platformOptions.openAudio = false;
  platformOptions.logFile = fs::absolute(argv[0]).parent_path() / "mod_tags_check.log";
  if (!platform::Init(platformOptions)) {
    return 1;
  }
  native::assets::ServiceOptions assetOptions;
  assetOptions.content = platform::ContentRoot();
  assetOptions.missing = native::assets::MissingAssets::kReport;
  native::assets::ServiceInit(assetOptions);

  const ModTags mods = FreezeModTags();
  Boot();
  GiveStats(mods.frostWorm, mods.worm);
  GiveStats(mods.slowWorm, mods.worm);
  GiveStats(mods.cityBird, mods.eagle);
  GiveStats(mods.orphan, mods.worm);

  const auto run = [](const char* name, auto&& check) {
    std::printf("%s\n", name);
    std::fflush(stdout);
    check();
  };
  run("names and classes", [&] { CheckNames(mods); });
  run("anim table slots", [&] { CheckAnimSlots(mods); });
  player::playerInst_s* const local = MakePlayer();
  player::playerGetWorkspace()->localPlayer = local;
  run("auto stats", [&] { CheckAutoStats(mods, local); });
  run("the profile's counts", [&] { CheckProfileSave(mods, local); });
  run("the garden's counts", [&] { CheckGardenSave(mods, local); });
  run("wild cards", [&] { CheckWildcards(local); });
  run("tables", [&] { CheckTables(mods); });
  run("tag groups", [&] { CheckTagGroups(mods); });
  run("returning visitors", [&] { CheckReturningVisitors(mods); });

  native::assets::ServiceShutdown();  // its asset workers would hold up the exit
  platform::LogCloseFile();
  platform::Shutdown();
  if (gFailures != 0) {
    std::printf("mod_tags_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("mod_tags_check: every check holds\n");
  return 0;
}
