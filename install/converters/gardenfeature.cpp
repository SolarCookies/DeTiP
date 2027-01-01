// The gardenfeature converter (docs/native_install.md 10.4): the 37 garden feature assets, aid_gardenfeature_<name>,
// each to one json file, content/gardenfeature/<name>.json. A garden feature is a set piece a garden places at a marker
// or at random spots of a feature class: surfaces raked into the ground (sand, water, snow, flower beds), single tags
// (plants, props, animals) and random tags of a tag group, each at its offset from the marker
// (game/garden/garden_feature_types.h; gardenFeatureInstAlloc and the garden feature scene controller read them).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of features, each
// the beta PDB's structure of its opCodeEnum (gardenFeatureType_e), starting with gardenFeature_Null_Structure_s
// (sizeOf, the bytes to the next feature, and common.opCodeEnum), ended by a Null feature (8 bytes):
//
//   gardenFeature_Surface (1)    gardenFeature_Surface_Structure_s, 1032 bytes: tag, rasterStep, area (cursorArea_s)
//   gardenFeature_Tag (2)        gardenFeature_Tag_Structure_s, 36 bytes: tag, pos, pyr
//   gardenFeature_TagGroup (3)   gardenFeature_TagGroup_Structure_s, 164 bytes: tagGroupAid (128 byte text), pos, pyr,
//                                onlyAddTagsNotAlreadyPresent
//
// Retail's tag is the supportPinataTag_e number where the beta had its 256 byte name, and the surface's area is the
// retail cursorArea_s: 50 points of 20 bytes (pos, a yaw and a spade, both 0 in every asset) and the count, then the
// cursor's own fields (0). The json keeps the features in order by the PDB's names, one a line, the area's points up
// to the last one that is not all zero (a point past numVertices is kept: one of pond_donut's surfaces has 20 where it
// counts 7):
//
//   {"asset": "aid_gardenfeature_pinata_puddle", "aid": "4e56239b8a83f1b2", "features": [
//    {"opCodeEnum": "Surface", "tag": 675, "rasterStep": 3.0, "area": {"numVertices": 7, "vertices": [{"x": -12.33495, "y": 0.0, "z": -1.415725}, ...]}}
//   ], "afterEnd": []}
//
// and, in other assets, {"opCodeEnum": "Tag", "tag": 1080, "pos": {"x": ..., "y": ..., "z": ...}, "pyr": {"p": ..., "y":
// ..., "r": ...}} and {"opCodeEnum": "TagGroup", "tagGroupAid": "aid_taggroup_pinata_basic_avatar_bifplant_buttercup",
// "pos": {...}, "pyr": {...}, "onlyAddTagsNotAlreadyPresent": 0}.
//
// One asset, aid_gardenfeature_pinata_oaktreeclump, holds seven tag groups and a second Null feature after its first
// one, which no reader reaches; they are kept as "afterEnd" and not loaded.
//
// Refused: a type past TagGroup, a size that is not its type's, a feature past the asset's end, a byte no member holds
// that is not zero, text without its zero, an area counting more than 50 points, an asset whose features do not end in
// a Null feature at its last byte.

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
constexpr std::string_view kTypes[] = {"gardenfeature"};
constexpr std::string_view kFolder = "gardenfeature/";
constexpr uint32_t kHeadBytes = 8;  // gardenFeature_Null_Structure_s

// gardenFeatureType_e: each type's name and its structure's size.
struct FeatureType {
  std::string_view name;
  uint32_t size;
};
constexpr FeatureType kFeatureTypes[] = {{"Null", kHeadBytes}, {"Surface", 1032}, {"Tag", 36}, {"TagGroup", 164}};
constexpr uint32_t kTypeCount = sizeof(kFeatureTypes) / sizeof(kFeatureTypes[0]);
constexpr uint32_t kSurface = 1, kTag = 2;  // and 3, TagGroup

// The surface's area (cursorArea_s from +16): 50 points of 20 bytes (pos, then a yaw and a spade), the count after them.
constexpr uint32_t kAreaAt = 16, kPointBytes = 20, kMaxPoints = 50;
constexpr uint32_t kCountAt = kAreaAt + kPointBytes * kMaxPoints;

// mlVec and mlRot_s: three floats by the PDB's names.
constexpr std::string_view kVecNames[] = {"x", "y", "z"};
constexpr std::string_view kRotNames[] = {"p", "y", "r"};

std::string FeatureFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

// Three floats at `at` as an object of the names given, and their fields marked as held.
Json Triple(std::span<const uint8_t> record, uint32_t at, const std::string_view (&names)[3], std::vector<Field>& held) {
  Json object = Json::object();
  for (uint32_t i = 0; i < 3; ++i) {
    object[std::string(names[i])] = fields::FloatJson(LoadBigU32(record.data() + at + 4 * i));
    held.push_back({names[i], Scalar::kF32, at + 4 * i});
  }
  return object;
}

// One feature of a type that is not Null into its json; false with *why set when a byte of it is not what it holds.
bool FeatureJson(uint32_t type, std::span<const uint8_t> record, const AidNames& aids, Json& feature, std::string* why) {
  std::vector<Field> held = {{"sizeOf", Scalar::kU32, 0}, {"opCodeEnum", Scalar::kI32, 4}};
  feature = {{"opCodeEnum", kFeatureTypes[type].name}};
  if (type == kSurface) {
    const Field members[] = {{"tag", Scalar::kI32, 8}, {"rasterStep", Scalar::kF32, 12}};
    if (!fields::Write(members, record, aids, feature, why)) return false;
    held.insert(held.end(), std::begin(members), std::end(members));
    const uint32_t count = LoadBigU32(record.data() + kCountAt);
    if (count > kMaxPoints) {
      *why = std::format("its area counts {} points, more than the {} it holds", count, kMaxPoints);
      return false;
    }
    held.push_back({"numVertices", Scalar::kU32, kCountAt});
    // The points written: up to numVertices, and on to the last one whose position is not all zero.
    uint32_t points = count;
    for (uint32_t i = count; i < kMaxPoints; ++i) {
      bool zero = true;
      for (uint32_t b = 0; b < 12; ++b) zero = zero && record[kAreaAt + kPointBytes * i + b] == 0;
      if (!zero) points = i + 1;
    }
    Json vertices = Json::array();
    for (uint32_t i = 0; i < points; ++i) vertices.push_back(Triple(record, kAreaAt + kPointBytes * i, kVecNames, held));
    feature["area"] = {{"numVertices", count}, {"vertices", std::move(vertices)}};
  } else if (type == kTag) {
    const Field members[] = {{"tag", Scalar::kI32, 8}};
    if (!fields::Write(members, record, aids, feature, why)) return false;
    held.insert(held.end(), std::begin(members), std::end(members));
    feature["pos"] = Triple(record, 12, kVecNames, held);
    feature["pyr"] = Triple(record, 24, kRotNames, held);
  } else {
    const Field text[] = {{"tagGroupAid", Scalar::kText, 8, 128}};
    if (!fields::Write(text, record, aids, feature, why)) return false;
    held.push_back(text[0]);
    feature["pos"] = Triple(record, 136, kVecNames, held);
    feature["pyr"] = Triple(record, 148, kRotNames, held);
    const Field flag[] = {{"onlyAddTagsNotAlreadyPresent", Scalar::kI32, 160}};
    if (!fields::Write(flag, record, aids, feature, why)) return false;
    held.push_back(flag[0]);
  }
  return fields::RestZero(held, record, 0, why);
}

// A run of features from `at` up to its Null feature, each into `out`; `at` left past the Null feature. False with
// *why set when the run is not whole.
bool ReadRun(std::span<const uint8_t> data, size_t& at, const AidNames& aids, std::vector<Json>& out, std::map<std::string, uint32_t>& counts, std::string* why) {
  while (true) {
    if (data.size() - at < kHeadBytes) {
      *why = std::format("its features end at +0x{:X} without a Null feature", at);
      return false;
    }
    const uint32_t size = LoadBigU32(data.data() + at);
    const uint32_t type = LoadBigU32(data.data() + at + 4);
    if (type >= kTypeCount) {
      *why = std::format("its feature at +0x{:X} has opCodeEnum {}, which gardenFeatureType_e does not have", at, type);
      return false;
    }
    if (size != kFeatureTypes[type].size || data.size() - at < size) {
      *why = std::format("its {} feature at +0x{:X} is {} bytes long, not {}", kFeatureTypes[type].name, at, size, kFeatureTypes[type].size);
      return false;
    }
    if (type == 0) {
      at += size;
      return true;
    }
    Json feature;
    if (!FeatureJson(type, data.subspan(at, size), aids, feature, why)) {
      *why = std::format("its {} feature at +0x{:X}: {}", kFeatureTypes[type].name, at, *why);
      return false;
    }
    out.push_back(std::move(feature));
    ++counts[std::string(kFeatureTypes[type].name)];
    at += size;
  }
}

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({FeatureFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = FeatureFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a gardenfeature caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> features, afterEnd;
  std::map<std::string, uint32_t> counts, afterCounts;
  size_t at = 0;
  std::string why;
  if (!ReadRun(data, at, work.aid_names, features, counts, &why)) return fail(why);
  // What follows the first Null feature, which no reader reaches: more runs, each ended by its Null feature.
  while (at < data.size()) {
    if (!ReadRun(data, at, work.aid_names, afterEnd, afterCounts, &why)) return fail("after its end: " + why);
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"features", features}, {"afterEnd", afterEnd}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"features", features.size()}, {"after_end", afterEnd.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "features", "after_end"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("features", 0)), std::to_string(facts.value("after_end", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  uint64_t afterEnd = 0;
  for (const OutputRecord* record : outputs) {
    afterEnd += record->facts.value("after_end", 0u);
    if (!record->facts.contains("types")) continue;
    for (const auto& [name, count] : record->facts["types"].items()) counts[name] += count.get<uint64_t>();
  }
  std::string list;
  for (const auto& [name, count] : counts) list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  summary.lines.push_back(std::format("Garden features: {} assets, features {}; {} after an end", outputs.size(), list, afterEnd));
}

}  // namespace

extern const Converter kGardenFeatureConverter;
const Converter kGardenFeatureConverter{
    .name = "gardenfeature",
    .option = "gardenfeatures",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"gardenfeature.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
