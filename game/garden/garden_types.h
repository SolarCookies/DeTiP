#pragma once

// garden, native (stage 2): the garden's structures (stage 1 game/garden, which reaches most of them by offset; names
// from the beta PDB's gardenMainWorkspace_s and its members, offsets the retail ones stage 1 uses). The garden budget
// is a global of its own (the guest's at 0x83A5A8A8), not part of the garden.
//
// Same field order as the guest, little endian, every guest address a Ptr, so in 32 bit pointer mode the sizes and
// offsets are the guest's (checked at the end).

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/garden/garden_feature_types.h"
#include "game/marker/marker_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

// The garden's tables with a slot a tag or a species are sized by the tag registry when they are made (tags::End(),
// tags::SpeciesCount(); docs/native_tags.md 3.3). The guest kept them as fixed arrays inside the garden's structures, of
// 2,260 tags and of 166 species (tags 3 to 168, a species being tag - 3); the 32 bit layout checks below take those
// bytes off the guest's offsets.
inline constexpr uint32_t kGuestTagSlots = 2260;
inline constexpr uint32_t kGuestSpeciesSlots = 166;

// gardenSpeciesFlags_s (native only): the bouncer board's three flags a species, by species index (tags::SpeciesOf):
// whether it may be unlocked, whether it is, and whether it is allowed in (the "bouncerBoardFlag" bools a save keeps).
// The allowed flags a save names by key are read into their species; those of a key the registry lacks (its mod is
// missing) are kept as they were and written back (docs/native_tags.md 3.5).
struct gardenSpeciesFlags_s {
  std::vector<uint32_t> unlockable;
  std::vector<uint32_t> unlocked;
  std::vector<uint32_t> allowed;
  std::vector<std::pair<std::string, uint32_t>> keptAllowed;
};

// gardenTagTableCache_s (native only): how many of each tag the garden holds, by tag id.
struct gardenTagTableCache_s {
  std::vector<int32_t> counts;
};

// The garden feature structures (gardenFeatureInst_s and the asset's records) are in garden_feature_types.h.

// gardenPerimeterStone_s: a stone of the perimeter, linked in one of its four edge lists (12 bytes).
struct gardenPerimeterStone_s {
  ds::dsLinkedListNode_s node;       // +0x00 the sentinel or the stone before, the stone after
  Ptr<avatar::avatarInst_s> avatar;  // +0x08
};

// gardenPerimeterNumStones_s: the stone counts of the three perimeter sizes. Also the native record of the
// perimeterStones asset (aid_misc_pinata_garden_perimeterstones, its json's counts), which the perimeter copies.
struct gardenPerimeterNumStones_s {
  int32_t stones[3];
};

// gardenWidthLevel_s: a width threshold asset (aid_misc_pinata_garden_widthlevel0 to 3, the json's width), the data
// assetManOpen gives for it.
struct gardenWidthLevel_s {
  int32_t width;
};

// The perimeter's modes: 0 settled (actors moved out of its way), 1 the stones thrown to a new size, 2 the stones
// raised, 3 the stones dropped and taken away.
inline constexpr int32_t kPerimeterModeSettled = 0;
inline constexpr int32_t kPerimeterModeResize = 1;
inline constexpr int32_t kPerimeterModeRaise = 2;
inline constexpr int32_t kPerimeterModeDrop = 3;

// gardenPerimeterWorkspace_s: the garden's perimeter of stones (84 bytes): four edge lists behind their sentinels, the
// stones an edge has and had, their spacing, the mode, the stones still moving, the music values kept for mode 3, the
// stone counts of the three sizes and the four widthLevel thresholds.
struct gardenPerimeterWorkspace_s {
  ds::dsLinkedListNode_s topSentinel;     // +0x00
  ds::dsLinkedListNode_s bottomSentinel;  // +0x08
  ds::dsLinkedListNode_s leftSentinel;    // +0x10
  ds::dsLinkedListNode_s rightSentinel;   // +0x18
  int32_t numEdgeStones;                  // +0x20
  int32_t prevNumEdgeStones;              // +0x24
  float prevStoneSpacing;                 // +0x28
  float stoneSpacing;                     // +0x2C
  int32_t mode;                           // +0x30
  int32_t wantedMode;                     // +0x34 1 at one of the three sizes, 3 past the third threshold
  int32_t numStonesWorking;               // +0x38 the time before the mode moves on
  float prevCloudCover;                   // +0x3C
  float prevPrecipitationLevel;           // +0x40
  gardenPerimeterNumStones_s numStones;   // +0x44
  Ptr<int32_t> widthThresholds;           // +0x50 four lengths, by size
};

// gardenPerimeterBoxPosition_s: a place around the perimeter box (36 bytes): its centre and the two ends of its piece
// of the perimeter (the beta's gardenPerimeterBox_s, saved as centre, min and max).
struct gardenPerimeterBoxPosition_s {
  ml::mlVec centre;  // +0x00
  ml::mlVec start;   // +0x0C
  ml::mlVec end;     // +0x18
};

// gardenPerimeterBoxWorkspace_s: the places around the perimeter box (8 bytes).
struct gardenPerimeterBoxWorkspace_s {
  int32_t count;
  Ptr<gardenPerimeterBoxPosition_s> positions;
};

// gardenHubMarker_s: a way point hub marker (marker type 21): the spawn point the entry point's mask is indexed by,
// its kind (1 a flying spot, 2 a climbing spot) and the entry type it is kept for (0 for any).
using gardenHubMarker_s = marker::marker_PinataSpawn_Structure_s;

// gardenWayPointHub_s: a hub of way point markers (32 bytes, gardenWayPointHub_Serialise).
struct gardenWayPointHub_s {
  Ptr<gardenHubMarker_s> markerUnit;  // +0x00 the hub's marker
  int32_t inUse;                      // +0x04 the markers taken
  ds::dsList2_s usedByUniqueIdList;   // +0x08 the taken markers, a halfword each
  uint32_t inUseType;                 // +0x1C who took the hub last
};

// gardenWayPointWorkspace_s: the hubs (8 bytes).
struct gardenWayPointWorkspace_s {
  int32_t hubCount;
  Ptr<gardenWayPointHub_s> hubList;
};

// The bytes of the garden's name (gardenNameWorkspace_s).
inline constexpr uint32_t kGardenNameSize = 32;

// gardenBouncerBoardWorkspace_s: the bouncer board and the species flags (1996 bytes on the guest, where the three flag
// arrays of 166 words followed the board at +0x004, +0x29C and +0x534; natively they are a side table sized at the
// garden's making, gardenBouncerBoardFlags in garden.h).
struct gardenBouncerBoardWorkspace_s {
  Ptr<avatar::avatarInst_s> board;       // +0x000 the budget's avatar
  Ptr<gardenSpeciesFlags_s> species;     // native only: the flags, made on first use and freed with the garden
};

// gardenHarvestMenuWorkspace_s: five "ignored" flags a save keeps, which retail uses as the synced global effects' on
// flags, in the order of the synced effect table.
inline constexpr uint32_t kSyncedEffectCount = 5;
struct gardenHarvestMenuWorkspace_s {
  uint32_t ignored[kSyncedEffectCount];
};

// gardenObstacleWorkspace_s: the obstacles the scene's markers placed (24 bytes).
struct gardenObstacleWorkspace_s {
  int32_t initialised;
  ds::dsList2_s obstacleList;  // Ptr<avatar::avatarInst_s> blocks
};

// gardenHiddenItemsItem_s: a hidden item (16 bytes, gardenHiddenItemsItem_Serialise): its position and whether it is
// still hidden.
struct gardenHiddenItemsItem_s {
  ml::mlVec pos;
  uint32_t hidden;
};

// gardenHiddenItemsWorkspace_s: the items hidden in the ground (192 bytes, at +0x8E8 of the garden).
inline constexpr uint32_t kHiddenItemsChances = 8;
inline constexpr uint32_t kHiddenItemsDigSoundSize = 128;
struct gardenHiddenItemsWorkspace_s {
  float searchRadius;                        // +0x00 how far from the centre items lie
  int32_t batchSize;                         // +0x04 items in a batch
  int32_t numItems;                          // +0x08 the items still hidden
  Ptr<gardenHiddenItemsItem_s> items;        // +0x0C batchSize of them
  float itemRadius;                          // +0x10 the edge margin, and the clear ground an item needs
  float chances[kHiddenItemsChances];        // +0x14 rising: three cash amounts, then four booty tags, then one more
  uint32_t cashAmount[3];                    // +0x34 small, medium and large
  char digSound[kHiddenItemsDigSoundSize];   // +0x40 the dig sound's cue name
};

// The name other native modules gave the hidden items workspace.
using gardenHiddenItems_s = gardenHiddenItemsWorkspace_s;

// gardenMateRecord_s (name proposed): one cell of the paving grid (16 bytes): the paving piece laid there, which a
// save keeps as the cell's kept mate pinata record: its flags (bit 0 kept, bit 1 to be made again), its cell, tag,
// disco variant, hit points and yaw in quarter turns.
struct gardenMateRecord_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00 the piece (saved as null; a kept pinata is made again on reading)
  uint8_t flags;                     // +0x04
  uint8_t x;                         // +0x05
  uint8_t z;                         // +0x06
  uint8_t unused_07;
  int32_t tag;                       // +0x08
  uint8_t discoVariant;              // +0x0C
  uint8_t hitPoints;                 // +0x0D
  uint8_t yaw;                       // +0x0E
  uint8_t unused_0F;
};

inline constexpr uint8_t kMateRecordKept = 1;
inline constexpr uint8_t kMateRecordRemake = 2;

// gardenPavingWorkspace_s: the 32 by 32 paving grid (cell column * 32 + row), the counted pieces in each column and
// row, and the turntables (16644 bytes, all cleared together).
inline constexpr int32_t kPavingCells = 32;
struct gardenPavingWorkspace_s {
  gardenMateRecord_s grid[kPavingCells * kPavingCells];  // +0x0000
  uint32_t columnCounts[kPavingCells];                   // +0x4000
  uint32_t rowCounts[kPavingCells];                      // +0x4080
  int32_t numTurntables;                                 // +0x4100
};

// gardenGlobalEffectsUnit_s: one global effect (8 bytes): how many hold it, and its value.
struct gardenGlobalEffectsUnit_s {
  int32_t refCount;
  float value;
};

// gardenGlobalEffectsWorkspace_s: the ten global effects ("types" in a save; 80 bytes). Units 1 to 9 take their
// values from gardenGlobalEffectsTable.
inline constexpr uint32_t kGlobalEffectUnits = 10;
struct gardenGlobalEffectsWorkspace_s {
  gardenGlobalEffectsUnit_s types[kGlobalEffectUnits];
};

// gardenFence_s: the garden's fence (scenePinataFenceWorkspace_s in the beta, 16 bytes): the garden, its panels, its
// posts and its gates.
struct gardenFence_s {
  Ptr<gardenMain_s> garden;                                 // +0x00
  Ptr<scene::scenePinataFencePanels_s> panels;              // +0x04
  Ptr<scene::scenePinataFencePosts_s> posts;                // +0x08
  Ptr<scene::scenePinataFenceGatesWorkspace_s> gates;       // +0x0C
};

// gardenButterflyEvolve_s: an entry of a butterfly evolve table (the json's evolutions[i]): the requirement table the
// garden opens for it and the species tag.
struct gardenButterflyEvolve_s {
  uint8_t requirement[8];  // an aid, the eight bytes native modules keep
  int32_t tag;
};

// gardenButterflyEvolveTable_s: a butterfly evolve table asset (aid_misc_pinata_actor_animal_butterflyevolve_table and
// _justforfun), the data assetManOpen gives for it: an entry an evolve option, from evolve type 5.
struct gardenButterflyEvolveTable_s {
  std::vector<gardenButterflyEvolve_s> evolutions;
};

// The butterfly evolve tables: the table asset, then the nine tables it names.
inline constexpr uint32_t kButterflyTables = 9;
struct gardenButterflyTables_s {
  Ptr<const gardenButterflyEvolveTable_s> table;
  Ptr<const void> tables[kButterflyTables];
};

// gardenShopUnit_s (name proposed): one of the garden's shops (40 bytes): its items, the budget entry it was given,
// its flags, its price scale and the pricing asset's sell scale, and a last word set to -1.
inline constexpr uint32_t kGardenShops = 12;
inline constexpr uint32_t kGardenPricedShops = 9;
struct gardenShopUnit_s {
  ds::dsList2_s items;    // +0x00
  int32_t budgetEntry;    // +0x14 -1 for none
  uint32_t flags;         // +0x18
  float rate;             // +0x1C
  float sellRate;         // +0x20 from shopPricing<shop> (+20)
  int32_t unknown_24;     // +0x24 -1 after the shop's init
};

// gardenMainWorkspace_s: the garden (29024 bytes on the guest). The parts named by the pending accessors of other
// modules are noted with those accessors' names.
struct gardenMain_s {
  Ptr<app::appScene_s> scene;               // +0x0000
  int32_t gardenWidth;                      // +0x0004 the garden's size
  int32_t gardenHalfWidth;                  // +0x0008
  float gardenArea;                         // +0x000C
  int32_t cursorLimitWidth;                 // +0x0010 gardenMainSetParameters' height
  int32_t cursorLimitHalfWidth;             // +0x0014
  int32_t perimeterFixedWidth;              // +0x0018 gardenMainSetParameters' depth
  int32_t perimeterFixedHalfWidth;          // +0x001C
  int32_t gardenMaxWidth;                   // +0x0020
  int32_t gardenMaxHalfWidth;               // +0x0024
  int32_t prevGardenWidth;                  // +0x0028
  int32_t prevGardenHalfWidth;              // +0x002C
  int32_t forestHalfWidth;                  // +0x0030
  int32_t cachedGardenValue;                // +0x0034 -1 until worked out
  uint32_t cachedGardenValueTick;           // +0x0038
  int32_t bgReset;                          // +0x003C set: the A* confined area is made again on a resize
  int32_t gardenWidthReset;                 // +0x0040 also read as the way points being busy
  int32_t activeForSave;                    // +0x0044
  uint8_t timeSplineAid[8];                 // +0x0048 the clock's curve
  int32_t haveDiggableSurface;              // +0x0050
  int32_t unlockStuff;                      // +0x0054
  int32_t unlockBasics;                     // +0x0058
  int32_t haveTables;                       // +0x005C
  int32_t growthAnims;                      // +0x0060
  float timeStart;                          // +0x0064 the time of day the clock starts at, in seconds
  gardenPerimeterWorkspace_s perimeter;     // +0x0068
  gardenPerimeterBoxWorkspace_s perimeterBoxes;  // +0x00BC
  gardenWayPointWorkspace_s wayPoints;      // +0x00C4
  char name[kGardenNameSize];               // +0x00CC gardenNameWorkspace_s, the start marker's name
  Ptr<avatar::avatarInst_s> totemPole;      // +0x00EC gardenTotemPoleWorkspace_s
  gardenBouncerBoardWorkspace_s bouncerBoard;    // +0x00F0
  gardenHarvestMenuWorkspace_s harvestMenu;      // +0x08BC
  gardenObstacleWorkspace_s obstacle;            // +0x08D0
  gardenHiddenItemsWorkspace_s hiddenItems;      // +0x08E8
  gardenPavingWorkspace_s paving;                // +0x09A8
  gardenGlobalEffectsWorkspace_s globalEffects;  // +0x4AAC
  Ptr<gardenFence_s> fence;                      // +0x4AFC
  Ptr<scene::scenePinataTriggerWorkspace_s> trigger;  // +0x4B00
  Ptr<pinata::pinataClockState_s> time;          // +0x4B04 supportPinataTimeWorkspace_s
  Ptr<support::supportPinataLabelWorkspace_s> label;      // +0x4B08
  Ptr<support::supportPinataLabelWorkspace_s> mainLabel;  // +0x4B0C a sub garden's, the main garden's labels
  Ptr<generator2::generator2Generator_s> gen;    // +0x4B10
  Ptr<scene::sceneControlObjInst_s> stork;       // +0x4B14 the stork controller
  Ptr<scene::sceneControlObjInst_s> seedos;      // +0x4B18
  entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s dastardos;  // +0x4B1C
  entity::entitySceneControlPinataRuffianLists_s ruffians;         // +0x4BA8
  Ptr<scene::sceneControlObjInst_s> dedos;       // +0x4BC4
  Ptr<void> challenges;                          // +0x4BC8 the challenges' runtime
  Ptr<scene::sceneControlObjInst_s> helpers;     // +0x4BCC
  Ptr<scene::sceneControlObjInst_s> doctor;      // +0x4BD0
  Ptr<scene::sceneControlObjInst_s> builder;     // +0x4BD4
  Ptr<scene::sceneControlObjInst_s> tinker;      // +0x4BD8
  Ptr<scene::sceneControlObjInst_s> hunter;      // +0x4BDC
  Ptr<scene::sceneControlObjInst_s> store;       // +0x4BE0
  gardenButterflyTables_s butterfly;             // +0x4BE4
  gardenShopUnit_s shops[kGardenShops];          // +0x4C0C
  int32_t shopBorder;                            // +0x4DEC the shop border's XUI handle id, -1 for none
  int32_t shopMenu;                              // +0x4DF0 the shop's XUI scene's handle id, -1 for none
  Ptr<avatar::avatarInst_s> menuTarget;          // +0x4DF4 the avatar the cursor held before the shop
  uint32_t uiSceneHandle;                        // +0x4DF8 the name border's handle, or the mate game's scene
  float playedSecs;                              // +0x4DFC
  Ptr<gardenTagTableCache_s> tagTableCache;      // +0x4E00 how many of each tag the garden holds (the guest's 2,260 words;
                                                 // natively sized tags::End(), gardenMainTagTableCache in garden.h)
  int32_t tagTableCacheDirtyFlag;                // +0x7150
  uint32_t tagTableCacheTimeUntilNextUpdate;     // +0x7154 the scene tick of the next recount
  Ptr<ds::dsList2_s> pendingCrates;              // +0x7158 gardenPendingCrate_s blocks
  uint8_t unknown_715C[4];                       // +0x715C
};

// gardenPendingCrate_s (name proposed): a crate on its way to the garden (12 bytes): its game id and the tag it holds.
struct gardenPendingCrate_s {
  obj::gameIdComplete_s id;  // +0x00
  int32_t tag;               // +0x08
};

// gardenBudgetCost_s: a class's entry of the budget costs table (the json's classes[i]): its count limit, the cost
// each adds and the memory each takes (both scaled by 1024 once loaded).
inline constexpr uint32_t kBudgetClasses = 45;
struct gardenBudgetCost_s {
  uint32_t limit;
  uint32_t cost;
  uint32_t memory;
};

// gardenBudgetCostTable_s: the budget costs table (aid_misc_pinata_garden_tagclassbudgetdata, tagclassbudgetdata), the
// data assetManOpen gives for it: an entry a class, kBudgetClasses of them at least.
struct gardenBudgetCostTable_s {
  std::vector<gardenBudgetCost_s> classes;
};

// gardenBudgetData_s: the budget asset (aid_misc_pinata_garden_budgetdata, tagbudgetdata), the data assetManOpen gives
// for it: a cost word a tag (the json's costs), one for every base tag at least (tags::kBaseEnd).
struct gardenBudgetData_s {
  std::vector<uint32_t> costs;
};

// gardenHiddenItemsParams_s: the hidden items asset (aid_misc_pinata_garden_hiddenitems, gardenHiddenItemsParams), the
// data assetManOpen gives for it: the batch size, the item radius, the eight chances, the three cash amounts and the dig
// sound's cue name (the json's fields of the same names).
struct gardenHiddenItemsParams_s {
  int32_t batchSize;
  float itemRadius;
  float chances[kHiddenItemsChances];
  uint32_t cashAmount[3];
  std::string digSound;
};

// gardenBudgetException_s: a scene's budget exception (8 bytes): the tag the budget lets through there (1 for none),
// then its value.
inline constexpr uint32_t kBudgetSceneIds = 49;
struct gardenBudgetException_s {
  int32_t tag;
  uint32_t value;
};

// gardenBudgetWorkspace_s: the garden budget (28144 bytes; the guest's at 0x83A5A8A8): the memory and cost totals, the
// budget and costs assets, each tag's count and memory, each class's count, the special tag counters, the last tag let
// through and the last refusal, the scene exceptions, and the occupancy levels.
struct gardenBudgetWorkspace_s {
  uint32_t totalPhysical;                    // +0x0000 the memory the tags take
  uint32_t totalVirtual;                     // +0x0004
  uint32_t totalCosts;                       // +0x0008 the costs table's total
  uint32_t totalTagCost;                     // +0x000C the budget asset's cost of the tags
  uint32_t memoryOver;                       // +0x0010 the memory over the 64 MB mark
  uint8_t unknown_14[12];                    // +0x0014
  uint32_t memoryLimit;                      // +0x0020 from the memory settings
  uint32_t memoryInUse;                      // +0x0024
  uint32_t audioInUse;                       // +0x0028
  uint8_t unknown_2C[24];                    // +0x002C
  Ptr<gardenBudgetData_s> budgetData;        // +0x0044 the budget asset
  // +0x0048 to +0x6A37 on the guest: tagCounts, tagPhysical (the memory a tag's stats asset takes) and tagVirtual, a
  // word a tag each. Natively they are sized tags::End() in the budget module (budget::PerTag()).
  Ptr<gardenBudgetCostTable_s> costs;       // +0x6A38 the costs table, by class
  uint32_t typeCounts[kBudgetClasses];       // +0x6A3C
  uint32_t typeTagCounts[kBudgetClasses];    // +0x6AF0 the different tags of each class
  uint32_t tagLimitUnits;                    // +0x6BA4
  uint32_t gateCount;                        // +0x6BA8
  uint32_t tag757Count;                      // +0x6BAC
  uint32_t lampTagCount;                     // +0x6BB0
  uint32_t tag767Count;                      // +0x6BB4
  uint32_t tag2221Count;                     // +0x6BB8
  uint32_t tag798Count;                      // +0x6BBC
  uint32_t limitedCount;                     // +0x6BC0 class 43 in the main garden
  uint32_t countedCount;                     // +0x6BC4 the other counted classes in the main garden
  uint32_t totalTagCount;                    // +0x6BC8
  uint32_t acceptedTag;                      // +0x6BCC
  uint32_t acceptedClass;                    // +0x6BD0
  gardenBudgetException_s exceptions[kBudgetSceneIds];  // +0x6BD4 by scene id
  int32_t budgetOff;                         // +0x6D5C 1 turns the whole budget off
  uint32_t refusedTag;                       // +0x6D60
  uint32_t refusedType;                      // +0x6D64
  uint32_t refusedMessage;                   // +0x6D68
  uint32_t occupancyDirty;                   // +0x6D6C
  float occupancyCost;                       // +0x6D70
  float occupancyCosts;                      // +0x6D74
  float occupancyMemory;                     // +0x6D78
  float occupancyLevel;                      // +0x6D7C the highest, held under 0.995
  uint32_t occupancyKind;                    // +0x6D80 which one it is
  float occupancyScale;                      // +0x6D84 the scale of a tag's share
  uint8_t unknown_6D88[96];                  // +0x6D88
  uint32_t unknown_6DE8;                     // +0x6DE8 cleared by the construct
  uint8_t unknown_6DEC[4];                   // +0x6DEC
};

// The name other native modules gave the budget workspace.
using gardenBudget_s = gardenBudgetWorkspace_s;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(gardenPerimeterStone_s) == 12);
static_assert(sizeof(gardenPerimeterWorkspace_s) == 84 && offsetof(gardenPerimeterWorkspace_s, numStones) == 68);
static_assert(sizeof(gardenPerimeterBoxPosition_s) == 36 && sizeof(gardenWayPointHub_s) == 32);
static_assert(sizeof(gardenBouncerBoardWorkspace_s) == 1996 - 3 * kGuestSpeciesSlots * 4 + 4 && sizeof(gardenObstacleWorkspace_s) == 24 && sizeof(gardenHiddenItemsWorkspace_s) == 192);
static_assert(sizeof(gardenMateRecord_s) == 16 && sizeof(gardenPavingWorkspace_s) == 16644 && sizeof(gardenGlobalEffectsWorkspace_s) == 80);
static_assert(sizeof(gardenFence_s) == 16 && sizeof(gardenButterflyTables_s) == 40 && sizeof(gardenShopUnit_s) == 40);
// The bytes moved out of the garden: the bouncer board's three flag arrays (less the side table's pointer), then the tag
// table cache (less its pointer).
constexpr uint32_t kMovedBoardBytes = 3 * kGuestSpeciesSlots * 4 - 4;
constexpr uint32_t kMovedGardenBytes = kMovedBoardBytes + kGuestTagSlots * 4 - 4;
constexpr uint32_t kMovedBudgetBytes = 3 * kGuestTagSlots * 4;
static_assert(offsetof(gardenMain_s, perimeter) == 104 && offsetof(gardenMain_s, perimeterBoxes) == 188 && offsetof(gardenMain_s, wayPoints) == 196);
static_assert(offsetof(gardenMain_s, name) == 204 && offsetof(gardenMain_s, totemPole) == 236 && offsetof(gardenMain_s, bouncerBoard) == 240);
static_assert(offsetof(gardenMain_s, harvestMenu) == 2236 - kMovedBoardBytes && offsetof(gardenMain_s, obstacle) == 2256 - kMovedBoardBytes && offsetof(gardenMain_s, hiddenItems) == 2280 - kMovedBoardBytes);
static_assert(offsetof(gardenMain_s, paving) == 2472 - kMovedBoardBytes && offsetof(gardenMain_s, globalEffects) == 19116 - kMovedBoardBytes && offsetof(gardenMain_s, fence) == 19196 - kMovedBoardBytes);
static_assert(offsetof(gardenMain_s, gen) == 19216 - kMovedBoardBytes && offsetof(gardenMain_s, dastardos) == 19228 - kMovedBoardBytes && offsetof(gardenMain_s, ruffians) == 19368 - kMovedBoardBytes);
static_assert(offsetof(gardenMain_s, dedos) == 19396 - kMovedBoardBytes && offsetof(gardenMain_s, store) == 19424 - kMovedBoardBytes && offsetof(gardenMain_s, butterfly) == 19428 - kMovedBoardBytes);
static_assert(offsetof(gardenMain_s, shops) == 19468 - kMovedBoardBytes && offsetof(gardenMain_s, shopBorder) == 19948 - kMovedBoardBytes && offsetof(gardenMain_s, uiSceneHandle) == 19960 - kMovedBoardBytes);
static_assert(offsetof(gardenMain_s, tagTableCache) == 19968 - kMovedBoardBytes && offsetof(gardenMain_s, tagTableCacheDirtyFlag) == 29008 - kMovedGardenBytes && offsetof(gardenMain_s, pendingCrates) == 29016 - kMovedGardenBytes);
static_assert(sizeof(gardenMain_s) == 29024 - kMovedGardenBytes && sizeof(gardenPendingCrate_s) == 12);
static_assert(offsetof(gardenBudgetWorkspace_s, budgetData) == 68 && offsetof(gardenBudgetWorkspace_s, costs) == 27192 - kMovedBudgetBytes);
static_assert(offsetof(gardenBudgetWorkspace_s, tagLimitUnits) == 27556 - kMovedBudgetBytes && offsetof(gardenBudgetWorkspace_s, exceptions) == 27604 - kMovedBudgetBytes && offsetof(gardenBudgetWorkspace_s, budgetOff) == 27996 - kMovedBudgetBytes);
static_assert(offsetof(gardenBudgetWorkspace_s, occupancyDirty) == 28012 - kMovedBudgetBytes && offsetof(gardenBudgetWorkspace_s, occupancyScale) == 28036 - kMovedBudgetBytes && sizeof(gardenBudgetWorkspace_s) == 28144 - kMovedBudgetBytes);
#endif

}  // namespace detip::native::garden
