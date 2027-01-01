#include "game/modding/mazes/mazes.h"

#include <cstring>
#include <format>
#include <map>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "fabric/content/content.h"
#include "fabric/hash.h"
#include "fabric/report.h"
#include "game/asset/asset.h"
#include "game/modding/mazes/maze_asset.h"
#include "game/modding/things/thing_names.h"
#include "platform/platform_log.h"

namespace detip::native::modding::mazes {

namespace {

using Aid = uint64_t;

constexpr std::string_view kGameMaze = "aid_misc_pinata_mateminigame_";

struct Made {
  std::string path;
  std::string name;  // the game's for it
  Aid aid = 0;
};

struct Mazes {
  std::map<std::string, Made> byPath;  // by lower case path
  std::map<Aid, Made> replacing;       // by the aid of the game's maze
};

// Filled in `makeAssets` and only read after that.
Mazes& Table() {
  static Mazes mazes;
  return mazes;
}

Aid AidOf(const std::string& name) {
  uint8_t bytes[sizeof(Aid)] = {};
  asset::statsCommonGetStatsAidFromTag(name.c_str(), bytes);
  Aid aid = 0;
  std::memcpy(&aid, bytes, sizeof(aid));
  return aid;
}

// The end of the path to read it by in a log, then a hash of the whole path, which case does not change.
std::string NameOf(std::string_view path) {
  constexpr size_t kShown = 30;  // of the asset's own name in the game's, which has room for 86 in all
  const std::string lowered = things::Lowered(path);
  return std::format("{}mod_{}_{:016x}", kGameMaze, lowered.substr(lowered.rfind('/') + 1).substr(0, kShown), fabric::Hash64().Add(lowered).value());
}

void PutInPlaceOf(const std::string& replaced, const fabric::content::GameAsset& asset, const Made& made) {
  const std::string game = std::format("{}{}", kGameMaze, things::Lowered(replaced));
  if (!assets::HasAsset(game)) {
    fabric::Warn(asset.mod, asset.path, "replaces \"{}\", which is no maze of the game", replaced);
    return;
  }
  if (const auto [first, isNew] = Table().replacing.emplace(AidOf(game), made); !isNew) {
    fabric::Warn(asset.mod, asset.path, "replaces \"{}\", which {} does already: the first one loaded stays", replaced, first->second.path);
  }
}

}  // namespace

void MakeMazes() {
  for (const fabric::content::GameAsset& asset : fabric::content::GameAssets(kMazeType)) {
    const nlohmann::json fields = nlohmann::json::parse(asset.json, nullptr, false);
    const std::string name = NameOf(asset.path);
    if (std::string why; !assets::MakeAsset(name, MazeFile(name, fields), &why)) {
      fabric::Error(asset.mod, asset.path, "it can't be played: {}", why);
      continue;
    }
    const Made made{.path = asset.path, .name = name, .aid = AidOf(name)};
    Table().byPath.emplace(things::Lowered(asset.path), made);
    if (const std::string replaced = fields.value("replaces", std::string()); !replaced.empty()) {
      PutInPlaceOf(replaced, asset, made);
    }
  }
}

std::string MazeAt(std::string_view path) {
  const auto found = Table().byPath.find(things::Lowered(path));
  return found != Table().byPath.end() ? found->second.name : std::string();
}

const uint8_t* MazeInPlaceOf(const uint8_t* aid) {
  Aid wanted = 0;
  std::memcpy(&wanted, aid, sizeof(wanted));
  const auto found = Table().replacing.find(wanted);
  if (found == Table().replacing.end()) {
    return aid;
  }
  platform::LogInfo("mods: the romance plays {} in place of the game's maze", found->second.path);
  return reinterpret_cast<const uint8_t*>(&found->second.aid);
}

}  // namespace detip::native::modding::mazes
