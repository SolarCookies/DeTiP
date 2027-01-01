#include "fabric/content/asset_registry.h"

#include <algorithm>
#include <fstream>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

#include "fabric/content/game_assets.h"
#include "fabric/hash.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

struct Registry {
  std::shared_mutex mutex;
  std::vector<Asset> assets;
  std::unordered_map<AssetId, size_t> by_id;
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

struct KindName {
  std::string_view name;
  AssetKind kind;
};
constexpr KindName kKinds[] = {
    {"class", AssetKind::kClass}, {"enum", AssetKind::kEnum}, {"struct", AssetKind::kStruct}, {"table", AssetKind::kTable}, {"language", AssetKind::kLanguage}, {"texture", AssetKind::kTexture},
    {"map_edit", AssetKind::kMapEdit}, {"material", AssetKind::kMaterial}, {"mesh", AssetKind::kMesh}, {"world", AssetKind::kWorld}, {"avatar_patch", AssetKind::kAvatarPatch},
};

// Whether a file is an asset's own rather than one of the files beside one ("Rock.json", not "Rock.graph.json").
bool IsAssetFile(const std::filesystem::path& file) { return Same(Utf8(file.extension()), kAssetExtension) && file.stem().extension().empty(); }

// nlohmann's message without its own error code: "parse error at line 3, column 5: ...".
std::string ParseProblem(const nlohmann::json::parse_error& error) {
  const std::string_view text = error.what();
  const size_t end = text.find("] ");
  return std::string(end == std::string_view::npos ? text : text.substr(end + 2));
}

// Reads an asset's file and says what it is.
void ReadFile(Asset& asset) {
  const auto refuse = [&asset](AssetState state, std::string why) {
    asset.state = state;
    asset.why = std::move(why);
  };
  std::ifstream in(asset.file, std::ios::binary);
  if (!in) return refuse(AssetState::kRefused, "its file can't be opened");
  nlohmann::json json;
  try {
    json = nlohmann::json::parse(in);
  } catch (const nlohmann::json::parse_error& error) {
    return refuse(AssetState::kRefused, "it isn't JSON: " + ParseProblem(error));
  }
  asset.json = std::make_shared<const nlohmann::json>(std::move(json));
  if (!asset.json->is_object()) return refuse(AssetState::kRefused, "it isn't a JSON object");
  const auto kind = asset.json->find("asset");
  if (kind == asset.json->end() || !kind->is_string()) return refuse(AssetState::kUnknown, "it doesn't say what it is in \"asset\"");
  asset.kind_name = kind->get<std::string>();
  if (const std::optional<AssetKind> known = BuiltInKind(asset.kind_name)) {
    asset.kind = *known;
  } else if (const std::shared_ptr<const AssetType> type = FindAssetTypeByKind(asset.kind_name)) {
    asset.kind = AssetKind::kGame;
    asset.type = type->path;
  } else {
    refuse(AssetState::kUnknown, "this version knows no asset of the kind \"" + asset.kind_name + "\", so it does nothing");
  }
}

// The assets of one mod's content folder, by path. A folder or file whose name can't be part of a path is left out.
std::vector<Asset> ScanMod(const ModInfo& mod) {
  std::vector<Asset> assets;
  std::error_code error;
  const std::filesystem::path root = mod.dir / kContentFolder;
  if (!std::filesystem::is_directory(root, error)) return assets;
  std::string why;
  if (!ValidName(mod.folder, &why)) {
    Error(mod.folder, {}, "its content can't load, as assets are named after the mod's folder and {}", why);
    return assets;
  }
  for (auto it = std::filesystem::recursive_directory_iterator(root, error); !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
    const std::filesystem::path& file = it->path();
    const std::string inside = Utf8(file.lexically_relative(root));
    const bool folder = it->is_directory(error);
    if (!folder && !IsAssetFile(file)) continue;
    const std::string name = Utf8(folder ? file.filename() : file.stem());
    if (!ValidName(name, &why)) {
      Warn(mod.folder, {}, "{}/{} is left out: {}", kContentFolder, inside, why);
      if (folder) it.disable_recursion_pending();
      continue;
    }
    if (folder) continue;
    Asset asset{.path = mod.folder + "/" + inside.substr(0, inside.size() - kAssetExtension.size()), .name = name, .mod = mod.folder, .file = file};
    asset.id = IdOf(asset.path);
    ReadFile(asset);
    assets.push_back(std::move(asset));
  }
  if (error) Error(mod.folder, {}, "its content folder can't be read to the end: {}", error.message());
  std::sort(assets.begin(), assets.end(), [](const Asset& a, const Asset& b) { return Lower(a.path) < Lower(b.path); });
  return assets;
}

template <typename Accept>
std::vector<Asset> Select(Accept accept) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  std::vector<Asset> assets;
  std::copy_if(registry.assets.begin(), registry.assets.end(), std::back_inserter(assets), accept);
  return assets;
}

}  // namespace

AssetId IdOf(std::string_view path) {
  const AssetId id = Hash64().Add(Lower(path)).value();
  return id != 0 ? id : 1;
}

std::optional<AssetKind> BuiltInKind(std::string_view name) {
  const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [name](const KindName& kind) { return kind.name == name; });
  return found != std::end(kKinds) ? std::optional<AssetKind>(found->kind) : std::nullopt;
}

void ScanAssets(const std::vector<ModInfo>& mods) {
  std::vector<Asset> assets;
  std::unordered_map<AssetId, size_t> by_id;
  for (const ModInfo& mod : mods) {
    for (Asset& asset : ScanMod(mod)) {
      // Only where file names tell cases apart can two assets of a mod have one path; the ids of two paths are never
      // the same in practice, but a save must not find the wrong one if they ever are.
      if (const auto [taken, added] = by_id.try_emplace(asset.id, assets.size()); !added) {
        Error(asset.mod, asset.path, "it's left out, as {} has its name already", assets[taken->second].path);
        continue;
      }
      if (asset.state == AssetState::kRefused) Error(asset.mod, asset.path, "{}", asset.why);
      if (asset.state == AssetState::kUnknown) Warn(asset.mod, asset.path, "{}", asset.why);
      assets.push_back(std::move(asset));
    }
  }
  Registry& registry = Get();
  std::unique_lock lock(registry.mutex);
  registry.assets = std::move(assets);
  registry.by_id = std::move(by_id);
}

std::vector<Asset> Assets() {
  return Select([](const Asset&) { return true; });
}

std::vector<Asset> AssetsOf(std::string_view mod) {
  return Select([mod](const Asset& asset) { return Same(asset.mod, mod); });
}

std::vector<Asset> ReadableAssets(AssetKind kind) {
  return Select([kind](const Asset& asset) { return asset.kind == kind && asset.state == AssetState::kRead; });
}

std::optional<Asset> FindAsset(AssetId id) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const auto found = registry.by_id.find(id);
  return found != registry.by_id.end() ? std::optional<Asset>(registry.assets[found->second]) : std::nullopt;
}

std::optional<Asset> FindAsset(std::string_view path) {
  std::optional<Asset> found = FindAsset(IdOf(path));
  return found && Same(found->path, path) ? found : std::nullopt;
}

void RefuseAsset(const Asset& asset, std::string why) {
  Error(asset.mod, asset.path, "{}", why);
  Registry& registry = Get();
  std::unique_lock lock(registry.mutex);
  const auto found = registry.by_id.find(asset.id);
  if (found == registry.by_id.end()) return;
  registry.assets[found->second].state = AssetState::kRefused;
  registry.assets[found->second].why = std::move(why);
}

std::vector<std::filesystem::path> Companions(const std::filesystem::path& asset_file) {
  std::vector<std::filesystem::path> found;
  std::error_code error;
  const std::string prefix = Lower(Utf8(asset_file.stem())) + ".";
  for (const auto& entry : std::filesystem::directory_iterator(asset_file.parent_path(), error)) {
    const std::string name = Utf8(entry.path().filename());
    if (entry.is_regular_file(error) && Lower(name).starts_with(prefix) && !Same(name, Utf8(asset_file.filename()))) found.push_back(entry.path());
  }
  std::sort(found.begin(), found.end());
  return found;
}

}  // namespace detip::native::fabric::content
