// The animtable converter (docs/native_install.md 10.4): the 30 anim table assets, aid_animtable_<name>, each to one json
// file, content/animtable/<name>.json. An anim table is a pinata class's list of labelled animations (aid_animtable_
// pinata_actor_animal, _actor_helper, one for each kind of avatar), each naming its animation and event table by a
// template the species fills in ("aid_anim_pinata_actor_animal_%s_cheer"); supportPinataAnimTableGetReference builds a
// tag's runtime table from it (meBuildTable).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is the beta PDB's
// animTable_s (numEntries, entries, numAliases, aliases; the pointers 0, set by animTableInitAsset to what follows), then
// numEntries animTableEntry_s of 340 bytes, sorted by label:
//
//   label            char[64]
//   animName         assetId_s, char[128]: the animation's aid name or its template
//   eventTableName   assetId_s, char[128]: the event table's
//   animDuration, cycleStart, tweenTime, fadeTime   float
//   playMode, terminateMode, blendMode, stream      char
//
// then numAliases animTableAlias_s of 128 bytes (label and aliasedTo, char[64] each; no retail table has any). The json
// keeps both lists by the PDB's names, one entry a line:
//
//   {"asset": "aid_animtable_pinata_actor_animal", "aid": "3fabde1ab46d064c", "entries": [
//    {"label": "charge", "animName": "aid_anim_pinata_actor_animal_%s_charge", "eventTableName": "aid_animevents_...",
//     "animDuration": 0.5, "cycleStart": 0.0, "tweenTime": 0.5, "fadeTime": 0.2, "playMode": 0, "terminateMode": 64,
//     "blendMode": 32, "stream": 0}
//   ], "aliases": []}
//
// Refused: a count below zero, pointers that are not 0, an asset that is not exactly the header and its lists, text that
// fills its array or has bytes after its end.

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"animtable"};
constexpr std::string_view kFolder = "animtable/";
constexpr uint32_t kHeaderBytes = 16, kEntryBytes = 340, kAliasBytes = 128;

constexpr Field kEntry[] = {
    {"label", Scalar::kText, 0, 64}, {"animName", Scalar::kText, 64, 128}, {"eventTableName", Scalar::kText, 192, 128},
    {"animDuration", Scalar::kF32, 320}, {"cycleStart", Scalar::kF32, 324}, {"tweenTime", Scalar::kF32, 328}, {"fadeTime", Scalar::kF32, 332},
    {"playMode", Scalar::kI8, 336}, {"terminateMode", Scalar::kI8, 337}, {"blendMode", Scalar::kI8, 338}, {"stream", Scalar::kI8, 339},
};
constexpr Field kAlias[] = {{"label", Scalar::kText, 0, 64}, {"aliasedTo", Scalar::kText, 64, 64}};

std::string TableFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({TableFile(owner), owner.name});
}

// Each record of a list into json by its fields.
bool Records(std::span<const uint8_t> data, uint32_t at, int32_t count, uint32_t bytes, std::span<const Field> fields, const AidNames& aids, std::vector<Json>& out, std::string* why) {
  for (int32_t i = 0; i < count; ++i) {
    Json record = Json::object();
    if (!fields::Write(fields, data.subspan(at + uint32_t(i) * bytes, bytes), aids, record, why)) {
      *why = std::format("record {}: {}", i, *why);
      return false;
    }
    out.push_back(std::move(record));
  }
  return true;
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = TableFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an animtable caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() < kHeaderBytes) return fail("it is shorter than its header");
  const int32_t numEntries = int32_t(LoadBigU32(data.data()));
  const int32_t numAliases = int32_t(LoadBigU32(data.data() + 8));
  if (numEntries < 0 || numAliases < 0 || LoadBigU32(data.data() + 4) != 0 || LoadBigU32(data.data() + 12) != 0) return fail("its header's counts are below zero or its pointers are set");
  const uint64_t size = kHeaderBytes + uint64_t(numEntries) * kEntryBytes + uint64_t(numAliases) * kAliasBytes;
  if (size != data.size()) return fail(std::format("{} entries and {} aliases make {} bytes, the asset is {}", numEntries, numAliases, size, data.size()));

  std::vector<Json> entries, aliases;
  std::string why;
  if (!Records(data, kHeaderBytes, numEntries, kEntryBytes, kEntry, work.aid_names, entries, &why)) return fail("its entries' " + why);
  if (!Records(data, kHeaderBytes + uint32_t(numEntries) * kEntryBytes, numAliases, kAliasBytes, kAlias, work.aid_names, aliases, &why)) return fail("its aliases' " + why);

  file.bytes = fields::Document(work.owner, Json::object(), {{"entries", entries}, {"aliases", aliases}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"entries", numEntries}, {"aliases", numAliases}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "entries", "aliases"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("entries", 0)), std::to_string(facts.value("aliases", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t entries = 0, aliases = 0;
  for (const OutputRecord* record : outputs) {
    entries += record->facts.value("entries", 0u);
    aliases += record->facts.value("aliases", 0u);
  }
  summary.lines.push_back(std::format("Anim tables: {} tables, {} entries, {} aliases", outputs.size(), entries, aliases));
}

}  // namespace

extern const Converter kAnimTableConverter;
const Converter kAnimTableConverter{
    .name = "animtable",
    .option = "animtables",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"animtable.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
