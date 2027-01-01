#include "game/modding/ui/ui_shapes.h"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/asset_made_store.h"
#include "fabric/ui/shapes.h"
#include "game/modding/modding_species.h"
#include "game/modding/pinatas/pinata_requirements.h"
#include "game/modding/strategies/strategy_actions.h"
#include "game/modding/strategies/strategy_names.h"
#include "game/pinataactor/pinataactor_body_flag_names.h"
#include "game/tags/tags.h"

namespace detip::native::modding::ui {

namespace {

using namespace fabric::ui;
using fabric::content::Container;
using fabric::content::PropertyType;
using Words = std::vector<std::string>;

constexpr std::string_view kStrategy = "strategy";
constexpr std::string_view kPinata = "pinata";
constexpr std::string_view kTagGroupType = "taggroup";
constexpr std::string_view kGameTags = "tip:";
constexpr uint32_t kBodyFlagsEnd = 152;
const char* const kEverySpecies = "*";

// What a name can be, asked for as its list opens.

ChoiceSource These(Words words) {
  return [words = std::move(words)] { return AsChoices(words); };
}

ChoiceSource Names(std::span<const std::string> (*names)()) {
  return [names] { return AsChoices(Words(names().begin(), names().end())); };
}

// The game's tags without their "tip:", as mods name them, and the mods' with theirs.
Words Tags() {
  Words tags;
  for (int32_t tag = 1; tag < tags::End(); ++tag) {
    if (!tags::IsTag(tag)) {
      continue;
    }
    const std::string& key = tags::Info(tag).key;
    tags.push_back(key.starts_with(kGameTags) ? key.substr(kGameTags.size()) : key);
  }
  std::sort(tags.begin(), tags.end());
  return tags;
}

Words TagGroups() {
  Words groups;
  const assets::Index& index = assets::ServiceIndex();
  for (uint32_t i = 0; i < index.Count(); ++i) {
    if (index.Row(i).type == kTagGroupType && index.Row(i).name.starts_with(tags::kGroupPrefix)) {
      groups.push_back(index.Row(i).name.substr(tags::kGroupPrefix.size()));
    }
  }
  std::sort(groups.begin(), groups.end());
  return groups;
}

Words TagsAndGroups() {
  Words names = Tags();
  const Words groups = TagGroups();
  names.insert(names.end(), groups.begin(), groups.end());
  return names;
}

Words Species() {
  Words species;
  for (uint32_t i = 0; i < tags::SpeciesCount(); ++i) {
    species.push_back(SpeciesRowOf(tags::SpeciesTag(i)));
  }
  std::sort(species.begin(), species.end());
  species.insert(species.begin(), kEverySpecies);
  return species;
}

Words BodyFlags() {
  Words flags;
  for (uint32_t flag = 0; flag < kBodyFlagsEnd; ++flag) {
    if (const std::string_view name = pinataactor::BodyFlagName(flag); !name.empty()) {
      flags.emplace_back(name);
    }
  }
  return flags;
}

// What a condition can read. A strategy's own variables can be typed.
Words Reads() {
  Words reads = {"hour", "happiness", "target_distance", "target_exists"};
  const Words flags = BodyFlags();
  reads.insert(reads.end(), flags.begin(), flags.end());
  return reads;
}

ChoiceSource Asked(Words (*names)()) {
  return [names] { return AsChoices(names()); };
}

ShapeRef Number() {
  return ValueShape({.type = PropertyType::kFloat});
}

ShapeRef Whole() {
  return ValueShape({.type = PropertyType::kInt});
}

ShapeRef YesNo() {
  return ValueShape({.type = PropertyType::kBool});
}

ShapeRef Line() {
  return ValueShape({.type = PropertyType::kString});
}

ShapeRef List(ChoiceSource choices, std::string noun) {
  return ListShape(TextShape(std::move(choices)), std::move(noun), "");
}

ShapeForm FormWith(std::string label, std::string key, ShapeRef inside, Json start) {
  ShapeForm form{.label = std::move(label), .is = [key](const Json& value) { return value.is_object() && value.contains(key); }, .shape = ObjectShape({{.name = key, .shape = std::move(inside), .start = start}}), .start = Json::object()};
  form.start[key] = std::move(start);
  return form;
}

// A condition: something read and compared, a chance, or others put together, which have conditions inside them. It is made
// once and kept, as it holds itself.
ShapeRef Condition() {
  static const ShapeRef condition = [] {
    const std::shared_ptr<Shape> shape = FormsShape();
    const ShapeRef list = ListShape(shape, "condition", {{"read", "hour"}, {"min", 6}, {"max", 20}});
    const ShapeRef read = ObjectShape({
        {.name = "read", .help = "The garden's hour, the pinata's happiness, how far its target is, whether there is one, a flag of its body, or one of the strategy's variables", .shape = TextShape(Asked(Reads)), .start = ""},
        {.name = "is", .help = "For what is true or false, or one number", .shape = YesNo(), .start = true},
        {.name = "min", .help = "For a number: at least this. From 20 to 6 the hour goes over midnight", .shape = Number(), .start = 0},
        {.name = "max", .help = "For a number: at most this", .shape = Number(), .start = 0},
    });
    shape->forms = {
        {.label = "Reads", .is = [](const Json& value) { return value.is_object() && value.contains("read"); }, .shape = read, .start = {{"read", "IsResident"}}},
        FormWith("Chance", "chance", Number(), 0.5),
        FormWith("All of", "all", list, Json::array()),
        FormWith("Any of", "any", list, Json::array()),
        FormWith("Not", "not", shape, {{"read", "IsChild"}}),
    };
    return shape;
  }();
  return condition;
}

// What a step of the kind find has, and all the strategy's own `find` has.
std::vector<ShapeField> FindFields() {
  return {
      {.name = "tags", .label = "Tags", .help = "What it looks for: the nearest of any of these", .shape = List(Asked(Tags), "tag"), .start = Json::array()},
      {.name = "class", .label = "Class", .help = "Or the nearest of a whole class", .shape = TextShape(Names(strategies::TagClassNames)), .start = ""},
      {.name = "radius", .label = "Radius", .help = "How far it looks, 0 for the whole garden", .shape = Number(), .start = 0},
  };
}

ShapeRef Step() {
  const ShapeRef lead = Line();
  std::vector<ShapeField> fields = {
      {.name = "do", .label = "Do", .help = "find something, walk to it, face it, play an action, wait, stand still, branch on a condition, take a chance, or set or add to a variable", .shape = TextShape(These({"find", "walk", "face", "play", "wait", "stand", "branch", "chance", "set", "add"})), .start = ""},
      {.name = "name", .help = "What other steps go to it by", .shape = Line(), .start = ""},
      {.name = "action", .help = "What it plays. The step fails for a species without the animation", .shape = TextShape(Names(strategies::ActionNames)), .start = "", .when = {"play"}},
      {.name = "seconds", .help = "How long. Or from Min to Max, drawn each time", .shape = Number(), .start = 0, .when = {"play", "wait"}},
      {.name = "min", .shape = Number(), .start = 0, .when = {"play", "wait"}},
      {.name = "max", .shape = Number(), .start = 0, .when = {"play", "wait"}},
      {.name = "if", .label = "If", .help = "It goes on to Then when this passes, to Fail when it doesn't", .shape = Condition(), .when = {"branch"}},
      {.name = "of", .label = "Chance", .help = "0 for never, 1 for always", .shape = Number(), .start = 0.5, .when = {"chance"}},
      {.name = "variable", .shape = Line(), .start = "", .when = {"set", "add"}},
      {.name = "to", .label = "To", .shape = Number(), .start = 0, .when = {"set"}},
      {.name = "by", .label = "By", .shape = Number(), .start = 1, .when = {"add"}},
      {.name = "then", .label = "Then", .help = "The step after it: a name, next or end. Next when it isn't given", .shape = lead, .start = "next"},
      {.name = "fail", .label = "Fail", .help = "The step after it fails: a name, next or end. End when it isn't given", .shape = lead, .start = "end"},
      {.name = "time_limit", .help = "Seconds until it counts as failed", .shape = Number(), .start = 0},
  };
  std::vector<ShapeField> find = FindFields();
  for (ShapeField& field : find) field.when = {"find"};
  fields.insert(fields.begin() + 2, find.begin(), find.end());  // after what it does and its name
  return ObjectShape(std::move(fields), "do");
}

void DeclareStrategy() {
  const auto set = [](std::string_view field, ShapeRef shape) { SetShape(kStrategy, field, std::move(shape)); };
  set("group", TextShape(These({"Recreation", "Main", "PointToPoint", "Play"})));
  set("like", TextShape(Names(strategies::StrategyNames)));
  set("allowed", List(These({"animals", "helpers"}), "kind"));
  set("required", List(Asked(BodyFlags), "flag"));
  set("forbidden", List(Asked(BodyFlags), "flag"));
  set("weights", MapShape(Asked(Species), Whole(), "species", 100));
  set("variables", MapShape({}, Number(), "variable", 0));
  set("when", Condition());
  set("find", ObjectShape(FindFields()));
  set("steps", ListShape(Step(), "step", {{"do", "wait"}, {"seconds", 1}}));
  set("interrupts", MapShape(Names(strategies::InterruptNames),
                             ObjectShape({
                                 {.name = "to", .label = "To", .help = "The step it goes to. Alone, or with the method HandledByCurrent", .shape = Line(), .start = ""},
                                 {.name = "method", .help = "What it does with the interrupt otherwise", .shape = TextShape(Names(strategies::MethodNames)), .start = ""},
                                 {.name = "next", .help = "With a method that starts with Default: the game's strategy that comes next", .shape = TextShape(Names(strategies::StrategyNames)), .start = ""},
                             }),
                             "interrupt", {{"method", "Ignored"}}));
}

void DeclarePinata() {
  const auto set = [](std::string_view field, ShapeRef shape) { SetShape(kPinata, field, std::move(shape)); };
  set("region", TextShape(These({"", "Main", "Pinarctic", "DessertDesert"})));
  set("value", ObjectShape({
                   {.name = "price", .help = "What it is worth, in coins", .shape = Whole(), .start = 0},
                   {.name = "buy_rate", .help = "The buy rate of its record, 0 to 100", .shape = Number(), .start = 0},
                   {.name = "level", .help = "The gardener's level it belongs to", .shape = Whole(), .start = 0},
                   {.name = "sweets", .help = "How many sweets are in it", .shape = Whole(), .start = 0},
                   {.name = "variant_price", .label = "Variant prices", .help = "Three: what each of its variants is worth", .shape = ListShape(Whole(), "price", 0), .start = Json::array()},
               }));
  const ShapeRef foods = List(Asked(TagsAndGroups), "tag or group");
  set("diet", ObjectShape({
                  {.name = "eats", .help = "What it needs to eat", .shape = foods, .start = Json::array()},
                  {.name = "loves", .shape = foods, .start = Json::array()},
                  {.name = "likes", .shape = foods, .start = Json::array()},
                  {.name = "dislikes", .shape = foods, .start = Json::array()},
                  {.name = "hates", .shape = foods, .start = Json::array()},
              }));
  set("groups", ObjectShape({
                    {.name = "like_base", .help = "In every tag group its base is in", .shape = YesNo(), .start = true},
                    {.name = "add", .shape = List(Asked(TagGroups), "group"), .start = Json::array()},
                    {.name = "remove", .shape = List(Asked(TagGroups), "group"), .start = Json::array()},
                }));
  const Json step = {{"step", "Level"}, {"count", 1}};
  const ShapeRef requirement = FormsShape({
      {.label = "Steps", .is = [](const Json& value) { return value.is_array(); }, .shape = ValueShape({.type = PropertyType::kStruct, .of = "TiP/RequirementStep", .container = Container::kArray}), .start = Json::array({step})},
      {.label = "A Requirement asset", .is = [](const Json& value) { return value.is_string(); }, .shape = ValueShape({.type = PropertyType::kAsset, .of = "TiP/Requirement"}), .start = ""},
  });
  set("requirements", MapShape([] { return AsChoices(pinatas::RequirementNames()); }, requirement, "requirement", Json::array({step})));
  // Any value of its record, by a path only the record knows ("actorCommon.movement.db.walk.acceleration").
  set("stats", MapShape({}, ValueShape({.type = PropertyType::kJson}), "value", 0));
}

}  // namespace

void DeclareShapes() {
  DeclareStrategy();
  DeclarePinata();
}

}  // namespace detip::native::modding::ui
