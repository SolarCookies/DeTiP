#pragma once

// ui_game_shop, native: the shops' structures (stage 1 game/ui/ui_game/ui_game_shop.cpp and its ui_game_shop folder):
// the shops' parameter tables (the callout, hunter, pet shop and tinker params the ui system loads into its tweak
// tables at 0x83D1E024), the raw asset records the shops read (shopPricing, shopItems, shopUnlockables and the stats
// fields), and the unlockables manager each player profile keeps (stage 1
// ui_game_shop/ui_game_shop_unlockables/ui_game_shop_unlockables_types.h): the items unlocked so far, a lookup of where
// each tag class starts in them, the shopUnlockables tables it loaded and the trigger lists of the rows still waiting
// to be unlocked. Same fields and order as the guest; offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The shops' parameter tables (filled from the params assets by the ui system's init, stage 1
// game/ui/ui_system/ui_system_pinata.cpp; natively each is a global of its own, ui_game_shop.h has the accessors)
// ---------------------------------------------------------------------------------------------------------------------

// The levels a price table has a row for (0 to 10; higher levels use the last).
inline constexpr int32_t kShopMaxLevel = 10;
inline constexpr uint32_t kShopLevels = 11;

// The text fields of the tables (an asset or loc text name).
inline constexpr uint32_t kShopNameSize = 128;
inline constexpr uint32_t kShopShortNameSize = 32;

// uiGameShopCalloutParams_s: "calloutCost" (0x83D1E02C, 44 bytes): the percentage of an animal's value a shop callout
// costs, by the animal's level.
struct uiGameShopCalloutParams_s {
  int32_t percentByLevel[kShopLevels];  // +0x00
};

// uiGameShopHunterLevel_s: a row of a hunter service's table (20 bytes): his price for an animal of the level, and the
// shortest and longest a hunt for it takes (days and hours each). The wait is what supportPinataServiceGetWait gives
// (entity_scenecontrol_pinata_helperchars_pending.h, entityScenePinataHelperServiceWait_s, read 4 bytes in).
struct uiGameShopHunterLevel_s {
  int32_t price;          // +0x00
  int32_t shortestDays;   // +0x04
  int32_t shortestHours;  // +0x08
  int32_t longestDays;    // +0x0C
  int32_t longestHours;   // +0x10
};

// uiGameShopHunterService_s: one of the hunter's services (508 bytes): its reel icon's name, its loc text aid and name
// (the slot machine's bottom line), and its table by level.
struct uiGameShopHunterService_s {
  char iconName[kShopNameSize];                 // +0x000
  char locAid[kShopNameSize];                   // +0x080
  char name[kShopShortNameSize];                // +0x100
  uiGameShopHunterLevel_s levels[kShopLevels];  // +0x120
};

// uiGameShopHunterParams_s: "hunterParams" (0x83D1E0A0, 1144 bytes): the hunter's own reel icon (shown while he has no
// animal), then his two services.
inline constexpr uint32_t kHunterServices = 2;
struct uiGameShopHunterParams_s {
  char iconName[kShopNameSize];                         // +0x000
  uiGameShopHunterService_s services[kHunterServices];  // +0x080
};

// uiGameShopPetShopParams_s: "petShopParams" (0x83D1E518, 3456 bytes): the reel icon names of the pet shop's classes
// and of the accessory colours.
inline constexpr uint32_t kPetShopClassIcons = 13;
inline constexpr uint32_t kPetShopColourIcons = 14;
struct uiGameShopPetShopParams_s {
  char classIconNames[kPetShopClassIcons][kShopNameSize];    // +0x000
  char colourIconNames[kPetShopColourIcons][kShopNameSize];  // +0x680
};

// uiGameShopTinkerTicket_s: one of the tinker's tickets, a service (bronze, silver, gold; 440 bytes): his percentage of
// the result's value, the stats name its reel icon comes from, its loc text aid, the appearance the cursor shows while
// marking, and its name.
struct uiGameShopTinkerTicket_s {
  int32_t percentage;                // +0x000
  char statsName[kShopNameSize];     // +0x004
  char locAid[kShopNameSize];        // +0x084
  char appearance[kShopNameSize];    // +0x104
  char name[kShopShortNameSize];     // +0x184
  uint8_t unknown_1A4[20];           // +0x1A4
};

// uiGameShopTinkerParams_s: "tinkerParams" (0x83D1F298, 1320 bytes).
inline constexpr uint32_t kTinkerTickets = 3;
struct uiGameShopTinkerParams_s {
  uiGameShopTinkerTicket_s tickets[kTinkerTickets];  // +0x000
};

// ---------------------------------------------------------------------------------------------------------------------
// The raw asset records the shops read (the installed assets' records, handed over by the asset manager)
// ---------------------------------------------------------------------------------------------------------------------

// uiGameShopPricing_s: a shop's "shopPricing<shop>" record: the rolls that decide the day's pricing, the bounds of a
// sale's factor, how far the factor varies without one, and the sell back factor.
struct uiGameShopPricing_s {
  float noChange;  // +0x00 a roll above it keeps the factor at 1
  float noSale;    // +0x04 a roll above it varies the factor instead of a sale
  float saleMin;   // +0x08
  float saleMax;   // +0x0C
  float variance;  // +0x10 the factor varies by up to this either way
  float sellBack;  // +0x14
};

// The kinds of a shopItems record (db::dbUIMenuItem_e, its items' itemEnum).
inline constexpr int32_t kShopItemsEnd = 0;
inline constexpr int32_t kShopItemsTag = 2;          // the unlocked entry of the tag
inline constexpr int32_t kShopItemsExcludedTag = 3;  // a tag kept out of the classes of kind 4
inline constexpr int32_t kShopItemsClass = 4;        // every unlocked entry of the class
inline constexpr int32_t kShopItemsGuests = 7;
inline constexpr int32_t kShopItemsTickets = 8;
inline constexpr int32_t kShopItemsServices = 9;
inline constexpr int32_t kShopItemsHunter = 10;
inline constexpr int32_t kShopItemsObstacle = 12;
inline constexpr int32_t kShopItemsTagGroup = 13;    // the unlocked entries of the tags of a tag group asset

// ---------------------------------------------------------------------------------------------------------------------
// The unlockables manager
// ---------------------------------------------------------------------------------------------------------------------

// The tag classes (the manager's lookup has a slot each) and the class of a shop list's special entries.
inline constexpr uint32_t kShopTagClasses = 45;
inline constexpr uint32_t kShopSpecialClass = 46;

// The tag a message's value starts as; never unlocked from a table.
inline constexpr int32_t kShopTagNone = 2260;

// uiGameShopUnlockedEntry_s: an unlocked item (36 bytes on the guest), in the manager's sorted list and in a shop's list
// (gardenShopUnit_s.items, which the slot machine shows as entityAvatarPinataSlotMachineItem_s).
struct uiGameShopUnlockedEntry_s {
  int32_t tag;                              // +0x00
  uint32_t tagClass;                        // +0x04
  uint32_t kind;                            // +0x08 0 an item; a shop list's special entries 2, 4, 6, 7 and 12
  uint32_t newCount;                        // +0x0C counted down as the item is seen
  uint32_t sortKey;                         // +0x10 the lists are sorted by it, unsigned
  uint32_t unlocksMore;                     // +0x14
  uint32_t buyable;                         // +0x18
  uint32_t index;                           // +0x1C -1, a house's flag, or a special entry's index
  Ptr<uiGameShopUnlockedEntry_s> source;    // +0x20 always null here (the slot machine's parent item)
};

// uiGameShopUnlockableSaved_s: an unlocked item or a waiting row as a profile saves it (description component 9,
// version 20, 40 bytes): an entry's fields, then the trigger bits it still waits on (0 for an unlocked item).
struct uiGameShopUnlockableSaved_s {
  int32_t tag;           // +0x00
  uint32_t tagClass;     // +0x04
  uint32_t kind;         // +0x08
  uint32_t newCount;     // +0x0C
  uint32_t sortKey;      // +0x10
  uint32_t unlocksMore;  // +0x14
  uint32_t buyable;      // +0x18
  uint32_t index;        // +0x1C
  uint32_t source;       // +0x20
  uint32_t triggers;     // +0x24
};

// The trigger lists: a row waits on list n (1 to 8) while bit n of its waiting bits is set, and holds the value that
// meets it in triggerValues[n - 1]. List 1 takes a count (met at or above it), lists 2 to 5 a tag, list 6 a value below
// 4, list 7 a row group (1 to 22) and list 8 a value of 1 to 6 (each met when equal).
inline constexpr uint32_t kTriggerLists = 8;
inline constexpr uint32_t kTriggerBitGroup = 7;

// uiGameShopUnlockablesRecord_s: a record of the shopUnlockables asset (40 bytes): the tag it unlocks, the value of each
// trigger list (the group the tag joins in list 7's), and its sort key.
struct uiGameShopUnlockablesRecord_s {
  int32_t tag;                           // +0x00
  uint32_t triggerValues[kTriggerLists]; // +0x04
  uint32_t sortKey;                      // +0x24
};

// uiGameShopUnlockablesAsset_s: the shopUnlockables asset (aid_xlsdata_pinata_shop_unlockables, installed as
// content/xlsdata/<name>.csv, the columns tag, "trigger 1" to "trigger 8" and sortKey), the data assetManOpen gives for
// it: its records in order.
struct uiGameShopUnlockablesAsset_s {
  std::vector<uiGameShopUnlockablesRecord_s> records;
};

// uiGameShopUnlockablesRow_s: a table row (48 bytes): its record, and the trigger lists it still waits on (bit n for
// list n, 0 once unlocked).
struct uiGameShopUnlockablesRow_s {
  uint32_t unknown_00;                    // +0x00 cleared
  uiGameShopUnlockablesRecord_s record;   // +0x04
  uint32_t waiting;                       // +0x2C
};

// uiGameShopUnlockablesTableInst_s: a loaded shopUnlockables table (8 bytes, glMemAlloc).
struct uiGameShopUnlockablesTableInst_s {
  uint32_t count;                         // +0x00
  Ptr<uiGameShopUnlockablesRow_s> rows;   // +0x04 [count]
};

// uiGameShopUnlockablesTableNode_s: a node of the manager's list of loaded tables (12 bytes, glMemAlloc). The first
// node's previous link is the manager's own head (uiGameShopUnlockablesManagerInst_s.tables).
struct uiGameShopUnlockablesTableNode_s {
  ds::dsLinkedListNode_s link;                    // +0x00
  Ptr<uiGameShopUnlockablesTableInst_s> table;    // +0x08
};

// uiGameShopUnlockablesTriggerList_s: a trigger list (24 bytes, glMemAlloc): its bit (1 to 8), then the rows waiting
// on it (Ptr<uiGameShopUnlockablesRow_s> blocks), sorted by their tags.
struct uiGameShopUnlockablesTriggerList_s {
  uint32_t bit;       // +0x00
  ds::dsList2_s list; // +0x04
};

// uiGameShopUnlockablesLookup_s: where a tag class's entries start in the sorted unlocked list (-1 for none) and how
// many there are.
struct uiGameShopUnlockablesLookup_s {
  uint32_t start;  // +0x00
  uint32_t count;  // +0x04
};

// The row groups (1 to 22) each keep a list of the tags their rows unlock.
inline constexpr int32_t kUnlockablesGroupFirst = 1;
inline constexpr int32_t kUnlockablesGroupEnd = 23;
inline constexpr uint32_t kUnlockablesGroups = 22;

// uiGameShopUnlockablesManagerInst_s: a profile's shop unlockables (836 bytes, glMemAlloc; profileInst_s.unlockables).
struct uiGameShopUnlockablesManagerInst_s {
  ds::dsLinkedListNode_s tables;                                    // +0x000 the head of the loaded tables' nodes (its next)
  ds::dsList2_s unlocked;                                           // +0x008 uiGameShopUnlockedEntry_s, sorted by sortKey
  Ptr<Ptr<uiGameShopUnlockablesTriggerList_s>> triggers;            // +0x01C [kTriggerLists]
  int32_t loaded;                                                   // +0x020 set once a load from the save cleared the lists
  uiGameShopUnlockablesLookup_s lookup[kShopTagClasses];            // +0x024
  ds::dsList2_s groups[kUnlockablesGroups];                         // +0x18C int32_t tags, groups 1 to 22
};

// The manager's messages (uiGameShopUnlockablesManagerInstMessageHandler): 482 a game event
// (support::supportPinataMsgGameEvent_s), 664 whether a tag is unlocked (answered at +8), 683 a tag seen.
inline constexpr uint32_t kShopMsgGameEvent = 482;
inline constexpr uint32_t kShopMsgIsTagUnlocked = 664;
inline constexpr uint32_t kShopMsgTagSeen = 683;

// uiGameShopUnlockablesMsgTag_s: messages 664 and 683 (12 bytes): the tag, and the answer to 664.
struct uiGameShopUnlockablesMsgTag_s {
  obj::objMsg_s head;  // +0x00
  int32_t tag;         // +0x04
  uint32_t answer;     // +0x08
};

// The callbacks the unlockables tables and trigger lists are given. The original never calls through them: the
// compiler folded in the only ones passed (meNewRowCallback and meItemUnlockedCallback).
using uiGameShopUnlockablesRowCallback = void (*)(uiGameShopUnlockablesManagerInst_s* manager, uiGameShopUnlockablesRow_s* row);
using uiGameShopUnlockablesItemCallback = void (*)(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag, uint32_t triggers, uint32_t sortKey);

static_assert(sizeof(uiGameShopCalloutParams_s) == 44 && sizeof(uiGameShopHunterLevel_s) == 20 && sizeof(uiGameShopHunterService_s) == 508);
static_assert(sizeof(uiGameShopHunterParams_s) == 1144 && sizeof(uiGameShopPetShopParams_s) == 3456);
static_assert(sizeof(uiGameShopTinkerTicket_s) == 440 && sizeof(uiGameShopTinkerParams_s) == 1320);
static_assert(offsetof(uiGameShopHunterService_s, levels) == 288 && offsetof(uiGameShopTinkerTicket_s, appearance) == 260 && offsetof(uiGameShopTinkerTicket_s, name) == 388);
static_assert(sizeof(uiGameShopPricing_s) == 24);
static_assert(sizeof(uiGameShopUnlockableSaved_s) == 40 && sizeof(uiGameShopUnlockablesRecord_s) == 40 && sizeof(uiGameShopUnlockablesRow_s) == 48);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiGameShopUnlockedEntry_s) == 36 && sizeof(uiGameShopUnlockablesTableInst_s) == 8 && sizeof(uiGameShopUnlockablesTableNode_s) == 12);
static_assert(sizeof(uiGameShopUnlockablesTriggerList_s) == 24 && sizeof(uiGameShopUnlockablesMsgTag_s) == 12);
static_assert(sizeof(uiGameShopUnlockablesManagerInst_s) == 836 && offsetof(uiGameShopUnlockablesManagerInst_s, lookup) == 36 && offsetof(uiGameShopUnlockablesManagerInst_s, groups) == 396);
#endif

}  // namespace detip::native::ui
