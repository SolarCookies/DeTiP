// The xlsdata converter (docs/native_install.md 2.4, data): the game's spreadsheet tables, the 20 assets of type
// xlsdata, each to one csv file, content/xlsdata/<name>.csv. The designers kept these tables in Excel and the tools
// exported each sheet as a flat block of big endian records: a row per pinata tag (or per line, level, entry), a
// column per value. Each is the only asset of a plain caff: one .data section, no relocations, no pools, so no
// pointers; only words, the few aids of the character events, and the bytes of the logical break grid.
//
// The game's modules read them in place through their own record structs, or copy their rows out at start up:
//
//   characterEventTable          gameEventCharacterTableRow_s, 56 bytes a line (game/game_event)
//   traps escape and auto trap   trapsManagerEscapeEntry_s and trapsManagerAutoTrapEntry_s (game/traps_manager)
//   ruffians appear              entitySceneControlPinataRuffiansAppearRecord_s, 64 bytes a record (game/entity)
//   obj_strength_table           16 words a level, read as table[level * 16 + power - 1] (supportPinataFightGetBreak...)
//   tablelogicalbreak            kept open by tableMainInit; no retail function reads it (a grid of bytes)
//   tableanimalbreakvalue_multi  a row count, then a tag and 10 words a row (tableBreakCountInit)
//   shopUnlockables              a row count, the trigger list count, then uiGameShopUnlockablesRecord_s rows
//   happyMeter, SweetNSourMeter  a row count, the event count, each event's time, then a tag and a value an event
//   tablestrategyweights*_multi  a row count, the strategy count, a 256 byte name a strategy, then a tag and a weight
//                                a strategy (tableStrategyWeightsInit)
//   tableanimweights_multi       a row count, the animation count, a 32 byte label an animation, then a tag and a 16
//                                byte weight an animation (weight, loops min, loops max, kind)
//   tableanimperches             the same with a word an animation (tableAnimPerchesInit)
//   tablejointeffects_multi      the same, 15 animations (tableJointEffectsInit)
//   tableanimalanimalimpact      four parts, each after the word 0x12341234: the poke table (10 words), the normal and
//                                angry chance tables (60 entries of three floats: dizzy, angry, third) and the
//                                injured table (60 words) (tableAnimalImpactInit)
//
// The csv is the sheet again: a header row naming the columns, then a row per record, and every row starts with the
// asset's name and aid (2.4). What the block's head holds is in the table's shape rather than in cells of its own:
// the row count is the rows; the column count is the columns; the labels and strategy names are the column names
// ("Rest1", "Hover", or "Rest1 weight", "Rest1 loops min" where a column has several values); the meters' event times
// are a first row whose tag reads "time". The animal impact table is one row per entry (strength 1 to 6 by size 1 to
// 10, as the game indexes it) with both chance tables and the injured value side by side, and the ten poke values in
// a column of their own in the first ten rows. A number is written as the reader reads it (a signed word, a float as
// the shortest decimal that reads back to it, a byte), an aid as its asset's name (16 hex digits when no asset of the
// index has it, empty for none). A column that only numbers the rows (level, row, entry, strength, size) is for the
// reader of the csv; the loader does not need it.
//
// The loader (assets/loaders/xlsdata.cpp) knows the same tables by the asset's name and fills each table's
// native record from the sheet, finding its columns by name. The converter refuses a table that is not exactly its
// shape (a head that does not match the rows, a label with bytes after its NUL, bytes left over), so what it writes
// holds every value the game reads; tests/xlsdata_check.cpp compares the records with the pack for every asset.
//
// The pinata tags are written as their numbers. Their names (supportPinataTag_e) are the game's code, not its data,
// so the installer has none to write; a tag name column can come when the install has the tags.

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/csv.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"xlsdata"};
constexpr std::string_view kFolder = "xlsdata/";

// ---------------------------------------------------------------------------------------------------------------------
// The tables, first match wins. The loader has the same table (assets/loaders/xlsdata.cpp); docs/native_install.md
// 10.4 lists them.
// ---------------------------------------------------------------------------------------------------------------------

// What a cell holds: a word (written as a signed number), a float, an 8 byte aid, or a byte.
enum class Cell { kWord, kFloat, kAid, kByte };

// What comes before the rows.
enum class Head {
  kNone,          // rows from the first byte, as many as the block holds
  kCount,         // a word: the row count
  kColumns,       // the row count, then the column count (the repeated fields of a row)
  kTimes,         // the row count, the column count, then a word a column (the meters' event times)
  kLabels,        // the row count, the column count, then a label of labelBytes a column
  kAnimalImpact,  // the four parts of the animal impact table
};

struct Field {
  std::string_view name;
  Cell cell = Cell::kWord;
};

struct Table {
  std::string_view kind;
  std::string_view prefix;  // the assets whose names start with it
  Head head = Head::kNone;
  uint32_t labelBytes = 0;      // kLabels: the bytes of a label
  std::string_view index = {};  // a first column numbering the rows from 0, not in the data; empty for none
  std::span<const Field> fixed = {};     // the row's fields before the repeated ones
  std::span<const Field> repeated = {};  // the fields of one column of the head (or of `repeats`)
  uint32_t repeats = 0;                  // with no column count in the head: how many times the repeated fields come
  uint32_t numberFrom = 0;               // the number of the first repeated column in its name ("event 0", "power 1")
  std::span<const Field> trailing = {};  // the row's fields after the repeated ones
};

constexpr Field kTag[] = {{"tag"}};
constexpr Field kValue[] = {{"value"}};
constexpr Field kCharacterLine[] = {{"lineId"}, {"pip"}, {"alwaysShow"}, {"eventArg"}, {"lineAsset", Cell::kAid}, {"lineAssetList", Cell::kAid}, {"doneStat"}, {"firstTimeStat"}, {"setStat"}, {"clearStat"}, {"disabled"}, {"unknown_34"}};
constexpr Field kEscape[] = {{"tag"}, {"chance 2189"}, {"chance 2190"}, {"chance 2191"}};
constexpr Field kAutoTrap[] = {{"tag"}, {"sceneId"}, {"weight 2189"}, {"weight 2190"}, {"weight 2191"}};
constexpr Field kRuffians[] = {{"gardenValueFrom"}, {"gardenValueTo"}, {"ruffianChance"}, {"number chance 1"}, {"number chance 2"}, {"number chance 3"}, {"number chance 4"}, {"number chance 5"}, {"type chance 391"}, {"type chance 392"}, {"type chance 390"}, {"type chance 393"}, {"countdownDays"}, {"pesterChance"}, {"unknown_38"}, {"unknown_3C"}};
constexpr Field kPower[] = {{"power"}};
constexpr Field kByteColumn[] = {{"column", Cell::kByte}};
constexpr Field kImpact[] = {{"impact"}};
constexpr Field kTrigger[] = {{"trigger"}};
constexpr Field kSortKey[] = {{"sortKey"}};
constexpr Field kEvent[] = {{"event"}};
constexpr Field kAnimWeight[] = {{"weight"}, {"loops min"}, {"loops max"}, {"kind"}};

constexpr Table kTables[] = {
    // gameEventCharacterTableRow_s (game/game_event/game_event_types.h).
    {.kind = "character events", .prefix = "aid_xlsdata_pinata_events_character", .fixed = kCharacterLine},
    // trapsManagerEscapeEntry_s and trapsManagerAutoTrapEntry_s (game/traps_manager/traps_manager_types.h): a chance or
    // weight for each trap kind, by its tag.
    {.kind = "trap escape", .prefix = "aid_xlsdata_pinata_traps_escape", .fixed = kEscape},
    {.kind = "auto trap", .prefix = "aid_xlsdata_pinata_traps_autotrap", .fixed = kAutoTrap},
    // entitySceneControlPinataRuffiansAppearRecord_s (game/entity/.../entity_scenecontrol_pinata_ruffians_types.h) and
    // the 8 bytes after it of the 64 byte record.
    {.kind = "ruffians appear", .prefix = "aid_xlsdata_pinata_ruffians_appear", .fixed = kRuffians},
    // supportPinataFightGetBreakAtemptsForObject (game/support/support_pinata/support_pinata_fight.cpp): a level's row.
    {.kind = "object strength", .prefix = "aid_xlsdata_pinata_fight_objectstrength", .index = "level", .repeated = kPower, .repeats = 16, .numberFrom = 1},
    // No retail reader: a grid of bytes, ten a row, the block rounded up to a whole word.
    {.kind = "logical break", .prefix = "aid_xlsdata_pinata_break_logicalbreak", .index = "row", .repeated = kByteColumn, .repeats = 10, .numberFrom = 1},
    // tableBreakCountInit (game/table/table_breakcount.cpp): the hits of each impact type 1 to 10.
    {.kind = "break count", .prefix = "aid_xlsdata_pinata_breakvalue_", .head = Head::kCount, .fixed = kTag, .repeated = kImpact, .repeats = 10, .numberFrom = 1},
    // uiGameShopUnlockablesAsset_s and uiGameShopUnlockablesRecord_s (game/ui/ui_game/ui_game_shop_types.h).
    {.kind = "shop unlockables", .prefix = "aid_xlsdata_pinata_shop_", .head = Head::kColumns, .fixed = kTag, .repeated = kTrigger, .numberFrom = 1, .trailing = kSortKey},
    // supportPinataHappyMeterDb_s and supportPinataSweetNSourMeterHeader_s (game/support/support_pinata_sweet_types.h).
    {.kind = "happy meter", .prefix = "aid_xlsdata_pinata_happymeter_", .head = Head::kTimes, .fixed = kTag, .repeated = kEvent},
    {.kind = "sweet n sour meter", .prefix = "aid_xlsdata_pinata_sweetnsourmeter_", .head = Head::kTimes, .fixed = kTag, .repeated = kEvent},
    // tableStrategyWeightsInit (game/table/table_strategyweights.cpp).
    {.kind = "strategy weights", .prefix = "aid_xlsdata_pinata_strategy_", .head = Head::kLabels, .labelBytes = 256, .fixed = kTag, .repeated = kValue},
    // tableAnimWeightsInit, tableAnimPerchesInit and tableJointEffectsInit (game/table).
    {.kind = "anim weights", .prefix = "aid_xlsdata_pinata_animweights_", .head = Head::kLabels, .labelBytes = 32, .fixed = kTag, .repeated = kAnimWeight},
    {.kind = "anim perches", .prefix = "aid_xlsdata_pinata_animperches_", .head = Head::kLabels, .labelBytes = 32, .fixed = kTag, .repeated = kValue},
    {.kind = "joint effects", .prefix = "aid_xlsdata_pinata_jointeffects_", .head = Head::kLabels, .labelBytes = 32, .fixed = kTag, .repeated = kValue},
    // tableAnimalImpactInit (game/table/table_animalimpact.cpp, tableAnimalImpact_s in table_types.h).
    {.kind = "animal impact", .prefix = "aid_xlsdata_pinata_animalimpact_", .head = Head::kAnimalImpact},
};

const Table* TableOf(std::string_view name) {
  for (const Table& table : kTables) {
    if (name.starts_with(table.prefix)) return &table;
  }
  return nullptr;
}

// The animal impact table's parts (tableAnimalImpact_s): each starts with this word.
constexpr uint32_t kImpactMagic = 0x12341234;
constexpr uint32_t kImpactPokes = 10;
constexpr uint32_t kImpactEntries = 60;     // strength 1 to 6 by size 1 to 10: entry strength * 10 + size - 11
constexpr uint32_t kImpactChances = 3;      // dizzy, angry, third
constexpr uint32_t kImpactSizes = 10;
constexpr uint32_t kImpactBytes = 0x6C8;
constexpr uint32_t kImpactNormal = 0x2C, kImpactAngry = 0x300, kImpactInjured = 0x5D4;

// The text a multi field column's name puts between the label and the field ("Rest1 weight").
constexpr std::string_view kLabelSeparator = " ";
// The tag cell of the meters' times row.
constexpr std::string_view kTimesRow = "time";

uint32_t CellBytes(Cell cell) { return cell == Cell::kAid ? 8 : cell == Cell::kByte ? 1 : 4; }

uint32_t FieldBytes(std::span<const Field> fields) {
  uint32_t bytes = 0;
  for (const Field& field : fields) bytes += CellBytes(field.cell);
  return bytes;
}

// ---------------------------------------------------------------------------------------------------------------------
// Cells
// ---------------------------------------------------------------------------------------------------------------------

std::string WordText(uint32_t word) { return std::to_string(int32_t(word)); }

// The shortest decimal that reads back to the same float; a value that is not a finite number as its bits in hex.
std::string FloatText(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::string(text, end);
}

std::string CellText(std::span<const uint8_t> data, size_t at, Cell cell, const AidNames& names) {
  switch (cell) {
    case Cell::kWord:
      return WordText(LoadBigU32(data.data() + at));
    case Cell::kFloat:
      return FloatText(LoadBigU32(data.data() + at));
    case Cell::kByte:
      return std::to_string(data[at]);
    case Cell::kAid: {
      const uint64_t aid = (uint64_t(LoadBigU32(data.data() + at)) << 32) | LoadBigU32(data.data() + at + 4);
      if (aid == 0) return {};
      const auto name = names.find(aid);
      return name != names.end() ? name->second : AidText(aid);
    }
  }
  return {};
}

// A label's text: printable ASCII up to a NUL with only zeros after it, and no separator when the column has several
// fields (the loader finds the label again before the last one). None otherwise.
std::optional<std::string> LabelText(std::span<const uint8_t> bytes, bool separated) {
  const auto nul = std::find(bytes.begin(), bytes.end(), uint8_t(0));
  if (nul == bytes.end() || !std::all_of(nul, bytes.end(), [](uint8_t b) { return b == 0; })) return std::nullopt;
  if (!std::all_of(bytes.begin(), nul, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) return std::nullopt;
  std::string text(bytes.begin(), nul);
  if (text.empty() || (separated && text.find(kLabelSeparator) != std::string::npos)) return std::nullopt;
  return text;
}

// ---------------------------------------------------------------------------------------------------------------------
// The sheet
// ---------------------------------------------------------------------------------------------------------------------

// The csv being written: the header row, then rows that each start with the asset's name and aid.
class Sheet {
 public:
  Sheet(const CaffOwner& owner) : owner_(owner) {}

  void Header(std::vector<std::string> columns) {
    columns_ = columns.size() + 2;
    columns.insert(columns.begin(), {"asset", "aid"});
    Line(columns);
  }
  void Row(std::vector<std::string> cells) {
    cells.insert(cells.begin(), {owner_.name, owner_.aid});
    Line(cells);
    ++rows_;
  }

  std::string text = "\xEF\xBB\xBF";
  uint32_t rows() const { return rows_; }
  uint32_t columns() const { return uint32_t(columns_); }

 private:
  void Line(const std::vector<std::string>& cells) {
    for (size_t i = 0; i < cells.size(); ++i) {
      if (i) text += ',';
      text += CsvField(cells[i]);
    }
    text += "\r\n";
  }

  const CaffOwner& owner_;
  size_t columns_ = 0;
  uint32_t rows_ = 0;
};

// The animal impact table: a row per entry, then the pokes in the first ten rows. Empty, or why it is not the shape.
std::string ImpactSheet(std::span<const uint8_t> data, Sheet& sheet) {
  if (data.size() != kImpactBytes) return std::format("the animal impact table is {} bytes, not {}", data.size(), kImpactBytes);
  for (const uint32_t part : {0u, kImpactNormal, kImpactAngry, kImpactInjured}) {
    if (LoadBigU32(data.data() + part) != kImpactMagic) return std::format("its part at +0x{:X} does not start with 0x{:08X}", part, kImpactMagic);
  }
  sheet.Header({"entry", "strength", "size", "normal dizzy", "normal angry", "normal third", "angry dizzy", "angry angry", "angry third", "injured", "pokes"});
  for (uint32_t entry = 0; entry < kImpactEntries; ++entry) {
    std::vector<std::string> cells = {std::to_string(entry), std::to_string(entry / kImpactSizes + 1), std::to_string(entry % kImpactSizes + 1)};
    for (const uint32_t part : {kImpactNormal, kImpactAngry}) {
      for (uint32_t chance = 0; chance < kImpactChances; ++chance) cells.push_back(FloatText(LoadBigU32(data.data() + part + 4 + (entry * kImpactChances + chance) * 4)));
    }
    cells.push_back(WordText(LoadBigU32(data.data() + kImpactInjured + 4 + entry * 4)));
    cells.push_back(entry < kImpactPokes ? WordText(LoadBigU32(data.data() + 4 + entry * 4)) : std::string());
    sheet.Row(std::move(cells));
  }
  return {};
}

// A table of rows: its head read and checked, the header row, then a csv row per record. Empty, or why the block is not
// the table's shape.
std::string RowsSheet(const Table& table, std::span<const uint8_t> data, const AidNames& names, Sheet& sheet) {
  size_t at = 0;
  const auto word = [&](size_t offset) { return LoadBigU32(data.data() + offset); };
  const bool counted = table.head != Head::kNone;
  const bool hasColumns = table.head == Head::kColumns || table.head == Head::kTimes || table.head == Head::kLabels;
  if (data.size() < (hasColumns ? 8u : counted ? 4u : 0u)) return "the block is shorter than its head";
  const uint32_t count = counted ? word(0) : 0;
  const uint32_t groups = hasColumns ? word(4) : table.repeats;
  at = hasColumns ? 8 : counted ? 4 : 0;

  // The header row: the index, the fixed fields, each group's fields, the trailing fields.
  std::vector<std::string> header;
  if (!table.index.empty()) header.emplace_back(table.index);
  for (const Field& field : table.fixed) header.emplace_back(field.name);
  std::vector<std::string> times;
  for (uint32_t group = 0; group < groups; ++group) {
    std::string label;
    if (table.head == Head::kLabels) {
      if (data.size() - at < table.labelBytes) return "the labels run past the block";
      const std::optional<std::string> text = LabelText(data.subspan(at, table.labelBytes), table.repeated.size() > 1);
      if (!text) return std::format("label {} is not text with only zeros after its NUL", group);
      label = *text;
      at += table.labelBytes;
    } else if (table.head == Head::kTimes) {
      if (data.size() - at < 4) return "the times run past the block";
      times.push_back(WordText(word(at)));
      at += 4;
    }
    for (const Field& field : table.repeated) {
      if (!label.empty()) {
        header.push_back(table.repeated.size() > 1 ? label + std::string(kLabelSeparator) + std::string(field.name) : label);
      } else {
        header.push_back(std::format("{} {}", field.name, table.numberFrom + group));
      }
    }
  }
  for (const Field& field : table.trailing) header.emplace_back(field.name);
  sheet.Header(header);

  // The times row, then the records.
  if (table.head == Head::kTimes) {
    std::vector<std::string> cells(1, std::string(kTimesRow));
    cells.insert(cells.end(), times.begin(), times.end());
    sheet.Row(std::move(cells));
  }
  const uint32_t rowBytes = FieldBytes(table.fixed) + groups * FieldBytes(table.repeated) + FieldBytes(table.trailing);
  if (rowBytes == 0) return "the table's rows have no fields";
  const uint32_t rows = counted ? count : uint32_t((data.size() - at) / rowBytes);
  if ((data.size() - at) / rowBytes < rows) return std::format("its head says {} rows of {} bytes; the block holds {}", rows, rowBytes, (data.size() - at) / rowBytes);
  for (uint32_t row = 0; row < rows; ++row) {
    std::vector<std::string> cells;
    if (!table.index.empty()) cells.push_back(std::to_string(row));
    const auto take = [&](std::span<const Field> fields) {
      for (const Field& field : fields) {
        cells.push_back(CellText(data, at, field.cell, names));
        at += CellBytes(field.cell);
      }
    };
    take(table.fixed);
    for (uint32_t group = 0; group < groups; ++group) take(table.repeated);
    take(table.trailing);
    sheet.Row(std::move(cells));
  }

  // Only the zeros that round the block up to a whole word may follow.
  const size_t left = data.size() - at;
  if (left >= 4 || data.size() % 4 != 0 || !std::all_of(data.begin() + at, data.end(), [](uint8_t b) { return b == 0; })) return std::format("{} bytes follow the last row", left);
  return {};
}

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string TableFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".csv"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({TableFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = TableFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an xlsdata caff holds {} assets, not one", work.caff.assets.size()));
  const Table* table = TableOf(work.owner.name);
  if (table == nullptr) return fail("no table of the xlsdata converter names this asset");
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  Sheet sheet(work.owner);
  const std::string why = table->head == Head::kAnimalImpact ? ImpactSheet(data, sheet) : RowsSheet(*table, data, work.aid_names, sheet);
  if (!why.empty()) return fail(std::format("table \"{}\": {}", table->kind, why));
  file.bytes.assign(sheet.text.begin(), sheet.text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", table->kind}, {"size", data.size()}, {"rows", sheet.rows()}, {"columns", sheet.columns()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "kind", "size", "rows", "columns"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), facts.value("kind", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("rows", 0)), std::to_string(facts.value("columns", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint32_t> kinds;
  uint64_t rows = 0, bytes = 0;
  for (const OutputRecord* record : outputs) {
    ++kinds[record->facts.value("kind", "")];
    rows += record->facts.value("rows", 0u);
    bytes += record->facts.value("size", 0u);
  }
  summary.lines.push_back(std::format("Xlsdata: {} tables of {} kinds, {} rows from {} bytes", outputs.size(), kinds.size(), rows, bytes));
}

}  // namespace

extern const Converter kXlsDataConverter;
const Converter kXlsDataConverter{
    .name = "xlsdata",
    .option = "xlsdata",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"xlsdata.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
