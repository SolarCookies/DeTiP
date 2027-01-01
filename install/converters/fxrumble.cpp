// The fxrumble converter (docs/native_install.md 10.4): the 62 fx rumble assets, aid_fxrumble_<name>, each to one json
// file, content/fxrumble/<name>.json. An fx rumble asset is a pad rumble effect: how long it lasts and how each of the
// pad's two motors rumbles over that time and over the distance from where it plays (padHardwareRumbleExecAsset opens
// it for a particle's OnHit_InsertRumble, an animation's InsertRumble event or a callout).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian, 224 bytes: the beta PDB's
// dbPadRumble_s, its time, two dbPadRumble_Motor_s (timeLine[10] and inOutFade[10], the spline keys of the power over
// the effect's time and across the distance band; osc, the oscillation's min, max, rate and phase; prim, the band's
// innerRadius and outerRadius and the speed its wave spreads at) and localEffect. The json keeps them by the PDB's names:
//
//   {"asset": "aid_fxrumble_pinata_hitsmall", "aid": "...", "time": 0.25, "localEffect": 0, "motors": [
//    {"timeLine": [10 numbers], "inOutFade": [10 numbers], "osc": {"min": 0, "max": 0, "rate": 0, "phase": 0}, "prim": {"innerRadius": 0, "outerRadius": 0, "speed": 0}},
//    {...}
//   ]}
//
// Refused: an asset that is not 224 bytes.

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
constexpr std::string_view kTypes[] = {"fxrumble"};
constexpr std::string_view kFolder = "fxrumble/";

constexpr uint32_t kAssetBytes = 224;    // dbPadRumble_s
constexpr uint32_t kMotorsAt = 4;
constexpr uint32_t kMotorBytes = 108;    // dbPadRumble_Motor_s
constexpr uint32_t kMotors = 2;
constexpr uint32_t kKeys = 10;           // timeLine and inOutFade
constexpr uint32_t kLocalEffectAt = 220;

// A motor's osc and prim, from the motor's start.
constexpr Field kOsc[] = {{"min", Scalar::kF32, 80}, {"max", Scalar::kF32, 84}, {"rate", Scalar::kF32, 88}, {"phase", Scalar::kF32, 92}};
constexpr Field kPrim[] = {{"innerRadius", Scalar::kF32, 96}, {"outerRadius", Scalar::kF32, 100}, {"speed", Scalar::kF32, 104}};

std::string RumbleFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({RumbleFile(owner), owner.name});
}

// A run of float keys as a json list.
Json Keys(std::span<const uint8_t> motor, uint32_t at) {
  Json keys = Json::array();
  for (uint32_t i = 0; i < kKeys; ++i) keys.push_back(fields::FloatJson(LoadBigU32(motor.data() + at + 4 * i)));
  return keys;
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = RumbleFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an fxrumble caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() != kAssetBytes) return fail(std::format("it is {} bytes, not the {} of a dbPadRumble_s", data.size(), kAssetBytes));

  std::vector<Json> motors;
  std::string why;
  for (uint32_t m = 0; m < kMotors; ++m) {
    const std::span<const uint8_t> motor = data.subspan(kMotorsAt + m * kMotorBytes, kMotorBytes);
    Json osc = Json::object(), prim = Json::object();
    if (!fields::Write(kOsc, motor, work.aid_names, osc, &why) || !fields::Write(kPrim, motor, work.aid_names, prim, &why)) return fail(std::format("motor {}: {}", m, why));
    motors.push_back({{"timeLine", Keys(motor, 0)}, {"inOutFade", Keys(motor, 4 * kKeys)}, {"osc", std::move(osc)}, {"prim", std::move(prim)}});
  }
  const int32_t localEffect = int32_t(LoadBigU32(data.data() + kLocalEffectAt));
  const Json head = {{"time", fields::FloatJson(LoadBigU32(data.data()))}, {"localEffect", localEffect}};
  file.bytes = fields::Document(work.owner, head, {{"motors", motors}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"local", localEffect}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "local_effect"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("local", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t local = 0;
  for (const OutputRecord* record : outputs) local += record->facts.value("local", 0) != 0 ? 1 : 0;
  summary.lines.push_back(std::format("Fx rumbles: {} assets, {} of them local effects", outputs.size(), local));
}

}  // namespace

extern const Converter kFxRumbleConverter;
const Converter kFxRumbleConverter{
    .name = "fxrumble",
    .option = "fxrumbles",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"fxrumble.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
