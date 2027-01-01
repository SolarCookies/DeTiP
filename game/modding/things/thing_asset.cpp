#include "game/modding/things/thing_asset.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <utility>

#include "game/modding/models/models.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"

namespace detip::native::modding::things {

namespace {

using fabric::content::AssetFieldDecl;
using fabric::content::Container;
using fabric::content::PropertyType;
using json = nlohmann::json;

constexpr double kSmallest = 0.25;
constexpr double kLargest = 4.0;

// What keeps a value from being the field's, empty for nothing.
std::string ValueProblem(const ValueField& field, const json& value) {
  const auto good = [&field](const json& number) { return field.whole ? IsNumberIn(number, field.least, field.most) : number.is_number() && number.get<double>() >= static_cast<double>(field.least) && number.get<double>() <= static_cast<double>(field.most); };
  if (field.count > 1) {
    const bool holds = value.is_array() && value.size() == field.count && std::ranges::all_of(value, good);
    return holds ? std::string() : std::format("{} is not a list of {} whole numbers from {} to {}", value.dump(), field.count, field.least, field.most);
  }
  return good(value) ? std::string() : std::format("{} is not a {} from {} to {}", value.dump(), field.whole ? "whole number" : "number", field.least, field.most);
}

// "price, buy_rate or level"
std::string NamesOf(std::span<const ValueField> fields) {
  std::string names;
  for (size_t i = 0; i < fields.size(); ++i) {
    names += i == 0 ? "" : i + 1 == fields.size() ? " or " : ", ";
    names += fields[i].name;
  }
  return names;
}

void CheckGameTag(const json& asset, std::string_view field, const ThingClass& thingClass, const ThingKind& kind, Lines& problems) {
  const std::string name = TextOf(asset, field);
  if (std::string why; !name.empty() && kind.find(thingClass, field, name, &why) == tags::kNoTag) {
    problems.push_back(why);
  }
}

// The names of tag groups as the registry keeps them.
std::vector<std::string> GroupNames(const json& names) {
  std::vector<std::string> read;
  for (const json& name : names) {
    std::string group = Lowered(name.get<std::string>());
    for (const std::string_view prefix : {tags::kGroupPrefix, std::string_view("pinata_")}) {
      if (group.starts_with(prefix)) {
        group.erase(0, prefix.size());
      }
    }
    read.push_back(std::move(group));
  }
  return read;
}

tags::GroupChoice ReadGroups(const json& groups) {
  tags::GroupChoice read;
  if (groups.is_object()) {
    read.likeBase = groups.value("like_base", true);
    read.add = GroupNames(FieldOf(groups, "add"));
    read.remove = GroupNames(FieldOf(groups, "remove"));
  }
  return read;
}

}  // namespace

const json& FieldOf(const json& asset, std::string_view name) {
  static const json none;
  const auto found = asset.find(name);
  return found != asset.end() ? *found : none;
}

std::string TextOf(const json& asset, std::string_view name) {
  const json& value = FieldOf(asset, name);
  return value.is_string() ? value.get<std::string>() : std::string();
}

std::string NameOf(const json& asset) {
  return TextOf(FieldOf(asset, "texts"), "name");
}

bool IsNumberIn(const json& value, int64_t least, int64_t most) {
  return value.is_number_integer() && value.get<double>() >= static_cast<double>(least) && value.get<double>() <= static_cast<double>(most);
}

bool IsListOfNames(const json& value) {
  return value.is_array() && std::ranges::all_of(value, [](const json& name) { return name.is_string() && !name.get_ref<const std::string&>().empty(); });
}

bool HasObject(const json& asset, std::string_view name, Lines& problems) {
  const json& value = FieldOf(asset, name);
  if (value.is_null()) {
    return false;
  }
  if (!value.is_object()) {
    problems.push_back(std::format("{} is not an object of fields", name));
  }
  return value.is_object();
}

bool IsTagName(std::string_view tag, std::string_view prefix) {
  if (!tag.starts_with(prefix)) {
    return false;
  }
  const std::string_view name = tag.substr(prefix.size());
  const auto letter = [](unsigned char c) { return c < 0x80 && std::isalpha(c) != 0; };
  return !name.empty() && name.size() <= kLongestName && letter(static_cast<unsigned char>(name.front())) && std::ranges::all_of(name, [&](unsigned char c) { return letter(c) || std::isdigit(c) != 0; });
}

void CheckBase(const json& asset, const ThingClass& thingClass, const ThingKind& kind, Lines& problems) {
  CheckGameTag(asset, "base", thingClass, kind, problems);
  if (!models::IsModelPath(TextOf(asset, "model"))) {
    CheckGameTag(asset, "model", thingClass, kind, problems);
  }
  if (!TextOf(asset, "base").empty()) {
    return;
  }
  if (TextOf(asset, "model").empty()) {
    problems.push_back(std::format("it has no \"model\": without a \"base\" it has to say which {} of the game it has the model of, or name a Model asset", kind.word));
  }
  if (NameOf(asset).empty()) {
    problems.push_back("it has no \"name\" in its \"texts\", and no \"base\" to be called after");
  }
}

void CheckValues(const json& asset, std::string_view name, std::span<const ValueField> fields, Lines& problems) {
  if (!HasObject(asset, name, problems)) {
    return;
  }
  for (const auto& [key, value] : FieldOf(asset, name).items()) {
    const auto field = std::ranges::find(fields, key, &ValueField::name);
    if (field == fields.end()) {
      problems.push_back(std::format("{} \"{}\" is no value: {}", name, key, NamesOf(fields)));
    } else if (const std::string problem = ValueProblem(*field, value); !problem.empty()) {
      problems.push_back(std::format("{} \"{}\": {}", name, key, problem));
    }
  }
}

void CheckSize(const json& asset, Lines& problems) {
  const json& size = FieldOf(asset, "size");
  if (size.is_number() && (size.get<double>() < kSmallest || size.get<double>() > kLargest)) {
    problems.push_back(std::format("size {} is not from {} to {}", size.dump(), kSmallest, kLargest));
  }
}

void CheckGroups(const json& asset, Lines& problems) {
  if (!HasObject(asset, "groups", problems)) {
    return;
  }
  for (const auto& [name, value] : FieldOf(asset, "groups").items()) {
    if (name == "like_base") {
      if (!value.is_boolean()) {
        problems.push_back("groups \"like_base\" is not true or false");
      }
    } else if (name != "add" && name != "remove") {
      problems.push_back(std::format("groups \"{}\" is nothing: like_base, add or remove", name));
    } else if (!IsListOfNames(value)) {
      problems.push_back(std::format("groups \"{}\" is not a list of tag groups", name));
    }
  }
}

void CheckStats(const json& asset, const ThingClass& thingClass, Lines& problems) {
  if (!HasObject(asset, "stats", problems)) {
    return;
  }
  for (const auto& [path, value] : FieldOf(asset, "stats").items()) {
    if (const std::string problem = StatProblem(thingClass, path, value); !problem.empty()) {
      problems.push_back(problem.starts_with(':') ? std::format("stats \"{}\"{}", path, problem) : std::format("stats \"{}\" {}", path, problem));
    }
  }
}

void WarnOfNames(const json& asset, Lines& warnings) {
  const std::string base = TextOf(asset, "base");
  if (!base.empty() && NameOf(asset).empty()) {
    warnings.push_back(std::format("it has no name of its own, so it is called as its base is ({})", base));
  }
}

void WarnOfIcon(const json& asset, Lines& warnings) {
  if (TextOf(asset, "base").empty() && TextOf(asset, "icon").empty()) {
    warnings.push_back("it has no \"icon\", and no \"base\" to have one from: the menus show none for it");
  }
}

void ReadThing(const fabric::content::GameAsset& asset, const json& file, const ThingClass& thingClass, const ThingKind& kind, Thing& thing) {
  thing.path = asset.path;
  thing.mod = asset.mod;
  thing.tag = TextOf(file, "tag");
  thing.tagClass = thingClass.tagClass;
  std::string why;
  const auto gameTag = [&](std::string_view field) { return TextOf(file, field).empty() ? tags::kNoTag : kind.find(thingClass, field, TextOf(file, field), &why); };
  thing.base = gameTag("base");
  if (const std::string model = TextOf(file, "model"); models::IsModelPath(model)) {
    thing.ownModel = model;
  } else {
    thing.model = gameTag("model");
  }
  for (const auto& [key, words] : FieldOf(file, "texts").items()) {
    if (words.is_string() && !words.get_ref<const std::string&>().empty()) {
      thing.texts[key] = words.get<std::string>();
    }
  }
  thing.icon = TextOf(file, "icon");
  const json& value = FieldOf(file, "value");
  if (const json& price = FieldOf(value, kPriceField.name); !price.is_null()) {
    thing.price = price.get<int64_t>();
  }
  if (const json& buyRate = FieldOf(value, kBuyRateField.name); !buyRate.is_null()) {
    thing.buyRate = buyRate.get<double>();
  }
  if (const json& level = FieldOf(value, kLevelField.name); !level.is_null()) {
    thing.level = level.get<int64_t>();
  }
  if (const json& size = FieldOf(file, "size"); size.is_number()) {
    thing.size = size.get<double>();
  }
  for (const json& pair : FieldOf(file, "textures")) {
    if (pair.is_array() && pair.size() == 2 && pair[0].is_string() && pair[1].is_string()) {
      thing.textures[pair[0].get<std::string>()] = pair[1].get<std::string>();
    }
  }
  thing.groups = ReadGroups(FieldOf(file, "groups"));
  for (const auto& [path, stat] : FieldOf(file, "stats").items()) {
    thing.stats[path] = stat;
  }
}

AssetFieldDecl TextField(std::string name, std::string of, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString, .of = std::move(of)}, .value = std::string(), .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl FreeField(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kJson}, .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl StructField(std::string name, std::string of, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kStruct, .of = std::move(of)}, .label = std::move(label), .help = std::move(help)};
}

fabric::content::PropertyDecl WordsField(std::string name, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kText}, .value = std::string(), .help = std::move(help)};
}

AssetFieldDecl IconField() {
  return {.name = "icon", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .label = "Icon", .help = "Its picture in the menus"};
}

AssetFieldDecl SizeField() {
  return {.name = "size", .type = {.type = PropertyType::kFloat}, .value = 1.0, .label = "Size", .help = "How large it is beside the one whose model it has"};
}

AssetFieldDecl TexturesField() {
  return {.name = "textures", .type = {.type = PropertyType::kAsset, .of = "Texture", .container = Container::kMap}, .label = "Textures", .help = "Pictures in place of its model's, by the model's texture slots"};
}

AssetFieldDecl GroupsField() {
  return FreeField("groups", "Groups", "The tag groups it is in: like_base, add and remove");
}

AssetFieldDecl StatsField() {
  return FreeField("stats", "Stats", "Any other value of its record, by its path");
}

}  // namespace detip::native::modding::things
