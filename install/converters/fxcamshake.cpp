// The fxcamshake converter (docs/native_install.md 10.4): the 3 fx camera shake assets, aid_fxcamshake_<name>, each to
// one json file, content/fxcamshake/<name>.json. An fx camera shake asset is a camera shake camShakeExecAsset starts
// (the fights' hits: fighthitsmall, fighthitmedium, fighthitlarge, named by callouts).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian, 20 bytes: the beta PDB's
// camShakeDb_s, direction, power, decay, radiusInner and radiusOuter (a shake with a position and an outer radius is
// local to it). The json keeps them by the PDB's names:
//
//   {"asset": "aid_fxcamshake_pinata_fighthitsmall", "aid": "3b93cbfdfbd8e0b4", "direction": 0, "power": 1, "decay": 4, "radiusInner": 0, "radiusOuter": 0}
//
// Refused: an asset that is not 20 bytes.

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
constexpr std::string_view kTypes[] = {"fxcamshake"};
constexpr std::string_view kFolder = "fxcamshake/";

// camShakeDb_s.
constexpr Field kCamShakeDb[] = {{"direction", Scalar::kI32, 0}, {"power", Scalar::kF32, 4}, {"decay", Scalar::kF32, 8}, {"radiusInner", Scalar::kF32, 12}, {"radiusOuter", Scalar::kF32, 16}};
constexpr uint32_t kAssetBytes = 20;

std::string ShakeFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ShakeFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ShakeFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an fxcamshake caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() != kAssetBytes) return fail(std::format("it is {} bytes, not the {} of a camShakeDb_s", data.size(), kAssetBytes));
  Json shake = Json::object();
  std::string why;
  if (!fields::Write(kCamShakeDb, data, work.aid_names, shake, &why)) return fail(why);
  file.bytes = fields::Document(work.owner, shake, {});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (!outputs.empty()) summary.lines.push_back(std::format("Fx camera shakes: {} assets", outputs.size()));
}

}  // namespace

extern const Converter kFxCamShakeConverter;
const Converter kFxCamShakeConverter{
    .name = "fxcamshake",
    .option = "fxcamshakes",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"fxcamshake.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
