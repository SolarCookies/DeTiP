#pragma once

// Every asset of the loaded mods as its file has it: read once at a load, before anything that uses it, and kept whether
// it worked out or not. An asset of a kind nobody knows, one whose file is broken and one its loader refused are all
// here with why, so nothing a mod ships is lost: a later version, or a feature declared later, finds it as it was.
//
// An asset is known by its path ("MyMod/Garden/Rock" for mods/MyMod/content/Garden/Rock.json) and by an id made from the
// path alone, the same on every machine and in every run, for what can't keep text: a save, a recording, a packet on
// the network.
//
// Files beside an asset named after it ("Rock.graph.lua", "Rock.png") are its own and aren't assets.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/json_read.h"
#include "fabric/mods.h"

namespace detip::native::fabric::content {

// The folder of a mod its assets are in, and the extension of every asset file.
inline constexpr std::string_view kContentFolder = "content";
inline constexpr std::string_view kAssetExtension = ".json";

using AssetId = uint64_t;
// The id of the asset at `path`, ignoring case; never 0.
AssetId IdOf(std::string_view path);

// What an asset file holds, by its "asset": one of the fabric's own kinds, an asset of one of the game's asset types
// (kGame, the type in Asset::type), or a kind nobody declared (kOther).
enum class AssetKind { kClass, kEnum, kStruct, kTable, kLanguage, kTexture, kMapEdit, kMaterial, kMesh, kWorld, kAvatarPatch, kGame, kOther };
// The fabric's own kind an "asset" names ("class", "texture"), which no game asset type may take.
std::optional<AssetKind> BuiltInKind(std::string_view name);

enum class AssetState {
  kRead,     // its file was read, and its loader (if its kind has one) took it
  kRefused,  // its file is broken, or its loader couldn't take what it says
  kUnknown,  // no kind of asset it could be is known
};

struct Asset {
  AssetId id = 0;
  std::string path;  // "MyMod/Garden/Rock"
  std::string name;  // "Rock"
  std::string mod;   // "MyMod"
  std::filesystem::path file;
  std::string kind_name;  // its "asset", as its file has it
  AssetKind kind = AssetKind::kOther;
  std::string type;  // a game asset's type ("TiP/Packet")
  AssetState state = AssetState::kRead;
  std::string why;  // why it's refused or unknown
  // The whole file, every field it has whether anything knows it or not; null when it isn't JSON.
  std::shared_ptr<const nlohmann::json> json;
};

// Forgets the last load's assets and reads those of `mods`, in their load order and by path within one. Files that can't
// be read, names that aren't valid and kinds nobody knows are reported.
void ScanAssets(const std::vector<ModInfo>& mods);

// Every asset, or those of one kind; refused and unknown ones too. Any thread.
std::vector<Asset> Assets();
std::vector<Asset> AssetsOf(std::string_view mod);
// The assets of a kind their files were read for, for their loader.
std::vector<Asset> ReadableAssets(AssetKind kind);
std::optional<Asset> FindAsset(std::string_view path);
std::optional<Asset> FindAsset(AssetId id);

// The asset can't be used as its file has it: it's kept as refused, and reported. For its loader.
void RefuseAsset(const Asset& asset, std::string why);

// What `read` makes of the asset's JSON, or none with the asset refused when it throws a ReadError.
template <typename Read>
auto ReadAsset(const Asset& asset, Read read) -> std::optional<decltype(read(*asset.json))> {
  try {
    return read(*asset.json);
  } catch (const ReadError& error) {
    RefuseAsset(asset, error.what());
    return std::nullopt;
  }
}

// The files that are an asset's own, named after it and then a dot ("Rock.graph.lua" for Rock.json).
std::vector<std::filesystem::path> Companions(const std::filesystem::path& asset_file);

}  // namespace detip::native::fabric::content
