// entity_avatar_pinata_slotmachine_items, native: the slot machine's lists (the classes, the positions of a class and
// the items of a position) made from the shop's items, what is available and unlockable, the selection on them and the
// navigation between them.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/packets/packet_owning.h"
#include "game/modding/packets/packet_things.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/tags.h"
#include "lib/crt/crt.h"

namespace detip::native::entity {

using namespace slotmachine;

namespace {

// The owner's queries and notices the lists send.
constexpr uint32_t kQueryCleared = 0;
constexpr uint32_t kQueryBack = 3;
constexpr uint32_t kQueryNavigatePrevious = 8;
constexpr uint32_t kQueryNavigateNext = 9;
constexpr uint32_t kQueryChoose = 11;
constexpr uint32_t kQueryBought = 14;
constexpr uint32_t kQueryBackNotice = 36;
constexpr uint32_t kQueryCrates = 37;
constexpr uint32_t kQueryAccessories = 40;
constexpr uint32_t kQueryColourItem = 41;
constexpr uint32_t kQueryAccessoryChosen = 51;
constexpr uint32_t kQueryClasslessChosen = 52;
constexpr uint32_t kQueryObstacles = 64;

// The item types and kinds the lists make and test.
constexpr int32_t kTypeItem = 0;
constexpr int32_t kTypeClass = 1;
constexpr int32_t kTypeBackItem = 2;
constexpr int32_t kTypeAccessoryPosition = 5;
constexpr int32_t kTypeClassless = 6;
constexpr int32_t kTypeEmpty = 8;
constexpr int32_t kTypeConfirm = 11;
constexpr int32_t kTypeObstacles = 12;
constexpr int32_t kTypePlayer = 13;
constexpr int32_t kKindNone = 46;
constexpr int32_t kKindTotem = 27;
constexpr int32_t kKindAnyClass = -1;

constexpr int32_t kTagLocked171 = 171;
constexpr int32_t kTagShopOnly = 1479;
constexpr int32_t kTagBudget757 = 757;
constexpr int32_t kTagBudget798 = 798;
constexpr int32_t kTagSpecial = 952;
constexpr int32_t kTagUsableCrates = 32;
constexpr int32_t kAccessoryPositionNone = 12;

// The player stats an item's unlock lives in.
constexpr uint32_t kStatUnlockedKinds23 = 9026;  // a bit per tag from 950
constexpr uint32_t kStatUnlockedKinds37 = 9025;  // a count against the tag from 928
constexpr uint32_t kStatUnlocked33A = 9027;      // tags 1112 to 1131, from 1111
constexpr uint32_t kStatUnlocked33B = 9028;      // tags 1134 to 1153, from 1133
constexpr uint32_t kStatUnlocked33C = 9029;      // the rest, from 1155
constexpr uint32_t kStatFirstSpecial = 4596;
constexpr uint32_t kStatTotemPiece = 9164;

constexpr uint32_t kGiftSlotCrates = 1;
constexpr uint32_t kSlotFreeForAll = 7;  // supportPinataService_meFindShop's answers
constexpr uint32_t kSlotOther = 8;
constexpr uint32_t kCrateIncomingNow = 0x1;
constexpr uint32_t kCrateReturned = 0x2;
constexpr uint32_t kCrateIncoming = 0x20;
constexpr uint32_t kCrateLockedJustForFun = 0x200;
constexpr uint32_t kPlayers = 4;
constexpr uint32_t kNameBufferSize = 2048;  // the shared name buffer's size (the guest's at 0x83E9ECB0)

// The accessories that cannot go on an actor (95 rows at 0x82BA66A8: the actor's tag and three accessories).
struct AccessoryExclusion {
  int32_t actor;
  int32_t accessories[3];
};

constexpr AccessoryExclusion kAccessoryExclusions[] = {
    {3, {1978, 1987, 1963}}, {5, {1910, 1984, 1927}}, {6, {2028, 1929, 1980}}, {7, {2047, 1926, 1964}}, {8, {1928, 2042, 1952}},
    {9, {2034, 1985, 1952}}, {11, {1980, 2039, 1943}}, {13, {1948, 1987, 1971}}, {15, {2070, 1914, 1938}}, {16, {1913, 1980, 1906}},
    {17, {1933, 1955, 2019}}, {18, {2046, 1982, 1960}}, {19, {1963, 1978, 1957}}, {20, {2035, 2078, 2000}}, {21, {1979, 1949, 2008}},
    {22, {2069, 2059, 1906}}, {23, {2043, 2058, 1938}}, {24, {1932, 1909, 1960}}, {25, {1919, 1927, 1959}}, {26, {2056, 1951, 2046}},
    {27, {1983, 2003, 1974}}, {28, {2027, 1991, 2071}}, {30, {2031, 2055, 1907}}, {33, {1947, 1995, 2081}}, {34, {2033, 1976, 1985}},
    {36, {1955, 1962, 2038}}, {38, {1934, 2075, 2076}}, {39, {1969, 2060, 2046}}, {40, {1916, 1996, 2002}}, {42, {1984, 1988, 1959}},
    {43, {2064, 1915, 1932}}, {44, {1950, 1922, 1971}}, {45, {1953, 2040, 1912}}, {52, {1990, 2012, 2019}}, {53, {2054, 2029, 2063}},
    {54, {2052, 1918, 1928}}, {10, {1973, 2053, 1930}}, {12, {1973, 2053, 1930}}, {14, {1973, 2053, 1930}}, {55, {1973, 2053, 1930}},
    {83, {1973, 2053, 1930}}, {93, {1973, 2053, 1930}}, {95, {1973, 2053, 1930}}, {100, {1973, 2053, 1930}}, {131, {1973, 2053, 1930}},
    {137, {1973, 2053, 1930}}, {58, {1945, 2049, 2063}}, {59, {2005, 1992, 1980}}, {60, {1944, 2079, 2024}}, {61, {2030, 1939, 1996}},
    {62, {1927, 2073, 1936}}, {63, {2004, 2074, 2055}}, {65, {2057, 2083, 2045}}, {69, {2066, 1937, 2048}}, {73, {2065, 2050, 2021}},
    {75, {1978, 2043, 1934}}, {77, {2085, 2016, 1916}}, {78, {1905, 1957, 2006}}, {79, {2047, 1994, 1952}}, {80, {2006, 2023, 1936}},
    {81, {2038, 2018, 2075}}, {84, {1958, 1983, 1980}}, {85, {2036, 2024, 1963}}, {86, {2070, 2033, 2027}}, {87, {2028, 2068, 1980}},
    {88, {1915, 1925, 1987}}, {89, {2010, 2024, 2035}}, {90, {1982, 2077, 2050}}, {91, {2025, 1948, 1949}}, {92, {1956, 1976, 1945}},
    {94, {1965, 1979, 1973}}, {96, {1951, 1969, 1961}}, {97, {1931, 1997, 2051}}, {101, {2082, 1980, 1959}}, {103, {1955, 1946, 1984}},
    {108, {2061, 1912, 2000}}, {109, {2080, 1963, 1906}}, {111, {2062, 2015, 2083}}, {112, {1992, 1943, 2050}}, {113, {2027, 2012, 2056}},
    {114, {1963, 2032, 2021}}, {119, {2030, 1953, 1941}}, {121, {1917, 1928, 2052}}, {123, {2031, 1949, 2017}}, {126, {1985, 1993, 1952}},
    {129, {1941, 1958, 1957}}, {130, {2005, 2037, 1971}}, {132, {2035, 1995, 2075}}, {133, {1930, 2006, 1906}}, {134, {2085, 1950, 1916}},
    {135, {2045, 2054, 2022}}, {136, {1944, 1953, 1991}}, {138, {2057, 2067, 1964}}, {140, {2053, 1986, 1949}}, {159, {2081, 1927, 1965}},
};

// The class of a tag as the received crate list's inlined search finds it: the classifier's own binary search of the
// class data (0x82BA4280), which the boot sorts by last tag (meInitSundry's meQuickSortTagClassData) before any shop
// opens. 46 when the tag is a class's marker. A mod tag (docs/native_tags.md) answers its class from the registry.
// (Until 2026-12-19 this searched an unsorted copy of the image's table: tag 172 came out as class 1 rather than the
// crates' 10, so a received crate got the shop's default buttons and choosing it bought a new crate instead of
// delivering it.)
uint32_t TagKeyLookup(int32_t key) {
  if (key >= tags::kFirstModTag) {
    return static_cast<uint32_t>(tags::Info(key).tagClass);
  }
  return static_cast<uint32_t>(support::supportPinataTagClassify(key));
}

// The current player's value of a player stat.
uint32_t PlayerStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
}

// The stat and the offset of a kind 33 tag: the tags of each of three ranges.
void Kind33Stat(int32_t tag, uint32_t& stat, uint32_t& offset) {
  if (tag > 1111 && tag < 1132) {
    stat = kStatUnlocked33A;
    offset = static_cast<uint32_t>(tag - 1111);
  } else if (tag > 1133 && tag < 1154) {
    stat = kStatUnlocked33B;
    offset = static_cast<uint32_t>(tag - 1133);
  } else {
    stat = kStatUnlocked33C;
    offset = static_cast<uint32_t>(tag - 1155);
  }
}

// An item's fields set at once (the order the original stores them in is kept by the callers where it matters).
void SetItem(Item* item, int32_t tag, int32_t kind, int32_t type, uint32_t count, uint32_t pass, int32_t label) {
  item->count = count;
  item->tag = tag;
  item->pass = pass;
  item->kind = kind;
  item->type = type;
  item->unlockable = 0u;
  item->available = 1u;
  item->label = label;
  item->parent = nullptr;
}

// A new block at the end of the positions list.
Item* AddPosition(Inst* part) {
  return static_cast<Item*>(ds::dsList2Insert(&part->positions));
}

// A class item of the classes list: the empty kind, the given type, with no label.
void AddClassItem(Inst* part, int32_t type) {
  Item* item = static_cast<Item*>(ds::dsList2Insert(&part->classes));
  SetItem(item, 1, kKindNone, type, 0u, 0u, -1);
}

// A block at the end of a list (grown by its step when full) for the caller to fill.
Item* AppendBlock(ds::dsList2_s* list) {
  if (list->top == list->max) {
    ds::meRealloc(list, list->allocSize);
  }
  Item* block = EndItem(list);
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = list->top.get() + list->blockSize;
  return block;
}

// The selection put on the last row of a list of `count` items, column 0.
void SelectLastRow(Inst* part, uint32_t count) {
  part->column = 0u;
  part->row = (count - 1u) >> 3;
}

// The selection, abilities and the bought item's availability refreshed after an unlock: the item and its parent no
// longer available. The original clears the word at guest address 24 for an item without a parent; natively nothing.
void AfterUnlock(avatarInst_s* machine, Item* item, bool updateStates) {
  Item* parent = item->parent;
  item->available = 0u;
  if (parent != nullptr) {
    parent->available = 0u;
  }
  if (updateStates) {
    entityAvatarPinataSlotMachineUpdateItemStates(machine);
  }
  entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, 1u);
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, SlotMachineOf(machine)->enabled);
}

// supportPinataService_meFindShop of the ui system's default user.
uint32_t DefaultUserSlot() {
  const uint32_t key = ui::uiSystemGetDefaultUserSessionKey(0u);
  return support::supportPinataService_meFindShop(key);
}

// Whether the script leaves an item out of the display type's lists.
bool ScriptHides(const Inst* part, const Item* item) {
  return support::supportPinataScriptIsEventAllowed(part->displayType, reinterpret_cast<const support::supportPinataScriptItem_s*>(item)) != 0;
}

// Whether a source item may be listed for kind 0: always unless the default user's slot is 7; there, tag 32 never, and
// in just for fun mode only tags that cannot appear yet and are unlocked.
bool ListKind0(const Item* item) {
  if (DefaultUserSlot() != kSlotFreeForAll) {
    return true;
  }
  const int32_t tag = item->tag;
  if (tag == kTagUsableCrates || !JustForFun()) {
    return tag != kTagUsableCrates;
  }
  if (support::supportPinataTag_meCanAppear(tag, 0u) != 0) {
    return false;
  }
  return support::supportPinataScript_meIsTagUnlocked(item->tag) != 0;
}

// Whether an accessory (kind 4) may be listed: of the position the menu shows, and for the actor the menu dresses (or,
// for 1, any usable one). The original lowers the use count at guest address 8 without a stats unit.
bool ListKind4(const Inst* part, const Item* item) {
  const int32_t colour = part->accessoryColour;
  if (colour == 1) {
    if (support::supportPinataTagIsUsable(item->tag) == 0) {
      return false;
    }
  } else {
    const int32_t tag = item->tag;
    if (support::supportPinataAccessoryDoesAccessoryMatchActor(colour, tag, 1u) == 0 || support::supportPinataAccessoryGetAccessoryPos(colour, tag) == 0) {
      return false;
    }
  }
  stats::statsManagerUnit_s* unit = StatsOpen(item->tag);
  const int32_t position = static_cast<int32_t>(StatsData<stats::statsAvatarAccessory_s>(unit)->accessoryPos);
  StatsClose(unit);
  return part->position == position;
}

// The player stat query the class lists ask with the current player.
uint32_t AutoStat(uint32_t stat, int32_t tag) {
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player::playerInstGetCurrentPlayer());
}

// Whether a kind 19 item may be listed: tag 1492 only once the player has both of its stats; in just for fun mode, tag
// 1475 needs either of two stats and most others their animal unlocked (1479, 1492, 1590 and 1596 are always allowed).
bool ListKind19(const Item* item) {
  const int32_t tag = item->tag;
  if (tag == 1492 && (AutoStat(3u, 90) == 0 || AutoStat(3u, 119) == 0)) {
    return false;
  }
  if (!JustForFun()) {
    return true;
  }
  switch (tag) {
    case 1479:
    case 1492:
    case 1590:
    case 1596:
      return true;
    case 1475: {
      player::playerInst_s* current = player::playerWorkspaceGetTutorialPlayer();
      if (current == nullptr) {
        current = player::playerWorkspaceGetLocalPlayer();
      }
      const uint32_t first = support::supportPinataMsg_Send_QueryAutoPlayerStat(4u, 24, current);
      return AutoStat(4u, 136) + first != 0;
    }
    default: {
      const int32_t animal = entityAvatarPinataSlotMachine_meGetAnimalTag(tag);
      return support::supportPinataScript_meIsTagUnlocked(animal) != 0;
    }
  }
}

// Whether a kind 46 item may be listed: by the default user's slot (8 lists everything; 7 lists tag 32 only while a
// pinata of tag 32 is in the garden), else by kind.
bool ListKind46(const Item* item) {
  static constexpr ml::mlVec kSearchPos = {0.0f, 0.0f, 0.0f};                   // 0x820EB760
  static constexpr scene::scenePinataSearchFlags_s kSearchFilter = {0u, 0u, 0u};  // 0x820DA08C
  constexpr float kAnyRange = 0.0f;                                               // 0x8215C724
  const uint32_t slot = DefaultUserSlot();
  if (slot == kSlotOther) {
    return true;
  }
  if (slot != kSlotFreeForAll || item->tag != kTagUsableCrates) {
    return item->kind == kKindNone;
  }
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  return scene::scenePinataSearchFindClosestPinataTag(garden::gardenMainGetScene(garden), nullptr, &kSearchPos, kTagUsableCrates, 0u, nullptr, &kSearchFilter, 0u, kAnyRange) != nullptr;
}

// Whether a source item may be listed for the class: by the kind the list is made for.
bool ListItem(const Inst* part, const Item* item, int32_t kind, int32_t label) {
  switch (kind) {
    case 0:
      return item->kind == 0 && ListKind0(item);
    case kKindAccessory:
      return item->kind == kKindAccessory && ListKind4(part, item);
    case kKindHouse:
      return item->kind == kKindHouse && label == item->label && ListKind19(item);
    case kKindTotem: {
      if (JustForFun()) {
        const int32_t tag = item->tag;
        if ((tag >= 860 && tag <= 867) || (tag >= 799 && tag <= 802)) {
          return false;
        }
      }
      return item->kind == kKindTotem;
    }
    case 28: {
      if (item->kind != 28) {
        return false;
      }
      if (!JustForFun()) {
        return true;
      }
      // The original lowers the use count at guest address 8 without a stats unit.
      stats::statsManagerUnit_s* unit = StatsOpen(item->tag);
      const bool listed = StatsData<stats::statsAvatarSeed_s>(unit)->isWeed == 0;
      StatsClose(unit);
      return listed;
    }
    case kKindNone:
      return ListKind46(item);
    default:
      return item->kind == kind;
  }
}

}  // namespace

// entityAvatarPinataSlotMachine_meHasAnyItems(machine): whether the list the reels show has any items.
uint32_t entityAvatarPinataSlotMachine_meHasAnyItems(avatarInst_s* machine) {
  const ds::dsList2_s* list = ShownList(SlotMachineOf(machine));
  if (list == nullptr) {
    return 0;
  }
  return list->base.get() != list->top.get() ? 1u : 0u;
}
DETIP_NATIVE(sub_82363808, entityAvatarPinataSlotMachine_meHasAnyItems);

// entityAvatarPinataSlotMachineUpdateItemStates(machine) (name proposed): the unlockable and available state of every
// item of type 0.
void entityAvatarPinataSlotMachineUpdateItemStates(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  Item* end = EndItem(&part->items);
  for (Item* item = FirstItem(&part->items); item < end; ++item) {
    if (item->type == kTypeItem) {
      entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(item);
    }
  }
}
DETIP_NATIVE(sub_82364998, entityAvatarPinataSlotMachineUpdateItemStates);

// entityAvatarPinataSlotMachine_meSortAccessoryPosList(a, b): accessory positions in order of their label.
int32_t entityAvatarPinataSlotMachine_meSortAccessoryPosList(const void* a, const void* b) {
  const int32_t left = static_cast<const Item*>(a)->label;
  const int32_t right = static_cast<const Item*>(b)->label;
  if (left < right) {
    return -1;
  }
  return left > right ? 1 : 0;
}
DETIP_NATIVE(sub_82365F98, entityAvatarPinataSlotMachine_meSortAccessoryPosList);

// entityAvatarPinataSlotMachine_meSearchAccessoryPosList(position, key): 1 when the position is after the key, 2 before
// it, 0 at it.
int32_t entityAvatarPinataSlotMachine_meSearchAccessoryPosList(void* position, void* key) {
  const int32_t value = static_cast<const Item*>(position)->label;
  const int32_t wanted = *static_cast<const int32_t*>(key);
  if (value > wanted) {
    return 1;
  }
  return value < wanted ? 2 : 0;
}
DETIP_NATIVE(sub_82365FC0, entityAvatarPinataSlotMachine_meSearchAccessoryPosList);

// entityAvatarPinataSlotMachine_mePokeInDummyItem(machine): an empty item (kind 46, type 8) added to the list the reels
// show.
void entityAvatarPinataSlotMachine_mePokeInDummyItem(avatarInst_s* machine) {
  ds::dsList2_s* list = ShownList(SlotMachineOf(machine));
  if (list == nullptr) {
    return;
  }
  Item* item = static_cast<Item*>(ds::dsList2Insert(list));
  SetItem(item, 1, kKindNone, kTypeEmpty, 0u, 0u, 0);
}
DETIP_NATIVE(sub_823661C0, entityAvatarPinataSlotMachine_mePokeInDummyItem);

// entityAvatarPinataSlotMachine_meSetInitialItem(machine): the selection on the last row (column 0) of the list the
// reels show. Returns the row times four.
uint32_t entityAvatarPinataSlotMachine_meSetInitialItem(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const ds::dsList2_s* list = ShownList(part);
  const uint32_t count = list != nullptr ? static_cast<uint32_t>(list->listSize) : 0u;
  part->column = 0u;
  part->row = (count - 1u) >> 3;
  return part->row * 4;
}
DETIP_NATIVE(sub_82366248, entityAvatarPinataSlotMachine_meSetInitialItem);

// entityAvatarPinataSlotMachineGetSelectedItem(machine): the item at the selection (row times four plus column) of the
// list the reels show, null for none.
Item* entityAvatarPinataSlotMachineGetSelectedItem(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const ds::dsList2_s* list = ShownList(part);
  if (list == nullptr) {
    return nullptr;
  }
  return ItemAt(list, part->row * 4 + part->column);
}
DETIP_NATIVE(sub_823670F8, entityAvatarPinataSlotMachineGetSelectedItem);

// entityAvatarPinataSlotMachineSetItems(machine, source, classesBack, canGoBack, keepsClass, classArg): the machine's
// lists made for a new menu. With classesBack the classes list gains its back items (and a gift item with full
// permissions) and shows; otherwise the positions list shows, and unless going back is allowed the items of the class
// kept (or of none) show. Then the selection, the abilities and the owner (query 0) are updated. classArg is handed to
// the class list, which does not read it.
void entityAvatarPinataSlotMachineSetItems(avatarInst_s* machine, ds::dsList2_s* source, uint32_t classesBack, uint32_t canGoBack, uint32_t keepsClass, [[maybe_unused]] uint32_t classArg) {
  constexpr int32_t kTypeBackClasses = 9;
  constexpr int32_t kTypeGiftClass = 10;
  Inst* part = SlotMachineOf(machine);
  part->classesBack = classesBack;
  part->keepsClass = keepsClass;
  part->canGoBack = canGoBack;
  part->source = source;
  entityAvatarPinataSlotMachine_meInitClassList(machine);
  if (classesBack != 0) {
    AddClassItem(part, kTypeBackClasses);
    if (entityAvatarPinataSlotMachine_meQueryHaveFullPermissions() != 0) {
      AddClassItem(part, kTypeGiftClass);
    }
    part->list = 0;
    entityAvatarPinataSlotMachine_meSetInitialItem(machine);
    part->classIndex = 0u;
  } else {
    part->list = 1;
    if (part->displayType == kDisplayGift) {
      meSetCurrentDisplayType(13);
    }
    if (keepsClass != 0) {
      if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
        entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
      }
      part->classIndex = entityAvatarPinataSlotMachine_meSetInitialItem(machine);
    }
    if (canGoBack == 0) {
      int32_t kind = kKindNone;
      int32_t label = kKindAnyClass;
      if (keepsClass != 0) {
        const Item* position = ItemAt(&part->positions, part->classIndex);
        kind = position->kind;
        label = position->label;
      }
      entityAvatarPinataSlotMachine_meInitItemListForClass(machine, kind, label);
      part->list = 2;
      if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
        entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
      }
      entityAvatarPinataSlotMachine_meSetInitialItem(machine);
    }
  }
  entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, 1u);
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
  NotifySelected(machine, kQueryCleared);
}
DETIP_NATIVE(sub_82365FE8, entityAvatarPinataSlotMachineSetItems);

// entityAvatarPinataSlotMachineSelectItem(machine): the selected item chosen. A type 12 item asks its owner (query 64);
// in the classes list the positions list shows; in the positions list a class (unless kind 4, which asks query 40 after
// clearing the saved selection, or 10, which asks query 11) shows its items; in the items list a type 5 item saves the
// selection and lists the accessories (query 51), type 6 lists the classless items (query 52), type 11 asks to confirm
// and the rest are bought and asked about (query 11). A new list starts at its first item with the reels spinning.
void entityAvatarPinataSlotMachineSelectItem(avatarInst_s* machine) {
  constexpr uint32_t kQuestionConfirm = 44;
  constexpr uint32_t kQuestionYes = 47;
  Inst* part = SlotMachineOf(machine);
  Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  const int32_t type = item->type;
  if (type == kTypeObstacles) {
    Query(machine, kQueryObstacles, item, 0u);
    return;
  }
  const int32_t list = part->list;
  if (list == 0) {
    part->list = 1;
    if (part->displayType == kDisplayGift) {
      meSetCurrentDisplayType(13);
    }
  } else if (list == 1) {
    const int32_t kind = item->kind;
    if (kind == kKindAccessory) {
      part->notifyBack = 0u;
      part->savedPosition = -1;
      part->accessoryColour = 1;
      part->savedItem = -1;
      part->savedItemOffset = 0;
      Query(machine, kQueryAccessories, item, 0u);
      return;
    }
    if (kind == kKindCrate) {
      Query(machine, kQueryChoose, item, 0u);
      return;
    }
    const uint32_t index = (part->row << 2) + part->column;
    part->classIndex = index;
    const Item* position = ItemAt(&part->positions, index);
    entityAvatarPinataSlotMachine_meInitItemListForClass(machine, position->kind, position->label);
    part->list = 2;
    if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
      entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
    }
  } else if (list == 2) {
    if (type == kTypeAccessoryPosition) {
      const uint32_t index = (part->row << 2) + part->column;
      part->savedItem = -1;
      part->savedItemOffset = 0;
      part->position = item->label;
      part->savedPosition = static_cast<int32_t>(index);
      Query(machine, kQueryAccessoryChosen, item, 0u);
      entityAvatarPinataSlotMachineInitAccessoryList(machine);
      return;
    }
    if (type == kTypeClassless) {
      Query(machine, kQueryClasslessChosen, item, 0u);
      entityAvatarPinataSlotMachine_meInitItemListForClass(machine, 0, kKindAnyClass);
      if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
        entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
      }
    } else if (type == kTypeConfirm) {
      entityAvatarPinataSlotMachine_meAskUserToConfirm(machine, kQuestionConfirm, kQuestionYes, kQueryNone);
      return;
    } else {
      entityAvatarPinataSlotMachine_meUpdateItemUnlockableAndAvailabilityState(machine, item);
      Query(machine, kQueryChoose, item, 0u);
      return;
    }
  } else {
    return;
  }
  entityAvatarPinataSlotMachine_meSetInitialItem(machine);
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
}
DETIP_NATIVE(sub_823673F0, entityAvatarPinataSlotMachineSelectItem);

// entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(item): whether an item is unlockable and
// available, by its kind: kind 19's shop only tag by the garden budget; kinds 23, 33 and 37 unlock by the current
// player's stats; kind 27 is a totem piece (available unless the garden's totem pole has its head) or a budgeted tag;
// anything else is available. An item with a parent is only available when the parent is.
void entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(Item* item) {
  const int32_t tag = item->tag;
  switch (item->kind) {
    case kKindHouse:
      if (tag != kTagShopOnly) {
        break;
      }
      item->available = static_cast<uint32_t>(garden::gardenBudgetGetCanBuyFromShop(kTagShopOnly));
      item->unlockable = 0u;
      break;
    case 23: {
      item->unlockable = 1u;
      // Native only: a mod's packet is the player's once bought (modding/packets/packet_owning.h).
      if (const modding::packets::Packet* const packet = modding::packets::PacketOfTag(tag)) {
        item->available = modding::packets::IsOwned(*packet) ? 0u : 1u;
        break;
      }
      const uint32_t shift = static_cast<uint32_t>(tag - 950) & 0x3Fu;
      const uint32_t bit = (shift & 0x20u) != 0 ? 0u : 1u << shift;
      item->available = (PlayerStat(kStatUnlockedKinds23) & bit) == 0 ? 1u : 0u;
      break;
    }
    case 33: {
      item->unlockable = 1u;
      uint32_t stat = 0;
      uint32_t offset = 0;
      Kind33Stat(tag, stat, offset);
      item->available = PlayerStat(stat) < offset ? 1u : 0u;
      break;
    }
    case 37: {
      const uint32_t offset = static_cast<uint32_t>(tag - 928);
      item->unlockable = 1u;
      item->available = PlayerStat(kStatUnlockedKinds37) < offset ? 1u : 0u;
      break;
    }
    case kKindTotem: {
      if (support::supportPinataTagIsTotemPiece(tag) != 0) {
        item->unlockable = 1u;
        garden::gardenMain_s* garden = garden::gardenMainGetGarden();
        item->available = garden::gardenTotemPoleGetHeadFromTag(garden, item->tag) != nullptr ? 0u : 1u;
        break;
      }
      if (tag == kTagBudget757) {
        item->available = garden::gardenBudgetGetIsTagAvailable(kTagBudget757, item->kind) != 0 ? 1u : 0u;
        item->unlockable = 0u;
        break;
      }
      if (tag == kTagBudget798) {
        item->available = static_cast<uint32_t>(garden::gardenBudgetGetIsTagAvailable(kTagBudget798, item->kind));
        item->unlockable = 0u;
        break;
      }
      item->available = 1u;
      item->unlockable = 0u;
      break;
    }
    default:
      item->available = 1u;
      item->unlockable = 0u;
      break;
  }
  const Item* parent = item->parent;
  if (parent != nullptr) {
    item->available &= parent->available;
  }
}
DETIP_NATIVE(sub_823649F8, entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState);

// entityAvatarPinataSlotMachine_meInitClassList(machine): the positions list made from the machine's source list: items
// the script allows, of type 12 copied, type 2 (multiplayer only) as a back item, and type 0 grouped by kind into one
// position each (kind 10 by tag, 19 by label), counting the items of a kind already listed (accessories of the first
// colours excepted). New positions: kind 4 adds a usable crate position, kind 10 keeps the tag, kind 19 is labelled by
// whether its stats are unlockable. Gift slot 1 adds a crate position when a crate is unlocked.
void entityAvatarPinataSlotMachine_meInitClassList(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const ds::dsList2_s* source = part->source;
  Item* end = EndItem(source);
  for (Item* item = FirstItem(source); item < end; ++item) {
    if (ScriptHides(part, item)) {
      continue;
    }
    const int32_t type = item->type;
    if (type == kTypeObstacles) {
      Item* block = AddPosition(part);
      if (block != item) {
        std::memcpy(block, item, sizeof(Item));
      }
      continue;
    }
    if (type == kTypeBackItem) {
      if (live::liveSessionInstIsMultiplayerGame(0u) == 0) {
        continue;
      }
      Item* block = AddPosition(part);
      block->kind = kKindNone;
      block->count = 0u;
      block->type = kTypeBackItem;
      block->label = -1;
      block->parent = nullptr;
      block->available = 1u;
      block->unlockable = 0u;
      block->pass = 0u;
      block->tag = 1;
      continue;
    }
    if (type != kTypeItem) {
      continue;
    }
    entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(item);
    Item* match = nullptr;
    Item* positionsEnd = EndItem(&part->positions);
    for (Item* position = FirstItem(&part->positions); position < positionsEnd; ++position) {
      if (position->type != kTypeClass) {
        continue;
      }
      const int32_t kind = item->kind;
      if (kind != position->kind) {
        continue;
      }
      if (kind == kKindCrate ? item->tag == position->tag : kind == kKindHouse ? item->label == position->label : true) {
        match = position;
        break;
      }
    }
    if (match != nullptr) {
      if (item->count == 0 || item->type != kTypeItem) {
        continue;
      }
      if (item->kind == kKindAccessory && static_cast<uint32_t>(item->label) < static_cast<uint32_t>(kAccessoryColoursLocked)) {
        continue;
      }
      ++match->count;
      continue;
    }
    if (item->kind == kKindCrate) {
      const int32_t tag = item->tag;
      if (tag == kTagLocked171) {
        if (JustForFun()) {
          continue;
        }
      } else if (tag == kTagCrateSlot) {
        if (support::meHasFreeCrateSlot() == 0) {
          continue;
        }
      }
    }
    Item* block = AddPosition(part);
    const int32_t kind = item->kind;
    const uint32_t count = item->count;
    block->tag = 1;
    block->kind = kind;
    block->pass = 0u;
    block->type = kTypeClass;
    block->count = count;
    block->unlockable = 0u;
    block->available = 1u;
    block->label = -1;
    block->parent = nullptr;
    if (kind == kKindAccessory) {
      block->label = 0;
      if (support::supportPinataTagIsUsable(kTagUsableCrates) == 0 || JustForFun()) {
        continue;
      }
      Item* crates = AddPosition(part);
      const uint32_t crateCount = item->count;
      const int32_t crateKind = item->kind;
      crates->type = kTypeClass;
      crates->label = 1;
      crates->count = crateCount;
      crates->kind = crateKind;
      crates->parent = nullptr;
      crates->available = 1u;
      crates->unlockable = 0u;
      crates->pass = 0u;
      crates->tag = 1;
    } else if (kind == kKindCrate) {
      block->tag = item->tag;
    } else if (kind == kKindHouse) {
      // The original lowers the use count at guest address 8 without a stats unit.
      stats::statsManagerUnit_s* unit = StatsOpen(item->tag);
      const uint32_t unlockable = static_cast<uint32_t>(StatsData<stats::statsAvatarHouseBlock_s>(unit)->specialBuilding);
      StatsClose(unit);
      block->label = unlockable != 0 ? 1 : 0;
    }
  }
  // This box's session key as the original inlines liveUserGroupGetSessionKey here: its byte, -1 when not signed in.
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  const int32_t key = live::liveUserGroupGetMember(user) == 0 ? -1 : static_cast<int8_t>(live::liveUserGroupGetSessionKeyByte(user));
  if (GiftSlotOf(key) != kGiftSlotCrates) {
    return;
  }
  for (uint32_t crate = 0; crate < kPlayers; ++crate) {
    if (support::meIsCrateUnlocked(crate) == 0) {
      continue;
    }
    if (JustForFun()) {
      return;
    }
    Item* block = AddPosition(part);
    block->tag = 1;
    block->kind = kKindCrate;
    block->pass = 0u;
    block->unlockable = 0u;
    block->available = 1u;
    block->parent = nullptr;
    block->type = kTypeClass;
    block->label = 1;
    block->count = 0u;
    return;
  }
}
DETIP_NATIVE(sub_823645E8, entityAvatarPinataSlotMachine_meInitClassList);

// entityAvatarPinataSlotMachine_meUpdateItemUnlockableAndAvailabilityState(machine, item): an item bought: its unlock
// stored in the player's stats (kinds 23, 33 and 37; kind 23's tag 952 also sets a stat) and its journal entry
// unlocked, or a totem piece added to the garden's totem pole (or sent to the host on a client), or tag 798's budget
// looked up again. The owner is told (query 14), the item and its parent are no longer available and the selection and
// abilities are refreshed.
void entityAvatarPinataSlotMachine_meUpdateItemUnlockableAndAvailabilityState(avatarInst_s* machine, Item* item) {
  switch (item->kind) {
    case 23:
      // Native only: a mod's packet has no bit of the stat and no page of the journal.
      if (const modding::packets::Packet* const packet = modding::packets::PacketOfTag(item->tag)) {
        modding::packets::Own(*packet);
        Query(machine, kQueryBought, item, 0u);
        AfterUnlock(machine, item, false);
        return;
      }
      support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatUnlockedKinds23, static_cast<uint32_t>(item->tag) - 950u);
      if (item->tag == kTagSpecial) {
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatFirstSpecial, 1u);
      }
      support::supportPinataMsg_Send_JournalEntryUnlock(item->tag);
      Query(machine, kQueryBought, item, 0u);
      AfterUnlock(machine, item, false);
      return;
    case 37: {
      Query(machine, kQueryBought, item, 0u);
      stats::statsManagerUnit_s* unit = StatsOpen(item->tag);
      support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatUnlockedKinds37, static_cast<uint32_t>(StatsData(unit)->gameLevel) & 0xFFFFu);
      support::supportPinataMsg_Send_JournalEntryUnlock(item->tag);
      AfterUnlock(machine, item, true);
      // The original lowers the use count at guest address 8 without a stats unit.
      StatsClose(unit);
      return;
    }
    case 33: {
      uint32_t stat = 0;
      uint32_t offset = 0;
      Kind33Stat(item->tag, stat, offset);
      support::supportPinataMsg_Send_CheekilySetPlayerStat(stat, offset);
      Query(machine, kQueryBought, item, 0u);
      support::supportPinataMsg_Send_JournalEntryUnlock(item->tag);
      AfterUnlock(machine, item, true);
      return;
    }
    case kKindTotem: {
      if (support::supportPinataTagIsTotemPiece(item->tag) == 0) {
        if (item->tag == kTagBudget798) {
          item->available = static_cast<uint32_t>(garden::gardenBudgetGetIsTagAvailable(kTagBudget798, item->kind));
          item->unlockable = 0u;
        }
        return;
      }
      app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
      garden::gardenMain_s* garden = scene != nullptr ? scene->game->garden.get() : nullptr;
      if (!IsClient()) {
        garden::gardenTotemPoleTryAddHead(garden, item->tag, 0u, 0u, 1u);
      } else {
        support::supportPinataShopNetSyncSendBoughtTotemPiece(item->tag);
      }
      Query(machine, kQueryBought, item, 0u);
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatTotemPiece, 1u);
      AfterUnlock(machine, item, false);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82364D28, entityAvatarPinataSlotMachine_meUpdateItemUnlockableAndAvailabilityState);

// entityAvatarPinataSlotMachine_meInitItemListForClass(machine, kind, label): the items list made from the source list
// for a class: an accessory class first gets its colour item (when the owner allows it, query 41), then every source
// item the script allows and the class takes (or, unless going back, every type 12 item), each a copy whose parent is
// the source item, its availability worked out for type 0.
void entityAvatarPinataSlotMachine_meInitItemListForClass(avatarInst_s* machine, int32_t kind, int32_t label) {
  Inst* part = SlotMachineOf(machine);
  ds::dsList2_s* items = &part->items;
  EmptyList(items);
  const uint32_t notifyBack = part->notifyBack;
  part->unknown_17B0 = 0u;
  if (notifyBack == 0 && kind == kKindAccessory) {
    entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
    Item colourItem{};
    colourItem.tag = 1;
    colourItem.kind = kKindAccessory;
    colourItem.count = 0u;
    colourItem.type = kTypeAccessoryPosition;
    colourItem.unlockable = 0u;
    colourItem.available = 1u;
    const int32_t position = part->position;
    colourItem.pass = static_cast<uint32_t>(position);
    colourItem.label = position;
    colourItem.parent = nullptr;
    if (callBack != nullptr && callBack(machine, kQueryColourItem, &colourItem, part->owner) != 0) {
      Item* block = static_cast<Item*>(ds::dsList2Insert(items));
      block->tag = 1;
      block->kind = kKindAccessory;
      block->count = 0u;
      block->pass = 0u;
      block->type = kTypeConfirm;
      block->unlockable = 0u;
      block->available = 1u;
      block->label = part->position;
      block->parent = nullptr;
      part->savedItemOffset = 1;
    } else {
      part->savedItemOffset = 0;
    }
  }
  const ds::dsList2_s* source = part->source;
  Item* end = EndItem(source);
  for (Item* item = FirstItem(source); item < end; ++item) {
    if (ScriptHides(part, item)) {
      continue;
    }
    const bool listed = ListItem(part, item, kind, label);
    if (!listed && !(part->canGoBack == 0 && item->type == kTypeObstacles)) {
      continue;
    }
    Item* block = static_cast<Item*>(ds::dsList2Insert(items));
    if (block != item) {
      std::memcpy(block, item, sizeof(Item));
    }
    const int32_t type = block->type;
    block->parent = item;
    if (type == kTypeItem) {
      entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(block);
    }
  }
}
DETIP_NATIVE(sub_823652A8, entityAvatarPinataSlotMachine_meInitItemListForClass);

// entityAvatarPinataSlotMachine_meGetAnimalTag(tag): the animal tag of a tag: 131 for 1462, 9 for 1464 and 1559, 24 for
// 1475; otherwise the tag named "supportPinataTag_Animal_" and the tag's shortest name.
int32_t entityAvatarPinataSlotMachine_meGetAnimalTag(int32_t tag) {
  switch (tag) {
    case 1462:
      return 131;
    case 1464:
    case 1559:
      return 9;
    case 1475:
      return 24;
    default:
      break;
  }
  const char* name = support::supportPinataTagGetShortestName(tag);
  char animal[kNameBufferSize];
  libcmt::sprintf_s(animal, kNameBufferSize, "supportPinataTag_Animal_%s", name);  // 0x8212E6D8
  return support::supportPinataTagGetFromName(animal);
}
DETIP_NATIVE(sub_82365060, entityAvatarPinataSlotMachine_meGetAnimalTag);

// entityAvatarPinataSlotMachine_meDisplayReceivedCrates(machine): the items list remade from the crates received, in
// three passes (the incoming ones, then those neither incoming nor returned, then the returned ones), each crate the
// script has not unlocked a shop for and, outside just for fun mode, not unlocked itself (in that mode not incoming and
// not locked). With any, the selection goes on the last row, the reels spin and the owner is told (query 37); else the
// menu goes back.
void entityAvatarPinataSlotMachine_meDisplayReceivedCrates(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  if (part->displayType == kDisplayGift) {
    meSetCurrentDisplayType(14);
  }
  ds::dsList2_s* items = &part->items;
  EmptyList(items);
  part->unknown_17B0 = 0u;
  for (uint32_t pass = 0; pass < 3; ++pass) {
    const uint32_t count = support::supportPinataCrateTableGetCount();
    for (uint32_t index = 0; index < count; ++index) {
      const support::supportPinataCrate_s* crate = support::supportPinataCrateTableGetCrate(static_cast<int32_t>(index));
      const uint32_t flags = support::supportPinataCrateGetFlags(crate);
      if (pass == 0) {
        if ((flags & kCrateIncomingNow) == 0) {
          continue;
        }
      } else if ((flags & kCrateIncomingNow) != 0 || ((flags & kCrateReturned) != 0) != (pass == 2)) {
        continue;
      }
      uint32_t locked = 0;
      if (JustForFun()) {
        if ((flags & kCrateIncoming) != 0) {
          continue;
        }
        locked = flags & kCrateLockedJustForFun;
      } else {
        locked = support::supportPinataCrateGetUnlocked(crate);
      }
      if (locked != 0 || support::supportPinataScriptGetShopOrShopReqsUnlocked(crate) != 0) {
        continue;
      }
      // The list grown as the original inlines it: by its step, in a reallocated block.
      if (items->top == items->max) {
        uint8_t* old = items->base;
        const uint32_t used = static_cast<uint32_t>(items->top.get() - old);
        const uint32_t size = static_cast<uint32_t>(items->allocSize) * items->blockSize + used;
        auto* grown = static_cast<uint8_t*>(old != nullptr ? gl::glMemRealloc(old, size) : gl::glMemAlloc(size));
        items->base = grown;
        items->top = grown + used;
        items->max = grown + size;
      }
      Item* block = EndItem(items);
      items->listSize = static_cast<uint16_t>(items->listSize + 1);
      items->top = items->top.get() + items->blockSize;
      block->tag = kTagCrateSlot;
      block->kind = static_cast<int32_t>(TagKeyLookup(kTagCrateSlot));
      block->pass = pass;
      block->count = 0u;
      block->type = kTypeItem;
      block->unlockable = 0u;
      block->available = 1u;
      block->parent = nullptr;
      block->label = static_cast<int32_t>(index);
    }
  }
  part->list = 2;
  if (items->base.get() == items->top.get()) {
    entityAvatarPinataSlotMachineNavigateBack(machine);
    return;
  }
  SelectLastRow(part, items->listSize);
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
  Query(machine, kQueryCrates, nullptr, 0u);
}
DETIP_NATIVE(sub_82366758, entityAvatarPinataSlotMachine_meDisplayReceivedCrates);

// entityAvatarPinataSlotMachine_meDisplayPlayers(machine): the owner told (query 0), the items list made of the players
// in the game (players 1 to 3 whose crate is unlocked, tag 171 of kind 10 and type 13), shown (list 2), and with any
// the selection on the last row and the reels spun in.
void entityAvatarPinataSlotMachine_meDisplayPlayers(avatarInst_s* machine) {
  constexpr int32_t kTagPlayer = 171;
  Inst* part = SlotMachineOf(machine);
  Query(machine, kQueryCleared, nullptr, 0u);
  ds::dsList2_s* items = &part->items;
  EmptyList(items);
  part->unknown_17B0 = 0u;
  for (uint32_t playerIndex = 1; playerIndex < kPlayers; ++playerIndex) {
    if (support::meIsCrateUnlocked(playerIndex) == 0) {
      continue;
    }
    Item* item = AppendBlock(items);
    item->available = 1u;
    item->label = static_cast<int32_t>(playerIndex);
    item->tag = kTagPlayer;
    item->kind = kKindCrate;
    item->type = kTypePlayer;
    item->unlockable = 0u;
    item->count = 0u;
  }
  part->list = 2;
  if (items->base.get() == items->top.get()) {
    return;
  }
  SelectLastRow(part, items->listSize);
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
}
DETIP_NATIVE(sub_82365CA0, entityAvatarPinataSlotMachine_meDisplayPlayers);

// entityAvatarPinataSlotMachine_meInitAccessoryPosList(machine): the owner told (query 0), then the items list made of
// the accessory positions the class's accessories (kind 4) go on: an accessory not for the actor the menu dresses (or
// listed against it), not usable, or for position 12 is left out; each position listed once (type 5) and the list
// sorted by position. The original lowers the stats unit's use count at guest address 8 when it found none.
void entityAvatarPinataSlotMachine_meInitAccessoryPosList(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  Query(machine, kQueryCleared, nullptr, 0u);
  ds::dsList2_s* items = &part->items;
  EmptyList(items);
  const ds::dsList2_s* source = part->source;
  part->unknown_17B0 = 0u;
  Item* end = EndItem(source);
  for (Item* entry = FirstItem(source); entry < end; ++entry) {
    if (entry->kind != kKindAccessory) {
      continue;
    }
    const int32_t colour = part->accessoryColour;
    const int32_t tag = entry->tag;
    if (colour != 1) {
      if (support::supportPinataAccessoryDoesAccessoryMatchActor(colour, tag, 1u) == 0) {
        continue;
      }
      bool excluded = false;
      for (const AccessoryExclusion& row : kAccessoryExclusions) {
        if (row.actor != colour) {
          continue;
        }
        for (const int32_t accessory : row.accessories) {
          if (accessory == tag) {
            excluded = true;
            break;
          }
        }
        if (excluded) {
          break;
        }
      }
      if (excluded) {
        continue;
      }
    }
    if (support::supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const int32_t pos = static_cast<int32_t>(StatsData<stats::statsAvatarAccessory_s>(unit)->accessoryPos);
    StatsClose(unit);
    int32_t position = pos;
    if (pos == kAccessoryPositionNone) {
      continue;
    }
    if (items->top.get() > items->base.get()) {
      void* found = ds::dsList2BinarySearch(items, items->base.get(), items->top.get() - items->blockSize, entityAvatarPinataSlotMachine_meSearchAccessoryPosList, &position);
      if (found != nullptr) {
        continue;
      }
    }
    Item* item = static_cast<Item*>(ds::dsList2Insert(items));
    item->tag = 1;
    item->kind = kKindAccessory;
    item->count = 0u;
    item->type = kTypeAccessoryPosition;
    item->pass = static_cast<uint32_t>(position);
    item->unlockable = 0u;
    item->available = 1u;
    item->label = position;
    item->parent = nullptr;
    if (items->top.get() > items->base.get()) {
      crt::qsort(items->base.get(), items->listSize, items->blockSize, entityAvatarPinataSlotMachine_meSortAccessoryPosList);
    }
  }
}
DETIP_NATIVE(sub_82365AD0, entityAvatarPinataSlotMachine_meInitAccessoryPosList);

// entityAvatarPinataSlotMachine_meInitAccessoryColourList(machine): the items list remade as the selected accessory in
// each colour its model has a colour displacement for (colour 0 always), the selection kept for going back, the owner
// told (query 0), the selection put on the last row, and the reels spun.
void entityAvatarPinataSlotMachine_meInitAccessoryColourList(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  Item item{};
  const Item* selected = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  if (&item != selected) {
    std::memcpy(&item, selected, sizeof(Item));
  }
  const int32_t savedOffset = part->savedItemOffset;
  const int32_t tag = item.tag;
  part->savedItem = static_cast<int32_t>(part->row << 2) - savedOffset + static_cast<int32_t>(part->column);
  Query(machine, kQueryCleared, nullptr, 0u);
  ds::dsList2_s* items = &part->items;
  EmptyList(items);
  part->unknown_17B0 = 0u;
  model::modelInst_s* const model = support::supportPinataAccessoryCreateModelFromDbModel(static_cast<db::dbModel_s*>(part->accessoryData.get()), tag, part->accessoryColour);
  item.count = 0u;
  for (uint32_t colour = 0; colour < kAccessoryColours; ++colour) {
    if (colour != 0 && gl::glModelGetDoesColourDisplacementNameExist(model, kColourNames[colour]) == 0) {
      continue;
    }
    if (items->top == items->max) {
      ds::meRealloc(items, items->allocSize);
    }
    Item* block = EndItem(items);
    item.label = static_cast<int32_t>(colour);
    items->listSize = static_cast<uint16_t>(items->listSize + 1);
    items->top = items->top.get() + items->blockSize;
    if (block != &item) {
      std::memcpy(block, &item, sizeof(Item));
    }
  }
  gl::glModelKill(model);
  const ds::dsList2_s* list = ShownList(part);
  SelectLastRow(part, list != nullptr ? static_cast<uint32_t>(list->listSize) : 0u);
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
}
DETIP_NATIVE(sub_82365DD8, entityAvatarPinataSlotMachine_meInitAccessoryColourList);

// entityAvatarPinataSlotMachineInitAccessoryList(machine): the owner told (query 0), the accessories' items list made
// (kind 4, any class) with a dummy item when empty, the selection at the saved accessory (or the last row), and the
// reels spun in.
void entityAvatarPinataSlotMachineInitAccessoryList(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  Query(machine, kQueryCleared, nullptr, 0u);
  entityAvatarPinataSlotMachine_meInitItemListForClass(machine, kKindAccessory, kKindAnyClass);
  if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
    entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
  }
  const int32_t saved = part->savedItem;
  if (saved >= 0) {
    SelectIndex(part, part->savedItemOffset + saved);
  } else {
    entityAvatarPinataSlotMachine_meSetInitialItem(machine);
  }
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
}
DETIP_NATIVE(sub_82367668, entityAvatarPinataSlotMachineInitAccessoryList);

// entityAvatarPinataSlotMachineListAccessories(machine, colour): the accessory positions for an actor listed: with any,
// the selection at the saved position (or the last row) and the reels spun in; without, back to the positions list (the
// gift display type set back) and the owner told (query 3). Returns whether there were any.
uint32_t entityAvatarPinataSlotMachineListAccessories(avatarInst_s* machine, int32_t colour) {
  Inst* part = SlotMachineOf(machine);
  part->accessoryColour = colour;
  entityAvatarPinataSlotMachine_meInitAccessoryPosList(machine);
  part->list = 2;
  if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) != 0) {
    const int32_t saved = part->savedPosition;
    if (saved >= 0) {
      SelectIndex(part, saved);
    } else {
      entityAvatarPinataSlotMachine_meSetInitialItem(machine);
    }
    entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
    return 1;
  }
  part->list = 1;
  if (part->displayType == kDisplayGift) {
    meSetCurrentDisplayType(13);
  }
  NotifySelected(machine, kQueryBack);
  return 0;
}
DETIP_NATIVE(sub_823678A0, entityAvatarPinataSlotMachineListAccessories);

// entityAvatarPinataSlotMachineShuntReels(machine, down): an idle machine (not confirming) moves its selection a row up
// (mode 3) or, when the list has a row below, a row down (mode 2, the column held within the last row). Returns whether
// it moved.
uint32_t entityAvatarPinataSlotMachineShuntReels(avatarInst_s* machine, uint32_t down) {
  Inst* part = SlotMachineOf(machine);
  const uint32_t row = part->row;
  const uint32_t index = row * 4 + part->column;
  if (part->mode != kSlotMachineModeIdle || part->confirming != 0) {
    return 0;
  }
  if (down == 0) {
    if (index < 4) {
      return 0;
    }
    part->row = row - 1u;
    entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeShuntDown);
    return 1;
  }
  const ds::dsList2_s* list = ShownList(part);
  if (list == nullptr) {
    return 0;
  }
  const uint32_t count = list->listSize;
  if (!(count > 4) || !((index - (index & 3u)) + 4 < count)) {
    return 0;
  }
  part->row = row + 1u;
  if (!(index + 4 < count)) {
    part->column = (count & 3u) - 1u;
  }
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeShuntUp);
  return 1;
}
DETIP_NATIVE(sub_82367158, entityAvatarPinataSlotMachineShuntReels);

// entityAvatarPinataSlotMachineNavigateNext(machine, forward): a machine in modes 1 to 3 that is not confirming or busy
// moves its selection a column right (when the list has an item there) or left; the selection's change handled, the
// abilities set and the owner told (query 9 or 8). Returns whether it moved.
uint32_t entityAvatarPinataSlotMachineNavigateNext(avatarInst_s* machine, uint32_t forward) {
  Inst* part = SlotMachineOf(machine);
  const int32_t mode = part->mode;
  if (mode < kSlotMachineModeIdle || mode > kSlotMachineModeShuntDown) {
    return 0;
  }
  const uint32_t idle = mode == kSlotMachineModeIdle ? 1u : 0u;
  if (part->confirming != 0 || part->busy != 0) {
    return 0;
  }
  const uint32_t column = part->column;
  if (forward != 0) {
    if (column >= 3) {
      return 0;
    }
    const uint32_t index = part->row * 4 + column;
    const ds::dsList2_s* list = ShownList(part);
    const uint32_t count = list != nullptr ? static_cast<uint32_t>(list->listSize) : 0u;
    if (!(index < count - 1u)) {
      return 0;
    }
    part->column = column + 1u;
  } else {
    if (column == 0) {
      return 0;
    }
    part->column = column - 1u;
  }
  entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, idle);
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
  NotifySelected(machine, forward != 0 ? kQueryNavigateNext : kQueryNavigatePrevious);
  return 1;
}
DETIP_NATIVE(sub_82367268, entityAvatarPinataSlotMachineNavigateNext);

// entityAvatarPinataSlotMachineNavigateBack(machine): from the positions list (when it can) back to the classes list's
// start; from the items list back to the positions (the gift display type set back, the class selected again when
// kept), or (when it cannot go back) the items list made again for the class (a dummy item when empty) and its start
// selected; then the reels spun in and the owner told (query 3, and query 36 when asked).
void entityAvatarPinataSlotMachineNavigateBack(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const int32_t list = part->list;
  part->unknown_17B0 = 0u;
  if (list == 1) {
    if (part->classesBack != 0) {
      part->list = 0;
      entityAvatarPinataSlotMachine_meSetInitialItem(machine);
      entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
    }
    return;
  }
  if (list != 2) {
    return;
  }
  part->list = 1;
  if (part->displayType == kDisplayGift) {
    meSetCurrentDisplayType(13);
  }
  const uint32_t keepsClass = part->keepsClass;
  if (keepsClass != 0) {
    const uint32_t index = part->classIndex;
    part->row = index >> 2;
    part->column = index & 3u;
  }
  if (part->canGoBack == 0) {
    int32_t kind = kKindNone;
    int32_t itemClass = kKindAnyClass;
    if (keepsClass != 0) {
      const Item* item = ItemAt(&part->positions, part->classIndex);
      kind = item->kind;
      itemClass = item->label;
    }
    entityAvatarPinataSlotMachine_meInitItemListForClass(machine, kind, itemClass);
    part->list = 2;
    if (entityAvatarPinataSlotMachine_meHasAnyItems(machine) == 0) {
      entityAvatarPinataSlotMachine_mePokeInDummyItem(machine);
    }
    entityAvatarPinataSlotMachine_meSetInitialItem(machine);
  }
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeSpin);
  NotifySelected(machine, kQueryBack);
  if (part->notifyBack != 0) {
    Query(machine, kQueryBackNotice, nullptr, 0u);
  }
}
DETIP_NATIVE(sub_82367728, entityAvatarPinataSlotMachineNavigateBack);

}  // namespace detip::native::entity
