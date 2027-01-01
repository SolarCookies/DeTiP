#include "fabric/content/map_edits.h"

#include <algorithm>
#include <functional>
#include <map>
#include <mutex>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/content/avatars.h"
#include "fabric/content/types.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

// How many worlds deep a mod's world may be built on others: past this a chain is taken for a loop.
constexpr size_t kDeepestWorld = 8;

// A loaded mod's world: the world it's built on, or the one it's made from as a level of its own.
struct ModWorld {
  std::string mod;
  std::string path;
  std::string base;
  std::string template_world;
  std::string help;
  nlohmann::json fields;  // what its file has of the fields the game declared (DeclareWorldFields)
};

// A loaded mod's map edit.
struct Loaded {
  std::string mod;
  std::string path;
  MapEditAsset asset;
  std::vector<std::string> owns;  // a world's own objects only: the kinds it owns (WorldAsset::owns)
};

struct Registry {
  std::mutex mutex;
  std::vector<WorldDecl> worlds;  // the game's
  std::vector<AssetFieldDecl> world_fields;
  std::vector<ModWorld> mod_worlds;
  std::vector<std::shared_ptr<const MapEditKind>> kinds;
  std::vector<Loaded> loaded;
  // What went wrong the last time an edit was made, by its map edit's path and its name, in lower case.
  std::map<std::string, std::string> problems;
  uint64_t revision = 0;  // counts each change to what's loaded (MapEditsRevision)
  std::string world;  // as the game says
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

std::string ProblemKey(std::string_view path, std::string_view edit) { return Lower(path) + "\n" + Lower(edit); }

// A kind's properties as an edit has them: what it gives where that fits, `refused` told of what doesn't, and the kind's
// own values for the rest. `given` takes the names of those the edit gives.
AvatarValues ValuesOf(const MapEditKind& kind, const MapEditEntry& edit, const std::function<void(const std::string& why)>& refused, std::vector<std::string>* given) {
  AvatarValues values;
  for (const Property& property : kind.properties) {
    nlohmann::json value = property.value;
    for (const auto& [name, wanted] : edit.values.items()) {
      if (!Same(name, property.name)) continue;
      if (std::string why; !FitValue(LoadedTypes(), property.type, wanted, &value, &why)) refused(property.name + ": " + why);
      else given->push_back(property.name);
    }
    PutValue(values, property.name, property.type, value);
  }
  return values;
}

// The world and the worlds it's built on, nearest first: a mod's world, its base, and so on down to the game's.
std::vector<std::string> WorldChain(const Registry& registry, std::string_view world) {
  std::vector<std::string> chain;
  std::string at(world);
  while (!at.empty() && chain.size() < kDeepestWorld && std::none_of(chain.begin(), chain.end(), [&at](const std::string& seen) { return Same(seen, at); })) {
    chain.push_back(at);
    const auto found = std::find_if(registry.mod_worlds.begin(), registry.mod_worlds.end(), [&at](const ModWorld& known) { return Same(known.path, at); });
    at = found == registry.mod_worlds.end() ? std::string() : found->template_world.empty() ? found->base : found->template_world;
  }
  return chain;
}

// The declared fields a world's file has, by their declared names.
nlohmann::json FieldsOf(const nlohmann::json& file, const std::vector<AssetFieldDecl>& declared) {
  nlohmann::json fields = nlohmann::json::object();
  for (const auto& [name, value] : file.items()) {
    const auto field = std::find_if(declared.begin(), declared.end(), [&name = name](const AssetFieldDecl& known) { return Same(known.name, name); });
    if (field != declared.end()) fields[field->name] = value;
  }
  return fields;
}

void AddMissing(const nlohmann::json& from, nlohmann::json* fields) {
  for (const auto& [name, value] : from.items()) {
    if (!fields->contains(name)) (*fields)[name] = value;
  }
}

// A loaded mod's world, or null.
const ModWorld* ModWorldAt(const Registry& registry, std::string_view path) {
  const auto found = std::find_if(registry.mod_worlds.begin(), registry.mod_worlds.end(), [path](const ModWorld& known) { return Same(known.path, path); });
  return found != registry.mod_worlds.end() ? &*found : nullptr;
}

bool IsGameWorld(const Registry& registry, std::string_view path) {
  return std::any_of(registry.worlds.begin(), registry.worlds.end(), [path](const WorldDecl& known) { return Same(known.path, path); });
}

// A loaded mod's world made from a template, or null.
const ModWorld* TemplateWorld(const Registry& registry, std::string_view path) {
  const ModWorld* const world = ModWorldAt(registry, path);
  return world && !world->template_world.empty() ? world : nullptr;
}

// The worlds whose map edits are made in `world`: its chain, cut after the first world made from a template, whose
// template's edits (and those of the worlds below) aren't made in it.
std::vector<std::string> EditChain(const Registry& registry, std::string_view world) {
  std::vector<std::string> chain = WorldChain(registry, world);
  const auto made = std::find_if(chain.begin(), chain.end(), [&registry](const std::string& at) { return TemplateWorld(registry, at) != nullptr; });
  if (made != chain.end()) chain.erase(made + 1, chain.end());
  return chain;
}

}  // namespace

bool DeclareWorld(WorldDecl decl) {
  std::string why;
  if (!ValidPath(decl.path, &why)) {
    GameError("the game's world {}: {}", decl.path, why);
    return false;
  }
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (std::any_of(registry.worlds.begin(), registry.worlds.end(), [&decl](const WorldDecl& known) { return Same(known.path, decl.path); })) {
    GameError("the game's world {} is declared twice", decl.path);
    return false;
  }
  registry.worlds.push_back(std::move(decl));
  return true;
}

bool DeclareMapEditKind(MapEditKindDecl decl) {
  std::string why;
  if (!ValidPath(decl.path, &why) || Same(decl.path, kSpawnEdit)) {
    GameError("the game's kind of map edit {}: {}", decl.path, why.empty() ? std::string("Spawn is the fabric's own") : why);
    return false;
  }
  auto kind = std::make_shared<MapEditKind>(MapEditKind{.path = std::move(decl.path), .help = std::move(decl.help), .transform = decl.transform, .properties = {}});
  for (PropertyDecl& property : decl.properties) kind->properties.push_back({.name = std::move(property.name), .type = std::move(property.type), .value = ToJson(property.value), .help = std::move(property.help)});
  const auto anything = [](std::string_view, std::string*) { return true; };
  if (!CheckDeclared(kind->properties, LoadedTypes(), anything, &why)) {
    GameError("the game's kind of map edit {}: {}", kind->path, why);
    return false;
  }
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (std::any_of(registry.kinds.begin(), registry.kinds.end(), [&kind](const auto& known) { return Same(known->path, kind->path); })) {
    GameError("the game's kind of map edit {} is declared twice", kind->path);
    return false;
  }
  registry.kinds.push_back(std::move(kind));
  return true;
}

void SetWorld(std::string_view path) {
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    registry.world = std::string(path);
  }
  WorldEntered();
}

std::shared_ptr<const MapEditKind> FindMapEditKind(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.kinds.begin(), registry.kinds.end(), [path](const auto& known) { return Same(known->path, path); });
  return found != registry.kinds.end() ? *found : nullptr;
}

std::vector<std::string> MapEditKindPaths() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<std::string> paths;
  for (const auto& kind : registry.kinds) paths.push_back(kind->path);
  return paths;
}

std::vector<WorldDecl> Worlds() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<WorldDecl> worlds = registry.worlds;
  for (const ModWorld& world : registry.mod_worlds) worlds.push_back({.path = world.path, .help = world.help.empty() ? "A world built on " + world.base : world.help});
  return worlds;
}

bool HasWorld(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return std::any_of(registry.worlds.begin(), registry.worlds.end(), [path](const WorldDecl& known) { return Same(known.path, path); }) || std::any_of(registry.mod_worlds.begin(), registry.mod_worlds.end(), [path](const ModWorld& known) { return Same(known.path, path); });
}

std::string WorldBase(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.mod_worlds.begin(), registry.mod_worlds.end(), [path](const ModWorld& known) { return Same(known.path, path); });
  return found != registry.mod_worlds.end() ? found->base : std::string();
}

std::string GameWorldOf(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const std::vector<std::string> chain = WorldChain(registry, path);
  if (chain.empty()) return {};
  const std::string& last = chain.back();
  const bool game = std::any_of(registry.worlds.begin(), registry.worlds.end(), [&last](const WorldDecl& known) { return Same(known.path, last); });
  return game ? last : std::string();
}

std::string TemplateOf(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  for (const std::string& at : WorldChain(registry, path)) {
    if (const ModWorld* made = TemplateWorld(registry, at)) return made->template_world;
  }
  return {};
}

std::vector<std::string> TemplateWorlds() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<std::string> paths;
  for (const ModWorld& world : registry.mod_worlds) {
    if (!world.template_world.empty()) paths.push_back(world.path);
  }
  return paths;
}

void DeclareWorldFields(std::vector<AssetFieldDecl> fields) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.world_fields = std::move(fields);
}

std::vector<AssetFieldDecl> WorldFields() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.world_fields;
}

std::vector<LoadedWorld> LoadedWorlds() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<LoadedWorld> loaded;
  for (const ModWorld& world : registry.mod_worlds) {
    const std::vector<std::string> chain = WorldChain(registry, world.path);
    LoadedWorld& added = loaded.emplace_back(LoadedWorld{.mod = world.mod, .path = world.path, .built_on = {}, .json = {}});
    if (IsGameWorld(registry, chain.back())) added.built_on.assign(chain.begin() + 1, chain.end());
    nlohmann::json fields = nlohmann::json::object();
    for (const std::string& at : chain) {
      if (const ModWorld* const from = ModWorldAt(registry, at)) AddMissing(from->fields, &fields);
    }
    added.json = fields.dump();
  }
  return loaded;
}

namespace {

// A template world's own objects: the map edit of the world's path that edits it (LoadMapEdits); null for another world.
const Loaded* OwnObjects(const Registry& registry, std::string_view world) {
  if (!TemplateWorld(registry, world)) return nullptr;
  const auto own = std::find_if(registry.loaded.begin(), registry.loaded.end(), [world](const Loaded& from) { return Same(from.path, world) && Same(from.asset.world, world); });
  return own != registry.loaded.end() ? &*own : nullptr;
}

}  // namespace

std::vector<WorldObject> WorldObjects(std::string_view world) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<WorldObject> objects;
  if (const Loaded* own = OwnObjects(registry, world)) {
    for (const MapEditEntry& entry : own->asset.edits) objects.push_back({.name = entry.name, .kind = entry.kind, .spawn = entry.spawn, .transform = entry.transform, .values = entry.values.dump()});
  }
  return objects;
}

std::vector<OwnedKind> WorldOwnedKinds(std::string_view world) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<OwnedKind> kinds;
  const Loaded* own = OwnObjects(registry, world);
  if (!own) return kinds;
  const auto add = [&kinds](const std::string& kind) -> OwnedKind& {
    auto found = std::find_if(kinds.begin(), kinds.end(), [&kind](const OwnedKind& known) { return Same(known.kind, kind); });
    if (found == kinds.end()) found = kinds.insert(kinds.end(), {.kind = kind});
    return *found;
  };
  for (const std::string& kind : own->owns) add(kind);
  for (const MapEditEntry& entry : own->asset.edits) {
    if (entry.kind != kSpawnEdit) ++add(entry.kind).objects;
  }
  return kinds;
}

bool WorldEdit::Gives(std::string_view property) const { return std::ranges::contains(given, property); }

std::vector<WorldEdit> WorldEdits(std::string_view world) {
  Registry& registry = Get();
  std::vector<std::string> chain;
  std::vector<Loaded> loaded;
  {
    std::lock_guard lock(registry.mutex);
    chain = EditChain(registry, world);
    loaded = registry.loaded;
  }
  std::vector<WorldEdit> edits;
  // The base's edits before the world's own, so a world's edit can change what its base made.
  for (auto at = chain.rbegin(); at != chain.rend(); ++at) {
    for (const Loaded& from : loaded) {
      if (!Same(from.asset.world, *at)) continue;
      for (const MapEditEntry& entry : from.asset.edits) {
        {
          std::lock_guard lock(registry.mutex);
          registry.problems.erase(ProblemKey(from.path, entry.name));
        }
        WorldEdit edit{.mod = from.mod, .path = from.path, .name = entry.name, .kind = entry.kind, .at = entry.transform, .values = {}, .given = {}, .spawn = entry.spawn, .spawn_values = {}};
        if (entry.kind == kSpawnEdit) {
          edit.spawn_values = entry.values.dump();
        } else if (const std::shared_ptr<const MapEditKind> kind = FindMapEditKind(entry.kind)) {
          edit.kind = kind->path;
          edit.values = ValuesOf(*kind, entry, [&edit](const std::string& why) { WorldEditProblem(edit, why); }, &edit.given);
        } else {
          WorldEditProblem(edit, "the game has no kind of edit " + entry.kind);
          continue;
        }
        edits.push_back(std::move(edit));
      }
    }
  }
  return edits;
}

void WorldEditProblem(const WorldEdit& edit, const std::string& why) {
  Warn(edit.mod, edit.path, "edit {}: {}", edit.name, why);
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::string& kept = registry.problems[ProblemKey(edit.path, edit.name)];
  kept += (kept.empty() ? "" : "; ") + why;
}

uint64_t MapEditsRevision() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.revision;
}

std::string CurrentWorld() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.world;
}

void LoadMapEdits() {
  // The worlds first, so a map edit of one is known.
  std::vector<ModWorld> worlds;
  std::vector<Loaded> loaded;
  const std::vector<AssetFieldDecl> declared = WorldFields();
  for (const Asset& asset : ReadableAssets(AssetKind::kWorld)) {
    std::optional<WorldAsset> read = ReadAsset(asset, ReadWorldAsset);
    if (!read) continue;
    worlds.push_back({.mod = asset.mod, .path = asset.path, .base = read->base, .template_world = read->template_world, .help = read->help, .fields = FieldsOf(*asset.json, declared)});
    // A template world's own objects are its first map edit, made before the mods' edits of it.
    if (!read->template_world.empty()) loaded.push_back({.mod = asset.mod, .path = asset.path, .asset = {.world = asset.path, .edits = std::move(read->objects)}, .owns = std::move(read->owns)});
  }
  Registry& registry = Get();
  {
    std::lock_guard lock(registry.mutex);
    registry.mod_worlds = std::move(worlds);
    for (const ModWorld& world : registry.mod_worlds) {
      const std::vector<std::string> chain = WorldChain(registry, world.path);
      const bool reaches_game = !chain.empty() && std::any_of(registry.worlds.begin(), registry.worlds.end(), [&chain](const WorldDecl& known) { return Same(known.path, chain.back()); });
      if (!reaches_game) Warn(world.mod, world.path, "it isn't built on or made from one of the game's worlds (\"{}\")", world.template_world.empty() ? world.base : world.template_world);
    }
  }
  for (const Asset& asset : ReadableAssets(AssetKind::kMapEdit)) {
    std::optional<MapEditAsset> read = ReadAsset(asset, ReadMapEditAsset);
    if (!read) continue;
    if (!HasWorld(read->world)) Warn(asset.mod, asset.path, "the game has no world \"{}\"", read->world);
    loaded.push_back({.mod = asset.mod, .path = asset.path, .asset = std::move(*read), .owns = {}});
  }
  std::lock_guard lock(registry.mutex);
  registry.loaded = std::move(loaded);
  ++registry.revision;
}

std::string MapEditProblem(std::string_view path, std::string_view edit) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = registry.problems.find(ProblemKey(path, edit));
  return found != registry.problems.end() ? found->second : std::string();
}

}  // namespace detip::native::fabric::content
