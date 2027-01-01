#include "fabric/content/assets.h"

#include <algorithm>
#include <span>

#include "fabric/json_read.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

// The keys each kind's file has, beside "asset".
constexpr std::string_view kClassKeys[] = {"parent", "help", "properties", "defaults", "backing", "components"};
constexpr std::string_view kEnumKeys[] = {"help", "values"};
constexpr std::string_view kStructKeys[] = {"help", "fields"};
constexpr std::string_view kTableKeys[] = {"row", "help", "rows"};
constexpr std::string_view kLanguageKeys[] = {"language", "help", "texts"};
constexpr std::string_view kFileKeys[] = {"help", "thumbnail"};  // a texture's and a mesh's, which are a file beside it
constexpr std::string_view kWorldKeys[] = {"base", "template", "help", "objects", "owns"};
constexpr std::string_view kMapEditKeys[] = {"world", "help", "edits"};
constexpr std::string_view kAvatarPatchKeys[] = {"target", "keys", "help", "values", "components"};
constexpr std::string_view kMaterialKeys[] = {"type", "help", "values", "preview", "graph"};

std::span<const std::string_view> KeysOf(AssetKind kind) {
  switch (kind) {
    case AssetKind::kClass: return kClassKeys;
    case AssetKind::kEnum: return kEnumKeys;
    case AssetKind::kStruct: return kStructKeys;
    case AssetKind::kTable: return kTableKeys;
    case AssetKind::kLanguage: return kLanguageKeys;
    case AssetKind::kTexture:
    case AssetKind::kMesh: return kFileKeys;
    case AssetKind::kMapEdit: return kMapEditKeys;
    case AssetKind::kMaterial: return kMaterialKeys;
    case AssetKind::kWorld: return kWorldKeys;
    case AssetKind::kAvatarPatch: return kAvatarPatchKeys;
    case AssetKind::kGame:
    case AssetKind::kOther: return {};
  }
  return {};
}

std::vector<Property> ReadAllDeclared(const nlohmann::json& list) {
  std::vector<Property> declared;
  for (const nlohmann::json& entry : list) declared.push_back(ReadDeclared(entry));
  return declared;
}

std::vector<std::string> ReadNames(const nlohmann::json& json, const char* key) {
  std::vector<std::string> names;
  for (const nlohmann::json& name : List(json, key)) {
    if (!name.is_string()) throw ReadError("\"" + std::string(key) + "\" is a list of names, not " + name.dump());
    names.push_back(name.get<std::string>());
  }
  return names;
}

// A list of map edit entries, as a map edit's "edits" and a template world's "objects" hold them.
std::vector<MapEditEntry> ReadEntries(const nlohmann::json& json, const char* key) {
  std::vector<MapEditEntry> entries;
  for (const nlohmann::json& entry : List(json, key)) {
    if (!entry.is_object()) throw ReadError("an entry of \"" + std::string(key) + "\" is an object, not " + entry.dump());
    entries.push_back({.name = Text(entry, "name"), .kind = Text(entry, "kind", std::string(kSpawnEdit)), .transform = ReadTransform(Fields(entry, "transform")), .spawn = Text(entry, "class"), .values = Fields(entry, "values")});
  }
  return entries;
}

// The file beside an asset's under its name and one of `extensions` ("Logo.png" for Logo.json, not "Logo.old.png").
std::filesystem::path FileBeside(const std::filesystem::path& asset_file, std::span<const std::string_view> extensions) {
  for (const std::filesystem::path& companion : Companions(asset_file)) {
    const std::string extension = Lower(Utf8(companion.extension()));
    if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end() && Same(Utf8(companion.stem()), Utf8(asset_file.stem()))) return companion;
  }
  return {};
}

// The file of a loaded mod's asset of `kind` that `find` finds beside it; none, with `why`, when there isn't one.
std::optional<std::filesystem::path> FileOf(std::string_view path, AssetKind kind, std::string_view what, std::filesystem::path (*find)(const std::filesystem::path&), std::string* why) {
  const auto fail = [why](std::string reason) -> std::optional<std::filesystem::path> {
    if (why) *why = std::move(reason);
    return std::nullopt;
  };
  const std::optional<Asset> asset = FindAsset(path);
  if (!asset) return fail("no loaded mod has " + std::string(path));
  if (asset->kind != kind || asset->state != AssetState::kRead) return fail(asset->path + " isn't a " + std::string(what) + " that loaded");
  const std::filesystem::path file = find(asset->file);
  if (file.empty()) return fail(asset->path + " has no file beside it");
  return file;
}

}  // namespace

ClassAsset ReadClassAsset(const nlohmann::json& json) { return {.parent = Text(json, "parent", std::string(kObjectClass)), .help = Text(json, "help"), .properties = ReadAllDeclared(List(json, "properties")), .defaults = Fields(json, "defaults"), .backing = Text(json, "backing"), .components = ReadComponents(List(json, "components"))}; }

EnumAsset ReadEnumAsset(const nlohmann::json& json) {
  EnumAsset asset{.help = Text(json, "help")};
  for (const nlohmann::json& entry : List(json, "values")) {
    if (!entry.is_object()) throw ReadError("a value is an object with its name, not " + entry.dump());
    asset.values.push_back({.name = Text(entry, "name"), .display = Text(entry, "display"), .help = Text(entry, "help")});
  }
  return asset;
}

StructAsset ReadStructAsset(const nlohmann::json& json) { return {.help = Text(json, "help"), .fields = ReadAllDeclared(List(json, "fields"))}; }

TableAsset ReadTableAsset(const nlohmann::json& json) {
  TableAsset asset{.row = Text(json, "row"), .help = Text(json, "help")};
  for (const nlohmann::json& entry : List(json, "rows")) {
    if (!entry.is_array() || entry.size() != 2 || !entry[0].is_string()) throw ReadError("a row is a [name, row] pair, not " + entry.dump());
    asset.rows.emplace_back(entry[0].get<std::string>(), entry[1]);
  }
  return asset;
}

TextureAsset ReadTextureAsset(const nlohmann::json& json) { return {.help = Text(json, "help")}; }

MeshAsset ReadMeshAsset(const nlohmann::json& json) { return {.help = Text(json, "help")}; }

WorldAsset ReadWorldAsset(const nlohmann::json& json) {
  WorldAsset asset{.base = Text(json, "base"), .template_world = Text(json, "template"), .help = Text(json, "help"), .objects = ReadEntries(json, "objects"), .owns = ReadNames(json, "owns")};
  if (!asset.base.empty() && !asset.template_world.empty()) throw ReadError("a world has a base or a template, not both");
  return asset;
}

MapEditAsset ReadMapEditAsset(const nlohmann::json& json) { return {.world = Text(json, "world"), .help = Text(json, "help"), .edits = ReadEntries(json, "edits")}; }

AvatarPatchAsset ReadAvatarPatchAsset(const nlohmann::json& json) { return {.target = Text(json, "target"), .keys = ReadNames(json, "keys"), .help = Text(json, "help"), .values = Fields(json, "values"), .components = ReadComponents(List(json, "components"))}; }

MaterialAsset ReadMaterialAsset(const nlohmann::json& json) { return {.type = Text(json, "type"), .help = Text(json, "help"), .values = Fields(json, "values"), .preview = json.value("preview", nlohmann::json()), .graph = json.value("graph", nlohmann::json())}; }

LanguageAsset ReadLanguageAsset(const nlohmann::json& json) { return {.language = Text(json, "language"), .help = Text(json, "help"), .texts = ReadTexts(json)}; }

std::filesystem::path TextureImageFile(const std::filesystem::path& asset_file) { return FileBeside(asset_file, kImageExtensions); }

std::filesystem::path MeshModelFile(const std::filesystem::path& asset_file) { return FileBeside(asset_file, kMeshExtensions); }

std::optional<std::filesystem::path> TexturePictureOf(std::string_view path, std::string* why) { return FileOf(path, AssetKind::kTexture, "texture", TextureImageFile, why); }

std::optional<std::filesystem::path> MeshModelOf(std::string_view path, std::string* why) { return FileOf(path, AssetKind::kMesh, "mesh", MeshModelFile, why); }

void CheckAssetFiles() {
  for (const Asset& asset : Assets()) {
    if (asset.state != AssetState::kRead || asset.kind == AssetKind::kGame) continue;
    const std::span<const std::string_view> known = KeysOf(asset.kind);
    const std::vector<AssetFieldDecl> of_game = asset.kind == AssetKind::kWorld ? WorldFields() : std::vector<AssetFieldDecl>();
    const auto declared = [&of_game](std::string_view key) { return std::ranges::any_of(of_game, [key](const AssetFieldDecl& field) { return Same(field.name, key); }); };
    for (const auto& [key, value] : asset.json->items()) {
      if (key != "asset" && std::find(known.begin(), known.end(), key) == known.end() && !declared(key)) Warn(asset.mod, asset.path, "a {} has no \"{}\", so it does nothing", asset.kind_name, key);
    }
    if (asset.kind == AssetKind::kTexture) ReadAsset(asset, ReadTextureAsset);
    if (asset.kind == AssetKind::kMesh) ReadAsset(asset, ReadMeshAsset);
    if (asset.kind == AssetKind::kTexture && TextureImageFile(asset.file).empty()) Warn(asset.mod, asset.path, "it has no picture beside it");
    if (asset.kind == AssetKind::kMesh && MeshModelFile(asset.file).empty()) Warn(asset.mod, asset.path, "it has no model beside it");
  }
}

}  // namespace detip::native::fabric::content
