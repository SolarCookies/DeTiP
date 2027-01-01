// The xlsdata loader: the game's spreadsheet tables (the 20 assets of type xlsdata), installed as
// content/xlsdata/<name>.csv by the installer's xlsdata converter (install/converters/xlsdata.cpp,
// docs/native_install.md 10.4), each given to the game as the native record of its table, filled row by row from the
// sheet's columns found by name. The tables are known by their asset names' prefixes (kTables below); each record lives
// with the module that reads it:
//
//   character events     game::gameEventCharacterTable_s                       game/game_event/game_event_types.h
//   trap escape          traps::trapsManagerEscapeTable_s                       game/traps_manager/traps_manager_types.h
//   auto trap            traps::trapsManagerAutoTrapTable_s                     the same
//   ruffians appear      entity::entitySceneControlPinataRuffiansAppearTable_s  game/entity/.../entity_scenecontrol_pinata_ruffians_types.h
//   object strength      support::supportPinataFightObjectStrengthTable_s       game/support/support_pinata_garden_types.h
//   logical break        table::tableLogicalBreakAsset_s                        game/table/table_types.h
//   break count          table::tableBreakValuesAsset_s                         the same
//   strategy weights     table::tableStrategyWeightsAsset_s                     the same
//   anim weights         table::tableAnimWeightsAsset_s                         the same
//   anim perches         table::tableAnimPerchesAsset_s                         the same
//   joint effects        table::tableJointEffectsAsset_s                        the same
//   animal impact        table::tableAnimalImpactAsset_s                        the same
//   shop unlockables     ui::uiGameShopUnlockablesAsset_s                       game/ui/ui_game/ui_game_shop_types.h
//   happy meter          support::supportPinataMeterTable_s                     game/support/support_pinata_sweet_types.h
//   sweet n sour meter   support::supportPinataMeterTable_s                     the same
//
// Every row of a sheet starts with the asset's name and aid (asset, aid), which the loader does not need. A column a
// record needs is found by its name, so columns may come in any order and a sheet may carry more; a sheet lacking one
// is refused, naming it. The labelled tables take their labels from their columns' names: every column after tag in
// order (the strategy names, the animations), or for the anim weights each "<label> weight" with its "<label> loops
// min", "<label> loops max" and "<label> kind". The meters' event times are the row whose tag reads "time". A column
// that only numbers the rows (entry, level, row) is for people: rows are taken in order (the animal impact table's by
// their strength and size).

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/asset_csv.h"
#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/game_event/game_event_types.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/table/table_types.h"
#include "game/traps_manager/traps_manager_types.h"
#include "game/ui/ui_game/ui_game_shop_types.h"

namespace detip::native::assets {

namespace {

using records::BytesOf;
using records::Sheet;

constexpr std::string_view kAssetColumn = "asset";
constexpr std::string_view kAidColumn = "aid";
constexpr std::string_view kTagColumn = "tag";
constexpr std::string_view kTimesRow = "time";

// A column named after a number: "power 1", "chance 2189".
std::string Numbered(std::string_view name, int64_t number) {
  return std::format("{} {}", name, number);
}

// ---------------------------------------------------------------------------------------------------------------------
// One fill a table: the record built from the sheet and given as the asset's data
// ---------------------------------------------------------------------------------------------------------------------

bool CharacterEvents(Sheet& sheet, const Index& index, Loaded& out, std::string* problem) {
  const int32_t lineId = sheet.Need("lineId");
  const int32_t pip = sheet.Need("pip");
  const int32_t alwaysShow = sheet.Need("alwaysShow");
  const int32_t eventArg = sheet.Need("eventArg");
  const int32_t lineAsset = sheet.Need("lineAsset");
  const int32_t lineAssetList = sheet.Need("lineAssetList");
  const int32_t doneStat = sheet.Need("doneStat");
  const int32_t firstTimeStat = sheet.Need("firstTimeStat");
  const int32_t setStat = sheet.Need("setStat");
  const int32_t clearStat = sheet.Need("clearStat");
  const int32_t disabled = sheet.Need("disabled");
  if (!sheet.Complete(problem)) {
    return false;
  }
  game::gameEventCharacterTable_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    game::gameEventCharacterTableRow_s& line = table.rows.emplace_back();
    line.lineId = sheet.Unsigned(row, lineId);
    line.pip = sheet.Unsigned(row, pip);
    line.alwaysShow = sheet.Unsigned(row, alwaysShow);
    line.eventArg = sheet.Unsigned(row, eventArg);
    sheet.Aid(row, lineAsset, index, line.aid);
    sheet.Aid(row, lineAssetList, index, line.aidList);
    line.doneStat = sheet.Int(row, doneStat);
    line.firstTimeStat = sheet.Int(row, firstTimeStat);
    line.setStat = sheet.Int(row, setStat);
    line.clearStat = sheet.Int(row, clearStat);
    line.disabled = sheet.Unsigned(row, disabled);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.rows);
  return sheet.Give(std::move(table), bytes, out, problem);
}

bool TrapEscape(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  const int32_t tag = sheet.Need(kTagColumn);
  int32_t chance[traps::kTrapKindCount];
  for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) {
    chance[kind] = sheet.Need(Numbered("chance", traps::kTrapKinds[kind]));
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  traps::trapsManagerEscapeTable_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    traps::trapsManagerEscapeEntry_s& entry = table.rows.emplace_back();
    entry.tag = sheet.Int(row, tag);
    for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) {
      entry.chance[kind] = sheet.Int(row, chance[kind]);
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.rows);
  return sheet.Give(std::move(table), bytes, out, problem);
}

bool AutoTrap(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  const int32_t tag = sheet.Need(kTagColumn);
  const int32_t sceneId = sheet.Need("sceneId");
  int32_t weight[traps::kTrapKindCount];
  for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) {
    weight[kind] = sheet.Need(Numbered("weight", traps::kTrapKinds[kind]));
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  traps::trapsManagerAutoTrapTable_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    traps::trapsManagerAutoTrapEntry_s& entry = table.rows.emplace_back();
    entry.tag = sheet.Int(row, tag);
    entry.sceneId = sheet.Int(row, sceneId);
    for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) {
      entry.weight[kind] = sheet.Unsigned(row, weight[kind]);
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.rows);
  return sheet.Give(std::move(table), bytes, out, problem);
}

bool RuffiansAppear(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using entity::kRuffianAppearNumbers;
  using entity::kRuffianAppearTypes;
  const int32_t from = sheet.Need("gardenValueFrom");
  const int32_t to = sheet.Need("gardenValueTo");
  const int32_t ruffianChance = sheet.Need("ruffianChance");
  int32_t numberChance[kRuffianAppearNumbers];
  for (uint32_t number = 0; number < kRuffianAppearNumbers; ++number) {
    numberChance[number] = sheet.Need(Numbered("number chance", number + 1));
  }
  int32_t typeChance[kRuffianAppearTypes];
  for (uint32_t type = 0; type < kRuffianAppearTypes; ++type) {
    typeChance[type] = sheet.Need(Numbered("type chance", entity::kRuffianAppearTypeTags[type]));
  }
  const int32_t countdownDays = sheet.Need("countdownDays");
  const int32_t pesterChance = sheet.Need("pesterChance");
  if (!sheet.Complete(problem)) {
    return false;
  }
  entity::entitySceneControlPinataRuffiansAppearTable_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    entity::entitySceneControlPinataRuffiansAppearRecord_s& record = table.rows.emplace_back();
    record.gardenValueFrom = sheet.Unsigned(row, from);
    record.gardenValueTo = sheet.Unsigned(row, to);
    record.ruffianChance = sheet.Int(row, ruffianChance);
    for (uint32_t number = 0; number < kRuffianAppearNumbers; ++number) {
      record.numberChances[number] = sheet.Int(row, numberChance[number]);
    }
    for (uint32_t type = 0; type < kRuffianAppearTypes; ++type) {
      record.typeChances[type] = sheet.Int(row, typeChance[type]);
    }
    record.countdownDays = sheet.Int(row, countdownDays);
    record.pesterChance = sheet.Int(row, pesterChance);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.rows);
  return sheet.Give(std::move(table), bytes, out, problem);
}

bool ObjectStrength(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using support::kFightBreakPowers;
  int32_t power[kFightBreakPowers];
  for (uint32_t p = 0; p < kFightBreakPowers; ++p) {
    power[p] = sheet.Need(Numbered("power", p + 1));
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  support::supportPinataFightObjectStrengthTable_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    support::supportPinataFightObjectStrengthLevel_s& level = table.levels.emplace_back();
    for (uint32_t p = 0; p < kFightBreakPowers; ++p) {
      level.hits[p] = sheet.Int(row, power[p]);
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.levels);
  return sheet.Give(std::move(table), bytes, out, problem);
}

bool LogicalBreak(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using table::kLogicalBreakColumns;
  int32_t column[kLogicalBreakColumns];
  for (uint32_t c = 0; c < kLogicalBreakColumns; ++c) {
    column[c] = sheet.Need(Numbered("column", c + 1));
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  table::tableLogicalBreakAsset_s grid;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    table::tableLogicalBreakRow_s& cells = grid.rows.emplace_back();
    for (uint32_t c = 0; c < kLogicalBreakColumns; ++c) {
      cells.cells[c] = sheet.Byte(row, column[c]);
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(grid)) + BytesOf(grid.rows);
  return sheet.Give(std::move(grid), bytes, out, problem);
}

bool BreakCount(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using table::kBreakImpactTypes;
  const int32_t tag = sheet.Need(kTagColumn);
  int32_t impact[kBreakImpactTypes];
  for (uint32_t type = 0; type < kBreakImpactTypes; ++type) {
    impact[type] = sheet.Need(Numbered("impact", type + 1));
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  table::tableBreakValuesAsset_s record;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    table::tableBreakValuesRow_s& values = record.rows.emplace_back();
    values.tag = sheet.Int(row, tag);
    for (uint32_t type = 0; type < kBreakImpactTypes; ++type) {
      values.hits[type] = sheet.Int(row, impact[type]);
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(record)) + BytesOf(record.rows);
  return sheet.Give(std::move(record), bytes, out, problem);
}

bool ShopUnlockables(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using ui::kTriggerLists;
  const int32_t tag = sheet.Need(kTagColumn);
  int32_t trigger[kTriggerLists];
  for (uint32_t list = 0; list < kTriggerLists; ++list) {
    trigger[list] = sheet.Need(Numbered("trigger", list + 1));
  }
  const int32_t sortKey = sheet.Need("sortKey");
  if (!sheet.Complete(problem)) {
    return false;
  }
  ui::uiGameShopUnlockablesAsset_s table;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    ui::uiGameShopUnlockablesRecord_s& record = table.records.emplace_back();
    record.tag = sheet.Int(row, tag);
    for (uint32_t list = 0; list < kTriggerLists; ++list) {
      record.triggerValues[list] = sheet.Unsigned(row, trigger[list]);
    }
    record.sortKey = sheet.Unsigned(row, sortKey);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.records);
  return sheet.Give(std::move(table), bytes, out, problem);
}

// The happy meter and the sweet and sour meter: the events "event 0" on, the times row, a row per tag.
bool Meter(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  const int32_t tag = sheet.Need(kTagColumn);
  std::vector<int32_t> events;
  events.push_back(sheet.Need(Numbered("event", 0)));
  for (int32_t column = sheet.Find(Numbered("event", 1)); column >= 0; column = sheet.Find(Numbered("event", static_cast<int64_t>(events.size())))) {
    events.push_back(column);
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  support::supportPinataMeterTable_s table;
  size_t times = sheet.Rows();
  uint32_t bytes = static_cast<uint32_t>(sizeof(table));
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    if (sheet.Text(row, tag) == kTimesRow) {
      if (times != sheet.Rows()) {
        sheet.Refuse(std::format("rows {} and {} both give the events' times", times + 1, row + 1));
      }
      times = row;
      for (const int32_t column : events) {
        table.eventTimes.push_back(sheet.Int(row, column));
      }
      continue;
    }
    support::supportPinataMeterTableRow_s& values = table.rows.emplace_back();
    values.tag = sheet.Int(row, tag);
    for (const int32_t column : events) {
      values.values.push_back(sheet.Int(row, column));
    }
    bytes += static_cast<uint32_t>(sizeof(values)) + BytesOf(values.values);
  }
  if (times == sheet.Rows()) {
    sheet.Refuse(std::format("no row's tag reads \"{}\" to give the events' times", kTimesRow));
  }
  bytes += BytesOf(table.eventTimes);
  return sheet.Give(std::move(table), bytes, out, problem);
}

// Whether a column is one of the two every row starts with.
bool LeadingColumn(std::string_view name) {
  return name == kAssetColumn || name == kAidColumn;
}

// A labelled table: a label a column after tag, a value a label. A label must be shorter than maxLabel (0 for any).
bool Labelled(Sheet& sheet, uint32_t maxLabel, Loaded& out, std::string* problem) {
  const int32_t tag = sheet.Need(kTagColumn);
  if (!sheet.Complete(problem)) {
    return false;
  }
  table::tableLabelledAsset_s record;
  std::vector<int32_t> columns;
  for (size_t column = 0; column < sheet.Columns().size(); ++column) {
    const std::string& name = sheet.Columns()[column];
    if (LeadingColumn(name) || static_cast<int32_t>(column) == tag) {
      continue;
    }
    if (maxLabel != 0 && name.size() >= maxLabel) {
      sheet.Refuse(std::format("the label \"{}\" is longer than {} characters", name, maxLabel - 1));
    }
    record.labels.push_back(name);
    columns.push_back(static_cast<int32_t>(column));
  }
  uint32_t bytes = static_cast<uint32_t>(sizeof(record));
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    table::tableLabelledRow_s& values = record.rows.emplace_back();
    values.tag = sheet.Int(row, tag);
    for (const int32_t column : columns) {
      values.values.push_back(sheet.Int(row, column));
    }
    bytes += static_cast<uint32_t>(sizeof(values)) + BytesOf(values.values);
  }
  for (const std::string& label : record.labels) {
    bytes += static_cast<uint32_t>(sizeof(label) + label.size());
  }
  return sheet.Give(std::move(record), bytes, out, problem);
}

bool StrategyWeights(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  return Labelled(sheet, 0, out, problem);
}

bool AnimLabelled(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  return Labelled(sheet, table::kAnimLabelSize, out, problem);
}

// The anim weights: a label for each "<label> weight" column, its other three columns found by name.
bool AnimWeights(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  constexpr std::string_view kWeight = " weight";
  struct LabelColumns {
    int32_t weight, loopsMin, loopsMax, kind;
  };
  const int32_t tag = sheet.Need(kTagColumn);
  table::tableAnimWeightsAsset_s record;
  std::vector<LabelColumns> columns;
  for (size_t column = 0; column < sheet.Columns().size(); ++column) {
    const std::string& name = sheet.Columns()[column];
    if (!name.ends_with(kWeight)) {
      continue;
    }
    const std::string label = name.substr(0, name.size() - kWeight.size());
    if (label.empty() || label.size() >= table::kAnimLabelSize) {
      sheet.Refuse(std::format("the column \"{}\" does not name a label of 1 to {} characters", name, table::kAnimLabelSize - 1));
    }
    record.labels.push_back(label);
    columns.push_back({static_cast<int32_t>(column), sheet.Need(label + " loops min"), sheet.Need(label + " loops max"), sheet.Need(label + " kind")});
  }
  if (!sheet.Complete(problem)) {
    return false;
  }
  uint32_t bytes = static_cast<uint32_t>(sizeof(record));
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    table::tableAnimWeightsRow_s& weights = record.rows.emplace_back();
    weights.tag = sheet.Int(row, tag);
    for (const LabelColumns& label : columns) {
      weights.weights.push_back({sheet.Int(row, label.weight), sheet.Int(row, label.loopsMin), sheet.Int(row, label.loopsMax), sheet.Int(row, label.kind)});
    }
    bytes += static_cast<uint32_t>(sizeof(weights)) + BytesOf(weights.weights);
  }
  for (const std::string& label : record.labels) {
    bytes += static_cast<uint32_t>(sizeof(label) + label.size());
  }
  return sheet.Give(std::move(record), bytes, out, problem);
}

// The animal impact table: each row placed at its entry by its strength and size; the pokes from the rows of strength
// 1, by size as the aggression level.
bool AnimalImpact(Sheet& sheet, const Index&, Loaded& out, std::string* problem) {
  using table::kAnimalImpactEntries;
  using table::kAnimalImpactPokes;
  using table::kAnimalImpactSizes;
  using table::kAnimalImpactStrengths;
  const int32_t strength = sheet.Need("strength");
  const int32_t size = sheet.Need("size");
  const int32_t normal[3] = {sheet.Need("normal dizzy"), sheet.Need("normal angry"), sheet.Need("normal third")};
  const int32_t angry[3] = {sheet.Need("angry dizzy"), sheet.Need("angry angry"), sheet.Need("angry third")};
  const int32_t injured = sheet.Need("injured");
  const int32_t pokes = sheet.Need("pokes");
  if (!sheet.Complete(problem)) {
    return false;
  }
  table::tableAnimalImpactAsset_s record = {};
  std::vector<bool> placed(kAnimalImpactEntries, false);
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    const uint32_t s = sheet.Unsigned(row, strength);
    const uint32_t z = sheet.Unsigned(row, size);
    if (s < 1 || s > kAnimalImpactStrengths || z < 1 || z > kAnimalImpactSizes) {
      sheet.Refuse(std::format("row {} has strength {} and size {}, not 1 to {} and 1 to {}", row + 1, s, z, kAnimalImpactStrengths, kAnimalImpactSizes));
      continue;
    }
    const uint32_t entry = (s - 1) * kAnimalImpactSizes + (z - 1);
    if (placed[entry]) {
      sheet.Refuse(std::format("row {} gives strength {} and size {} again", row + 1, s, z));
    }
    placed[entry] = true;
    table::tableAnimalImpactEntry_s& values = record.entries[entry];
    values.normal = {sheet.Float(row, normal[0]), sheet.Float(row, normal[1]), sheet.Float(row, normal[2])};
    values.angry = {sheet.Float(row, angry[0]), sheet.Float(row, angry[1]), sheet.Float(row, angry[2])};
    values.injured = sheet.Int(row, injured);
    if (s == 1 && z <= kAnimalImpactPokes) {
      record.pokes[z - 1] = sheet.Unsigned(row, pokes);
    }
  }
  for (uint32_t entry = 0; entry < kAnimalImpactEntries; ++entry) {
    if (!placed[entry]) {
      sheet.Refuse(std::format("no row gives strength {} and size {}", entry / kAnimalImpactSizes + 1, entry % kAnimalImpactSizes + 1));
      break;
    }
  }
  return sheet.Give(std::move(record), static_cast<uint32_t>(sizeof(record)), out, problem);
}

// ---------------------------------------------------------------------------------------------------------------------
// The tables, by their assets' names (the converter's kTables has the same prefixes)
// ---------------------------------------------------------------------------------------------------------------------

struct Table {
  std::string_view prefix;
  std::string_view name;  // as a message names it
  bool (*fill)(Sheet& sheet, const Index& index, Loaded& out, std::string* problem);
};

constexpr Table kTables[] = {
    {"aid_xlsdata_pinata_events_character", "the character line table", CharacterEvents},
    {"aid_xlsdata_pinata_traps_escape", "the trap escape table", TrapEscape},
    {"aid_xlsdata_pinata_traps_autotrap", "the auto trap table", AutoTrap},
    {"aid_xlsdata_pinata_ruffians_appear", "the ruffians' appear table", RuffiansAppear},
    {"aid_xlsdata_pinata_fight_objectstrength", "the object strength table", ObjectStrength},
    {"aid_xlsdata_pinata_break_logicalbreak", "the logical break grid", LogicalBreak},
    {"aid_xlsdata_pinata_breakvalue_", "a break count table", BreakCount},
    {"aid_xlsdata_pinata_shop_", "the shop unlockables table", ShopUnlockables},
    {"aid_xlsdata_pinata_happymeter_", "the happy meter table", Meter},
    {"aid_xlsdata_pinata_sweetnsourmeter_", "the sweet and sour meter table", Meter},
    {"aid_xlsdata_pinata_strategy_", "a strategy weights table", StrategyWeights},
    {"aid_xlsdata_pinata_animweights_", "an anim weights table", AnimWeights},
    {"aid_xlsdata_pinata_animperches_", "an anim perches table", AnimLabelled},
    {"aid_xlsdata_pinata_jointeffects_", "a joint effects table", AnimLabelled},
    {"aid_xlsdata_pinata_animalimpact_", "the animal impact table", AnimalImpact},
};

const Table* TableOf(std::string_view name) {
  for (const Table& table : kTables) {
    if (name.starts_with(table.prefix)) {
      return &table;
    }
  }
  return nullptr;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const Table* table = TableOf(request.row.SourceName());
  if (table == nullptr) {
    *problem = "no xlsdata table has this asset's name";
    return false;
  }
  CsvTable csv;
  if (!csv.Load(request.file, problem)) {
    return false;
  }
  Sheet sheet(csv, request.file, table->name);
  return table->fill(sheet, request.index, out, problem);
}

}  // namespace

extern const Loader kLoaderXlsdata;
const Loader kLoaderXlsdata{
    .type = "xlsdata",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
