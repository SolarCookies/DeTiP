// The entry point converter (docs/native_install.md 10.4, Entrypoint): the 138 entry point assets,
// aid_entrypoint_<name>, each to one json file, content/entrypoint/<name>.json. An entry point asset says where a
// species comes into the garden and goes out of it: the way point hubs it may spawn at, its peek and walkthrough
// markers, the hubs it may come back to (game/garden/garden_entrypoint_types.h, gardenEntryPointAsset_s; the readers are
// the garden's entry point code, the helpers' controllers and the animals' strategies).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a chain of the beta PDB's
// dbID records, each a type word (+0, dbIDType_e) and its members, the next record at the type's size on
// (g_dbIdRecordSizes, 0x82116600), ended by a record of type 0 (4 bytes). By type, the members the readers read:
//
//   RegionId (1), 8 bytes                regionId (+4)
//   PinataEntry (2), 20 bytes            markerId (+4, the way point hub), firstFlag (+8), secondFlag (+12), stat (+16)
//   PinataPeekWalkthrough (3), 12 bytes  peekMarkerId (+4), walkFromId (+6), walkToId (+8)
//   PinataReturn (4), 8 bytes            markerId (+4)
//
// The markers are halfwords; the words are signed. The json keeps the records in order, one a line, each its type by
// name and its members by name (the end record is not written):
//
//   {"asset": "aid_entrypoint_pinata_actor_animal_1", "aid": "...", "records": [
//    {"type": "PinataEntry", "markerId": 3, "firstFlag": 0, "secondFlag": 0, "stat": 1}
//   ]}
//
// Refused: a type past PinataReturn, a record past the asset's end, a byte no member holds that is not zero, records
// not ending in an end record at the asset's last byte.

#include <format>
#include <iterator>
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
constexpr std::string_view kTypes[] = {"entrypoint"};
constexpr std::string_view kFolder = "entrypoint/";

constexpr uint32_t kTypeBytes = 4;  // the type word every record starts with

constexpr Field kRegionId[] = {{"regionId", Scalar::kU16, 4}};
constexpr Field kPinataEntry[] = {{"markerId", Scalar::kU16, 4}, {"firstFlag", Scalar::kI32, 8}, {"secondFlag", Scalar::kI32, 12}, {"stat", Scalar::kI32, 16}};
constexpr Field kPinataPeekWalkthrough[] = {{"peekMarkerId", Scalar::kU16, 4}, {"walkFromId", Scalar::kU16, 6}, {"walkToId", Scalar::kU16, 8}};
constexpr Field kPinataReturn[] = {{"markerId", Scalar::kU16, 4}};

// A record type: its name in the json, its size and its members. Indexed by the type word.
struct RecordType {
  std::string_view name;
  uint32_t bytes;
  std::span<const Field> fields;
};
constexpr RecordType kRecordTypes[] = {
    {"Null", 4, {}},
    {"RegionId", 8, kRegionId},
    {"PinataEntry", 20, kPinataEntry},
    {"PinataPeekWalkthrough", 12, kPinataPeekWalkthrough},
    {"PinataReturn", 8, kPinataReturn},
};
constexpr uint32_t kNullType = 0;

std::string EntryPointFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({EntryPointFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = EntryPointFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an entry point caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> records;
  nlohmann::json counts = nlohmann::json::object();
  size_t at = 0;
  for (;;) {
    if (at + kTypeBytes > data.size()) return fail(std::format("its record at +{} runs past its {} bytes", at, data.size()));
    const uint32_t typeWord = LoadBigU32(data.data() + at);
    if (typeWord >= std::size(kRecordTypes)) return fail(std::format("its record at +{} is of type {}, past PinataReturn", at, typeWord));
    const RecordType& type = kRecordTypes[typeWord];
    if (at + type.bytes > data.size()) return fail(std::format("its {} record at +{} runs past its {} bytes", type.name, at, data.size()));
    const std::span<const uint8_t> record = data.subspan(at, type.bytes);
    std::string why;
    if (!fields::RestZero(type.fields, record, kTypeBytes, &why)) return fail(std::format("its {} record at +{}: {}", type.name, at, why));
    if (typeWord == kNullType) {
      if (at + type.bytes != data.size()) return fail(std::format("its end record at +{} is not at its end ({} bytes)", at, data.size()));
      break;
    }
    Json object = {{"type", type.name}};
    if (!fields::Write(type.fields, record, work.aid_names, object, &why)) return fail(std::format("its {} record at +{}: {}", type.name, at, why));
    records.push_back(std::move(object));
    const std::string name(type.name);
    counts[name] = counts.value(name, uint64_t(0)) + 1;
    at += type.bytes;
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"records", records}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"records", records.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "records"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("records", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t total = 0;
  std::string byType;
  for (const RecordType& type : kRecordTypes) {
    if (type.fields.empty()) continue;
    const std::string name(type.name);
    uint64_t count = 0;
    for (const OutputRecord* record : outputs) {
      const auto types = record->facts.find("types");
      if (types != record->facts.end()) count += types->value(name, uint64_t(0));
    }
    total += count;
    byType += std::format("{}{} {}", byType.empty() ? "" : ", ", type.name, count);
  }
  summary.lines.push_back(std::format("Entry points: {} assets, {} records ({})", outputs.size(), total, byType));
}

}  // namespace

extern const Converter kEntrypointConverter;
const Converter kEntrypointConverter{
    .name = "entrypoint",
    .option = "entrypoints",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"entrypoint.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
