// ui_game_shop_unlockables_manager_inst, native: the shops' unlockables manager (stage 1
// game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_manager/
// ui_game_shop_unlockables_manager_inst.cpp, docs/re/shop.md 2.1): what unlocking an item does (an entry in the sorted
// list, the class lookup moved on, the host told), the rows of the shopUnlockables tables as they load and their
// triggers firing, a shop's list made from its shopItems, and an unlock loaded from the save.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_session/live_session_send.h"
#include "game/modding/things/shop_rows.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game/ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_support.h"
#include "game/ui/ui_game/ui_game_shop_pending.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

using namespace unlockables;

namespace {

using RowPtr = Ptr<uiGameShopUnlockablesRow_s>;

constexpr int32_t kTagHiddenInJustForFun = 798;  // never unlocked while the just for fun mode runs
constexpr int32_t kClassHouse = 19;              // its entries' index is the stats' house flag
constexpr int32_t kClassHelper = 2;              // unlocking a helper plays its intro

constexpr uint32_t kNoEntry = 0xFFFFFFFFu;  // a lookup slot's start without entries, an entry's index without one
constexpr uint32_t kSortLast = 0xFFFFFFFFu;
constexpr uint32_t kSortModsThings = 0x7FFF0000u;  // native only: after the game's things, before the obstacles

// The growth of the manager's lists.
constexpr int32_t kUnlockedGrowth = 350;
constexpr int32_t kTriggerGrowth = 50;
constexpr int32_t kGroupGrowth = 5;
constexpr int32_t kGroupBlockSize = 4;

constexpr const char* kNameShopUnlockables = "shopUnlockables";  // 0x82149FEC

// The special entries of a shop's list (an entry's kind), all of class 46.
constexpr uint32_t kSpecialGuests = 2;
constexpr uint32_t kSpecialTickets = 4;
constexpr uint32_t kSpecialServices = 6;
constexpr uint32_t kSpecialHunter = 7;
constexpr uint32_t kSpecialObstacle = 12;
constexpr uint32_t kHunterSortKey = 2;

// The game events the triggers watch (supportPinataGameEvent_s.type), and the trigger list (0 based) each reports to.
constexpr uint32_t kEventFirst = 3;
constexpr uint32_t kEventLast = 17;
constexpr uint32_t kEventListFromType = 10;  // events 15 to 17 report to lists 5 to 7

// Event 11 counts only for a garden player with permissions (playerInst_s.permissions, +28).
constexpr uint32_t kNoPermissions = 0;

// Whether a tag is one of the asset's excluded tags (kind 3), looked for after the first item as stage 1 did (it called
// dbUIMenuItemsGetNextItemByType from the first op code, which skips it, and inlined the call for the rest).
bool IsExcluded(const db::dbUIMenuItems_s* items, int32_t tag) {
  if (items->items.empty()) {
    return false;
  }
  for (const db::dbUIMenuItem_s* item = db::dbUIMenuItemsGetNextItemByType(items, &items->items.front(), kShopItemsExcludedTag); item != nullptr; item = db::dbUIMenuItemsGetNextItemByType(items, item, kShopItemsExcludedTag)) {
    if (tag == item->tagDb) {
      return true;
    }
  }
  return false;
}

// A special entry of the shop's list: its kind, sort key and index set, the rest as every special entry has them.
void AddSpecialEntry(ds::dsList2_s* list, uint32_t kind, uint32_t sortKey, uint32_t index) {
  uiGameShopUnlockedEntry_s* const entry = static_cast<uiGameShopUnlockedEntry_s*>(ds::dsList2Insert(list));
  entry->sortKey = sortKey;
  entry->kind = kind;
  entry->index = index;
  entry->source = nullptr;
  entry->buyable = 1;
  entry->unlocksMore = 0;
  entry->newCount = 0;
  entry->tagClass = kShopSpecialClass;
  entry->tag = support::kTagNull;
}

// An unlocked entry of a tag, as every one starts.
void FillEntry(uiGameShopUnlockedEntry_s* entry, int32_t tag, uint32_t newCount, uint32_t sortKey) {
  entry->tag = tag;
  entry->tagClass = static_cast<uint32_t>(support::supportPinataTagClassify(tag));
  entry->newCount = newCount;
  entry->sortKey = sortKey;
  entry->kind = 0;
  entry->unlocksMore = 0;
  entry->buyable = 1;
  entry->index = kNoEntry;
  entry->source = nullptr;
  if (entry->tagClass != kClassHouse) {
    return;
  }
  // A house block's special building flag.
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  const stats::statsAvatarHouseBlock_s* const house = unit != nullptr ? stats::StatsAs<stats::statsAvatarHouseBlock_s>(unit->common.get()) : nullptr;
  if (unit != nullptr) {
    --unit->refCount;
  }
  entry->index = house != nullptr && house->specialBuilding != 0 ? 1u : 0u;
}

// Native only: whether a shop sells the mods' thing of a tag: its shopItems have the thing's class and exclude neither the
// tag nor the one it is modelled on, or they name one of the two, alone or in a group.
bool SellsThing(const db::dbUIMenuItems_s* items, int32_t tag) {
  const int32_t base = tags::Info(tag).base;
  const auto isIt = [tag, base](int32_t other) { return other == tag || (base != tags::kNoTag && other == base); };
  for (const db::dbUIMenuItem_s& record : items->items) {
    switch (record.itemEnum) {
      case kShopItemsTag:
        if (isIt(record.tagDb)) {
          return true;
        }
        break;
      case kShopItemsTagGroup: {
        support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(record.tagGroup, 1u);
        const auto* const first = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(group->tagGroup.base.get());
        const auto* const end = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(group->tagGroup.top.get());
        const bool has = std::any_of(first, end, [&isIt](const support::supportPinataTagGroupEntry_s& entry) { return isIt(entry.value); });
        --group->referenceCount;
        if (has) {
          return true;
        }
        break;
      }
      case kShopItemsClass:
        if (record.tagClass == support::supportPinataTagClassify(tag) && !IsExcluded(items, tag) && (base == tags::kNoTag || !IsExcluded(items, base))) {
          return true;
        }
        break;
      default:
        break;
    }
  }
  return false;
}

// Native only: the mods' things the shop sells, after its own (modding/things/shop_rows.h). None without mods.
void AddModsThings(const db::dbUIMenuItems_s* items, ds::dsList2_s* list) {
  if (!modding::things::HasShopRows()) {
    return;
  }
  uint32_t sortKey = kSortModsThings;
  for (const modding::things::ShopRow& row : modding::things::ShopRowsAt(uiGameShopGetSellingLevel())) {
    if (support::supportPinataTagIsUsable(row.tag) != 0 && SellsThing(items, row.tag)) {
      FillEntry(static_cast<uiGameShopUnlockedEntry_s*>(ds::dsList2Insert(list)), row.tag, 0u, sortKey++);
    }
  }
}

// A value reported to trigger list `index` (0 based).
void CheckU32(uiGameShopUnlockablesManagerInst_s* manager, uint32_t index, uint32_t value) {
  uiGameShopUnlockablesTriggerListCheckU32(TriggerListOf(manager, index), value, meItemUnlockedCallback, manager);
}

void CheckTag(uiGameShopUnlockablesManagerInst_s* manager, uint32_t index, int32_t tag) {
  uiGameShopUnlockablesTriggerListCheckTag(TriggerListOf(manager, index), tag, meItemUnlockedCallback, manager);
}

// A lookup slot's first entry and end (start + count) in the manager's unlocked list; false for a class without
// entries.
//
// Retail quirk: a class past the lookup (46, no class) reads its slot from the group lists after it; natively it has
// no entries.
bool ClassRange(const uiGameShopUnlockablesManagerInst_s* manager, uint32_t tagClass, uint32_t* start, uint32_t* end) {
  if (tagClass >= kShopTagClasses) {
    return false;
  }
  const uiGameShopUnlockablesLookup_s& slot = manager->lookup[tagClass];
  *start = slot.start;
  if (*start == kNoEntry) {
    return false;
  }
  *end = slot.count + *start;
  return true;
}

// A game event reported to the trigger lists (482). Returns the message's answer: 1 for the events the original counts
// as handled, 0 for the rest. The event's fields as each type fills them: its first alert word (+4) and fields 0, 1, 2
// and 5 (+36, +40, +44, +56).
uint32_t OnGameEvent(uiGameShopUnlockablesManagerInst_s* manager, const support::supportPinataGameEvent_s* event) {
  const uint32_t type = event->type;
  if (type - kEventFirst > kEventLast - kEventFirst) {
    return 0;
  }
  switch (type) {
    case 3:
      if (event->fields[1].value != 0 && !live::IsClient()) {
        CheckTag(manager, 4, event->fields[2].value);
      }
      return 0;
    case 7:
      if (!live::IsClient()) {
        CheckTag(manager, 3, static_cast<int32_t>(event->alert[0]));
      }
      return 1;
    case 8:
      if (!live::IsClient()) {
        CheckTag(manager, 2, event->fields[5].value);
      }
      return 0;
    case 11: {
      const player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
      if (event->fields[1].value == 0 || player == nullptr || player->permissions == kNoPermissions) {
        return 0;
      }
      const avatar::avatarInst_s* const avatar = static_cast<const avatar::avatarInst_s*>(event->fields[0].pointer.get());
      CheckTag(manager, 4, support::supportPinataAnimalGetBaseTag(avatar->_pinata.tag));
      return 0;
    }
    case 12:
      CheckU32(manager, 0, event->alert[0]);
      return 1;
    case 14:
      if (!live::IsClient()) {
        CheckTag(manager, 1, static_cast<int32_t>(event->alert[0]));
      }
      return 1;
    case 15:
    case 16:
    case 17:
      CheckU32(manager, type - kEventListFromType, event->alert[0]);
      return 1;
    default:
      return 0;
  }
}

}  // namespace

// uiGameShopUnlockablesManagerInstCreateUnlockedList(manager, items, list, flags): a shop's list made from its
// shopItems asset (a uimenuitems asset, its record's items in order; stage 1 stepped its op codes by size to the Null
// one): each item adds the unlocked entries of a tag, a class (but the excluded tags) or a tag group, or
// one of the special entries (an obstacle removal only while it is available and not done, never in the just for fun
// mode); then the list is sorted by sort key. The flags go unused.
void uiGameShopUnlockablesManagerInstCreateUnlockedList(uiGameShopUnlockablesManagerInst_s* manager, const db::dbUIMenuItems_s* items, ds::dsList2_s* list, [[maybe_unused]] uint32_t flags) {
  for (const db::dbUIMenuItem_s& record : items->items) {
    switch (record.itemEnum) {
      case kShopItemsTag:
        meAddUnlockedEntryOfTag(manager, record.tagDb, list);
        break;
      case kShopItemsTagGroup: {
        support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(record.tagGroup, 1u);
        const uint8_t* const end = group->tagGroup.top;
        for (const uint8_t* block = group->tagGroup.base; block < end; block += sizeof(support::supportPinataTagGroupEntry_s)) {
          meAddUnlockedEntryOfTag(manager, reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(block)->value, list);
        }
        --group->referenceCount;
        break;
      }
      case kShopItemsClass: {
        uint32_t start = 0;
        uint32_t last = 0;
        if (!ClassRange(manager, static_cast<uint32_t>(record.tagClass), &start, &last)) {
          break;
        }
        for (uint32_t index = start; index < last; ++index) {
          const uiGameShopUnlockedEntry_s* const entry = EntryAt(&manager->unlocked, index);
          if (IsExcluded(items, entry->tag)) {
            continue;
          }
          uiGameShopUnlockedEntry_s* const copy = static_cast<uiGameShopUnlockedEntry_s*>(ds::dsList2Insert(list));
          if (copy != entry) {
            *copy = *entry;
          }
        }
        break;
      }
      case kShopItemsGuests:
        AddSpecialEntry(list, kSpecialGuests, 0u, kNoEntry);
        break;
      case kShopItemsTickets:
        AddSpecialEntry(list, kSpecialTickets, static_cast<uint32_t>(record.type), static_cast<uint32_t>(record.type));
        break;
      case kShopItemsServices:
        AddSpecialEntry(list, kSpecialServices, static_cast<uint32_t>(record.type), static_cast<uint32_t>(record.type));
        break;
      case kShopItemsHunter:
        AddSpecialEntry(list, kSpecialHunter, kHunterSortKey, kNoEntry);
        break;
      case kShopItemsObstacle: {
        if (JustForFun()) {
          break;
        }
        player::playerInst_s* const host = player::playerMainGetHost();
        const uint32_t removal = static_cast<uint32_t>(record.obstacle);
        if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(uiGameShopObstacleGetAvailableStat(removal), host) == 0) {
          break;
        }
        if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(uiGameShopObstacleGetStat(removal), host) != 0) {
          break;
        }
        AddSpecialEntry(list, kSpecialObstacle, kSortLast, removal);
        break;
      }
      default:
        break;
    }
  }
  AddModsThings(items, list);
  uint8_t* const first = list->base;
  if (list->top.get() > first) {
    crt::qsort(first, list->listSize, list->blockSize, meCompareSortKeys);
  }
}
DETIP_NATIVE(sub_825B20F8, uiGameShopUnlockablesManagerInstCreateUnlockedList);

// uiGameShopUnlockablesManagerInstInit(): a new manager: the unlocked list (growing by 350), the 8 trigger lists (bits
// 1 to 8), an empty class lookup and the 22 group lists, then the shopUnlockables table loaded (each row through
// meNewRowCallback) and put at the head of the tables' list. Returns the manager.
uiGameShopUnlockablesManagerInst_s* uiGameShopUnlockablesManagerInstInit() {
  uiGameShopUnlockablesManagerInst_s* const manager = static_cast<uiGameShopUnlockablesManagerInst_s*>(Alloc(static_cast<uint32_t>(sizeof(uiGameShopUnlockablesManagerInst_s))));
  ds::dsList2ConstructX(&manager->unlocked, static_cast<int32_t>(sizeof(uiGameShopUnlockedEntry_s)), kUnlockedGrowth, 0);
  manager->triggers = static_cast<Ptr<uiGameShopUnlockablesTriggerList_s>*>(Alloc(kTriggerLists * static_cast<uint32_t>(sizeof(Ptr<uiGameShopUnlockablesTriggerList_s>))));
  for (uint32_t index = 0; index < kTriggerLists; ++index) {
    uiGameShopUnlockablesTriggerList_s* const triggers = static_cast<uiGameShopUnlockablesTriggerList_s*>(Alloc(static_cast<uint32_t>(sizeof(uiGameShopUnlockablesTriggerList_s))));
    triggers->bit = index + 1;
    ds::dsList2ConstructX(&triggers->list, static_cast<int32_t>(sizeof(RowPtr)), kTriggerGrowth, 0);
    manager->triggers[index] = triggers;
  }
  manager->tables.prevPtr = nullptr;
  manager->tables.nextPtr = nullptr;
  for (uiGameShopUnlockablesLookup_s& slot : manager->lookup) {
    slot.count = 0;
    slot.start = kNoEntry;
  }
  manager->loaded = 0;
  for (ds::dsList2_s& group : manager->groups) {
    ds::dsList2ConstructX(&group, kGroupBlockSize, kGroupGrowth, 0);
  }
  uint8_t aid[asset::kAidSize];
  char name[stats::kAidTextSize];
  if (game::gameAssetRefGetAidString(kNameShopUnlockables, name) != 0) {
    asset::statsCommonGetStatsAidFromTag(name, aid);
  } else {
    for (uint8_t& byte : aid) {
      byte = 0;
    }
  }
  uiGameShopUnlockablesTableNode_s* const node = static_cast<uiGameShopUnlockablesTableNode_s*>(Alloc(static_cast<uint32_t>(sizeof(uiGameShopUnlockablesTableNode_s))));
  node->table = uiGameShopUnlockablesTableInstInit(aid, meNewRowCallback, manager);
  ds::dsLinkedListNode_s* const next = manager->tables.nextPtr;
  manager->tables.nextPtr = &node->link;
  node->link.prevPtr = &manager->tables;
  node->link.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &node->link;
  }
  return manager;
}
DETIP_NATIVE(sub_825B1190, uiGameShopUnlockablesManagerInstInit);

// uiGameShopUnlockablesManagerInstRelease(manager): the lists emptied, every loaded table (its rows, the table and its
// node) unlinked and freed, then the unlocked list, the trigger lists, the group lists and the manager itself. (The
// trigger and group lists' destruction is dsList2Destruct inlined.)
void uiGameShopUnlockablesManagerInstRelease(uiGameShopUnlockablesManagerInst_s* manager) {
  meClearLists(manager);
  for (ds::dsLinkedListNode_s* link = manager->tables.nextPtr; link != nullptr; link = manager->tables.nextPtr) {
    ds::dsLinkedListNode_s* const previous = link->prevPtr;
    if (previous != nullptr) {
      previous->nextPtr = link->nextPtr;
    }
    ds::dsLinkedListNode_s* const next = link->nextPtr;
    if (next != nullptr) {
      next->prevPtr = link->prevPtr;
    }
    link->prevPtr = nullptr;
    link->nextPtr = nullptr;
    uiGameShopUnlockablesTableNode_s* const node = reinterpret_cast<uiGameShopUnlockablesTableNode_s*>(link);
    uiGameShopUnlockablesTableInst_s* const table = node->table;
    gl::glMemFree(table->rows);
    gl::glMemFree(table);
    gl::glMemFree(node);
  }
  ds::dsList2Destruct(&manager->unlocked);
  for (uint32_t index = 0; index < kTriggerLists; ++index) {
    uiGameShopUnlockablesTriggerList_s* const triggers = TriggerListOf(manager, index);
    ds::dsList2Destruct(&triggers->list);
    gl::glMemFree(triggers);
  }
  gl::glMemFree(manager->triggers);
  for (ds::dsList2_s& group : manager->groups) {
    ds::dsList2Destruct(&group);
  }
  gl::glMemFree(manager);
}
DETIP_NATIVE(sub_825B1360, uiGameShopUnlockablesManagerInstRelease);

// uiGameShopUnlockablesManagerInstMessageHandler(manager, msg): 482 a game event for the trigger lists, 664 whether a
// tag is unlocked (the answer at +8), 683 a tag seen (its entry's "new" count counted down). Returns 1 when handled.
uint32_t uiGameShopUnlockablesManagerInstMessageHandler(uiGameShopUnlockablesManagerInst_s* manager, obj::objMsg_s* msg) {
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id == static_cast<int32_t>(kShopMsgGameEvent)) {
    return OnGameEvent(manager, reinterpret_cast<const support::supportPinataMsgGameEvent_s*>(msg)->event);
  }
  uiGameShopUnlockablesMsgTag_s* const tagMsg = reinterpret_cast<uiGameShopUnlockablesMsgTag_s*>(msg);
  if (id == static_cast<int32_t>(kShopMsgIsTagUnlocked)) {
    tagMsg->answer = static_cast<uint32_t>(uiGameShopUnlockablesManagerInstIsTagUnlocked(manager, tagMsg->tag));
    return 1;
  }
  if (id != static_cast<int32_t>(kShopMsgTagSeen)) {
    return 0;
  }
  const int32_t tag = tagMsg->tag;
  uint32_t start = 0;
  uint32_t end = 0;
  if (!ClassRange(manager, static_cast<uint32_t>(support::supportPinataTagClassify(tag)), &start, &end)) {
    return 1;
  }
  for (uint32_t index = start; index < end; ++index) {
    uiGameShopUnlockedEntry_s* const entry = EntryAt(&manager->unlocked, index);
    if (entry->tag != tag) {
      continue;
    }
    const uint32_t marks = entry->newCount;
    if (marks != 0) {
      entry->newCount = marks - 1;
    }
    return 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825B15C0, uiGameShopUnlockablesManagerInstMessageHandler);

// meNewRowCallback(manager, row): a row of a shopUnlockables table as it loads: added to every trigger list (not in the
// just for fun mode), unlocked at once when nothing triggers it, and its tag added to its group's list (dsList2Insert
// inlined).
void meNewRowCallback(uiGameShopUnlockablesManagerInst_s* manager, uiGameShopUnlockablesRow_s* row) {
  if (!JustForFun()) {
    for (uint32_t index = 0; index < kTriggerLists; ++index) {
      uiGameShopUnlockablesTriggerListAddEntry(TriggerListOf(manager, index), row);
    }
  }
  if (row->waiting == 0) {
    _uiGameShopUnlockablesManagerUnlockItem(manager, row->record.tag, 1u, row->record.sortKey, 0u);
  }
  const int32_t group = static_cast<int32_t>(row->record.triggerValues[kTriggerBitGroup - 1]);
  if (group < kUnlockablesGroupFirst || group >= kUnlockablesGroupEnd) {
    return;
  }
  *static_cast<int32_t*>(ds::dsList2Insert(&manager->groups[group - kUnlockablesGroupFirst])) = row->record.tag;
}
DETIP_NATIVE(sub_825B14E0, meNewRowCallback);

// meClearLists(manager): the 8 trigger lists and the unlocked list emptied (their memory kept).
void meClearLists(uiGameShopUnlockablesManagerInst_s* manager) {
  for (uint32_t index = 0; index < kTriggerLists; ++index) {
    uiGameShopUnlockablesTriggerList_s* const triggers = TriggerListOf(manager, index);
    triggers->list.listSize = 0;
    triggers->list.top = triggers->list.base;
  }
  manager->unlocked.top = manager->unlocked.base;
  manager->unlocked.listSize = 0;
}
DETIP_NATIVE(sub_825B18D8, meClearLists);

// meItemUnlockedCallback(manager, tag, triggers, sortKey): a trigger fired for a tag: the tag's row taken off each
// trigger list of the bits still set (1 to 8), the tag unlocked, and a helper's intro played.
void meItemUnlockedCallback(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, uint32_t triggers, uint32_t sortKey) {
  int32_t key = 0;
  if (triggers != 0) {
    for (uint32_t index = 0; index < kTriggerLists; ++index) {
      if (((triggers >> (index + 1)) & 1u) == 0) {
        continue;
      }
      uiGameShopUnlockablesTriggerList_s* const trigger = TriggerListOf(manager, index);
      key = tag;
      ds::dsList2_s* const list = &trigger->list;
      uint8_t* const top = list->top;
      uint8_t* const first = list->base;
      if (!(top > first)) {
        continue;
      }
      uint8_t* const last = top - list->blockSize;
      RowPtr* const found = static_cast<RowPtr*>(ds::dsList2BinarySearch(list, first, last, uiGameShopUnlockablesTriggerListSearch, &key));
      if (found == nullptr) {
        continue;
      }
      uiGameShopUnlockablesRow_s* const row = *found;
      row->waiting &= ~ShiftLeftWord(1u, trigger->bit);
      ds::dsList2RemoveBlock(list, found);
    }
  }
  if (_uiGameShopUnlockablesManagerUnlockItem(manager, tag, 1u, sortKey, 1u) == 0) {
    return;
  }
  if (support::supportPinataTagClassify(tag) == kClassHelper) {
    uiGameHelperTriggerIntro(tag);
  }
}
DETIP_NATIVE(sub_825B1990, meItemUnlockedCallback);

// meUpdateLookupTable(manager, tagClass): after an entry of the class went into the sorted list, the class starts at
// its first entry and counts one more, and every other class starting at or after it moves on by one.
void meUpdateLookupTable(uiGameShopUnlockablesManagerInst_s* manager, uint32_t tagClass) {
  uiGameShopUnlockablesLookup_s& slot = manager->lookup[tagClass];
  const uint32_t count = manager->unlocked.listSize;
  for (uint32_t index = 0; index < count; ++index) {
    if (EntryAt(&manager->unlocked, index)->tagClass == tagClass) {
      slot.start = index;
      ++slot.count;
      break;
    }
  }
  for (uint32_t other = 0; other < kShopTagClasses; ++other) {
    if (tagClass == other) {
      continue;
    }
    const uint32_t start = manager->lookup[other].start;
    if (start != kNoEntry && start >= slot.start) {
      manager->lookup[other].start = start + 1;
    }
  }
}
DETIP_NATIVE(sub_825B1A90, meUpdateLookupTable);

// _uiGameShopUnlockablesManagerUnlockItem(manager, tag, isNew, sortKey, sort): an unlocked entry made for a usable tag
// (sorted in when asked), the class lookup kept up, the clients told when hosting; on a client the host's manager gets
// it too. 0 when the tag can't be unlocked, else 1.
//
// Retail quirks: a tag of class 19 without stats reads its flag from guest address 864 and lowers the word at guest
// address 8 (natively its flag is 0 then); a host without unlockables walks the list at guest address 8 and is unlocked
// into a manager at guest address 0 (natively nothing more happens then).
uint32_t _uiGameShopUnlockablesManagerUnlockItem(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, uint32_t isNew, uint32_t sortKey, uint32_t sort) {
  const uint32_t newCount = JustForFun() ? 0u : isNew;
  const int32_t usable = support::supportPinataTagIsUsable(tag);
  if (tag == kTagHiddenInJustForFun && JustForFun()) {
    return 0;
  }
  if (usable == 0) {
    return 0;
  }
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  ds::dsList2_s* const list = &manager->unlocked;
  uiGameShopUnlockedEntry_s* const entry = static_cast<uiGameShopUnlockedEntry_s*>(ds::dsList2Insert(list));
  FillEntry(entry, tag, newCount, sortKey);
  if (sort != 0) {
    uint8_t* const first = list->base;
    if (list->top.get() > first) {
      crt::qsort(first, list->listSize, list->blockSize, meCompareSortKeys);
    }
  }
  meUpdateLookupTable(manager, static_cast<uint32_t>(tagClass));
  if (live::liveSessionInstIsHosting(0u) != 0) {
    uiGameShopUnlockablesNetSyncSendUnlockSingleItem(tag);
  }
  if (!live::IsClient()) {
    return 1;
  }
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return 1;
  }
  uiGameShopUnlockablesManagerInst_s* const hostManager = ManagerOfPlayer(host);
  if (hostManager == nullptr || manager == hostManager || FindUnlockedEntry(hostManager, tag) != nullptr) {
    return 1;
  }
  _uiGameShopUnlockablesManagerUnlockItem(hostManager, tag, newCount, sortKey, 1u);
  return 1;
}
DETIP_NATIVE(sub_825B1BE0, _uiGameShopUnlockablesManagerUnlockItem);

// meCompareSortKeys(a, b) (name proposed): the qsort compare of two unlocked entries by their sort keys, unsigned: -1,
// 0 or 1.
int32_t meCompareSortKeys(const void* a, const void* b) {
  const uint32_t first = static_cast<const uiGameShopUnlockedEntry_s*>(a)->sortKey;
  const uint32_t second = static_cast<const uiGameShopUnlockedEntry_s*>(b)->sortKey;
  if (first < second) {
    return -1;
  }
  return first > second ? 1 : 0;
}
DETIP_NATIVE(sub_825B1DE0, meCompareSortKeys);

// uiGameShopUnlockablesManagerInstLoadUnlockable(manager, saved): an unlock loaded from the save (a description
// component 9, uiGameShopUnlockableSaved_s). The first load clears the lists and the class lookup. A tag with a table
// row gets the saved trigger bits back on its row and on their lists; one with no bits left is unlocked. A tag without
// a row that still had bits fails (0); else 1.
//
// Retail quirk: a missing manager reads its fields from low guest addresses; natively the load fails then.
uint32_t uiGameShopUnlockablesManagerInstLoadUnlockable(uiGameShopUnlockablesManagerInst_s* manager, const void* saved) {
  if (manager == nullptr) {
    return 0;
  }
  const uiGameShopUnlockableSaved_s* const unlockable = static_cast<const uiGameShopUnlockableSaved_s*>(saved);
  if (manager->loaded == 0) {
    meClearLists(manager);
    for (uiGameShopUnlockablesLookup_s& slot : manager->lookup) {
      slot.count = 0;
      slot.start = kNoEntry;
    }
    manager->loaded = 1;
  }
  uiGameShopUnlockablesRow_s* const row = meTryToUnlockForHost(manager, unlockable->tag);
  const uint32_t triggers = unlockable->triggers;
  if (row != nullptr) {
    row->waiting = triggers;
    if (unlockable->triggers != 0) {
      for (uint32_t index = 0; index < kTriggerLists; ++index) {
        if (((unlockable->triggers >> (index + 1)) & 1u) != 0) {
          uiGameShopUnlockablesTriggerListAddEntry(TriggerListOf(manager, index), row);
        }
      }
    }
  } else if (triggers != 0) {
    return 0;
  }
  if (unlockable->triggers == 0) {
    _uiGameShopUnlockablesManagerUnlockItem(manager, unlockable->tag, unlockable->newCount, unlockable->sortKey, 0u);
  }
  return 1;
}
DETIP_NATIVE(sub_825B1E08, uiGameShopUnlockablesManagerInstLoadUnlockable);

// meAddUnlockedEntryOfTag(manager, tag, list) (name proposed): the unlocked entry of a tag added to a shop's list: the
// tag's entry found among its class's in the lookup and copied into a new block of the list.
void meAddUnlockedEntryOfTag(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, ds::dsList2_s* list) {
  uint32_t start = 0;
  uint32_t end = 0;
  if (!ClassRange(manager, static_cast<uint32_t>(support::supportPinataTagClassify(tag)), &start, &end)) {
    return;
  }
  if (!(start < end)) {
    return;
  }
  for (uint32_t index = start; index < end; ++index) {
    const uiGameShopUnlockedEntry_s* const entry = EntryAt(&manager->unlocked, index);
    if (entry->tag != tag) {
      continue;
    }
    uiGameShopUnlockedEntry_s* const copy = static_cast<uiGameShopUnlockedEntry_s*>(ds::dsList2Insert(list));
    if (copy != entry) {
      *copy = *entry;
    }
    return;
  }
}
DETIP_NATIVE(sub_825B2430, meAddUnlockedEntryOfTag);

// uiGameShopUnlockablesManagerInstIsTagUnlocked(manager, tag) (name proposed; the beta's match is
// meDecrementNewCountForTag): whether a tag is unlocked: its entry among its class's in the lookup, 1 when found.
int32_t uiGameShopUnlockablesManagerInstIsTagUnlocked(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag) {
  // Native only: a mod's thing is unlocked from the level it is sold from.
  if (tag >= tags::kFirstModTag) {
    return modding::things::IsSoldAt(tag, uiGameShopGetSellingLevel()) ? 1 : 0;
  }
  uint32_t start = 0;
  uint32_t end = 0;
  if (!ClassRange(manager, static_cast<uint32_t>(support::supportPinataTagClassify(tag)), &start, &end)) {
    return 0;
  }
  if (!(start < end)) {
    return 0;
  }
  for (uint32_t index = start; index < end; ++index) {
    if (EntryAt(&manager->unlocked, index)->tag == tag) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825B2508, uiGameShopUnlockablesManagerInstIsTagUnlocked);

// uiGameShopUnlockablesManagerInstHasUnlockedEntry(manager, tag) (native only): whether any entry of the unlocked list
// has the tag, every entry looked at in order. The crate's anger surprise and the vision card's unlock scan the list
// inline this way (the guest's list from its +8 to its +12) rather than through the class lookup.
int32_t uiGameShopUnlockablesManagerInstHasUnlockedEntry(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag) {
  const auto* const end = reinterpret_cast<const uiGameShopUnlockedEntry_s*>(manager->unlocked.top.get());
  for (const auto* entry = reinterpret_cast<const uiGameShopUnlockedEntry_s*>(manager->unlocked.base.get()); entry < end; ++entry) {
    if (entry->tag == tag) {
      return 1;
    }
  }
  return 0;
}

// uiGameShopUnlockablesManagerInstUnlockSpecies(manager, tag) (name proposed): an animal's species met its requirement:
// every waiting row of the species' base tag taken off the trigger lists (its trigger bits cleared; dsList2RemoveBlock
// inlined, the walk stepping back over the removed element), and when any was, the base tag's table row unlocked.
void uiGameShopUnlockablesManagerInstUnlockSpecies(uiGameShopUnlockablesManagerInst_s* manager, uint32_t tag) {
  const int32_t species = support::supportPinataAnimalGetBaseTag(static_cast<int32_t>(tag));
  bool removed = false;
  for (uint32_t index = 0; index < kTriggerLists; ++index) {
    uiGameShopUnlockablesTriggerList_s* const trigger = TriggerListOf(manager, index);
    bool removedHere = false;
    uint32_t end = static_cast<uint32_t>(TriggerElementsEnd(trigger) - TriggerElements(trigger));
    for (uint32_t element = 0; element < end; ++element) {
      RowPtr* const at = TriggerElements(trigger) + element;
      uiGameShopUnlockablesRow_s* const row = *at;
      if (row->waiting == 0 || row->record.tag != species) {
        continue;
      }
      row->waiting &= ~ShiftLeftWord(1u, trigger->bit);
      ds::dsList2RemoveBlock(&trigger->list, at);
      --element;
      --end;
      removedHere = true;
    }
    if (removedHere) {
      removed = true;
    }
  }
  if (!removed) {
    return;
  }
  const uiGameShopUnlockablesRow_s* const row = meTryToUnlockForHost(manager, species);
  if (row != nullptr) {
    _uiGameShopUnlockablesManagerUnlockItem(manager, species, 0u, row->record.sortKey, 1u);
  }
}
DETIP_NATIVE(sub_825B2590, uiGameShopUnlockablesManagerInstUnlockSpecies);

}  // namespace detip::native::ui
