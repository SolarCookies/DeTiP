// The expression loader: an expression asset (aid_expression_<name>), installed as content/expression/<name>.json by the
// installer's expression converter (install/converters/expression.cpp, docs/native_install.md 10.4). The type
// holds two kinds, told apart by their fields, each given to the game as its native record:
//
// * expression params (the json has "GabbleTime"): pinatajuice::pinatajuiceExpressionParams_s
//   (game/pinatajuice/pinatajuice_types.h), GabbleTime's flMin and flMax and the nine expressions by their names, each
//   its dataAid (an expression database asset, or empty for none) and blendTime; pinatajuiceExpressionSetupParams copies
//   them to an avatar.
// * an expression database (the json has "values"): avatar::avatarExpressionDatabaseAsset_s (game/avatar/
//   avatar_types.h), its pairs in order, each blendShapeId and value; avatarExpressionConstruct opens them.
//
// A json of neither kind, a missing member, or a database without pairs is refused, naming it.

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/avatar/avatar_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::assets {

namespace {

bool LoadParams(const LoadRequest& request, records::Json& fields, const nlohmann::json& document, Loaded& out, std::string* problem) {
  pinatajuice::pinatajuiceExpressionParams_s params = {};
  fields.Begin(document["GabbleTime"], "GabbleTime");
  fields.Read("flMin", params.GabbleTime.flMin);
  fields.Read("flMax", params.GabbleTime.flMax);
  for (uint32_t i = 0; i < pinatajuice::kExpressionAnimCount; ++i) {
    const char* const name = pinatajuice::kExpressionParamNames[i];
    avatar::avatarExpressionParams_s& expression = params.*pinatajuice::kExpressionParams[i];
    const auto found = document.find(name);
    if (found == document.end()) {
      fields.Refuse(std::format("it lacks the expression \"{}\"", name));
      continue;
    }
    fields.Begin(*found, name);
    fields.Aid("dataAid", request.index, expression.aid);
    fields.Read("blendTime", expression.blendTime);
  }
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool LoadDatabase(records::Json& fields, const nlohmann::json& document, Loaded& out, std::string* problem) {
  avatar::avatarExpressionDatabaseAsset_s database;
  const nlohmann::json* values = fields.List(document, "values");
  for (size_t i = 0; values != nullptr && i < values->size(); ++i) {
    fields.Begin((*values)[i], std::format("value {}", i));
    avatar::avatarExpressionDatabase_s& pair = database.values.emplace_back();
    fields.Read("blendShapeId", pair.blendShapeId);
    fields.Read("value", pair.value);
  }
  if (values != nullptr && values->empty()) {
    fields.Refuse("an expression database needs at least one pair (the avatar reads the first of each)");
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(database) + database.values.size() * sizeof(avatar::avatarExpressionDatabase_s));
  return fields.Give(std::move(database), bytes, out, problem);
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  if (document.contains("GabbleTime")) {
    return LoadParams(request, fields, document, out, problem);
  }
  if (document.contains("values")) {
    return LoadDatabase(fields, document, out, problem);
  }
  *problem = request.file.string() + " is neither expression params (\"GabbleTime\") nor an expression database (\"values\")";
  return false;
}

}  // namespace

extern const Loader kLoaderExpression;
const Loader kLoaderExpression{
    .type = "expression",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
