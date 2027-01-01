// strategies_check: the strategy asset of mods (docs/native_fabric_strategies.md) through the fabric and the game's own
// asset system, beside an install's, without a window. It links the game library whole with the link stubs, as
// mod_tags_check does.
//
// - each file broken in one way is refused with its reason, and the rest of its mod loads;
// - all that is wrong with a file is said at once;
// - what works but is doubtful is said: an action a species lacks with those it has, a missing tag, the group Main;
// - a good file is the program it says, step by step.
//
// Usage: strategies_check [<install content folder>]. Exits 0 when every check holds, 1 when any fails, 77 (skipped, for
// ctest) when the folder holds no install.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "assets/assets.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/modding/names/names.h"
#include "game/modding/strategies/strategy_actions.h"
#include "game/modding/strategies/strategy_asset.h"
#include "game/tags/tags.h"
#include "platform/platform.h"

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace assets = native::assets;
namespace custom = native::entity::custom;
namespace fabric = native::fabric;
namespace platform = native::platform;
namespace strategies = native::modding::strategies;
namespace tags = native::tags;
using json = nlohmann::json;

constexpr int kSkipped = 77;

int gFailures = 0;

void Check(bool holds, std::string_view what) {
  if (!holds) {
    ++gFailures;
    std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
  }
}

void Write(const fs::path& file, std::string_view text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// A file with one thing wrong: the fields in place of the good file's, and a part of what has to be said about it.
struct Wrong {
  const char* name;
  const char* fields;
  const char* said;
};

// Beside these fields each has a weight for the rabbit, a find of a daisy and a walk.
constexpr Wrong kRefused[] = {
    {"Format", R"({"format": 2})", "its format is 2"},
    {"Like", R"({"like": "Grom"})", "Did you mean \"Groom\"?"},
    {"Group", R"({"group": "Pastime"})", "Main, Recreation, PointToPoint or Play"},
    {"Allowed", R"({"allowed": ["plants"]})", "animals or helpers"},
    {"Weight", R"({"weights": {"rabbit": -1}})", "not a number from 0 to 10000"},
    {"Flag", R"({"required": ["IsRsident"]})", "Did you mean \"IsResident\"?"},
    {"TimeLimit", R"({"time_limit": 9999})", "not a number from 1 to 600"},
    {"WhenTarget", R"({"when": {"read": "target_exists"}})", "there is no target yet"},
    {"WhenRead", R"({"when": {"read": "hours", "min": 1}})", "Did you mean \"hour\"?"},
    {"WhenFlagMin", R"({"when": {"read": "IsSick", "min": 1}})", "it is asked with \"is\""},
    {"WhenHour", R"({"when": {"read": "hour"}})", "asked with \"min\", \"max\" or \"is\""},
    {"WhenEmpty", R"({"when": {"all": []}})", "not a list of conditions"},
    {"Interrupt", R"({"interrupts": {"LoudNose": {"method": "Ignored"}}})", "Did you mean \"LoudNoise\"?"},
    {"InterruptNext", R"({"interrupts": {"Watered": {"method": "DefaultImmediate"}}})", "\"next\" does not name the strategy"},
    {"InterruptTo", R"({"interrupts": {"Watered": {"to": "nowhere"}}})", "is not the name of a step"},
    {"InterruptBoth", R"({"interrupts": {"Watered": {"method": "Ignored", "to": "go"}}})", "goes with the method HandledByCurrent"},
    {"VariableName", R"({"variables": {"hour": 1}})", "a condition reads already"},
    {"NoSteps", R"({"steps": null})", "steps is not a list"},
    {"Do", R"({"steps": [{"do": "eats"}]})", "which is no step. There are: find, walk"},
    {"Field", R"({"steps": [{"do": "wait", "secs": 1}]})", "\"secs\" is no field of it"},
    {"Action", R"({"steps": [{"do": "play", "action": "Cheeer"}]})", "Did you mean \"Cheer\"?"},
    {"StateNotAction", R"({"steps": [{"do": "play", "action": "Eat"}]})", "is not an action a pinata can play"},
    {"Then", R"({"steps": [{"name": "go", "do": "walk", "then": "goo"}]})", "Did you mean \"go\"?"},
    {"Twice", R"({"steps": [{"name": "go", "do": "walk"}, {"name": "Go", "do": "walk"}]})", "a step of that name already"},
    {"EndName", R"({"steps": [{"name": "end", "do": "walk"}]})", "are not names for a step"},
    {"Nothing", R"({"steps": [{"do": "wait"}]})", "waits for nothing"},
    {"Unreached", R"({"steps": [{"do": "walk", "then": "end"}, {"name": "never", "do": "stand"}]})", "step 2 \"never\": no step leads to it"},
    {"Round", R"({"steps": [{"name": "a", "do": "walk", "then": "a"}]})", "step 1 \"a\": the steps come back to it"},
    {"NoFind", R"({"find": null})", "it needs a target, and no step finds one"},
    {"FindBoth", R"({"find": {"class": "BifPlant", "tags": ["BifPlant_daisy"]}})", "some tags or for one tag class"},
    {"NoFood", R"({"find": null, "steps": [{"do": "eat"}]})", "it needs a target, and no step finds one"},
    {"Food", R"({"steps": [{"do": "eat", "food": "all"}]})", "target, or any for the closest food"},
    {"FollowNoTime", R"({"steps": [{"do": "follow"}]})", "follows for no time"},
    {"FlyNoTime", R"({"steps": [{"do": "fly_about"}]})", "flies for no time"},
    {"FlySeconds", R"({"steps": [{"do": "fly", "seconds": 4}]})", "\"seconds\" is no field of it"},
    {"FlyNoFind", R"({"find": null, "steps": [{"do": "fly"}]})", "it needs a target, and no step finds one"},
    {"Effect", R"({"steps": [{"do": "effect", "effect": "misc_lovehartfountain"}, {"do": "walk"}]})", "Did you mean \"misc_loveheartfountain\"?"},
    {"EffectJoint", R"({"steps": [{"do": "effect", "effect": "misc_loveheartfountain", "joint": "hed"}, {"do": "walk"}]})", "no place on a pinata. There are: feet, base"},
    {"EffectRound", R"({"steps": [{"name": "a", "do": "effect", "effect": "misc_loveheartfountain", "then": "a"}]})", "the steps come back to it"},
    {"Sound", R"({"steps": [{"do": "sound", "sound": "blueBottle_cheeer"}, {"do": "walk"}]})", "Did you mean \"blueBottle_cheer\"?"},
    {"Volume", R"({"steps": [{"do": "sound", "sound": "blueBottle_cheer", "volume": 2}, {"do": "walk"}]})", "not a number from 0.01 to 1"},
    {"SayNothing", R"({"steps": [{"do": "say"}, {"do": "walk"}]})", "it says nothing"},
    {"SayOpen", R"({"steps": [{"do": "say", "text": "Press [A"}, {"do": "walk"}]})", "opens a < or a [ that it does not close"},
    {"SayRound", R"({"steps": [{"name": "a", "do": "say", "text": "Hello", "then": "a"}]})", "the steps come back to it"},
    {"Variable", R"({"steps": [{"do": "add", "variable": "x", "by": 1}, {"do": "walk"}]})", "strategy's variables"},
};

constexpr Wrong kLate[] = {
    {"NoTag", R"({"find": {"tags": ["BifPlant_daizy"]}})", "Did you mean \"BifPlant_daisy\"?"},
};

constexpr Wrong kDoubtful[] = {
    {"MainForAll", R"({"group": "Main", "weights": {"*": 5}})", "joins the group Main for every species"},
    {"NoWeight", R"({"weights": {}})", "no pinata will ever choose it"},
    {"OneTag", R"({"find": {"tags": ["BifPlant_daisy", "BifPlant_popy"]}})", "Did you mean \"BifPlant_poppy\"?"},
    {"NoSpecies", R"({"weights": {"rabbit": 1, "rabit": 1}})", "no species \"rabit\". Did you mean \"rabbit\"?"},
    {"Helper", R"({"weights": {"rabbit": 1, "Helper_weeder": 1}})", "\"Helper_weeder\" is a helper"},
    {"RabbitDance", R"({"steps": [{"do": "play", "action": "Dance"}, {"do": "walk"}]})", "rabbit has no action \"Dance\", so the step fails for it. It has: Cheer"},
    {"HelperEats", R"({"weights": {"Helper_weeder": 1}, "allowed": ["helpers"], "steps": [{"do": "eat", "food": "any"}, {"do": "walk"}]})", "never eat, so the step fails for them: Helper_weeder"},
    {"RabbitFlies", R"({"steps": [{"do": "fly"}, {"do": "walk"}]})", "these cannot fly, so the step fails for them: rabbit"},
    {"AllFly", R"({"weights": {"*": 1}, "steps": [{"do": "fly_about", "seconds": 5}, {"do": "walk"}]})", "species that may choose it cannot fly"},
    {"AllDance", R"({"weights": {"*": 1}, "steps": [{"do": "play", "action": "Dance"}, {"do": "walk"}]})", "have no action \"Dance\""},
};

constexpr const char* kGood = R"({
  "asset": "strategy", "version": 3, "weights": {"tip:Animal_rabbit": 200, "*": 7}, "allowed": ["animals", "helpers"], "cooldown": 30, "interrupted_cooldown": 4,
  "when": {"any": [{"read": "hour", "min": 20, "max": 6}, {"not": {"read": "IsSick"}}, {"chance": 0.25}]},
  "find": {"class": "BifPlant", "radius": 40},
  "variables": {"count": 2, "yes": true},
  "interrupts": {"LoudNoise": {"to": "last"}, "Watered": {"method": "DefaultImmediate", "next": "Nap"}},
  "steps": [
    {"name": "first", "do": "walk", "fail": "last"},
    {"do": "add", "variable": "count", "by": -1},
    {"do": "wait", "min": 1, "max": 2},
    {"do": "branch", "if": {"read": "count", "min": 1}, "then": "first", "fail": "last"},
    {"name": "last", "do": "play", "action": "cheer"}
  ]
})";

constexpr const char* kSteps = R"({
  "asset": "strategy", "weights": {"rabbit": 1}, "find": {"class": "BifPlant"},
  "steps": [
    {"do": "effect", "effect": "misc_LoveHeartFountain", "joint": "head", "scale": 0.5, "seconds": 4},
    {"do": "effect", "effect": "aid_fxemitter_pinata_misc_trickpuff"},
    {"do": "sound", "sound": "bluebottle_CHEER", "volume": 0.5},
    {"do": "follow", "min": 2, "max": 5},
    {"do": "eat"},
    {"do": "eat", "food": "any"},
    {"do": "fly"},
    {"do": "fly_about", "min": 4, "max": 8},
    {"do": "land"},
    {"do": "say", "text": "A daisy!"},
    {"do": "say", "text": "Press [A]", "seconds": 0}
  ]
})";

std::string FileOf(const Wrong& wrong) {
  json file = json::parse(R"({"asset": "strategy", "weights": {"rabbit": 100}, "find": {"tags": ["BifPlant_daisy"]}, "steps": [{"name": "go", "do": "walk"}]})");
  file.update(json::parse(wrong.fields));
  return file.dump();
}

void WriteMods(const fs::path& mods) {
  const fs::path content = mods / "Demo" / "content";
  Write(mods / "Demo" / "mod.toml", "name = \"Demo\"\nversion = \"1.0.0\"\nnamespace = \"demomod\"\n");
  Write(content / "Good.json", kGood);
  Write(content / "Steps.json", kSteps);
  for (const Wrong& wrong : kRefused) {
    Write(content / "Refused" / (std::string(wrong.name) + ".json"), FileOf(wrong));
  }
  for (const Wrong& wrong : kLate) {
    Write(content / "Late" / (std::string(wrong.name) + ".json"), FileOf(wrong));
  }
  for (const Wrong& wrong : kDoubtful) {
    Write(content / "Doubtful" / (std::string(wrong.name) + ".json"), FileOf(wrong));
  }
  Write(content / "ManyWrong.json", FileOf({"", R"({"like": "Grom", "steps": [{"do": "eats"}, {"do": "play", "action": "Cheeer"}]})", ""}));
}

bool Said(std::string_view path, std::string_view text) {
  return std::ranges::any_of(fabric::Problems(), [&](const fabric::Problem& problem) { return problem.asset == path && problem.text.contains(text); });
}

const custom::Program* ProgramOf(std::string_view key) {
  return custom::Find(custom::IdOf(key));
}

template <size_t N>
void CheckEach(const Wrong (&list)[N], std::string_view folder, bool taken) {
  for (const Wrong& wrong : list) {
    const std::string name = std::format("{}/{}", folder, wrong.name);
    Check(Said("Demo/" + name, wrong.said), std::format("{} says {}", name, wrong.said));
    Check((ProgramOf("demomod:" + name) != nullptr) == taken, std::format("{} is {}", name, taken ? "taken" : "refused"));
  }
}

void CheckGood() {
  const custom::Program* const program = ProgramOf("demomod:Good");
  if (program == nullptr) {
    Check(false, "the good file is a program");
    return;
  }
  const int32_t rabbit = tags::Find("tip:Animal_rabbit");
  Check(program->mod == "Demo" && program->asset == "Demo/Good" && program->version == 3 && program->like == 1113, "its head");
  Check(program->forAnimals && program->forHelpers && program->defaultWeight == 7 && program->weights == std::vector<std::pair<int32_t, uint16_t>>{{rabbit, uint16_t{200}}} && program->cooldown == 30.0f && program->interruptedCooldown == 4.0f, "who chooses it");
  Check(program->when.kind == custom::ConditionKind::kAny && program->when.parts.size() == 3 && program->when.parts[0].least == 20.0f && program->when.parts[0].most == 6.0f && program->when.parts[1].kind == custom::ConditionKind::kNot, "its condition");
  Check(program->variables.size() == 2 && custom::StartValues(*program)[0] == 2.0f && custom::StartValues(*program)[1] == 1.0f, "its variables");
  const std::vector<custom::Step>& steps = program->steps;
  Check(steps.size() == 6 && steps[0].kind == custom::StepKind::kFind && steps[0].tagClass == 5 && steps[0].radius == 40.0f, "its find is the first step");
  Check(steps[1].fail == 5 && steps[3].timeMax == 2.0f && steps[4].then == 1 && steps[4].fail == 5 && steps[5].action == "Cheer" && steps[5].label == "step 5 \"last\"", "its steps are linked");
  Check(program->interrupts.size() == 2, "its interrupts");
  for (const custom::InterruptRule& rule : program->interrupts) {
    const bool noise = rule.interrupt == 14;
    Check(noise ? rule.step == 5 && rule.definition.handlerMethod == 4 : rule.definition.handlerMethod == 3 && custom::NameOf(static_cast<int32_t>(rule.definition.defaultNextStrategy)).contains("Nap"), "an interrupt's rule");
  }
}

void CheckSteps() {
  const custom::Program* const program = ProgramOf("demomod:Steps");
  if (program == nullptr || program->steps.size() != 12) {
    Check(false, "the file of the other steps is a program");
    return;
  }
  Check(program->interrupts.size() == 1 && program->interrupts[0].interrupt == 38 && custom::NameOf(static_cast<int32_t>(program->interrupts[0].definition.defaultNextStrategy)).contains("EmergencyLanding"), "a strategy that flies lands when told to");
  const std::vector<custom::Step>& steps = program->steps;
  Check(steps[1].kind == custom::StepKind::kEffect && steps[1].asset == "aid_fxemitter_pinata_misc_loveheartfountain" && steps[1].joint == 4 && steps[1].scale == 0.5f && steps[1].timeMax == 4.0f && steps[1].endless, "an effect that goes on, on the head");
  Check(steps[2].asset == "aid_fxemitter_pinata_misc_trickpuff" && steps[2].joint == custom::kAtFeet && steps[2].scale == 1.0f && !steps[2].endless, "an effect that ends by itself");
  Check(steps[3].kind == custom::StepKind::kSound && steps[3].asset == "blueBottle_cheer" && steps[3].scale == 0.5f && !steps[3].endless, "a sound");
  Check(steps[4].kind == custom::StepKind::kFollow && steps[4].timeMin == 2.0f && steps[4].timeMax == 5.0f, "a follow");
  Check(steps[5].kind == custom::StepKind::kEat && !steps[5].anyFood && steps[6].anyFood, "the two meals");
  Check(steps[7].kind == custom::StepKind::kFly && steps[8].kind == custom::StepKind::kFlyAbout && steps[8].timeMin == 4.0f && steps[8].timeMax == 8.0f && steps[9].kind == custom::StepKind::kLand, "a flight to the target, one about and a landing");
  Check(steps[10].kind == custom::StepKind::kSay && steps[10].text == "A daisy!" && steps[10].textPlace == "steps[10].text" && steps[10].timeMax == 5.0f && !steps[10].endless && steps[11].endless, "the two bubbles");
}

void CheckActions() {
  const std::vector<std::string>& rabbit = strategies::ActionsOf(tags::Find("tip:Animal_rabbit"));
  std::string all;
  for (const std::string& action : rabbit) {
    all += " " + action;
  }
  const std::vector<std::string>& weeder = strategies::ActionsOf(tags::Find("tip:Helper_weeder"));
  Check(std::ranges::binary_search(weeder, "OpenGate") && !std::ranges::binary_search(weeder, "Flirt"), "a helper has the helpers' actions");
  std::printf("  a rabbit has%s; there are %zu actions\n", all.c_str(), strategies::ActionNames().size());
  Check(std::ranges::binary_search(rabbit, "Flirt") && !std::ranges::binary_search(rabbit, "Dance"), "a rabbit flirts and does not dance");
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path content = argc > 1 ? fs::path(argv[1]) : fs::path();
  if (content.empty() || !fs::exists(content / "index.csv")) {
    std::printf("strategies_check: skipped (no install in %s)\n", content.string().c_str());
    return kSkipped;
  }
  const fs::path own = fs::absolute(argv[0]).parent_path();
  platform::PlatformOptions options;
  options.files.contentRoot = content;
  options.files.saveRoot = own / "strategies_check_saves";  // never the player's
  options.openAudio = false;
  options.logFile = own / "strategies_check.log";
  if (!platform::Init(options)) {
    return 1;
  }
  assets::ServiceOptions service;
  service.content = platform::ContentRoot();
  service.missing = assets::MissingAssets::kReport;
  assets::ServiceInit(service);

  const fs::path mods = own / "strategies_check_mods";
  std::error_code ignored;
  fs::remove_all(mods, ignored);
  WriteMods(mods);
  native::modding::names::Declare();
  strategies::DeclareStrategies();
  Check(fabric::Start({.mods_dir = mods, .game_version = {}}), "the mod loads");
  Check(std::ranges::none_of(fabric::Problems(), [](const fabric::Problem& problem) { return problem.mod.empty(); }), "the game's own declarations are good");
  std::string error;
  Check(tags::Freeze({}, &error), "the registry is ready: " + error);
  strategies::AddStrategies();
  assets::CloseMade();
  custom::Freeze();

  CheckEach(kRefused, "Refused", false);
  CheckEach(kLate, "Late", false);
  CheckEach(kDoubtful, "Doubtful", true);
  Check(Said("Demo/ManyWrong", "Groom") && Said("Demo/ManyWrong", "is no step") && Said("Demo/ManyWrong", "\"Cheer\""), "all that is wrong is said at once");
  CheckGood();
  CheckSteps();
  CheckActions();
  for (const fabric::Problem& problem : fabric::Problems()) {
    std::printf("  %s\n", fabric::Describe(problem).c_str());
  }

  fabric::Stop();
  assets::ServiceShutdown();
  platform::LogCloseFile();
  platform::Shutdown();
  if (gFailures != 0) {
    std::printf("strategies_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("strategies_check: every check holds\n");
  return 0;
}
