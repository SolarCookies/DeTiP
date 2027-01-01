// The callout converter (docs/native_install.md 2.4 and 10.4): the callout assets (aid_callout_*), what an avatar does
// when its code calls a callout out by id (a sound, an effect at a joint, a locator or in its volumes, a rumble, a camera
// shake), to content/callout/<name>.json. The avatar code opens its callout asset (avatarCalloutInstSetCallout) and runs
// every record of an id (avatarCalloutExec); the last record links to another callout asset, the common one its class
// shares, which the type's init opens (dbCalloutAsset_meInitAsset).
//
// Each asset is the only one of its caff: one .data section, big endian, its records back to back, each laid out as the
// beta PDB's dbCallout_<Type>_Structure_s for its type (the type at +2) less the beta's leading sizeOf: a record is as
// long as its type's retail size (g_dbCalloutRecordSizes, 0x82BF542C), its aids 8 bytes aligned to 8 where the beta
// kept 128 characters, its cue names 128 characters:
//
//   +0   u16 chainToParent      nonzero: a run of this id goes on into the linked asset
//   +2   u16 calloutDb          the type (dbCallout_e: Null, SfxParticle, SfxOnly, ParticleOnly, AttachedEmitter,
//                               AttachedEmitterLocator, AttachedEmitterVolumes, Rumble, FxCustom, CamShake, OneShotTune)
//   +4   char avCalloutId[64]   the callout's id name (avatarCalloutId_...)
//   +72  the type's extra (dbCalloutExtra_<Type>_s)
//
// The list ends with its only Null record, whose extra is the linked asset's aid and the pointer the init fills (0 in
// the pack). The json gives each record by its type's name and its fields by the PDB's names, aids as asset names:
//
//   {"asset": "aid_callout_pinata_background", "aid": "...", "callouts": [
//     {"calloutDb": "AttachedEmitterLocator", "chainToParent": 0, "avCalloutId": "avatarCalloutId_...", "emitterAid": "aid_...", "locatorId": 3, "flags": 0},
//     ...,
//     {"calloutDb": "Null", "chainToParent": 0, "avCalloutId": "", "aidCalloutLink": "aid_callout_pinata_avatar_common"}]}
//
// Refused: a type past OneShotTune, a record running past the asset's end, a byte no field names that is not zero, a
// Null record before the end or none at it, a filled link pointer, text without its terminating zero.

#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"callout"};
constexpr std::string_view kFolder = "callout/";

// The record types in their numbers' order (dbCallout_e) and each one's retail record size.
constexpr std::string_view kTypeNames[] = {"Null", "SfxParticle", "SfxOnly", "ParticleOnly", "AttachedEmitter", "AttachedEmitterLocator", "AttachedEmitterVolumes", "Rumble", "FxCustom", "CamShake", "OneShotTune"};
constexpr uint32_t kRecordSizes[] = {88, 216, 200, 80, 96, 88, 96, 88, 80, 80, 200};
static_assert(std::size(kTypeNames) == std::size(kRecordSizes));
constexpr uint16_t kTypeNull = 0;
constexpr uint32_t kTypeAt = 2;
constexpr uint32_t kLinkPointer = 80;  // the Null record's calloutLink

// The head every record starts with (dbCallout_CommonAndSize_s, retail).
constexpr Field kCommon[] = {{"chainToParent", Scalar::kU16, 0}, {"avCalloutId", Scalar::kText, 4, 64}};

// Each type's extra (dbCalloutExtra_<Type>_s) at its retail offset. The attached emitter's scale (+92) is retail's
// own: the beta has no field there, and avatarEmitterInsertFromAidLocator takes it as the emitter's scale.
constexpr Field kNull[] = {{"aidCalloutLink", Scalar::kAid, 72}};
constexpr Field kSfxParticle[] = {{"audioCue", Scalar::kText, 72, 128}, {"avSfxChannel", Scalar::kI32, 200}, {"aidOpCodeParticle", Scalar::kAid, 208}};
constexpr Field kSfxOnly[] = {{"channel", Scalar::kI32, 72}, {"audioCue", Scalar::kText, 76, 124}};
constexpr Field kParticleOnly[] = {{"aidOpCodeParticle", Scalar::kAid, 72}};
constexpr Field kAttachedEmitter[] = {{"emitterAid", Scalar::kAid, 72}, {"attachToJoint", Scalar::kI32, 80}, {"jointRef", Scalar::kI32, 84}, {"flags", Scalar::kU32, 88}, {"scale", Scalar::kF32, 92}};
constexpr Field kAttachedEmitterLocator[] = {{"emitterAid", Scalar::kAid, 72}, {"locatorId", Scalar::kI32, 80}, {"flags", Scalar::kU32, 84}};
constexpr Field kAttachedEmitterVolumes[] = {{"emitterAid", Scalar::kAid, 72}, {"useAllVolumes", Scalar::kI32, 80}, {"volMask", Scalar::kU32, 84}, {"flags", Scalar::kU32, 88}};
constexpr Field kRumble[] = {{"rumbleAid", Scalar::kAid, 72}, {"privateFlag", Scalar::kI32, 80}};
constexpr Field kFxCustom[] = {{"fxcustomAid", Scalar::kAid, 72}};
constexpr Field kCamShake[] = {{"camShakeAid", Scalar::kAid, 72}};
constexpr Field kOneShotTune[] = {{"audioCue", Scalar::kText, 72, 128}};
constexpr std::span<const Field> kExtras[] = {kNull, kSfxParticle, kSfxOnly, kParticleOnly, kAttachedEmitter, kAttachedEmitterLocator, kAttachedEmitterVolumes, kRumble, kFxCustom, kCamShake, kOneShotTune};
static_assert(std::size(kExtras) == std::size(kTypeNames));

// The records of an asset as json, or why it was refused; the count of each type for the facts.
struct Callouts {
  std::vector<Json> records;
  std::map<std::string, uint64_t> byType;
  std::string problem;
};

Callouts ReadCallouts(const AssetReader& reader, const AidNames& aids) {
  Callouts read;
  const std::span<const uint8_t> data = reader.data();
  uint32_t at = 0;
  while (true) {
    if (at + 4 > data.size()) {
      read.problem = std::format("the records end at +{} without a Null record", at);
      return read;
    }
    const uint16_t type = LoadBigU16(data.data() + at + kTypeAt);
    if (type >= std::size(kTypeNames)) {
      read.problem = std::format("the record at +{} has type {}", at, type);
      return read;
    }
    const uint32_t size = kRecordSizes[type];
    if (at + size > data.size()) {
      read.problem = std::format("the {} record at +{} runs past the asset's {} bytes", kTypeNames[type], at, data.size());
      return read;
    }
    const std::span<const uint8_t> record = data.subspan(at, size);
    std::vector<Field> all(std::begin(kCommon), std::end(kCommon));
    all.push_back({"calloutDb", Scalar::kU16, kTypeAt});
    all.insert(all.end(), kExtras[type].begin(), kExtras[type].end());
    if (type == kTypeNull) all.push_back({"calloutLink", Scalar::kU32, kLinkPointer});
    Json object = {{"calloutDb", std::string(kTypeNames[type])}};
    std::string why;
    if (!fields::Write(kCommon, record, aids, object, &why) || !fields::Write(kExtras[type], record, aids, object, &why) || !fields::RestZero(all, record, 0, &why)) {
      read.problem = std::format("the {} record at +{}: {}", kTypeNames[type], at, why);
      return read;
    }
    ++read.byType[std::string(kTypeNames[type])];
    read.records.push_back(std::move(object));
    if (type == kTypeNull) {
      if (reader.Pointer(at + kLinkPointer) || LoadBigU32(data.data() + at + kLinkPointer) != 0) {
        read.problem = std::format("the Null record at +{} has its link pointer filled", at);
        return read;
      }
      at += size;
      break;
    }
    at += size;
  }
  if (at != data.size()) {
    read.problem = std::format("the Null record ends at +{}, before the asset's end at +{}", at, data.size());
  }
  return read;
}

std::string CalloutFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({CalloutFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = CalloutFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a callout caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  Callouts read = ReadCallouts(reader, work.aid_names);
  if (!read.problem.empty()) {
    file.problem = std::move(read.problem);
    files.push_back(std::move(file));
    return;
  }
  file.bytes = fields::Document(work.owner, Json::object(), {{"callouts", read.records}});
  Json types = Json::object();
  for (const auto& [name, n] : read.byType) types[name] = n;
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", reader.data().size()}, {"records", read.records.size()}, {"types", std::move(types)}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "records"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("records", 0))};
}

// The assets, their records and how many of each type.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> types;
  uint64_t records = 0;
  for (const OutputRecord* record : outputs) {
    records += record->facts.value("records", 0);
    if (const auto found = record->facts.find("types"); found != record->facts.end() && found->is_object()) {
      for (const auto& [name, count] : found->items()) types[name] += count.get<uint64_t>();
    }
  }
  summary.lines.push_back(std::format("Callouts: {} assets, {} records", outputs.size(), records));
  summary.notes_title = "callout record types (records)";
  for (const auto& [name, count] : types) summary.notes.push_back(std::format("{}: {}", name, count));
}

}  // namespace

extern const Converter kCalloutConverter;
const Converter kCalloutConverter{
    .name = "callout",
    .option = "callouts",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"callout.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
