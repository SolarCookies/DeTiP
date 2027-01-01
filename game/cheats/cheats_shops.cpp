// cheats, native only: Unlock All Shops, Unlock All Shop Items (cheats.h, cheats_shops.h, docs/native_cheats.md). Stage
// 1's src/modding/cheats/cheats_shops.cpp, at the same points of the game's logic (docs/re/shop.md 9). Neither writes
// the save: the player's stats and unlocked items stay the game's, and each change shows the next time the ring or the
// shop opens.
//
// Unlock All Shops. The village ring (StarMenu type 2) has a leaf per shop, and the tool ring (type 0) the village leaf
// that opens it. StarMenu::_MeUpdateInterfaceWithItems enables a shop's leaf when the host's stat of its shopkeeper
// having arrived is set: 4632 Costolot's store, 4633 the post office, 4635 the inn, 4636 the builder, 4637 the pet shop,
// 4638 the tinker, 4639 the hunter, 4640 Langston (in a sub garden), each or the stat 361 past it (4993 to 5001); the
// village leaf when any is. The story sets them as the shopkeepers move in, which the player's level brings on.
// Pressing a shop's leaf runs StarMenu::_MeOpenService, which asks the same two stats again
// (supportPinataScript_meQueryStorePair): with the first set it opens the shop, with only the second the shop's
// requirements screen, with neither nothing. The stats are read through the player's stat query (message 646) and stand
// for more than the shops (4632 gates romance and the bags, 4633 the mail, 4634 the doctor), so they read as set only
// while one of the two rings builds its leaves or a leaf opens its shop (ShopsOpen), and nothing is written. The leaves'
// other tests (the player's state, a co-op player already in the shop, a busy tinker) stay the game's.
//
// Unlock All Shop Items. A shop's list is made as it opens (meUpdateItems) by
// uiGameShopUnlockablesManagerInstCreateUnlockedList from the shop's shopItems records and the player's unlocked items:
// the manager's unlocked entries, found by class through its lookup. So the list is made from a manager of the cheat's
// own instead (ShopItemsManager): the player's entries, and an entry for every row of the shop unlock tables the player
// has not unlocked yet, made as _uiGameShopUnlockablesManagerUnlockItem makes one (not new, the row's sort key, buyable,
// a house's kind as its index) and left out where that function leaves it out. The game then sells what each shop's
// records name, with the classes, exceptions and tag groups as it reads them, and sorts the list as always.
// meUpdateItems makes a list again only when the unlocked count changed since; a list made with the cheat in the other
// state is made again as its shop opens (cheatsShopListStale).

#include "game/cheats/cheats_shops.h"

#include <algorithm>
#include <unordered_set>
#include <vector>

#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/ds/ds_list2.h"
#include "game/player/player.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

// Unlock All Shops

constexpr uint32_t kFirstShopStat = 4632;
constexpr uint32_t kLastShopStat = 4640;

// How many ShopsOpen scopes are open now that count.
int g_shopsOpen = 0;
bool g_shopsLogged = false;

// Unlock All Shop Items

constexpr int32_t kTagHiddenInJustForFun = 798;  // never unlocked while the just for fun mode runs
constexpr uint32_t kClassHouse = 19;              // its entries' index is the stats' house flag
constexpr uint32_t kNoEntry = 0xFFFFFFFFu;
constexpr int32_t kListGrowth = 64;

// The shop lists made with every item. Let go when the garden changes, as the lists are the garden's.
std::unordered_set<const garden::gardenShopUnit_s*> g_listsWithEveryItem;
const garden::gardenMain_s* g_listsGarden = nullptr;

// An entry for a tag not unlocked yet, as _uiGameShopUnlockablesManagerUnlockItem makes it; false where it makes none.
bool LockedEntry(int32_t tag, uint32_t sortKey, ui::uiGameShopUnlockedEntry_s* entry) {
  if (support::supportPinataTagIsUsable(tag) == 0 || (tag == kTagHiddenInJustForFun && player::playerInstGetJustForFunFlag() != 0)) {
    return false;
  }
  *entry = {};
  entry->tag = tag;
  entry->tagClass = static_cast<uint32_t>(support::supportPinataTagClassify(tag));
  entry->sortKey = sortKey;
  entry->buyable = 1;
  entry->index = kNoEntry;
  entry->source = nullptr;
  if (entry->tagClass == kClassHouse) {
    stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
    const stats::statsAvatarHouseBlock_s* const house = unit != nullptr ? stats::StatsAs<stats::statsAvatarHouseBlock_s>(unit->common.get()) : nullptr;
    entry->index = house != nullptr && house->specialBuilding != 0 ? 1u : 0u;
    if (unit != nullptr) {
      --unit->refCount;
    }
  }
  return true;
}

// The player's unlocked entries and a locked entry for every row of the manager's tables not among them, grouped by
// class, each class in sort key order, as the lookup needs them.
std::vector<ui::uiGameShopUnlockedEntry_s> EveryEntry(const ui::uiGameShopUnlockablesManagerInst_s* manager, size_t* locked) {
  std::vector<ui::uiGameShopUnlockedEntry_s> entries;
  std::unordered_set<int32_t> unlocked;
  const ds::dsList2_s& own = manager->unlocked;
  for (uint32_t index = 0; index < own.listSize; ++index) {
    const auto* entry = reinterpret_cast<const ui::uiGameShopUnlockedEntry_s*>(own.base.get() + static_cast<uint32_t>(own.blockSize) * index);
    entries.push_back(*entry);
    unlocked.insert(entry->tag);
  }
  *locked = 0;
  for (const ds::dsLinkedListNode_s* link = manager->tables.nextPtr; link != nullptr; link = link->nextPtr) {
    const ui::uiGameShopUnlockablesTableInst_s* const table = reinterpret_cast<const ui::uiGameShopUnlockablesTableNode_s*>(link)->table;
    for (uint32_t index = 0; index < table->count; ++index) {
      const ui::uiGameShopUnlockablesRecord_s& record = table->rows[index].record;
      ui::uiGameShopUnlockedEntry_s entry;
      if (!unlocked.insert(record.tag).second || !LockedEntry(record.tag, record.sortKey, &entry)) {
        continue;
      }
      entries.push_back(entry);
      ++*locked;
    }
  }
  std::ranges::stable_sort(entries, [](const ui::uiGameShopUnlockedEntry_s& a, const ui::uiGameShopUnlockedEntry_s& b) { return a.tagClass != b.tagClass ? a.tagClass < b.tagClass : a.sortKey < b.sortKey; });
  return entries;
}

}  // namespace

ShopsOpen::ShopsOpen(bool opens) : counted_(opens && cheatsOn(Cheat::kUnlockShops)) {
  g_shopsOpen += counted_ ? 1 : 0;
}

ShopsOpen::~ShopsOpen() {
  g_shopsOpen -= counted_ ? 1 : 0;
}

uint32_t cheatsShopStatAnswer(uint32_t stat, uint32_t value) {
  if (g_shopsOpen == 0 || stat < kFirstShopStat || stat > kLastShopStat) {
    return value;
  }
  if (value == 0 && !g_shopsLogged) {
    g_shopsLogged = true;
    platform::LogInfo("cheats: Unlock All Shops: the shopkeeper's stat {} reads as set, the first of this run", stat);
  }
  return 1;
}

bool cheatsShopListStale(const garden::gardenShopUnit_s* list) {
  return g_listsWithEveryItem.contains(list) != cheatsOn(Cheat::kUnlockShopItems);
}

ShopItemsManager::ShopItemsManager(ui::uiGameShopUnlockablesManagerInst_s* player, const garden::gardenShopUnit_s* list) : player_(player) {
  if (!cheatsOn(Cheat::kUnlockShopItems)) {
    g_listsWithEveryItem.erase(list);
    return;
  }
  size_t locked = 0;
  const std::vector<ui::uiGameShopUnlockedEntry_s> entries = EveryEntry(player, &locked);
  ds::dsList2ConstructX(&own_.unlocked, static_cast<int32_t>(sizeof(ui::uiGameShopUnlockedEntry_s)), kListGrowth, 0);
  for (const ui::uiGameShopUnlockedEntry_s& entry : entries) {
    ds::dsList2InsertAndSetBlock(&own_.unlocked, &entry);
  }
  for (uint32_t tagClass = 0; tagClass < ui::kShopTagClasses; ++tagClass) {
    const auto first = std::ranges::find(entries, tagClass, &ui::uiGameShopUnlockedEntry_s::tagClass);
    const auto members = std::ranges::count(entries, tagClass, &ui::uiGameShopUnlockedEntry_s::tagClass);
    own_.lookup[tagClass].start = first != entries.end() ? static_cast<uint32_t>(first - entries.begin()) : kNoEntry;
    own_.lookup[tagClass].count = static_cast<uint32_t>(members);
  }
  every_ = true;
  g_listsWithEveryItem.insert(list);
  platform::LogInfo("cheats: Unlock All Shop Items: a shop made its list from every item: {} unlocked, {} of them by the cheat", entries.size(), locked);
}

ShopItemsManager::~ShopItemsManager() {
  if (every_) {
    ds::dsList2Destruct(&own_.unlocked);
  }
}

void cheatsShopsGardenTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain != g_listsGarden) {
    g_listsGarden = gardenMain;
    g_listsWithEveryItem.clear();
  }
}

}  // namespace detip::native::cheats
