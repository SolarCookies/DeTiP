#pragma once

// table, native (stage 2): the structures of stage 1 game/table/table_types.h on host data: the game's data tables
// (the pinata animation, joint effect, break count, interrupt method and strategy weight tables the scenes look things
// up in).
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr
// (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The asset pointers
// are the data of open assets.

#include <cstdint>
#include <string>
#include <vector>

#include "game/asset/asset_misc_types.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::table {

// assetIdArray_s: the asset id array assetIdArrayAllocX makes (game/asset/asset_types.h), a list of 87 byte aid strings
// and a 64 bit keyed tree over them. The table inits free it inline (AssetIdArrayFree).
using assetIdArray_s = asset::assetIdArray_s;

// The bytes of an aid string, a block of assetIdArray_s.aidList.
inline constexpr uint32_t kAidStringSize = 87;

// The bytes of an aid's text buffer (gameAssetRefGetAidString), and of an assetId_s.
inline constexpr uint32_t kAidTextSize = 128;
inline constexpr uint32_t kAidSize = 8;

// tableEntry_s: what the table lists hold, a supportPinataTag_e and its row of data in its own allocation.
struct tableEntry_s {
  int32_t tag;        // supportPinataTag_e, the sort and search key
  Ptr<uint8_t> data;  // the row
};

// The animation names a table's columns are labelled with.
inline constexpr uint32_t kAnimLabelSize = 32;

// tableAnimPerches_s: per pinata tag, a value for each of the 10 animations.
struct tableAnimPerches_s {
  int32_t numAnimations;    // 10
  Ptr<ds::dsList2_s> list;  // of tableEntry_s, data of numAnimations words
  Ptr<char> animLabels;     // numAnimations names of kAnimLabelSize bytes
};

// tableAnimWeights_s: per pinata tag, a 16 byte weight for each of the 10 animations (a tableAnimWeight_s).
struct tableAnimWeights_s {
  int32_t numAnimations;   // 10
  Ptr<ds::dsList_s> list;  // of tableEntry_s, data of numAnimations weights
  Ptr<char> animLabels;
};

// The size of one animation weight of tableAnimWeights_s.
inline constexpr uint32_t kAnimWeightSize = 16;

// tableBreakCount_s: per pinata tag, the break attempts for each impact type. Its list holds 44 byte blocks: the tag,
// then 10 words inline.
struct tableBreakCount_s {
  uint32_t numEntries;     // always 0 in the retail build
  Ptr<ds::dsList_s> list;
};

// tableJointEffects_s: per pinata tag, the enabled joint effects for each of the 15 animations.
struct tableJointEffects_s {
  int32_t numAnimations;  // 15
  ds::dsList2_s list;     // of tableEntry_s, data of numAnimations dbSkeletonEffect_e masks
  Ptr<char> animLabels;
};

// tableStrategyWeights_s: per pinata tag, a 16 bit weight for each strategy.
struct tableStrategyWeights_s {
  uint32_t numStrategies;
  ds::dsList2_s list;  // of tableEntry_s, data of numStrategies uint16_t
};

// The animal impact table: the spade pokes an angry wild animal takes by its aggression level (1 to 10), and for a hit
// of each strength (1 to 6) on an animal of each logical size (1 to 10), at entry strength * 10 + size - 11, its
// chances of making the animal dizzy, angry or the third reaction, and an injured value.
inline constexpr uint32_t kAnimalImpactPokes = 10;
inline constexpr uint32_t kAnimalImpactStrengths = 6;
inline constexpr uint32_t kAnimalImpactSizes = 10;
inline constexpr uint32_t kAnimalImpactEntries = kAnimalImpactStrengths * kAnimalImpactSizes;

// The word each of the table's four parts started with in the console's asset, which the table keeps.
inline constexpr uint32_t kAnimalImpactPartMark = 0x12341234;

// The chances of a hit's reactions (0 to 1).
struct tableAnimalImpactChances_s {
  float dizzy;
  float angry;
  float third;
};

// tableAnimalImpact_s: the animal impact table the scene keeps (tableMainWorkspace_s.animalImpact), copied from its
// asset in four parts as on the console, each after its part mark (tableAnimalImpactPoke_s, the normal and angry
// tableAnimalImpactTable_s, tableAnimalImpactInjured_s).
struct tableAnimalImpact_s {
  uint32_t pokeMark;                                      // +0x000 kAnimalImpactPartMark
  uint32_t pokes[kAnimalImpactPokes];                     // +0x004 by aggression level - 1
  uint32_t normalMark;                                    // +0x02C
  tableAnimalImpactChances_s normal[kAnimalImpactEntries];  // +0x030 a hit on a calm animal
  uint32_t angryMark;                                     // +0x300
  tableAnimalImpactChances_s angry[kAnimalImpactEntries];   // +0x304 a hit on an angry one
  uint32_t injuredMark;                                   // +0x5D4
  int32_t injured[kAnimalImpactEntries];                  // +0x5D8
};

// ---------------------------------------------------------------------------------------------------------------------
// The table assets (type xlsdata, installed as content/xlsdata/<name>.csv; docs/native_install.md 10.4): the records the
// xlsdata loader fills from the sheets by column name and gives as the assets' data, which the table inits read.
// ---------------------------------------------------------------------------------------------------------------------

// The animal impact asset (tableanimalanimalimpact, aid_xlsdata_pinata_animalimpact_*): a row per entry, placed by its
// columns strength and size, with the columns "normal dizzy", "normal angry", "normal third", the same for "angry",
// injured, and pokes (in the rows of strength 1, by size as the aggression level).
struct tableAnimalImpactEntry_s {
  tableAnimalImpactChances_s normal;
  tableAnimalImpactChances_s angry;
  int32_t injured;
};
struct tableAnimalImpactAsset_s {
  uint32_t pokes[kAnimalImpactPokes];
  tableAnimalImpactEntry_s entries[kAnimalImpactEntries];  // at strength * 10 + size - 11
};

// A row of a labelled table asset: a pinata tag (column tag) and its value under each of the table's labels, in the
// labels' order.
struct tableLabelledRow_s {
  int32_t tag;
  std::vector<int32_t> values;
};

// A labelled table asset: its labels (the sheet's columns after tag, by their names) and its rows.
struct tableLabelledAsset_s {
  std::vector<std::string> labels;
  std::vector<tableLabelledRow_s> rows;
};

// The strategy weights assets (tablestrategyweights*_multi, aid_xlsdata_pinata_strategy_*): a weight for each strategy,
// labelled by the strategy's name. A weight of -1 in a row after the first takes the first row's.
using tableStrategyWeightsAsset_s = tableLabelledAsset_s;
// The anim perches assets (tableanimperches, aid_xlsdata_pinata_animperches_*): whether each animation can perch,
// labelled by the animation's name (up to kAnimLabelSize - 1 characters).
using tableAnimPerchesAsset_s = tableLabelledAsset_s;
// The joint effects assets (tablejointeffects_multi, aid_xlsdata_pinata_jointeffects_*): each animation's effects as
// decimal digits (1000, 100, 10 and 1 for the effects 8, 4, 2 and 1), labelled by the animation's name.
using tableJointEffectsAsset_s = tableLabelledAsset_s;

// An animation's weight in the anim weights table, as its rows hold it (kAnimWeightSize bytes): how likely it is
// picked, the loops it plays (from loopsMin to loopsMax) and its kind (0 a plain weight, 2 an anim that must follow the
// last one).
struct tableAnimWeight_s {
  int32_t weight;
  int32_t loopsMin;
  int32_t loopsMax;
  int32_t kind;
};
static_assert(sizeof(tableAnimWeight_s) == kAnimWeightSize);

// The anim weights assets (tableanimweights_multi, aid_xlsdata_pinata_animweights_*): a pinata tag and a weight for each
// animation, labelled by its name; the sheet's columns "<label> weight", "<label> loops min", "<label> loops max" and
// "<label> kind".
struct tableAnimWeightsRow_s {
  int32_t tag;
  std::vector<tableAnimWeight_s> weights;
};
struct tableAnimWeightsAsset_s {
  std::vector<std::string> labels;
  std::vector<tableAnimWeightsRow_s> rows;
};

// The break value assets (tableanimalbreakvalue_multi, aid_xlsdata_pinata_breakvalue_*): the hits of each impact type
// (columns "impact 1" to "impact 10") that break the pinata of a tag.
inline constexpr uint32_t kBreakImpactTypes = 10;
struct tableBreakValuesRow_s {
  int32_t tag;
  int32_t hits[kBreakImpactTypes];
};
struct tableBreakValuesAsset_s {
  std::vector<tableBreakValuesRow_s> rows;
};

// The logical break asset (tablelogicalbreak, aid_xlsdata_pinata_break_logicalbreak): a grid of bytes, the columns
// "column 1" to "column 10" of each row, read as one flat grid: a breaker's logical size by an obstruction's break size
// (supportPinataAvatarCanBreakThroughObstruction, through scenePinataGetBreakTable). tableMainInit keeps it open.
inline constexpr uint32_t kLogicalBreakColumns = 10;
struct tableLogicalBreakRow_s {
  uint8_t cells[kLogicalBreakColumns];
};
struct tableLogicalBreakAsset_s {
  std::vector<tableLogicalBreakRow_s> rows;
};
static_assert(sizeof(tableLogicalBreakRow_s) == kLogicalBreakColumns);

// The interrupt method tables: for each table (the default animals' and the special characters' own), each strategy
// and each interrupt, what the strategy does when that interrupt comes (the handler method) and the strategy it leads
// to. Names after the beta PDB.

// How many tables, strategies and interrupts the unpacked tables hold room for.
inline constexpr int kInterruptTables = 9;
inline constexpr int kInterruptStrategies = 189;
inline constexpr int kInterruptIds = 39;  // 28 of the first group, 11 of the second

// The strategy ids of the asset's strategies: its first strategy is 1051, the next 1052 and so on.
inline constexpr uint32_t kInterruptFirstStrategyId = 1051;

// The handler methods (the beta's entityStrategyPinataAnimalInterruptHandlerMethod_e), by name in their numbers' order.
// The interrupt method asset lists exactly these, and its installed form names each definition's method by one.
inline constexpr const char* kInterruptHandlerMethodNames[] = {
    "NONE", "DefaultWhenGoalsEmpty", "DefaultAfterCurrent", "DefaultImmediate", "HandledByCurrent", "Ignored", "SelectorImmediate", "SelectorWhenGoalsEmpty", "UnderDevelopment", "NoInterrupts",
};
inline constexpr uint32_t kInterruptHandlerMethodCount = sizeof(kInterruptHandlerMethodNames) / sizeof(kInterruptHandlerMethodNames[0]);

// interruptHandlerDefinition_s: what a strategy does with one interrupt: the strategy it leads to (a strategy id) and
// its handler method (kInterruptHandlerMethodNames).
struct interruptHandlerDefinition_s {
  uint32_t defaultNextStrategy;
  int32_t handlerMethod;
};

// interruptHandlerTableRow_s: a strategy's definition for each interrupt, by the interrupt's index.
struct interruptHandlerTableRow_s {
  uint32_t currentStrategy;  // the strategy's id
  interruptHandlerDefinition_s definitions[kInterruptIds];
};

// tableInterruptMethodsDbDefinition_s: one definition as the asset gives it: the strategy it leads to as an index of
// the asset's strategyNames, and the handler method's number.
struct tableInterruptMethodsDbDefinition_s {
  uint32_t defaultNextStrategy;
  uint32_t handlerMethod;
};

// tableInterruptMethodsDb_s: the interrupt method asset (aid_interruptmethods_pinata_default, the beta's
// tableInterruptMethodsDbHeader_s, its name table and the definitions after them), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Interruptmethods). The interrupt method loader fills it from
// content/interruptmethods/<name>.json: the json's "tables" (each its "table" name), "strategies" and "interrupts"
// lists in order, and each table's definitions by strategy and interrupt name. The handler names are the game's
// (kInterruptHandlerMethodNames), so the record does not keep them. tableInterruptMethodsInit unpacks it.
struct tableInterruptMethodsDb_s {
  std::vector<std::string> tableNames;
  std::vector<std::string> strategyNames;   // the strategy ids from kInterruptFirstStrategyId in this order
  std::vector<std::string> interruptNames;  // the interrupt indices in this order
  std::vector<tableInterruptMethodsDbDefinition_s> definitions;  // by table, then strategy, then interrupt

  const tableInterruptMethodsDbDefinition_s& Definition(size_t table, size_t strategy, size_t interrupt) const {
    return definitions[(table * strategyNames.size() + strategy) * interruptNames.size() + interrupt];
  }
};

// tableInterruptMethodHandlers_s: the interrupt method tables, unpacked from their asset. The retail build drops the
// beta's name arrays: the rows follow the counts.
struct tableInterruptMethodHandlers_s {
  int16_t numberOfTables;
  int16_t numberOfStrategies;
  int16_t numberOfInterrupts;
  int16_t numberOfHandlerMethods;
  interruptHandlerTableRow_s tables[kInterruptTables][kInterruptStrategies];
};

// tableInteractWeights_s: an interaction weights asset (aid_misc_pinata_table_interactanimalaction, a row an aggression
// level from 1; aid_misc_pinata_table_interacthelperresponse, a row a mood from 5), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records): five weights out of 100 a row, the json's levels[i].weights or
// moods[i].weights.
inline constexpr uint32_t kInteractWeights = 5;
struct tableInteractWeightsRow_s {
  uint8_t weights[kInteractWeights];
};
struct tableInteractWeights_s {
  std::vector<tableInteractWeightsRow_s> rows;
};

// tableInteractResponses_s: the interact animal response asset (aid_misc_pinata_table_interactanimalresponse), the data
// assetManOpen gives for it: five responses a row, a row an aggression level from 1, the json's levels[i].responses.
struct tableInteractResponsesRow_s {
  uint32_t responses[kInteractWeights];
};
struct tableInteractResponses_s {
  std::vector<tableInteractResponsesRow_s> levels;
};

// tableMainWorkspace_s: every table a scene uses. The asset pointers are the data of open assets; the three chance
// tables are runs of floats by aggression level (asset::assetMiscFloats_s, the json's chances).
struct tableMainWorkspace_s {
  Ptr<void> logicalBreak;                     // the tablelogicalbreak asset (a tableLogicalBreakAsset_s)
  tableStrategyWeights_s strategyWeights[6];  // by tableStrategyWeightsId_e
  tableJointEffects_s jointEffects;
  Ptr<const asset::assetMiscFloats_s> angerWeights;       // the stingAngerTable asset
  tableAnimWeights_s animWeights;
  Ptr<tableInterruptMethodHandlers_s> interruptMethods;
  tableBreakCount_s breakCount;
  tableAnimalImpact_s animalImpact;
  Ptr<const asset::assetMiscFloats_s> tauntTable;         // the tauntbasedonaggression asset
  Ptr<const asset::assetMiscFloats_s> fightWateredTable;  // the fightwatered asset
  tableAnimPerches_s animPerches;
  Ptr<const tableInteractWeights_s> interactAnimalAction;      // the tableinteractanimalaction asset
  Ptr<const tableInteractResponses_s> interactAnimalResponse;  // the tableinteractanimalresponse asset
  Ptr<const tableInteractWeights_s> interactHelperResponse;    // the tableinteracthelperresponse asset
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/table/table_types.h; assetIdArray_s from the asset module's).
static_assert(sizeof(assetIdArray_s) == 0x68 && sizeof(tableEntry_s) == 0x8);
static_assert(sizeof(tableAnimPerches_s) == 0xC && sizeof(tableAnimWeights_s) == 0xC && sizeof(tableBreakCount_s) == 0x8);
static_assert(sizeof(tableJointEffects_s) == 0x1C && sizeof(tableStrategyWeights_s) == 0x18 && sizeof(tableAnimalImpact_s) == 0x6C8);
static_assert(sizeof(interruptHandlerDefinition_s) == 0x8 && sizeof(interruptHandlerTableRow_s) == 0x13C &&sizeof(tableInterruptMethodHandlers_s) == 537524);
static_assert(sizeof(tableMainWorkspace_s) == 0x7B4);
#endif

}  // namespace detip::native::table
