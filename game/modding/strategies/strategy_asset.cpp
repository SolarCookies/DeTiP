#include "game/modding/strategies/strategy_asset.h"

#include <string>
#include <utility>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/modding/strategies/strategy_compile.h"

namespace detip::native::modding::strategies {

namespace {

using fabric::content::AssetFieldDecl;
using fabric::content::Container;
using fabric::content::GameAsset;
using fabric::content::PropertyType;
using fabric::content::PropertyValue;

// The problems of a file as one: the fabric gives only the first of a list as its reason.
std::vector<std::string> CheckStrategy(const std::string& text) {
  std::string all;
  for (const std::string& problem : Compile(text, Knowledge::kOneFile).problems) {
    all += (all.empty() ? "" : "; ") + problem;
  }
  return all.empty() ? std::vector<std::string>() : std::vector<std::string>{std::move(all)};
}

// A strategy's key: its mod's namespace and its path in the mod ("flowerlover:Behaviour/VisitFlowers"). Saves keep it.
std::string KeyOf(const GameAsset& asset) {
  const fabric::ModInfo* const mod = fabric::FindLoadedMod(asset.mod);
  const size_t inMod = asset.path.find('/') + 1;
  return mod != nullptr && !mod->name_space.empty() ? mod->name_space + ":" + asset.path.substr(inMod) : std::string();
}

void AddStrategy(const GameAsset& asset) {
  Compiled compiled = Compile(asset.json, Knowledge::kEverything);
  for (const std::string& doubt : compiled.doubts) {
    fabric::Warn(asset.mod, asset.path, "{}", doubt);
  }
  for (const std::string& problem : compiled.problems) {
    fabric::Error(asset.mod, asset.path, "{}", problem);
  }
  std::string key = KeyOf(asset);
  if (key.empty()) {
    fabric::Error(asset.mod, asset.path, "its mod has no namespace, which a strategy is named with");
  }
  if (!compiled.problems.empty() || key.empty()) {
    return;
  }
  compiled.program.key = std::move(key);
  compiled.program.mod = asset.mod;
  compiled.program.asset = asset.path;
  entity::custom::Add(std::move(compiled.program));
}

AssetFieldDecl Text(std::string name, std::string value, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString}, .value = std::move(value), .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl Words(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kText}, .value = std::string(), .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl Number(std::string name, PropertyType type, PropertyValue value, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = type}, .value = std::move(value), .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl Names(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString, .container = Container::kArray}, .label = std::move(label), .help = std::move(help)};
}

AssetFieldDecl Free(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kJson}, .label = std::move(label), .help = std::move(help)};
}

}  // namespace

void DeclareStrategies() {
  fabric::content::DeclareAssetType({
      .path = std::string(kStrategyType),
      .kind = "strategy",
      .label = "Strategy",
      .help = "Something pinatas do: who does it and how often, and the steps it is made of",
      .fields = {
          Number("format", PropertyType::kInt, int64_t{1}, "Format", "The version of this file format, 1"),
          Number("version", PropertyType::kInt, int64_t{1}, "Version", "The strategy's own version. Raise it when a pinata saved in the middle of the old steps should not go on in the new ones"),
          Words("name", "Name", "Its name, for people"),
          Words("help", "Help", "What it does, for people"),
          Text("group", "Recreation", "Group", "The draw it joins: Recreation for pastimes, Main, PointToPoint or Play"),
          Free("weights", "Weights", "How often it is drawn, by species, with * for all others"),
          Names("allowed", "Allowed", "Who does it: animals, helpers or both"),
          Text("like", "Groom", "Like", "The game's strategy it has its manners from: when it may start and what interrupts it"),
          Names("required", "Required", "Flags of the pinata's body that have to be set, besides those of the strategy it is like"),
          Names("forbidden", "Forbidden", "Flags that must not be set"),
          Free("when", "When", "A condition that has to pass before it is considered"),
          Free("find", "Find", "What it is about: a step of the kind find. A pinata only chooses the strategy when there is one"),
          Number("block_time", PropertyType::kFloat, 10.0, "Block time", "Seconds until it is tried again after nothing was found"),
          Number("cooldown", PropertyType::kFloat, 60.0, "Cooldown", "Seconds until the same pinata does it again"),
          Number("interrupted_cooldown", PropertyType::kFloat, 10.0, "Cooldown when interrupted", "Seconds until the same pinata does it again after something cut it short"),
          Number("time_limit", PropertyType::kFloat, 120.0, "Time limit", "Seconds the whole strategy may take, 600 at most"),
          Free("interrupts", "Interrupts", "What it does with an interrupt, where that is not what the strategy it is like does"),
          Free("variables", "Variables", "Up to 16 numbers it counts with, and what they start as"),
          Free("steps", "Steps", "What the pinata does, step by step"),
      },
      .check = CheckStrategy,
  });
}

void AddStrategies() {
  for (const GameAsset& asset : fabric::content::GameAssets(kStrategyType)) {
    AddStrategy(asset);
  }
}

}  // namespace detip::native::modding::strategies
