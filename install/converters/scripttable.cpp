// The scripttable converter (docs/native_install.md 10.4, Scripttable): the 2 script tables, aid_scripttable_<name> (the
// animals' and the basic pinatas'), each to one json file, content/scripttable/<name>.json. A script table is what an
// actor's mind can be told to do by name: each entry a script's name and the asset holding the script's goals
// (game/actor/actor_mind_types.h, actorMindScriptTableEntry_s; the mind finds a script by a binary search of the names,
// so the entries are sorted by name without case).
//
// Each is the only asset of a plain caff: one .data section, no relocations. It is a run of 192 byte entries, all text:
// name (64 bytes) and scriptAid (128 byte assetId_s text, opened by name). The json keeps the entries in order, one a
// line, each member by name:
//
//   {"asset": "aid_scripttable_pinata_basic", "aid": "...", "entries": [
//    {"name": "...", "scriptAid": "aid_..."},
//    ...
//   ]}
//
// Refused: an asset not a whole number of entries, text that fills its array or has bytes after its end. The entries keep
// their order (sorted by the game's own name compare, which its binary search relies on).

#include <format>
#include <span>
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
constexpr std::string_view kTypes[] = {"scripttable"};
constexpr std::string_view kFolder = "scripttable/";

constexpr uint32_t kEntryBytes = 192;
constexpr Field kEntry[] = {
    {"name", Scalar::kText, 0, 64},
    {"scriptAid", Scalar::kText, 64, 128},
};

std::string TableFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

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
  if (work.caff.assets.size() != 1) return fail(std::format("a scripttable caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() % kEntryBytes != 0) return fail(std::format("its {} bytes are not a whole number of {} byte entries", data.size(), kEntryBytes));

  std::vector<Json> entries;
  for (size_t at = 0; at < data.size(); at += kEntryBytes) {
    std::string why;
    Json entry = Json::object();
    if (!fields::Write(kEntry, data.subspan(at, kEntryBytes), work.aid_names, entry, &why)) return fail(std::format("its entry {}: {}", at / kEntryBytes, why));
    entries.push_back(std::move(entry));
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"entries", entries}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"entries", entries.size()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "entries"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("entries", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t entries = 0;
  for (const OutputRecord* record : outputs) entries += record->facts.value("entries", uint64_t(0));
  summary.lines.push_back(std::format("Script tables: {} assets, {} entries", outputs.size(), entries));
}

}  // namespace

extern const Converter kScriptTableConverter;
const Converter kScriptTableConverter{
    .name = "scripttable",
    .option = "scripttables",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"scripttable.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
