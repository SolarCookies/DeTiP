// The expression converter (docs/native_install.md 10.4): the 20 expression assets, aid_expression_<name>, each to one
// json file, content/expression/<name>.json. The type holds two kinds, told apart by their names:
//
// * The expression params (aid_expression_pinata_bodyparams_<character>, 11), which a pinata kind's stats name: the
//   beta PDB's pinatajuiceExpressionParams_s, 152 bytes. GabbleTime (flMin, flMax: the seconds between speech
//   variations), then nine avatarExpressionParams_s (strExpressionHappy, _Sad, _Angry, _Surprised, strVisemeClosed, _O,
//   _M, _E, _A), each dataAid (an aid, the expression database asset) and blendTime, padded to 16 bytes.
// * The expression databases (aid_expression_pinata_database_<expression>, 9), which those name: a run of the PDB's
//   avatarExpressionDatabase_s, blendShapeId (a morph target) and value (its weight), 8 bytes each.
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. The json keeps the members by
// the PDB's names:
//
//   {"asset": "aid_expression_pinata_bodyparams_helper_dedos", "aid": "0d3bc04594548ef3",
//    "GabbleTime": {"flMin": 0.05, "flMax": 0.1}, "strExpressionHappy": {"dataAid": "aid_expression_pinata_database_happy",
//    "blendTime": 1.0}, ...}
//   {"asset": "aid_expression_pinata_database_happy", "aid": "0c034569a38159ae", "values": [{"blendShapeId": 7, "value": 1.0}]}
//
// Refused: an asset named as neither kind, params that are not 152 bytes or whose padding is not zero, a database that
// is empty or not a whole number of pairs.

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
constexpr std::string_view kTypes[] = {"expression"};
constexpr std::string_view kFolder = "expression/";
constexpr std::string_view kParamsPrefix = "aid_expression_pinata_bodyparams_";
constexpr std::string_view kDatabasePrefix = "aid_expression_pinata_database_";

// pinatajuiceExpressionParams_s: GabbleTime, then the nine expressions of 16 bytes from +8.
constexpr Field kGabbleTime[] = {{"flMin", Scalar::kF32, 0}, {"flMax", Scalar::kF32, 4}};
constexpr std::string_view kExpressions[] = {"strExpressionHappy", "strExpressionSad", "strExpressionAngry", "strExpressionSurprised", "strVisemeClosed", "strVisemeO", "strVisemeM", "strVisemeE", "strVisemeA"};
constexpr uint32_t kExpressionCount = sizeof(kExpressions) / sizeof(kExpressions[0]);
constexpr uint32_t kExpressionsAt = 8, kExpressionBytes = 16;
constexpr uint32_t kParamsBytes = kExpressionsAt + kExpressionCount * kExpressionBytes;
constexpr Field kExpression[] = {{"dataAid", Scalar::kAid, 0}, {"blendTime", Scalar::kF32, 8}};

// avatarExpressionDatabase_s.
constexpr Field kPair[] = {{"blendShapeId", Scalar::kI32, 0}, {"value", Scalar::kF32, 4}};
constexpr uint32_t kPairBytes = 8;

std::string ExpressionFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ExpressionFile(owner), owner.name});
}

// The params' members by name; false with *why set for params of another size or with bytes their members do not hold.
bool ParamsJson(std::span<const uint8_t> data, const AidNames& aids, Json& head, std::string* why) {
  if (data.size() != kParamsBytes) {
    *why = std::format("expression params are {} bytes, not {}", data.size(), kParamsBytes);
    return false;
  }
  Json gabble = Json::object();
  if (!fields::Write(kGabbleTime, data.subspan(0, kExpressionsAt), aids, gabble, why)) return false;
  head["GabbleTime"] = std::move(gabble);
  for (uint32_t i = 0; i < kExpressionCount; ++i) {
    const std::span<const uint8_t> record = data.subspan(kExpressionsAt + i * kExpressionBytes, kExpressionBytes);
    Json expression = Json::object();
    if (!fields::Write(kExpression, record, aids, expression, why) || !fields::RestZero(kExpression, record, 0, why)) {
      *why = std::format("{}: {}", kExpressions[i], *why);
      return false;
    }
    head[std::string(kExpressions[i])] = std::move(expression);
  }
  return true;
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ExpressionFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an expression caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::string why;
  Json head = Json::object();
  std::vector<Json> values;
  std::string kind;
  if (work.owner.name.starts_with(kParamsPrefix)) {
    kind = "params";
    if (!ParamsJson(data, work.aid_names, head, &why)) return fail(why);
  } else if (work.owner.name.starts_with(kDatabasePrefix)) {
    kind = "database";
    if (data.empty() || data.size() % kPairBytes != 0) return fail(std::format("an expression database of {} bytes is not a whole number of 8 byte pairs", data.size()));
    for (size_t at = 0; at < data.size(); at += kPairBytes) {
      Json pair = Json::object();
      if (!fields::Write(kPair, data.subspan(at, kPairBytes), work.aid_names, pair, &why)) return fail(why);
      values.push_back(std::move(pair));
    }
  } else {
    return fail(std::format("its name is neither {}<name> (expression params) nor {}<name> (an expression database)", kParamsPrefix, kDatabasePrefix));
  }

  if (kind == "params") {
    file.bytes = fields::Document(work.owner, head, {});
  } else {
    file.bytes = fields::Document(work.owner, head, {{"values", values}});
  }
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"kind", kind}, {"values", values.size()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "kind", "values"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), facts.value("kind", ""), std::to_string(facts.value("values", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint32_t params = 0, databases = 0;
  uint64_t values = 0;
  for (const OutputRecord* record : outputs) {
    (record->facts.value("kind", "") == "params" ? params : databases) += 1;
    values += record->facts.value("values", 0u);
  }
  summary.lines.push_back(std::format("Expressions: {} params, {} databases of {} pairs", params, databases, values));
}

}  // namespace

extern const Converter kExpressionConverter;
const Converter kExpressionConverter{
    .name = "expression",
    .option = "expressions",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"expression.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
