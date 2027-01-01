#include "game/modding/models/model_asset.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>
#include <vector>

#include "assets/authored/authored_look.h"
#include "assets/authored/authored_plot.h"
#include "assets/authored/authored_shape.h"
#include "assets/authored/authored_solid.h"
#include "fabric/content/content.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_asset.h"
#include "game/modding/things/thing_names.h"

namespace detip::native::modding::models {

namespace {

using json = nlohmann::json;
using fabric::content::PropertyType;
using things::FieldOf;
using things::Lines;
using things::TextOf;

constexpr double kShortest = 0.1;
constexpr double kLongest = 1000.0;

// The numbers and the names a material's entry can hold.
struct NumberPart {
  std::string_view name;
  double least;
  double most;
  std::optional<double> ModelMaterial::*value;
};
constexpr std::array kNumbers = {
    NumberPart{"hair", 0.0, 10.0, &ModelMaterial::hair},
    NumberPart{"pattern", 0.1, 100.0, &ModelMaterial::pattern},
    NumberPart{"shade", 0.0, 1.0, &ModelMaterial::shade},
    NumberPart{"shine", 0.0, 100.0, &ModelMaterial::shine},
    NumberPart{"solid", 0.0, 1.0, &ModelMaterial::solid},
    NumberPart{"marks", 0.0, 1.0, &ModelMaterial::marks},
    NumberPart{"edge", 0.0, 1.0, &ModelMaterial::edge},
};
struct NamePart {
  std::string_view name;
  std::string ModelMaterial::*value;
};
constexpr std::array kNames = {NamePart{"look", &ModelMaterial::look}, NamePart{"picture", &ModelMaterial::picture}, NamePart{"bald", &ModelMaterial::bald}, NamePart{"fur", &ModelMaterial::fur}, NamePart{"collision", &ModelMaterial::collision}};

constexpr std::string_view kAccessories = "accessories";
constexpr std::string_view kSoil = "soil";  // of "ground": the plot as it is without one
constexpr std::array<std::string_view, 3> kWorn = {"head", "body", "limbs"};
constexpr double kSmallest = 0.05;
constexpr double kLargest = 20.0;

constexpr std::string_view kShapes = "shapes";
constexpr std::string_view kWildcardList = "wildcards";

constexpr std::string_view kParts = "parts";
constexpr std::array<std::string_view, 3> kWhich = {"bones", "where", "clear"};  // what says which triangles a part is

template <typename Kinds>
std::vector<std::string> NamesOf(const Kinds& kinds) {
  std::vector<std::string> names;
  for (const auto& kind : kinds) {
    names.emplace_back(kind.name);
  }
  return names;
}

// The names in a sentence: "fur, paper or eye".
std::string OneOf(const std::vector<std::string>& names) {
  std::string list;
  for (size_t i = 0; i < names.size(); ++i) {
    list += (i == 0 ? "" : i + 1 == names.size() ? " or " : ", ") + names[i];
  }
  return list;
}

std::string EntryProblem(const std::string& part, const json& value) {
  if (const auto number = std::ranges::find(kNumbers, part, &NumberPart::name); number != kNumbers.end()) {
    return value.is_number() && value.get<double>() >= number->least && value.get<double>() <= number->most ? std::string() : std::format("is not a number from {} to {}", number->least, number->most);
  }
  if (std::ranges::find(kNames, part, &NamePart::name) == kNames.end()) {
    return "is nothing: look, picture, bald, fur, hair, pattern, shade, shine, solid, marks, edge, collision or parts";
  }
  if (!value.is_string()) {
    return "is not a text";
  }
  const std::string name = value.get<std::string>();
  if (part == "look" && assets::authored::FindLookKind(name) == nullptr) {
    const std::vector<std::string> looks = NamesOf(assets::authored::LookKinds());
    return std::format("is not a look: {}{}", OneOf(looks), things::DidYouMean(name, looks));
  }
  if (part == "collision" && assets::authored::FindSolidKind(name) == nullptr) {
    const std::vector<std::string> kinds = NamesOf(assets::authored::SolidKinds());
    return std::format("is not a kind of ground: {}{}", OneOf(kinds), things::DidYouMean(name, kinds));
  }
  return {};
}

// A material's look or that of one of its parts, but for what only one of them has.
void CheckLook(const std::string& what, const json& given, Lines& problems) {
  for (const auto& [part, value] : given.items()) {
    if (const std::string problem = EntryProblem(part, value); !problem.empty()) {
      problems.push_back(std::format("{}: \"{}\" {}", what, part, problem));
    }
  }
  if (!TextOf(given, "bald").empty() && !TextOf(given, "fur").empty()) {
    problems.push_back(std::format("{}: \"bald\" and \"fur\" say the same thing twice", what));
  }
}

void CheckPart(const std::string& what, const json& part, Lines& problems) {
  if (!part.is_object() || std::ranges::count_if(kWhich, [&](std::string_view which) { return part.contains(which); }) != 1) {
    problems.push_back(std::format("{} is not an object with one of \"bones\", \"where\" and \"clear\", which says what it is", what));
    return;
  }
  if (part.contains("bones") && (!things::IsListOfNames(part["bones"]) || part["bones"].empty())) {
    problems.push_back(std::format("{}: \"bones\" is not a list of bones", what));
  }
  if (part.contains("where") && TextOf(part, "where").empty()) {
    problems.push_back(std::format("{}: \"where\" is not a Texture asset", what));
  }
  if (part.contains("clear") && part["clear"] != true) {
    problems.push_back(std::format("{}: \"clear\" is not true", what));
  }
  json look = part;
  for (const std::string_view which : kWhich) {
    look.erase(std::string(which));
  }
  CheckLook(what, look, problems);
}

bool IsMove(const json& move) {
  return move.is_array() && move.size() == 3 && std::ranges::all_of(move, [](const json& each) { return each.is_number() && std::fabs(each.get<double>()) <= kLongest; });
}

void CheckAccessories(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, kAccessories, problems)) {
    return;
  }
  for (const auto& [part, given] : FieldOf(asset, kAccessories).items()) {
    if (std::ranges::find(kWorn, part) == kWorn.end() || !given.is_object()) {
      problems.push_back(std::format("accessories \"{}\" is not head, body or limbs with an object of \"size\" and \"move\"", part));
      continue;
    }
    if (given.contains("size") && (!given["size"].is_number() || given["size"].get<double>() < kSmallest || given["size"].get<double>() > kLargest)) {
      problems.push_back(std::format("accessories \"{}\": \"size\" is not a number from {} to {}", part, kSmallest, kLargest));
    }
    if (given.contains("move") && !IsMove(given["move"])) {
      problems.push_back(std::format("accessories \"{}\": \"move\" is not a list of three numbers: to its left, up and forward", part));
    }
  }
}

void CheckShapes(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, kShapes, problems)) {
    return;
  }
  std::vector<std::string> roles = NamesOf(assets::authored::ShapeRoles());
  roles.emplace_back(assets::authored::kNoShapeRole);
  for (const auto& [key, role] : FieldOf(asset, kShapes).items()) {
    if (const std::string name = role.is_string() ? role.get<std::string>() : std::string(); std::ranges::find(roles, name) == roles.end()) {
      problems.push_back(std::format("shapes \"{}\" is not {}{}", key, OneOf(roles), things::DidYouMean(name, roles)));
    }
  }
}

void CheckWildcards(const json& asset, Lines& problems) {
  const json& wildcards = FieldOf(asset, kWildcardList);
  if (wildcards.is_null()) {
    return;
  }
  const auto isNames = [](const json& each, const char* part) { return !each.contains(part) || things::IsListOfNames(each[part]); };
  if (!wildcards.is_array() || wildcards.size() > kWildcards || !std::ranges::all_of(wildcards, [&](const json& each) { return each.is_object() && isNames(each, "show") && isNames(each, "hide"); })) {
    problems.push_back(std::format("wildcards is not a list of up to {} objects, each with \"show\" and \"hide\", lists of the file's meshes", kWildcards));
  }
}

Lines CheckModel(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines problems;
  if (TextOf(asset, "mesh").empty()) {
    problems.push_back("it has no \"mesh\": the Mesh asset whose file it is made from");
  }
  if (const json& length = FieldOf(asset, "length"); length.is_number() && length.get<double>() != 0.0 && (length.get<double>() < kShortest || length.get<double>() > kLongest)) {
    problems.push_back(std::format("length {} is not from {} to {}", length.dump(), kShortest, kLongest));
  }
  if (const json& white = FieldOf(asset, "wild_white"); white.is_number() && !(white.get<double>() >= 0.0 && white.get<double>() <= 1.0)) {
    problems.push_back(std::format("wild_white {} is not from 0 to 1", white.dump()));
  }
  if (const std::string ground = TextOf(asset, "ground"); !ground.empty() && ground != kSoil && assets::authored::FindPlotGround(ground) == nullptr) {
    std::vector<std::string> kinds = NamesOf(assets::authored::PlotGrounds());
    kinds.emplace_back(kSoil);
    problems.push_back(std::format("ground \"{}\" is not {}{}", ground, OneOf(kinds), things::DidYouMean(ground, kinds)));
  }
  CheckAccessories(asset, problems);
  CheckShapes(asset, problems);
  CheckWildcards(asset, problems);
  if (!things::HasObject(asset, "materials", problems)) {
    return problems;
  }
  for (const auto& [name, material] : FieldOf(asset, "materials").items()) {
    if (!material.is_object()) {
      problems.push_back(std::format("materials \"{}\" is not an object with a \"look\"", name));
      continue;
    }
    const std::string what = std::format("materials \"{}\"", name);
    json look = material;
    look.erase(std::string(kParts));
    CheckLook(what, look, problems);
    if (things::HasObject(material, kParts, problems)) {
      for (const auto& [part, given] : material[kParts].items()) {
        CheckPart(std::format("{} part \"{}\"", what, part), given, problems);
      }
    }
  }
  return problems;
}

void ReadLook(const json& given, ModelMaterial& material) {
  for (const NamePart& part : kNames) {
    material.*part.value = TextOf(given, part.name);
  }
  for (const NumberPart& part : kNumbers) {
    if (const json& number = FieldOf(given, part.name); number.is_number()) {
      material.*part.value = number.get<double>();
    }
  }
}

}  // namespace

ModelAsset ReadModel(std::string path, std::string mod, const json& asset) {
  ModelAsset model{.path = std::move(path), .mod = std::move(mod), .mesh = TextOf(asset, "mesh"), .rig = TextOf(asset, "rig")};
  if (const json& length = FieldOf(asset, "length"); length.is_number()) {
    model.length = length.get<double>();
  }
  if (const json& collision = FieldOf(asset, "collision"); collision.is_boolean()) {
    model.collision = collision.get<bool>();
  }
  if (std::string ground = TextOf(asset, "ground"); ground != kSoil) {
    model.ground = std::move(ground);
  }
  for (const auto& [part, given] : FieldOf(asset, kAccessories).items()) {
    Wearing& wearing = model.accessories[part];
    wearing.size = given.value("size", wearing.size);
    wearing.move = given.value("move", wearing.move);
  }
  for (const auto& [key, role] : FieldOf(asset, kShapes).items()) {
    model.shapes[key] = role.get<std::string>();
  }
  if (const json& faces = FieldOf(asset, "faces"); faces.is_boolean()) {
    model.faces = faces.get<bool>();
  }
  if (const json& white = FieldOf(asset, "wild_white"); white.is_number() && white.get<double>() > 0.0) {
    model.wildWhite = white.get<double>();
  }
  if (const json& wildcards = FieldOf(asset, kWildcardList); wildcards.is_array()) {
    model.wildcards.emplace();
    for (size_t which = 0; which < wildcards.size(); ++which) {
      (*model.wildcards)[which] = {.show = wildcards[which].value("show", std::vector<std::string>()), .hide = wildcards[which].value("hide", std::vector<std::string>())};
    }
  }
  for (const auto& [name, given] : FieldOf(asset, "materials").items()) {
    ReadLook(given, model.materials[name]);
    for (const auto& [partName, partGiven] : FieldOf(given, kParts).items()) {
      ModelPart& part = model.parts[name].emplace_back();
      ReadLook(partGiven, part);
      part.name = partName;
      part.where = TextOf(partGiven, "where");
      part.clear = partGiven.contains("clear");
      if (partGiven.contains("bones")) {
        part.bones = partGiven["bones"].get<std::vector<std::string>>();
      }
    }
  }
  return model;
}

void DeclareModel() {
  fabric::content::DeclareAssetType({
      .path = std::string(kModelType),
      .kind = "model",
      .label = "Model",
      .help = "A model of the mod's own, from a glTF file, for a pinata or an item to have as its body",
      .fields = {
          {.name = "mesh", .type = {.type = PropertyType::kAsset, .of = "Mesh"}, .label = "Mesh", .help = "The glTF file, as a Mesh asset"},
          {.name = "rig", .type = {.type = PropertyType::kAsset, .of = std::string(kRigType)}, .label = "Rig", .help = "What its bones and clips are to the game. A model without bones needs none"},
          {.name = "length", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "Length", .help = "How long it is from front to back as it stands in the garden: a Whirlm is 8, a dragonfly 18, a dog 20, a horse 37. 0 leaves the file's own size"},
          {.name = "collision", .type = {.type = PropertyType::kBool}, .value = false, .label = "Collision", .help = "Whether it is stood on and walked into, triangle by triangle, as the land around a garden is. For a world's backdrop, not for a pinata. A material's collision says what is"},
          {.name = "ground", .type = {.type = PropertyType::kString}, .value = std::string(kSoil), .label = "Ground", .help = "For a world's backdrop: what the plot in the middle starts as: soil, sand, snow or grass"},
          things::FreeField("materials", "Materials", "How each of the file's materials looks, by its name: a look (fur, paper, eye, translucent or leaves) with picture, bald or fur, hair, pattern, shade and shine, or solid, marks and edge, its collision (ground, wall, camera or none), and parts of it that look another way"),
          things::FreeField("shapes", "Shape keys", "What the file's shape keys are to the game, by their names: blink, blink_bottom, angry, sad, sad_lids, happy, surprised, sick, sick2, big_right_eye, big_left_eye, small_right_eye, small_left_eye, ready, or none. Blink, Angry, Eyelid_Top and the like are known without it"),
          {.name = "faces", .type = {.type = PropertyType::kBool}, .value = true, .label = "Faces", .help = "Whether it blinks, shuts its eyes and pulls faces as the game's pinatas do in the clips of its file that move no shape key"},
          {.name = "wild_white", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "White when wild", .help = "For a pinata: how much of its coat is white while it is wild, 0 to 1; what is lightest is. 0 has it by its pictures"},
          things::FreeField("wildcards", "Wildcards", "For a pinata: up to three objects, one for each kind of wildcard, with \"show\", the meshes only it has, and \"hide\", those it does not have. Without it a mesh called Wildcard1_ and a name is shown by the first, and so on"),
          things::FreeField("accessories", "Accessories", "For a pinata: how the game's hats, shoes and the like are worn, by head, body and limbs, each with a size (1 as they fit by themselves) and a move of three numbers: to its left, up and forward"),
      },
      .check = CheckModel,
  });
}

}  // namespace detip::native::modding::models
