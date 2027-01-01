// The skeleton converter (docs/native_install.md 10.4): the 95 skeleton assets, aid_skeleton_<name>, each to one json
// file, content/skeleton/<name>.json. A skeleton asset is not the joints themselves (an animation's glb holds its bind
// pose, docs/native_install.md 2.5) but what the game layers over them: the joints a look at or a body turn turns
// within limits, the joints held at a set rotation, kept or frozen, and the four look ats' ranges
// (skeletonInstConstruct builds an actor's skeleton instance from it).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of entries, each
// the beta PDB's dbSkeleton_CommonAndSize_s head (sizeOf, the bytes to the next entry, and type, a dbSkeletonType_e)
// and its type's dbSkeletonExtra_*_s, ended by a dbSkeleton_Null entry (8 bytes):
//
//   dbSkeleton_JointLimits (1)         dbSkeletonExtra_JointLimits_s, 40 bytes
//   dbSkeleton_JointSet (2)            dbSkeletonExtra_JointSet_s, 20 bytes
//   dbSkeleton_LookAtRange (3)         dbSkeletonExtra_LookAtRange_s, 20 bytes
//   dbSkeleton_JointLimitsOffset (4)   dbSkeletonExtra_JointLimitsOffset_s, 52 bytes
//   dbSkeleton_JointKeepRotation (5)   dbSkeletonExtra_JointKeepRotation_s, 4 bytes
//   dbSkeleton_JointFreeze (6)         dbSkeletonExtra_JointFreeze_s, 4 bytes
//
// The json keeps the entries in order, each its type (the enum's name without "dbSkeleton_") and its extra's members by
// the PDB's names (the offset's yaw, pitch and roll as offsetYaw, offsetPitch, offsetRoll):
//
//   {"asset": "aid_skeleton_pinata_actor_animal_ant_default", "aid": "828586ddc4288718", "entries": [
//    {"type": "JointLimits", "jointRef": 4, "enableYaw": 1, "yawLimitMin": 45, ...},
//    {"type": "LookAtRange", "head": 0, "invertLookAt": 0, "yawLimitMin": -100, "yawLimitMax": 100, "maxDistance": 8}
//   ]}
//
// Refused: an entry of another type, a size that is not its type's, a byte its extra does not hold that is not zero,
// an end entry that is not the asset's last 8 bytes.

#include <format>
#include <map>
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
constexpr std::string_view kTypes[] = {"skeleton"};
constexpr std::string_view kFolder = "skeleton/";
constexpr uint32_t kHeadBytes = 8;  // dbSkeleton_CommonAndSize_s

// The extras, from the end of the head (+8).
constexpr Field kJointLimits[] = {
    {"jointRef", Scalar::kI32, 8}, {"enableYaw", Scalar::kI32, 12}, {"yawLimitMin", Scalar::kF32, 16}, {"yawLimitMax", Scalar::kF32, 20}, {"enablePitch", Scalar::kI32, 24},
    {"pitchLimitMin", Scalar::kF32, 28}, {"pitchLimitMax", Scalar::kF32, 32}, {"rotAcceleration", Scalar::kF32, 36}, {"rotMaxSpeed", Scalar::kF32, 40}, {"effectsMask", Scalar::kU32, 44},
};
constexpr Field kJointSet[] = {{"jointRef", Scalar::kI32, 8}, {"pitchR", Scalar::kF32, 12}, {"yawR", Scalar::kF32, 16}, {"rollR", Scalar::kF32, 20}, {"effectsMask", Scalar::kU32, 24}};
constexpr Field kLookAtRange[] = {{"head", Scalar::kI32, 8}, {"invertLookAt", Scalar::kI32, 12}, {"yawLimitMin", Scalar::kF32, 16}, {"yawLimitMax", Scalar::kF32, 20}, {"maxDistance", Scalar::kF32, 24}};
constexpr Field kJointLimitsOffset[] = {
    {"jointRef", Scalar::kI32, 8}, {"enableYaw", Scalar::kI32, 12}, {"yawLimitMin", Scalar::kF32, 16}, {"yawLimitMax", Scalar::kF32, 20}, {"enablePitch", Scalar::kI32, 24},
    {"pitchLimitMin", Scalar::kF32, 28}, {"pitchLimitMax", Scalar::kF32, 32}, {"offsetYaw", Scalar::kF32, 36}, {"offsetPitch", Scalar::kF32, 40}, {"offsetRoll", Scalar::kF32, 44},
    {"rotAcceleration", Scalar::kF32, 48}, {"rotMaxSpeed", Scalar::kF32, 52}, {"effectsMask", Scalar::kU32, 56},
};
constexpr Field kJointRef[] = {{"jointRef", Scalar::kI32, 8}};

// dbSkeletonType_e: each type's name, its entry's size and its extra's fields.
struct EntryType {
  std::string_view name;
  uint32_t size;
  std::span<const Field> fields;
};
constexpr EntryType kEntryTypes[] = {
    {"Null", kHeadBytes, {}},
    {"JointLimits", kHeadBytes + 40, kJointLimits},
    {"JointSet", kHeadBytes + 20, kJointSet},
    {"LookAtRange", kHeadBytes + 20, kLookAtRange},
    {"JointLimitsOffset", kHeadBytes + 52, kJointLimitsOffset},
    {"JointKeepRotation", kHeadBytes + 4, kJointRef},
    {"JointFreeze", kHeadBytes + 4, kJointRef},
};
constexpr uint32_t kTypeCount = sizeof(kEntryTypes) / sizeof(kEntryTypes[0]);

std::string SkeletonFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({SkeletonFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = SkeletonFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a skeleton caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> entries;
  std::map<std::string, uint32_t> counts;
  for (size_t at = 0;;) {
    if (data.size() - at < kHeadBytes) return fail(std::format("the entries end at +0x{:X} without their end entry", at));
    const uint32_t size = LoadBigU32(data.data() + at);
    const uint32_t type = LoadBigU32(data.data() + at + 4);
    if (type >= kTypeCount) return fail(std::format("its entry at +0x{:X} is of type {}, which dbSkeletonType_e does not have", at, type));
    const EntryType& kind = kEntryTypes[type];
    if (size != kind.size || data.size() - at < size) return fail(std::format("its {} entry at +0x{:X} is {} bytes long, not {}", kind.name, at, size, kind.size));
    if (type == 0) {
      if (at + size != data.size()) return fail(std::format("{} bytes follow its end entry", data.size() - at - size));
      break;
    }
    const std::span<const uint8_t> record = data.subspan(at, size);
    Json entry = {{"type", kind.name}};
    std::string why;
    if (!fields::Write(kind.fields, record, work.aid_names, entry, &why) || !fields::RestZero(kind.fields, record, kHeadBytes, &why)) return fail(std::format("its {} entry at +0x{:X}: {}", kind.name, at, why));
    entries.push_back(std::move(entry));
    ++counts[std::string(kind.name)];
    at += size;
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"entries", entries}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"entries", entries.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "entries"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("entries", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  for (const OutputRecord* record : outputs) {
    if (!record->facts.contains("types")) continue;
    for (const auto& [name, count] : record->facts["types"].items()) counts[name] += count.get<uint64_t>();
  }
  std::string list;
  for (const auto& [name, count] : counts) list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  summary.lines.push_back(std::format("Skeletons: {} assets, entries {}", outputs.size(), list));
}

}  // namespace

extern const Converter kSkeletonConverter;
const Converter kSkeletonConverter{
    .name = "skeleton",
    .option = "skeletons",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"skeleton.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
