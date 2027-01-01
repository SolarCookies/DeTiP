// The turningcircle converter (docs/native_install.md 10.4): the 127 turning circle assets, aid_turningcircle_<name>,
// each to one json file, content/turningcircle/<name>.json. A turning circle asset gives an actor kind the radius it
// turns in for each gait (its stats name it; entityBodyPinataInit opens it, and the body, path and tiptoe states read the
// radius for the animation's speed).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian, 140 bytes: the beta PDB's
// turningCircleInst_s, five turningCircleRadius_s (walk, run, tiptoe, swimslow, swimfast), each animSpeedMin,
// animSpeedMax and radius[5], the radius at five steps of the speed between them. The json keeps them by the PDB's names:
//
//   {"asset": "aid_turningcircle_pinata_actor_animal_ant", "aid": "88a86d359fd9001a",
//    "walk": {"animSpeedMin": 0.8, "animSpeedMax": 0.976, "radius": [2.6, 2.7, 2.8, 3.1, 3.2]}, "run": {...}, ...}
//
// Refused: an asset that is not 140 bytes.

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"turningcircle"};
constexpr std::string_view kFolder = "turningcircle/";

// turningCircleInst_s: its five gaits in order, each a turningCircleRadius_s of 28 bytes.
constexpr std::string_view kGaits[] = {"walk", "run", "tiptoe", "swimslow", "swimfast"};
constexpr uint32_t kRadiusBytes = 28, kSteps = 5;
constexpr uint32_t kAssetBytes = kRadiusBytes * (sizeof(kGaits) / sizeof(kGaits[0]));

std::string CircleFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({CircleFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = CircleFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a turningcircle caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() != kAssetBytes) {
    file.problem = std::format("it is {} bytes, not the {} of a turningCircleInst_s", data.size(), kAssetBytes);
    files.push_back(std::move(file));
    return;
  }

  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {}", Json(work.owner.name).dump(), Json(work.owner.aid).dump());
  uint32_t at = 0;
  for (const std::string_view gait : kGaits) {
    Json radius = Json::array();
    for (uint32_t step = 0; step < kSteps; ++step) radius.push_back(fields::FloatJson(LoadBigU32(data.data() + at + 8 + 4 * step)));
    const Json record = {{"animSpeedMin", fields::FloatJson(LoadBigU32(data.data() + at))}, {"animSpeedMax", fields::FloatJson(LoadBigU32(data.data() + at + 4))}, {"radius", std::move(radius)}};
    text += std::format(",\n {}: {}", Json(gait).dump(), record.dump());
    at += kRadiusBytes;
  }
  text += "\n}\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (!outputs.empty()) summary.lines.push_back(std::format("Turning circles: {} assets", outputs.size()));
}

}  // namespace

extern const Converter kTurningCircleConverter;
const Converter kTurningCircleConverter{
    .name = "turningcircle",
    .option = "turningcircles",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"turningcircle.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
