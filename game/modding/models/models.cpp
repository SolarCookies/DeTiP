#include "game/modding/models/models.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "fabric/hash.h"
#include "fabric/names.h"
#include "game/modding/models/model_asset.h"
#include "game/modding/models/model_maker.h"
#include "game/modding/models/rig_asset.h"

namespace detip::native::modding::models {

namespace {

constexpr size_t kNameShown = 16;  // of a model's own name in its assets', which have room for 86 letters in all

// The end of the path to read it by in a log, then a hash of the whole path, which case does not change.
std::string AssetNameOf(const std::string& path) {
  std::string shown;
  for (const char c : path.substr(path.rfind('/') + 1)) {
    if (static_cast<unsigned char>(c) < 0x80 && std::isalnum(static_cast<unsigned char>(c)) != 0 && shown.size() < kNameShown) {
      shown.push_back(c);
    }
  }
  return std::format("{}x{:08x}", shown, static_cast<uint32_t>(fabric::Hash64().Add(path).value()));
}

// The asset of a type at a path; none with *why.
std::optional<fabric::content::GameAsset> AssetAt(std::string_view path, std::string_view type, std::string_view word, std::string* why) {
  const std::vector<fabric::content::GameAsset> assets = fabric::content::GameAssets(type);
  const auto found = std::ranges::find_if(assets, [path](const fabric::content::GameAsset& asset) { return fabric::Lower(asset.path) == fabric::Lower(path); });
  if (found == assets.end()) {
    *why = std::format("{} is no {} asset that is loaded", path, word);
    return std::nullopt;
  }
  return *found;
}

std::optional<MadeModel> Make(std::string_view path, std::string_view kind, std::string* why) {
  const std::optional<fabric::content::GameAsset> asset = AssetAt(path, kModelType, "Model", why);
  if (!asset) {
    return std::nullopt;
  }
  const ModelAsset model = ReadModel(asset->path, asset->mod, nlohmann::json::parse(asset->json, nullptr, false));
  RigProfile rig;
  if (!model.rig.empty()) {
    const std::optional<fabric::content::GameAsset> file = AssetAt(model.rig, kRigType, "Rig", why);
    if (!file) {
      return std::nullopt;
    }
    rig = ReadRig(nlohmann::json::parse(file->json, nullptr, false));
  }
  return ModelMaker(model, rig, kind, AssetNameOf(fabric::Lower(asset->path))).Make(why);
}

struct Answer {
  std::optional<MadeModel> model;
  std::string why;
};

// What was asked for so far, by the lower case path and the kind. The game's thread.
std::map<std::pair<std::string, std::string>, Answer>& Answers() {
  static std::map<std::pair<std::string, std::string>, Answer> answers;
  return answers;
}

}  // namespace

void DeclareModels() {
  DeclareRig();
  DeclareModel();
}

bool IsModelPath(std::string_view name) {
  return name.find('/') != std::string_view::npos;
}

std::optional<MadeModel> MakeModelOf(std::string_view path, std::string_view kind, std::string* why) {
  const auto [found, first] = Answers().try_emplace({fabric::Lower(path), std::string(kind)});
  Answer& answer = found->second;
  if (first) {
    answer.model = Make(path, kind, &answer.why);
  }
  *why = answer.why;
  return answer.model;
}

std::vector<MadeModel> ModelsMadeOf(std::string_view path) {
  std::vector<MadeModel> made;
  for (const auto& [asked, answer] : Answers()) {
    if (answer.model && asked.first == fabric::Lower(path)) {
      made.push_back(*answer.model);
    }
  }
  return made;
}

std::vector<MadeModel> AllModelsMade() {
  std::vector<MadeModel> made;
  for (const auto& [asked, answer] : Answers()) {
    if (answer.model) {
      made.push_back(*answer.model);
    }
  }
  return made;
}

}  // namespace detip::native::modding::models
