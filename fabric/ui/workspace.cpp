#include "fabric/ui/workspace.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <system_error>
#include <utility>

#include "fabric/content/assets.h"
#include "fabric/content/classes.h"
#include "fabric/content/game_assets.h"
#include "fabric/content/localisation.h"
#include "fabric/content/map_edits.h"
#include "fabric/content/tables.h"
#include "fabric/content/types.h"
#include "fabric/names.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

using content::AssetKind;

// How far up a class's parents are followed: past this they go round in a circle.
constexpr int kMaxAncestry = 32;

struct KindShown {
  AssetKind kind;
  std::string_view label;
  std::string_view of;  // the class its assets are
};
constexpr KindShown kKinds[] = {
    {AssetKind::kClass, "Class", ""}, {AssetKind::kEnum, "Enum", ""}, {AssetKind::kStruct, "Struct", ""}, {AssetKind::kTable, "Data table", ""}, {AssetKind::kLanguage, "Game texts", ""}, {AssetKind::kTexture, "Texture", kTextureClass},
    {AssetKind::kMapEdit, "Map edit", "MapEdit"}, {AssetKind::kMaterial, "Material", "Material"}, {AssetKind::kMesh, "Mesh", "Mesh"}, {AssetKind::kWorld, "World", "World"}, {AssetKind::kAvatarPatch, "Avatar patch", "AvatarPatch"},
};

const KindShown* ShownKind(AssetKind kind) {
  const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [kind](const KindShown& shown) { return shown.kind == kind; });
  return found != std::end(kKinds) ? found : nullptr;
}

bool Fail(std::string* why, std::string reason) {
  if (why) *why = std::move(reason);
  return false;
}

std::string Join(std::string_view folder, std::string_view name) { return std::string(folder) + "/" + std::string(name); }

// `text` with `from` at its start as `to`, when it is `from`, something inside it, or a text's key of it ("MyMod/Rock:name").
std::optional<std::string> Repathed(std::string_view text, std::string_view from, std::string_view to) {
  if (text.size() < from.size() || !Same(text.substr(0, from.size()), from)) return std::nullopt;
  if (text.size() > from.size() && text[from.size()] != '/' && text[from.size()] != ':') return std::nullopt;
  return std::string(to) + std::string(text.substr(from.size()));
}

// Every text and key in `json` naming `from` as `to` instead. True when there was one.
bool Repath(Json& json, std::string_view from, std::string_view to) {
  if (json.is_string()) {
    const std::optional<std::string> text = Repathed(json.get_ref<const std::string&>(), from, to);
    if (text) json = *text;
    return text.has_value();
  }
  bool changed = false;
  if (json.is_array()) {
    for (Json& element : json) changed |= Repath(element, from, to);
  }
  if (json.is_object()) {
    Json fresh = Json::object();
    for (auto& [key, value] : json.items()) {
      changed |= Repath(value, from, to);
      const std::optional<std::string> renamed = Repathed(key, from, to);
      changed |= renamed.has_value();
      fresh[renamed.value_or(key)] = std::move(value);
    }
    json = std::move(fresh);
  }
  return changed;
}

bool Names(const Json& json, std::string_view path) {
  if (json.is_string()) return Within(json.get_ref<const std::string&>(), path);
  if (!json.is_structured()) return false;
  return std::any_of(json.begin(), json.end(), [path](const Json& value) { return Names(value, path); });
}

// The files of an asset: its own and those beside it.
std::vector<std::filesystem::path> FilesOf(const std::filesystem::path& file) {
  std::vector<std::filesystem::path> files = content::Companions(file);
  files.insert(files.begin(), file);
  return files;
}

// The name a file of the asset `from` has as one of `to`: what follows the asset's name stays.
std::filesystem::path NameAs(const std::filesystem::path& file, std::string_view from, std::string_view to) { return PathOf(std::string(to) + Utf8(file.filename()).substr(from.size())); }

}  // namespace

std::string_view ClassOfKind(AssetKind kind) {
  const KindShown* shown = ShownKind(kind);
  return shown ? shown->of : std::string_view();
}

Workspace::Workspace(std::filesystem::path root) : mods_(std::move(root)) {
  types_.find_enum = [this](std::string_view path) {
    const content::Enum* found = FindEnum(path);
    return found ? std::optional(*found) : std::nullopt;
  };
  types_.find_struct = [this](std::string_view path) {
    const content::Struct* found = FindStruct(path);
    return found ? std::optional(*found) : std::nullopt;
  };
  Refresh();
}

void Workspace::Refresh() {
  mods_.Scan();
  assets_.clear();
  folders_.clear();
  enums_.clear();
  structs_.clear();
  exists_.clear();
  std::vector<const ModInfo*> by_name;
  for (const ModInfo& mod : mods_.mods()) by_name.push_back(&mod);
  std::sort(by_name.begin(), by_name.end(), [](const ModInfo* a, const ModInfo* b) { return Lower(a->folder) < Lower(b->folder); });
  for (const ModInfo* mod : by_name) ReadMod(*mod);
  by_path_.clear();
  for (const auto& asset : assets_) by_path_.emplace(Lower(asset->path), asset);
  ++revision_;
}

void Workspace::ReadMod(const ModInfo& mod) {
  const std::filesystem::path top = mod.dir / content::kContentFolder;
  folders_[Lower(mod.folder)] = {.path = mod.folder, .folders = {}};
  std::vector<std::pair<std::string, std::filesystem::path>> files;
  // A folder at a time, so one that can't be opened costs its own files only.
  std::vector<std::pair<std::string, std::filesystem::path>> waiting{{mod.folder, top}};
  while (!waiting.empty()) {
    const auto [path, dir] = std::move(waiting.back());
    waiting.pop_back();
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
      const std::string name = Utf8(entry.path().filename());
      if (entry.is_directory(error)) {
        if (name.starts_with(".")) continue;
        const std::string inner = Join(path, name);
        folders_[Lower(path)].folders.push_back(inner);
        folders_[Lower(inner)] = {.path = inner, .folders = {}};
        waiting.emplace_back(inner, entry.path());
      } else if (Same(Utf8(entry.path().extension()), content::kAssetExtension) && entry.path().stem().extension().empty()) {
        files.emplace_back(Join(path, Utf8(entry.path().stem())), entry.path());
      }
    }
    std::vector<std::string>& inside = folders_[Lower(path)].folders;
    std::sort(inside.begin(), inside.end(), [](const std::string& a, const std::string& b) { return Lower(a) < Lower(b); });
  }
  std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return Lower(a.first) < Lower(b.first); });
  for (const auto& [path, file] : files) assets_.push_back(ReadEntry(path, mod.folder, file));
}

std::shared_ptr<const AssetEntry> Workspace::ReadEntry(const std::string& path, const std::string& mod, const std::filesystem::path& file) const {
  const uint64_t stamp = StampOf(file);
  if (const auto known = by_path_.find(Lower(path)); known != by_path_.end() && known->second->stamp == stamp && known->second->path == path) return known->second;
  AssetEntry entry{.path = path, .name = std::string(NameOf(path)), .mod = mod, .file = file, .stamp = stamp};
  std::optional<Json> json = ReadJsonFile(file, &entry.problem);
  if (json && !json->is_object()) entry.problem = Utf8(file.filename()) + " holds no JSON object";
  if (json && json->is_object()) {
    entry.kind = TextMember(*json, "asset");
    entry.json = std::make_shared<const Json>(*std::move(json));
  }
  if (const std::optional<AssetKind> kind = content::BuiltInKind(entry.kind)) {
    entry.built_in = *kind;
    entry.label = ShownKind(*kind)->label;
    entry.type = ShownKind(*kind)->of;
  } else if (const auto type = content::FindAssetTypeByKind(entry.kind)) {
    entry.built_in = AssetKind::kGame;
    entry.label = type->label;
    entry.type = type->path;
  } else {
    entry.label = entry.kind.empty() ? "File" : entry.kind;
  }
  if (std::string why; entry.problem.empty() && !ValidPath(InsideMod(path), &why)) entry.problem = why;
  return std::make_shared<const AssetEntry>(std::move(entry));
}

std::shared_ptr<const AssetEntry> Workspace::Find(std::string_view path) const {
  const auto found = by_path_.find(Lower(path));
  return found != by_path_.end() ? found->second : nullptr;
}

const FolderEntry* Workspace::FindFolder(std::string_view path) const {
  const auto found = folders_.find(Lower(path));
  return found != folders_.end() ? &found->second : nullptr;
}

std::filesystem::path Workspace::FolderOnDisk(std::string_view path) const {
  const ModInfo* mod = mods_.Find(ModOf(path));
  const std::filesystem::path top = (mod ? mod->dir : root() / PathOf(ModOf(path))) / content::kContentFolder;
  const std::string_view inside = InsideMod(path);
  return inside.empty() ? top : top / PathOf(inside);
}

std::filesystem::path Workspace::FileOnDisk(std::string_view path) const {
  std::filesystem::path file = FolderOnDisk(path);
  file += content::kAssetExtension;
  return file;
}

// Types.

const content::Enum* Workspace::FindEnum(std::string_view path) {
  const auto [found, added] = enums_.try_emplace(Lower(path));
  std::optional<content::Enum>& known = found->second;
  if (!added) return known ? &*known : nullptr;
  if (const auto asset = Find(path); asset && asset->built_in == AssetKind::kEnum && asset->json) {
    try {
      content::EnumAsset read = content::ReadEnumAsset(Plain(*asset->json));
      known = content::Enum{.path = asset->path, .mod = asset->mod, .help = std::move(read.help), .values = std::move(read.values), .numbers = {}};
    } catch (const ReadError&) {
      // Its own editor says what is wrong; here it's an enum nobody has.
    }
  } else if (std::optional<content::Enum> game = content::FindEnum(path); game && game->mod.empty()) {
    known = std::move(game);
  }
  return known ? &*known : nullptr;
}

const content::Struct* Workspace::FindStruct(std::string_view path) {
  const std::string key = Lower(path);
  const auto [found, added] = structs_.try_emplace(key);
  if (!added) return found->second ? &*found->second : nullptr;
  std::optional<content::Struct>& known = found->second;
  if (const auto asset = Find(path); asset && asset->built_in == AssetKind::kStruct && asset->json) {
    try {
      content::StructAsset read = content::ReadStructAsset(Plain(*asset->json));
      known = content::Struct{.path = asset->path, .mod = asset->mod, .help = std::move(read.help), .fields = std::move(read.fields)};
    } catch (const ReadError&) {
      return nullptr;
    }
    for (content::Property& field : known->fields) field.value = Plain(DefaultOf(field));
  } else if (std::optional<content::Struct> game = content::FindStruct(path); game && game->mod.empty()) {
    known = std::move(game);
  }
  return known ? &*known : nullptr;
}

Json Workspace::DefaultOf(const content::Property& property) const {
  const bool empty_asset = property.type.type == content::PropertyType::kAsset && property.type.container == content::Container::kSingle;
  if (!property.value.is_null() || empty_asset) return Ordered(property.value);
  return Ordered(content::EmptyValue(types_, property.type));
}

// Classes.

std::vector<content::Property> Workspace::PropertiesOf(std::string_view class_path) const {
  // From the class up to the first that isn't a mod's, whose properties the fabric knows.
  std::vector<std::shared_ptr<const AssetEntry>> chain;
  std::string at(class_path);
  while (chain.size() < kMaxAncestry) {
    const auto asset = Find(at);
    if (!asset || asset->built_in != AssetKind::kClass || !asset->json) break;
    chain.push_back(asset);
    at = TextMember(*asset->json, "parent");
    if (at.empty()) at = content::kObjectClass;
  }
  std::vector<content::Property> properties = content::Properties(at);
  for (auto asset = chain.rbegin(); asset != chain.rend(); ++asset) {
    content::ClassAsset read;
    try {
      read = content::ReadClassAsset(Plain(*(*asset)->json));
    } catch (const ReadError&) {
      continue;
    }
    for (const auto& [name, value] : read.defaults.items()) {
      const auto changed = std::find_if(properties.begin(), properties.end(), [&name](const content::Property& known) { return Same(known.name, name); });
      if (changed == properties.end()) continue;
      changed->value = value;
      changed->value_from = (*asset)->path;
    }
    for (content::Property& added : read.properties) {
      added.declared_by = added.value_from = (*asset)->path;
      added.value = Plain(DefaultOf(added));
      properties.push_back(std::move(added));
    }
  }
  return properties;
}

bool Workspace::IsA(std::string_view class_path, std::string_view base) const {
  std::string at(class_path);
  for (int up = 0; up < kMaxAncestry; ++up) {
    if (Same(at, base)) return true;
    const auto asset = Find(at);
    if (!asset || asset->built_in != AssetKind::kClass || !asset->json) return content::IsA(at, base);
    at = TextMember(*asset->json, "parent");
    if (at.empty()) at = content::kObjectClass;
  }
  return false;
}

std::string Workspace::GameClassOf(std::string_view class_path) const {
  std::string at(class_path);
  for (int up = 0; up < kMaxAncestry; ++up) {
    const auto asset = Find(at);
    if (!asset || asset->built_in != AssetKind::kClass || !asset->json) return at;
    at = TextMember(*asset->json, "parent");
    if (at.empty()) at = content::kObjectClass;
  }
  return std::string(content::kObjectClass);
}

std::optional<ComponentShape> Workspace::FindComponent(std::string_view path) const {
  if (const auto asset = Find(path)) {
    if (asset->built_in != AssetKind::kClass || !asset->json || !IsA(path, content::kComponentClass)) return std::nullopt;
    ComponentShape shape{.help = TextMember(*asset->json, "help"), .properties = PropertiesOf(path)};
    for (const std::string& type : content::ComponentTypePaths()) {
      if (IsA(path, type)) shape.transform = content::FindComponentType(type)->transform;
    }
    return shape;
  }
  const auto type = content::FindComponentType(path);
  if (!type) return std::nullopt;
  return ComponentShape{.help = type->help, .transform = type->transform, .properties = type->properties};
}

// What a mod may name.

bool Workspace::Exists(std::string_view path) {
  const auto [found, added] = exists_.try_emplace(Lower(path));
  if (added) found->second = Find(path) || (!mods_.Find(ModOf(path)) && (content::FindClass(path) || content::FindGameAsset(path) || content::HasWorld(path)));
  return found->second;
}

bool Workspace::MayUse(std::string_view mod, std::string_view path) const {
  const std::string_view of = ModOf(path);
  if (Same(of, mod) || !mods_.Find(of)) return true;
  const ModInfo* info = mods_.Find(mod);
  return info && std::any_of(info->dependencies.begin(), info->dependencies.end(), [of](const ModDependency& needed) { return Same(needed.mod, of); });
}

void Workspace::ForUsable(std::string_view mod, const std::function<void(const AssetEntry& asset)>& visit) const {
  for (const auto& asset : assets_) {
    if (MayUse(mod, asset->path)) visit(*asset);
  }
}

std::vector<std::string> Workspace::UsableOf(std::string_view mod, AssetKind kind) const {
  std::vector<std::string> paths;
  ForUsable(mod, [&](const AssetEntry& asset) { if (asset.built_in == kind) paths.push_back(asset.path); });
  return paths;
}

std::vector<std::string> Workspace::AssetsOfClass(std::string_view mod, std::string_view of) const {
  std::vector<std::string> paths;
  if (!of.empty()) paths = content::BuiltInAssetPaths(of);
  // A class is picked where one of a class above it is asked for: the game's, then the mods'.
  if (!of.empty() && !content::FindAssetType(of)) {
    for (const std::string& path : content::ClassPaths()) {
      const std::optional<content::Class> known = content::FindClass(path);
      if (known && known->mod.empty() && !Same(path, of) && content::IsA(path, of) && std::none_of(std::begin(kKinds), std::end(kKinds), [&path](const KindShown& kind) { return Same(kind.of, path); })) paths.push_back(path);
    }
  }
  ForUsable(mod, [&](const AssetEntry& asset) {
    const bool fits = of.empty() || (asset.built_in == AssetKind::kClass ? IsA(asset.path, of) : !asset.type.empty() && IsA(asset.type, of));
    if (fits) paths.push_back(asset.path);
  });
  return paths;
}

std::vector<std::string> Workspace::Enums(std::string_view mod) const {
  std::vector<std::string> paths = content::EnumPaths({});
  std::erase_if(paths, [this](const std::string& path) { return Find(path) != nullptr; });
  const std::vector<std::string> own = UsableOf(mod, AssetKind::kEnum);
  paths.insert(paths.end(), own.begin(), own.end());
  return paths;
}

std::vector<std::string> Workspace::Structs(std::string_view mod) const {
  std::vector<std::string> paths = content::StructPaths({});
  std::erase_if(paths, [this](const std::string& path) { return Find(path) != nullptr; });
  const std::vector<std::string> own = UsableOf(mod, AssetKind::kStruct);
  paths.insert(paths.end(), own.begin(), own.end());
  return paths;
}

std::vector<std::string> Workspace::Classes(std::string_view mod) const {
  std::vector<std::string> paths = content::ClassPaths();
  std::erase_if(paths, [this](const std::string& path) { return Find(path) != nullptr; });
  const std::vector<std::string> own = UsableOf(mod, AssetKind::kClass);
  paths.insert(paths.end(), own.begin(), own.end());
  return paths;
}

std::vector<std::string> Workspace::Components(std::string_view mod) const {
  std::vector<std::string> paths = content::ComponentTypePaths();
  for (const std::string& path : UsableOf(mod, AssetKind::kClass)) {
    if (IsA(path, content::kComponentClass)) paths.push_back(path);
  }
  return paths;
}

std::vector<std::string> Workspace::Worlds(std::string_view mod) const {
  std::vector<std::string> paths;
  for (const content::WorldDecl& world : content::Worlds()) {
    if (!Find(world.path)) paths.push_back(world.path);
  }
  const std::vector<std::string> own = UsableOf(mod, AssetKind::kWorld);
  paths.insert(paths.end(), own.begin(), own.end());
  return paths;
}

std::vector<std::string> Workspace::StringSources(std::string_view mod) const {
  std::vector<std::string> paths = content::GameTablePaths();
  const std::vector<std::string> own = UsableOf(mod, AssetKind::kTable);
  paths.insert(paths.end(), own.begin(), own.end());
  return paths;
}

// Changes.

bool Workspace::Save(std::string_view path, const Json& json, std::string* why) {
  const auto known = Find(path);
  if (!WriteJsonFile(known ? known->file : FileOnDisk(path), json, why)) return false;
  Refresh();
  return true;
}

bool Workspace::Create(std::string_view path, const Json& json, std::string* why) {
  if (!mods_.Find(ModOf(path))) return Fail(why, "There is no mod " + std::string(ModOf(path)));
  if (!ValidPath(InsideMod(path), why)) return false;
  if (Find(path)) return Fail(why, std::string(path) + " is there already");
  if (FindFolder(path)) return Fail(why, std::string(path) + " is a folder");
  return Save(path, json, why);
}

bool Workspace::CreateFolder(std::string_view path, std::string* why) {
  if (!ValidPath(InsideMod(path), why)) return false;
  if (Find(path) || FindFolder(path)) return Fail(why, std::string(path) + " is there already");
  std::error_code error;
  if (!std::filesystem::create_directories(FolderOnDisk(path), error)) return Fail(why, "Couldn't make the folder: " + error.message());
  Refresh();
  return true;
}

bool Workspace::CreateMod(const std::string& folder, std::string* why) {
  if (!ValidName(folder, why)) return false;
  if (mods_.Find(folder)) return Fail(why, "There is a mod " + folder + " already");
  std::error_code error;
  if (!std::filesystem::create_directories(root() / PathOf(folder) / content::kContentFolder, error)) return Fail(why, "Couldn't make the folder: " + error.message());
  if (!WriteMetadata({.folder = folder, .dir = root() / PathOf(folder), .name = folder, .version = "1.0.0"}, why)) return false;
  Refresh();
  return true;
}

bool Workspace::Duplicate(std::string_view path, std::string* copy, std::string* why) {
  const auto asset = Find(path);
  if (!asset || !asset->json) return Fail(why, "There is no asset " + std::string(path) + " to copy");
  const std::string fresh = FreeName(asset->path, [this](const std::string& name) { return Find(name) || FindFolder(name); });
  std::error_code error;
  for (const std::filesystem::path& file : FilesOf(asset->file)) {
    std::filesystem::copy_file(file, asset->file.parent_path() / NameAs(file, asset->name, NameOf(fresh)), error);
    if (error) return Fail(why, "Couldn't copy " + Utf8(file.filename()) + ": " + error.message());
  }
  Refresh();
  if (copy) *copy = fresh;
  return true;
}

bool Workspace::Rename(std::string_view from, std::string_view to, std::string* why) {
  const auto asset = Find(from);
  const FolderEntry* folder = asset ? nullptr : FindFolder(from);
  if ((!asset && !folder) || InsideMod(from).empty()) return Fail(why, "There is no " + std::string(from) + " to rename");
  if (!Same(ModOf(from), ModOf(to))) return Fail(why, "It stays in its own mod");
  if (!ValidPath(InsideMod(to), why)) return false;
  if (folder && Within(to, from) && !Same(to, from)) return Fail(why, "A folder can't go inside itself");
  if (!Same(from, to) && (Find(to) || FindFolder(to))) return Fail(why, std::string(to) + " is there already");
  const std::string old_path = asset ? asset->path : folder->path;
  const std::string new_path(to);
  std::error_code error;
  std::filesystem::create_directories(FolderOnDisk(FolderOf(to)), error);
  if (asset) {
    // The file beside it first: were one held open, the asset would still be whole under its old name.
    std::vector<std::filesystem::path> files = FilesOf(asset->file);
    std::reverse(files.begin(), files.end());
    std::vector<std::pair<std::filesystem::path, std::filesystem::path>> moved;
    for (const std::filesystem::path& file : files) {
      const std::filesystem::path target = FolderOnDisk(FolderOf(to)) / NameAs(file, asset->name, NameOf(to));
      std::filesystem::rename(file, target, error);
      if (error) {
        const std::string reason = "Couldn't rename " + Utf8(file.filename()) + ": " + error.message();
        for (const auto& [was, is] : moved) std::filesystem::rename(is, was, error);
        return Fail(why, reason);
      }
      moved.emplace_back(file, target);
    }
  } else {
    std::filesystem::rename(FolderOnDisk(from), FolderOnDisk(to), error);
    if (error) return Fail(why, "Couldn't rename the folder: " + error.message());
  }
  Renamed(old_path, new_path);
  return true;
}

void Workspace::Renamed(const std::string& from, const std::string& to) {
  Refresh();
  for (const auto& asset : assets_) {
    if (!asset->json) continue;
    if (Json json = *asset->json; Repath(json, from, to)) WriteJsonFile(asset->file, json, nullptr);
  }
  // The translations are keyed by the asset their text is in.
  for (const ModInfo& mod : mods_.mods()) {
    std::error_code error;
    std::vector<std::filesystem::path> tables;
    for (const auto& entry : std::filesystem::directory_iterator(mod.dir / content::kLocalisationFolder, error)) tables.push_back(entry.path());
    for (const std::filesystem::path& table : tables) {
      if (!Same(Utf8(table.extension()), content::kAssetExtension)) continue;
      std::optional<Json> json = ReadJsonFile(table, nullptr);
      if (json && Repath(*json, from, to)) WriteJsonFile(table, *json, nullptr);
    }
  }
  Refresh();
}

bool Workspace::Delete(std::string_view path, std::string* why) {
  const auto asset = Find(path);
  if ((!asset && !FindFolder(path)) || InsideMod(path).empty()) return Fail(why, "There is no " + std::string(path) + " to delete");
  // A folder of its own for each time something is deleted, so nothing deleted before is in the way.
  const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
  const std::string when = FreeName(std::format("{:%Y%m%d_%H%M%S}", now), [this](const std::string& name) { return std::filesystem::exists(root() / kTrashFolder / PathOf(name)); });
  const std::filesystem::path target = root() / kTrashFolder / PathOf(when) / PathOf(FolderOf(path));
  std::error_code error;
  std::filesystem::create_directories(target, error);
  const std::vector<std::filesystem::path> files = asset ? FilesOf(asset->file) : std::vector{FolderOnDisk(path)};
  for (const std::filesystem::path& file : files) {
    std::filesystem::rename(file, target / file.filename(), error);
    if (error) return Fail(why, "Couldn't delete " + Utf8(file.filename()) + ": " + error.message());
  }
  Refresh();
  return true;
}

std::vector<std::string> Workspace::NamedBy(std::string_view path) const {
  std::vector<std::string> paths;
  for (const auto& asset : assets_) {
    if (asset->json && !Within(asset->path, path) && Names(*asset->json, path)) paths.push_back(asset->path);
  }
  return paths;
}

}  // namespace detip::native::fabric::ui
