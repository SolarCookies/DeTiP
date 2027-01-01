// xlsdata_check: the installed spreadsheet tables, as the xlsdata loader gives them to the game (each table's native
// record, listed in assets/loaders/xlsdata.cpp), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/xlsdata.cpp).
//
// Stage 1 reads an xlsdata asset in place: its .data, big endian, through each reader's record layout or as the table
// code walks it (a row count, a column count, labels, rows of a tag and words). So for every xlsdata asset of the
// install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with
// the installer's caff reader, reads the block the way the game's reader does (written here from stage 1's layouts,
// independently of the converter and the loader), loads content/xlsdata/<name>.csv through the loader, and compares
// the record with it row by row and field by field:
//
//   character events     each line's id, words, line asset and asset list (as aids)
//   trap escape, auto    each entry's tag, scene and chance or weight by trap kind
//   ruffians appear      each record's garden values, chances, countdown and Pester's chance
//   object strength      each level's hits by power
//   logical break        each row's cells
//   break count          each row's tag and hits by impact type
//   shop unlockables     each record's tag, trigger values and sort key
//   meters               the events' times, each row's tag and values
//   labelled tables      the labels (strategy names, animations) and each row's tag and values (the anim weights' four
//                        fields a label)
//   animal impact        the pokes, and each entry's normal and angry chances (floats by their bits) and injured value
//
// It also checks that the reading used the whole block (only the zeros that round it to a word left), so no value of
// the pack goes unread. What the records do not keep is what no reader reads: the character line's last word, the
// ruffian record's last two words (overwritten by its pointers), the shop's trigger list count (the record's array has
// its 8) and the animal impact parts' marks.
//
// Usage: xlsdata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no xlsdata assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/game_event/game_event_types.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/table/table_types.h"
#include "game/traps_manager/traps_manager_types.h"
#include "game/ui/ui_game/ui_game_shop_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderXlsdata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace entity = detip::native::entity;
namespace game = detip::native::game;
namespace support = detip::native::support;
namespace table = detip::native::table;
namespace traps = detip::native::traps;
namespace ui = detip::native::ui;

constexpr int kSkipped = 77;

// ---------------------------------------------------------------------------------------------------------------------
// The pack's block read in order, and the record compared with it
// ---------------------------------------------------------------------------------------------------------------------

// The block read front to back as stage 1's reader reads it: words and aids big endian, labels and bytes as they are.
// Reading past the end gives zeros and is remembered.
class Cursor {
 public:
  explicit Cursor(const std::vector<uint8_t>& block) : block_(block) {}

  uint32_t Word() { return Take(4) ? install::LoadBigU32(block_.data() + at_ - 4) : 0u; }
  int32_t Int() { return static_cast<int32_t>(Word()); }
  uint64_t Aid() { return Take(8) ? tests::AidOf(block_.data() + at_ - 8) : 0u; }
  uint8_t Byte() { return Take(1) ? block_[at_ - 1] : uint8_t{0}; }
  // A label of `bytes` bytes: the text up to its NUL.
  std::string Label(size_t bytes) {
    if (!Take(bytes)) return {};
    const char* text = reinterpret_cast<const char*>(block_.data() + at_ - bytes);
    size_t length = 0;
    while (length < bytes && text[length] != 0) ++length;
    return std::string(text, length);
  }
  void Skip(size_t bytes) { Take(bytes); }

  size_t Size() const { return block_.size(); }
  size_t Left() const { return block_.size() - at_; }
  // Whether the reading stayed in the block and used all of it but the zeros rounding it to a word.
  bool Whole() const {
    if (past_ || Left() >= 4) return false;
    for (size_t i = at_; i < block_.size(); ++i) {
      if (block_[i] != 0) return false;
    }
    return true;
  }

 private:
  bool Take(size_t bytes) {
    if (Left() < bytes) {
      past_ = true;
      at_ = block_.size();
      return false;
    }
    at_ += bytes;
    return true;
  }

  const std::vector<uint8_t>& block_;
  size_t at_ = 0;
  bool past_ = false;
};

// A record's values compared with the pack's, each counted; a difference fails naming the asset, row and field.
class Compare {
 public:
  Compare(const std::string& asset, tests::Failures& failures) : asset_(asset), failures_(failures) {}

  void Count(const char* what, size_t pack, size_t record) {
    if (pack != record) failures_.Fail("%s: %zu %s in the pack, %zu in the record", asset_.c_str(), pack, what, record);
  }
  void Int(const char* field, size_t row, int64_t pack, int64_t record) {
    ++values_;
    if (pack != record) failures_.Fail("%s: row %zu %s is %lld in the pack, %lld in the record", asset_.c_str(), row, field, static_cast<long long>(pack), static_cast<long long>(record));
  }
  void Float(const char* field, size_t row, uint32_t packBits, float record) {
    ++values_;
    const uint32_t bits = std::bit_cast<uint32_t>(record);
    if (packBits != bits) failures_.Fail("%s: row %zu %s is 0x%08X in the pack, 0x%08X in the record", asset_.c_str(), row, field, packBits, bits);
  }
  void Aid(const char* field, size_t row, uint64_t pack, const uint8_t* record) {
    ++values_;
    const uint64_t aid = tests::AidOf(record);
    if (pack != aid) failures_.Fail("%s: row %zu %s is %016llx in the pack, %016llx in the record", asset_.c_str(), row, field, static_cast<unsigned long long>(pack), static_cast<unsigned long long>(aid));
  }
  void Text(const char* field, size_t row, const std::string& pack, const std::string& record) {
    ++values_;
    if (pack != record) failures_.Fail("%s: %s %zu is \"%s\" in the pack, \"%s\" in the record", asset_.c_str(), field, row, pack.c_str(), record.c_str());
  }
  void Whole(const Cursor& cursor) {
    if (!cursor.Whole()) failures_.Fail("%s: the pack's block (%zu bytes) is not read to its end as its reader reads it (%zu bytes left)", asset_.c_str(), cursor.Size(), cursor.Left());
  }

  uint64_t Values() const { return values_; }

 private:
  const std::string& asset_;
  tests::Failures& failures_;
  uint64_t values_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The tables, read from the pack as their readers read them and compared with their records
// ---------------------------------------------------------------------------------------------------------------------

// gameEventCharacterTableInit: 56 byte rows from the block's start, as many as it holds.
void CharacterEvents(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const game::gameEventCharacterTable_s*>(data);
  constexpr size_t kRowBytes = 56;
  const size_t rows = pack.Size() / kRowBytes;
  compare.Count("rows", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    const game::gameEventCharacterTableRow_s& line = record.rows[row];
    compare.Int("lineId", row, pack.Word(), line.lineId);
    compare.Int("pip", row, pack.Word(), line.pip);
    compare.Int("alwaysShow", row, pack.Word(), line.alwaysShow);
    compare.Int("eventArg", row, pack.Word(), line.eventArg);
    compare.Aid("lineAsset", row, pack.Aid(), line.aid);
    compare.Aid("lineAssetList", row, pack.Aid(), line.aidList);
    compare.Int("doneStat", row, pack.Int(), line.doneStat);
    compare.Int("firstTimeStat", row, pack.Int(), line.firstTimeStat);
    compare.Int("setStat", row, pack.Int(), line.setStat);
    compare.Int("clearStat", row, pack.Int(), line.clearStat);
    compare.Int("disabled", row, pack.Word(), line.disabled);
    pack.Skip(4);  // the last word, which the table does not take
  }
}

// trapsManagerEscapeTableInit: 16 byte entries, as many as the block holds.
void TrapEscape(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const traps::trapsManagerEscapeTable_s*>(data);
  const size_t rows = pack.Size() / sizeof(traps::trapsManagerEscapeEntry_s);
  compare.Count("entries", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    compare.Int("tag", row, pack.Int(), record.rows[row].tag);
    for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) compare.Int("chance", row, pack.Int(), record.rows[row].chance[kind]);
  }
}

// trapsManagerAutoTrapTableInit: 20 byte entries, as many as the block holds.
void AutoTrap(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const traps::trapsManagerAutoTrapTable_s*>(data);
  const size_t rows = pack.Size() / sizeof(traps::trapsManagerAutoTrapEntry_s);
  compare.Count("entries", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    compare.Int("tag", row, pack.Int(), record.rows[row].tag);
    compare.Int("sceneId", row, pack.Int(), record.rows[row].sceneId);
    for (uint32_t kind = 0; kind < traps::kTrapKindCount; ++kind) compare.Int("weight", row, pack.Word(), record.rows[row].weight[kind]);
  }
}

// entitySceneControlPinataRuffiansAppearTableInit: 64 byte records, as many as the block holds.
void RuffiansAppear(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const entity::entitySceneControlPinataRuffiansAppearTable_s*>(data);
  constexpr size_t kRecordBytes = 64;
  const size_t rows = pack.Size() / kRecordBytes;
  compare.Count("records", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    const entity::entitySceneControlPinataRuffiansAppearRecord_s& r = record.rows[row];
    compare.Int("gardenValueFrom", row, pack.Word(), r.gardenValueFrom);
    compare.Int("gardenValueTo", row, pack.Word(), r.gardenValueTo);
    compare.Int("ruffianChance", row, pack.Int(), r.ruffianChance);
    for (uint32_t i = 0; i < entity::kRuffianAppearNumbers; ++i) compare.Int("numberChances", row, pack.Int(), r.numberChances[i]);
    for (uint32_t i = 0; i < entity::kRuffianAppearTypes; ++i) compare.Int("typeChances", row, pack.Int(), r.typeChances[i]);
    compare.Int("countdownDays", row, pack.Int(), r.countdownDays);
    compare.Int("pesterChance", row, pack.Int(), r.pesterChance);
    pack.Skip(8);  // the two words the controller overwrites with its pointers
  }
}

// supportPinataFightGetBreakAtemptsForObject: 16 words a level.
void ObjectStrength(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const support::supportPinataFightObjectStrengthTable_s*>(data);
  const size_t levels = pack.Size() / (support::kFightBreakPowers * 4);
  compare.Count("levels", levels, record.levels.size());
  for (size_t level = 0; level < levels && level < record.levels.size(); ++level) {
    for (uint32_t power = 0; power < support::kFightBreakPowers; ++power) compare.Int("hits", level, pack.Int(), record.levels[level].hits[power]);
  }
}

// tablelogicalbreak: no reader; rows of 10 bytes, the block rounded up to a word.
void LogicalBreak(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableLogicalBreakAsset_s*>(data);
  const size_t rows = pack.Size() / table::kLogicalBreakColumns;
  compare.Count("rows", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    for (uint32_t column = 0; column < table::kLogicalBreakColumns; ++column) compare.Int("cell", row, pack.Byte(), record.rows[row].cells[column]);
  }
}

// tableBreakCountInit: a row count, then a tag and the hits of each impact type a row.
void BreakCount(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableBreakValuesAsset_s*>(data);
  const uint32_t rows = pack.Word();
  compare.Count("rows", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    compare.Int("tag", row, pack.Int(), record.rows[row].tag);
    for (uint32_t type = 0; type < table::kBreakImpactTypes; ++type) compare.Int("hits", row, pack.Int(), record.rows[row].hits[type]);
  }
}

// uiGameShopUnlockablesTableInstInit: the record count, the trigger list count (which the record's array has), then the
// records.
void ShopUnlockables(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const ui::uiGameShopUnlockablesAsset_s*>(data);
  const uint32_t rows = pack.Word();
  compare.Count("trigger lists", pack.Word(), ui::kTriggerLists);
  compare.Count("records", rows, record.records.size());
  for (size_t row = 0; row < rows && row < record.records.size(); ++row) {
    const ui::uiGameShopUnlockablesRecord_s& r = record.records[row];
    compare.Int("tag", row, pack.Int(), r.tag);
    for (uint32_t list = 0; list < ui::kTriggerLists; ++list) compare.Int("triggerValues", row, pack.Word(), r.triggerValues[list]);
    compare.Int("sortKey", row, pack.Word(), r.sortKey);
  }
}

// supportPinataHappyMeterInit and supportPinataSweetNSourMeterInit: the row count, the event count, each event's time,
// then a tag and a value an event a row.
void Meter(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const support::supportPinataMeterTable_s*>(data);
  const uint32_t rows = pack.Word();
  const uint32_t events = pack.Word();
  compare.Count("events", events, record.eventTimes.size());
  for (size_t event = 0; event < events; ++event) compare.Int("event time", event, pack.Int(), event < record.eventTimes.size() ? record.eventTimes[event] : 0);
  compare.Count("rows", rows, record.rows.size());
  for (size_t row = 0; row < rows && row < record.rows.size(); ++row) {
    compare.Int("tag", row, pack.Int(), record.rows[row].tag);
    compare.Count("values of a row", events, record.rows[row].values.size());
    for (size_t event = 0; event < events; ++event) compare.Int("value", row, pack.Int(), event < record.rows[row].values.size() ? record.rows[row].values[event] : 0);
  }
}

// The labelled tables as the table code walks them: a row count, the label count, the labels, then rows of a tag and
// `fields` words a label.
template <typename Row>
void Labelled(Cursor& pack, const std::vector<std::string>& labels, const std::vector<Row>& rows, size_t labelBytes, Compare& compare, void (*fields)(Cursor& pack, const Row& row, size_t index, size_t label, Compare& compare)) {
  const uint32_t count = pack.Word();
  const uint32_t labelCount = pack.Word();
  compare.Count("labels", labelCount, labels.size());
  for (size_t label = 0; label < labelCount; ++label) compare.Text("label", label, pack.Label(labelBytes), label < labels.size() ? labels[label] : std::string());
  compare.Count("rows", count, rows.size());
  for (size_t row = 0; row < count && row < rows.size(); ++row) {
    compare.Int("tag", row, pack.Int(), rows[row].tag);
    for (size_t label = 0; label < labelCount; ++label) fields(pack, rows[row], row, label, compare);
  }
}

void LabelValue(Cursor& pack, const table::tableLabelledRow_s& row, size_t index, size_t label, Compare& compare) {
  compare.Int("value", index, pack.Int(), label < row.values.size() ? row.values[label] : 0);
}

void LabelWeight(Cursor& pack, const table::tableAnimWeightsRow_s& row, size_t index, size_t label, Compare& compare) {
  const table::tableAnimWeight_s weight = label < row.weights.size() ? row.weights[label] : table::tableAnimWeight_s{};
  compare.Int("weight", index, pack.Int(), weight.weight);
  compare.Int("loops min", index, pack.Int(), weight.loopsMin);
  compare.Int("loops max", index, pack.Int(), weight.loopsMax);
  compare.Int("kind", index, pack.Int(), weight.kind);
}

// tableStrategyWeightsInit: 256 byte strategy names.
void StrategyWeights(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableStrategyWeightsAsset_s*>(data);
  Labelled(pack, record.labels, record.rows, 256, compare, LabelValue);
}

// tableAnimPerchesInit and tableJointEffectsInit: 32 byte animation labels.
void AnimLabelled(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableLabelledAsset_s*>(data);
  Labelled(pack, record.labels, record.rows, table::kAnimLabelSize, compare, LabelValue);
}

// tableAnimWeightsInit: 32 byte animation labels, four words a label.
void AnimWeights(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableAnimWeightsAsset_s*>(data);
  Labelled(pack, record.labels, record.rows, table::kAnimLabelSize, compare, LabelWeight);
}

// tableAnimalImpactInit and the impact code: four parts, each after its mark: the pokes, the normal and the angry
// chances (three floats an entry) and the injured values.
void AnimalImpact(Cursor& pack, const void* data, Compare& compare) {
  const auto& record = *static_cast<const table::tableAnimalImpactAsset_s*>(data);
  const auto mark = [&] { compare.Int("part mark", 0, pack.Word(), table::kAnimalImpactPartMark); };
  mark();
  for (uint32_t level = 0; level < table::kAnimalImpactPokes; ++level) compare.Int("pokes", level, pack.Word(), record.pokes[level]);
  const auto chances = [&](const char* field, table::tableAnimalImpactChances_s table::tableAnimalImpactEntry_s::*part) {
    mark();
    for (uint32_t entry = 0; entry < table::kAnimalImpactEntries; ++entry) {
      const table::tableAnimalImpactChances_s& c = record.entries[entry].*part;
      compare.Float(field, entry, pack.Word(), c.dizzy);
      compare.Float(field, entry, pack.Word(), c.angry);
      compare.Float(field, entry, pack.Word(), c.third);
    }
  };
  chances("normal chances", &table::tableAnimalImpactEntry_s::normal);
  chances("angry chances", &table::tableAnimalImpactEntry_s::angry);
  mark();
  for (uint32_t entry = 0; entry < table::kAnimalImpactEntries; ++entry) compare.Int("injured", entry, pack.Int(), record.entries[entry].injured);
}

// The reader of each table, by the start of its assets' names.
struct Reader {
  std::string_view prefix;
  void (*compare)(Cursor& pack, const void* data, Compare& compare);
};

constexpr Reader kReaders[] = {
    {"aid_xlsdata_pinata_events_character", CharacterEvents},
    {"aid_xlsdata_pinata_traps_escape", TrapEscape},
    {"aid_xlsdata_pinata_traps_autotrap", AutoTrap},
    {"aid_xlsdata_pinata_ruffians_appear", RuffiansAppear},
    {"aid_xlsdata_pinata_fight_objectstrength", ObjectStrength},
    {"aid_xlsdata_pinata_break_logicalbreak", LogicalBreak},
    {"aid_xlsdata_pinata_breakvalue_", BreakCount},
    {"aid_xlsdata_pinata_shop_", ShopUnlockables},
    {"aid_xlsdata_pinata_happymeter_", Meter},
    {"aid_xlsdata_pinata_sweetnsourmeter_", Meter},
    {"aid_xlsdata_pinata_strategy_", StrategyWeights},
    {"aid_xlsdata_pinata_animweights_", AnimWeights},
    {"aid_xlsdata_pinata_animperches_", AnimLabelled},
    {"aid_xlsdata_pinata_jointeffects_", AnimLabelled},
    {"aid_xlsdata_pinata_animalimpact_", AnimalImpact},
};

const Reader* ReaderOf(std::string_view name) {
  for (const Reader& reader : kReaders) {
    if (name.starts_with(reader.prefix)) return &reader;
  }
  return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xlsdata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("xlsdata") == 0) {
    std::printf("xlsdata_check: skipped (no pack under %s or no xlsdata assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t tables = 0, same = 0;
  uint64_t values = 0, bytes = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "xlsdata") continue;
    ++tables;
    const Reader* reader = ReaderOf(row.name);
    if (reader == nullptr) {
      failures.Fail("%s: no reader of this check reads it", row.name.c_str());
      continue;
    }
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", row.name.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderXlsdata.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Cursor cursor(*block);
    Compare compare(row.name, failures);
    reader->compare(cursor, loaded.data, compare);
    compare.Whole(cursor);
    if (failures.Count() == before) {
      ++same;
      bytes += block->size();
    }
    values += compare.Values();
    loaded.release(loaded.data);
  }

  std::printf("xlsdata: %u tables, %u the same as the pack read as their readers read it (%llu bytes), %llu values compared\n", tables, same, static_cast<unsigned long long>(bytes), static_cast<unsigned long long>(values));
  if (failures.Count() > 0) {
    std::printf("xlsdata_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("xlsdata_check: all match\n");
  return 0;
}
