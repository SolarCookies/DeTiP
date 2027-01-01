#include "fabric/mod_set.h"

#include <format>
#include <fstream>
#include <iterator>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/content/game_assets.h"
#include "fabric/hash.h"
#include "fabric/names.h"
#include "fabric/settings.h"

namespace detip::native::fabric {
namespace {

// The keys of a file that only say something about it.
constexpr const char* kSpokenKeys[] = {"help", "thumbnail"};

std::string ReadBytes(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A script as its text says it, whichever line ends its editor wrote.
std::string ScriptText(const std::filesystem::path& file) {
  std::string text = ReadBytes(file);
  std::erase(text, '\r');
  return text;
}

bool CanChangeTheGame(const content::Asset& asset) {
  if (asset.state == content::AssetState::kRefused) return false;
  switch (asset.kind) {
    case content::AssetKind::kTexture:
    case content::AssetKind::kMaterial:
    case content::AssetKind::kLanguage: return false;
    case content::AssetKind::kGame: return content::AffectsSimulation(asset.path);
    default: return true;
  }
}

// The hash of a mod's part; 0 for nothing.
uint64_t HashOf(const ModInfo& mod) {
  Hash64 hash;
  bool anything = false;
  const auto add = [&hash, &anything](std::string_view what, std::string_view name, std::string_view text) {
    hash.Part(what).Part(name).Part(text);
    anything = true;
  };
  for (const content::Asset& asset : content::AssetsOf(mod.folder)) {
    if (!asset.json || !CanChangeTheGame(asset)) continue;
    nlohmann::json json = *asset.json;
    for (const char* key : kSpokenKeys) {
      if (json.is_object()) json.erase(key);
    }
    // Its keys sorted, its numbers as they read, no spaces.
    add("asset", Lower(asset.path), json.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    if (asset.kind == content::AssetKind::kMesh) add("model", Lower(asset.path), ReadBytes(content::MeshModelFile(asset.file)));
  }
  for (const std::filesystem::path& script : LuaScripts(mod.dir)) add("script", Lower(Utf8(script.lexically_relative(mod.dir))), ScriptText(script));
  // A script's modules are found as it asks for them, so every Lua file of the scripts folder counts.
  for (const std::filesystem::path& module : LuaModules(mod.dir)) add("module", Lower(Utf8(module.lexically_relative(mod.dir))), ScriptText(module));
  if (!anything) return 0;
  for (const ModSetting& setting : ModSettings()) {
    if (Same(setting.mod, mod.folder)) add("setting", Lower(setting.name), std::visit([](const auto& value) { return nlohmann::json(value).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace); }, setting.value));
  }
  return hash.value();
}

}  // namespace

ModSet MakeModSet(const std::vector<ModInfo>& mods) {
  ModSet set;
  Hash64 hash;
  bool anything = false;
  for (const ModInfo& mod : mods) {
    ModSetEntry& entry = set.mods.emplace_back(ModSetEntry{.folder = mod.folder, .name = mod.name, .version = mod.version, .hash = HashOf(mod)});
    if (entry.hash == 0) continue;
    hash.Part(Lower(mod.folder)).Part(HashText(entry.hash));
    anything = true;
  }
  if (anything) set.hash = hash.value();
  return set;
}

std::string HashText(uint64_t hash) { return std::format("{:016x}", hash); }

std::string Describe(const ModSet& set) {
  std::string text;
  for (const ModSetEntry& mod : set.mods) {
    if (mod.hash == 0) continue;
    if (!text.empty()) text += ", ";
    text += mod.name;
    if (!mod.version.empty()) text += " " + mod.version;
  }
  return text;
}

}  // namespace detip::native::fabric
