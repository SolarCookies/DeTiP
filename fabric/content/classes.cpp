#include "fabric/content/classes.h"

#include <algorithm>
#include <functional>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <unordered_set>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/content/tables.h"
#include "fabric/content/types.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

constexpr std::string_view kTexture = "Texture";

// The classes of the fabric's own kinds of asset, so an asset property of one picks one of its assets.
struct AssetClass {
  std::string_view path;
  std::string_view help;
};
constexpr AssetClass kAssetClasses[] = {
    {kTexture, "A picture a mod brings"},
    {"MapEdit", "Changes to one of the game's worlds, made each time it's entered: avatars spawned in it, and what the game's own kinds of edit do"},
    {"Material", "How something the game draws looks: textures, colours and the rest its material type offers"},
    {"Mesh", "A 3D model a mod brings, which the game draws"},
    {"World", "One of the game's worlds as a mod changes it: its base, with this world's map edits besides its own"},
};

struct Registry {
  std::shared_mutex mutex;
  std::vector<Class> classes;
  std::unordered_map<std::string, size_t> by_path;  // lower case path -> index
  size_t declared = 0;  // the classes before this are Object's and the game's
  std::unordered_map<std::string, std::unordered_set<std::string>> dependencies;  // lower case mod -> its dependencies

  Registry() {
    Class object{.path = std::string(kObjectClass), .help = "The root of every class"};
    object.properties.push_back({.name = "thumbnail", .type = {.type = PropertyType::kAsset, .of = std::string(kTexture)}, .value = nullptr, .help = "A picture shown for it in a list of assets; none for the usual one", .declared_by = std::string(kObjectClass)});
    Add(std::move(object));
    for (const AssetClass& kind : kAssetClasses) Add({.path = std::string(kind.path), .parent = std::string(kObjectClass), .help = std::string(kind.help)});
    // The class every component type is below: the game's types are classes below it, and mods' component classes below
    // those.
    Add({.path = std::string(kComponentClass), .parent = std::string(kObjectClass), .help = "A part of an avatar that does something where it is: one of the game's component types, or a mod's class below one"});
    declared = classes.size();
  }

  // Forgets every class after the game's.
  void DropMods() {
    classes.resize(declared);
    by_path.clear();
    for (size_t i = 0; i < classes.size(); ++i) by_path[Lower(classes[i].path)] = i;
  }

  void Add(Class added) {
    by_path[Lower(added.path)] = classes.size();
    classes.push_back(std::move(added));
  }

  const Class* Find(std::string_view path) const {
    const auto it = by_path.find(Lower(path));
    return it != by_path.end() ? &classes[it->second] : nullptr;
  }

  // The class an object type names: a class by its path, or the class standing for a game type.
  const Class* Resolve(std::string_view type) const {
    if (const Class* found = Find(type)) return found;
    const auto standing = std::find_if(classes.begin(), classes.end(), [type](const Class& known) { return !known.type.empty() && known.type == type; });
    return standing != classes.end() ? &*standing : nullptr;
  }

  // The backing a mod class below `path`, or `path` itself when it's a mod's, gets: the nearest mod class's that names
  // one, or the game's first for the game class above them.
  std::string BackingFrom(std::string_view path) const {
    for (const Class* at : Chain(path)) {
      if (!at->mod.empty() && !at->backing.empty()) return at->backing;
      if (at->mod.empty()) {
        const std::vector<std::string> offered = BackingsFor(at->path);
        return offered.empty() ? std::string() : offered.front();
      }
    }
    return {};
  }

  // A class's backing: none for a game class, which has no avatars of its own.
  std::string BackingOf(std::string_view path) const {
    const Class* found = Find(path);
    return found && !found->mod.empty() ? BackingFrom(path) : std::string();
  }

  // The class and its ancestors, nearest first.
  std::vector<const Class*> Chain(std::string_view path) const {
    std::vector<const Class*> chain;
    for (const Class* at = Find(path); at && chain.size() <= classes.size(); at = at->parent.empty() ? nullptr : Find(at->parent)) chain.push_back(at);
    return chain;
  }

  // Every property the class has, its ancestors' first, each with the nearest value along the chain and the class
  // it's from.
  std::vector<Property> PropertiesOf(std::string_view path) const {
    const std::vector<const Class*> chain = Chain(path);
    std::vector<Property> properties;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
      for (const Property& property : (*it)->properties) properties.push_back(property);
    }
    for (Property& property : properties) {
      property.value_from = property.declared_by;
      for (const Class* at : chain) {
        if (const auto set = at->defaults.find(property.name); set != at->defaults.end()) {
          property.value = *set;
          property.value_from = at->path;
          break;
        }
        if (at->path == property.declared_by) break;
      }
    }
    return properties;
  }

  // A component type or class as a component's type, for checking a class's components under the lock.
  std::shared_ptr<const ComponentType> ComponentTypeOf(std::string_view path) const {
    const std::vector<const Class*> chain = Chain(path);
    const bool component = std::any_of(chain.begin(), chain.end(), [](const Class* at) { return at->path == kComponentClass; });
    if (chain.empty() || !component || chain.front()->path == kComponentClass) return nullptr;
    std::vector<std::string> ancestry;
    for (const Class* at : chain) ancestry.push_back(at->path);
    return ComponentClassType(chain.front()->path, chain.front()->help, ancestry, PropertiesOf(path));
  }

  const Property* FindProperty(std::string_view path, std::string_view name) const {
    for (const Class* at : Chain(path)) {
      for (const Property& property : at->properties) {
        if (Same(property.name, name)) return &property;
      }
    }
    return nullptr;
  }
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

bool MayReferenceLocked(const Registry& registry, std::string_view from, std::string_view path, std::string* why) {
  // A name without a folder is the fabric's or the game's: Object, a game type or enum ("tip.Weather").
  if (from.empty() || path.find('/') == std::string_view::npos) return true;
  const Class* target = registry.Find(path);
  if (target && target->mod.empty()) return true;  // the fabric's or the game's
  const std::string mod = Lower(ModOf(path));
  // Under a folder of the game's ("TiP/Nothing"), a path no class has is the caller's to find missing, not a mod's.
  const auto game_folder = [&mod](const Class& known) { return known.mod.empty() && Lower(ModOf(known.path)) == mod; };
  if (!target && std::any_of(registry.classes.begin(), registry.classes.begin() + static_cast<ptrdiff_t>(registry.declared), game_folder)) return true;
  if (mod == Lower(from)) return true;
  const auto deps = registry.dependencies.find(Lower(from));
  if (deps != registry.dependencies.end() && deps->second.contains(mod)) return true;
  if (why) *why = std::string(from) + " doesn't depend on " + std::string(ModOf(path)) + ", so it can't use " + std::string(path);
  return false;
}

// A class before its parent is known: what it says of itself, its defaults and components not yet checked.
struct Pending {
  Asset asset;
  Class added;
  std::vector<std::string> notes;  // what's left out of it
};

// Every component name a class's ancestors take, itself included.
std::vector<std::string> ComponentNames(const Registry& registry, std::string_view path) {
  std::vector<std::string> names;
  const std::function<void(const std::vector<Component>&)> collect = [&](const std::vector<Component>& components) {
    for (const Component& component : components) {
      names.push_back(component.name);
      collect(component.children);
    }
  };
  for (const Class* at : registry.Chain(path)) collect(at->components);
  return names;
}

// Checks a mod class's backing and components: a backing the game offers for the game class above it, and components
// whose names its ancestors' don't take, on a class that has a backing or is a component's. Under the lock.
bool CheckAvatarParts(const Registry& registry, Pending& pending, std::string* why) {
  Class& added = pending.added;
  if (!added.backing.empty()) {
    const std::shared_ptr<const BackingDecl> backing = FindBacking(added.backing);
    if (!backing) {
      *why = "the game has no backing " + added.backing;
      return false;
    }
    const std::vector<const Class*> chain = registry.Chain(added.parent);
    const auto game = std::find_if(chain.begin(), chain.end(), [](const Class* at) { return at->mod.empty(); });
    if (game == chain.end() || !Same((*game)->path, backing->for_class)) {
      *why = "its backing " + backing->path + " is for classes below " + backing->for_class + ", and it's below " + (game != chain.end() ? (*game)->path : std::string("no game class"));
      return false;
    }
    added.backing = backing->path;
  }
  if (added.components.empty()) return true;
  if (added.backing.empty() && registry.BackingFrom(added.parent).empty()) {
    *why = "it has components, but it isn't an avatar class: nothing above it has a backing";
    return false;
  }
  std::vector<std::string> taken = ComponentNames(registry, added.parent);
  const auto find = [&registry](std::string_view path) { return registry.ComponentTypeOf(path); };
  if (!CheckComponents(added.components, taken, find, why, pending.notes)) return false;
  std::vector<std::string> chain = {added.path};
  for (const Class* at : registry.Chain(added.parent)) chain.push_back(at->path);
  return ComponentsFitClass(added.components, chain, find, why);
}

// The defaults a class sets that fit the properties it inherits; the rest are left out and noted. Under the lock.
nlohmann::json CheckDefaults(const Registry& registry, Pending& pending) {
  const Class& added = pending.added;
  nlohmann::json checked = nlohmann::json::object();
  for (const auto& [name, value] : added.defaults.items()) {
    const auto leave_out = [&pending, &name](const std::string& reason) { pending.notes.push_back("default for " + name + ": " + reason + ", so it's left out"); };
    const Property* inherited = registry.FindProperty(added.parent, name);
    if (!inherited) {
      leave_out(added.parent + " has no such property");
      continue;
    }
    std::string why;
    nlohmann::json fitted;
    if (!FitValue(LoadedTypes(), inherited->type, value, &fitted, &why, &pending.notes)) {
      leave_out(why);
      continue;
    }
    bool allowed = true;
    WalkValues(LoadedTypes(), inherited->type, fitted, [&](const ValueType& single, nlohmann::json& held) {
      if (allowed && single.type == PropertyType::kAsset && held.is_string()) allowed = MayReferenceLocked(registry, added.mod, held.get<std::string>(), &why);
    });
    if (allowed) checked[inherited->name] = std::move(fitted);
    else leave_out(why);
  }
  return checked;
}

// Adds a class whose parent is in, checking its properties and defaults against its ancestors'; false with `why` for one
// that can't be. Under the lock.
bool AddPending(Registry& registry, Pending& pending, std::string* why) {
  Class& added = pending.added;
  if (!MayReferenceLocked(registry, added.mod, added.parent, why)) return false;
  for (Property& property : added.properties) property.declared_by = added.path;
  const auto may_use = [&](std::string_view path, std::string* reason) { return MayReferenceLocked(registry, added.mod, path, reason); };
  if (!CheckDeclared(added.properties, LoadedTypes(), may_use, why)) {
    *why = "property " + *why;
    return false;
  }
  for (const Property& property : added.properties) {
    if (!registry.FindProperty(added.parent, property.name)) continue;
    *why = "property " + property.name + " is inherited already";
    return false;
  }
  added.defaults = CheckDefaults(registry, pending);
  if (!CheckAvatarParts(registry, pending, why)) return false;
  registry.Add(std::move(added));
  return true;
}

// Whether a class's components name a class still waiting to load (a component class of the same mod), which it waits
// for.
bool NamesWaiting(const Pending& pending, const std::vector<Pending>& waiting) {
  const std::function<bool(const std::vector<Component>&)> names = [&](const std::vector<Component>& components) {
    return std::any_of(components.begin(), components.end(), [&](const Component& component) {
      const bool waits = std::any_of(waiting.begin(), waiting.end(), [&](const Pending& other) { return &other != &pending && Same(other.added.path, component.type); });
      return waits || names(component.children);
    });
  };
  return names(pending.added.components);
}

// Adds every class of one mod that can be, each after its parent and its components' classes. Under the lock.
void AddModClasses(Registry& registry, std::vector<Pending> pending) {
  std::string why;
  for (bool progress = true; progress && !pending.empty();) {
    progress = false;
    for (auto it = pending.begin(); it != pending.end();) {
      const bool taken = registry.Find(it->added.path) != nullptr;
      if (!taken && (!registry.Find(it->added.parent) || NamesWaiting(*it, pending))) {
        ++it;
        continue;
      }
      if (taken) RefuseAsset(it->asset, "the game has a class of its path");
      else if (!AddPending(registry, *it, &why)) RefuseAsset(it->asset, why);
      for (const std::string& note : it->notes) Warn(it->asset.mod, it->asset.path, "{}", note);
      it = pending.erase(it);
      progress = true;
    }
  }
  for (const Pending& left : pending) RefuseAsset(left.asset, registry.Find(left.added.parent) ? "its components' classes go round in a circle" : "its parent " + left.added.parent + " isn't a class that loaded");
}

}  // namespace

bool DeclareClass(ClassDecl decl) {
  Registry& registry = Get();
  std::unique_lock lock(registry.mutex);
  std::string why;
  const std::string& path = decl.path;
  if (!ValidPath(path, &why)) {
    GameError("the game's class {}: {}", path, why);
    return false;
  }
  if (registry.Find(path)) {
    GameError("the game's class {} is declared twice", path);
    return false;
  }
  if (!registry.Find(decl.parent)) {
    GameError("the game's class {} has an unknown parent {}", path, decl.parent);
    return false;
  }
  if (!decl.type.empty() && !FindType(decl.type)) {
    GameError("the game's class {} stands for {}, which isn't a type of the game's", path, decl.type);
    return false;
  }
  if (const Class* taken = decl.type.empty() ? nullptr : registry.Resolve(decl.type)) {
    GameError("the game's class {} stands for {}, which {} stands for already", path, decl.type, taken->path);
    return false;
  }
  Pending pending{.added = {.path = std::move(decl.path), .parent = std::move(decl.parent), .help = std::move(decl.help), .type = std::move(decl.type), .test = std::move(decl.test), .events = std::move(decl.events)}};
  for (PropertyDecl& property : decl.properties) pending.added.properties.push_back({.name = std::move(property.name), .type = std::move(property.type), .value = ToJson(property.value), .help = std::move(property.help)});
  // Mod classes come after the game's; a declaration after mods loaded goes before them.
  std::vector<Class> mods(registry.classes.begin() + static_cast<ptrdiff_t>(registry.declared), registry.classes.end());
  registry.DropMods();
  const bool added = AddPending(registry, pending, &why);
  registry.declared = registry.classes.size();
  for (Class& mod_class : mods) registry.Add(std::move(mod_class));
  if (!added) GameError("the game's class {}: {}", pending.added.path, why);
  return added;
}

void LoadModClasses(const std::vector<ModInfo>& mods) {
  Registry& registry = Get();
  {
    std::unique_lock lock(registry.mutex);
    registry.DropMods();
    registry.dependencies.clear();
    for (const ModInfo& mod : mods) {
      auto& dependencies = registry.dependencies[Lower(mod.folder)];
      for (const ModDependency& dependency : mod.dependencies) dependencies.insert(Lower(dependency.mod));
    }
  }
  // The enums and structs first, then the tables of them, outside the lock, as their loaders ask who may use what.
  LoadModTypes();
  LoadModTables();
  std::map<std::string, std::vector<Pending>> by_mod;
  for (const Asset& asset : ReadableAssets(AssetKind::kClass)) {
    std::optional<ClassAsset> read = ReadAsset(asset, ReadClassAsset);
    if (!read) continue;
    Class added{.path = asset.path, .parent = std::move(read->parent), .mod = asset.mod, .help = std::move(read->help), .properties = std::move(read->properties), .defaults = std::move(read->defaults), .backing = std::move(read->backing), .components = std::move(read->components)};
    by_mod[asset.mod].push_back({.asset = asset, .added = std::move(added)});
  }
  std::unique_lock lock(registry.mutex);
  for (const ModInfo& mod : mods) AddModClasses(registry, std::move(by_mod[mod.folder]));
}

std::optional<Class> FindClass(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const Class* found = registry.Find(path);
  return found ? std::optional<Class>(*found) : std::nullopt;
}

std::vector<std::string> ClassPaths() {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  std::vector<std::string> paths;
  for (const Class& known : registry.classes) paths.push_back(known.path);
  return paths;
}

bool IsA(std::string_view path, std::string_view base) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const std::vector<const Class*> chain = registry.Chain(path);
  return std::any_of(chain.begin(), chain.end(), [&](const Class* at) { return Same(at->path, base); });
}

std::vector<std::string> AncestryOf(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  std::vector<std::string> paths;
  for (const Class* at : registry.Chain(path)) paths.push_back(at->path);
  return paths;
}

std::vector<Property> Properties(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  return registry.PropertiesOf(path);
}

std::optional<nlohmann::json> Default(std::string_view path, std::string_view property) {
  for (const Property& known : Properties(path)) {
    if (Same(known.name, property)) return std::make_optional(known.value);
  }
  return std::nullopt;
}

std::string BackingOf(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  return registry.BackingOf(path);
}

std::vector<Component> ComponentsOf(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const std::vector<const Class*> chain = registry.Chain(path);
  std::vector<Component> components;
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) components.insert(components.end(), (*it)->components.begin(), (*it)->components.end());
  return components;
}

std::vector<std::string> AvatarClassPaths(std::string_view from) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  std::vector<std::string> paths;
  for (const Class& known : registry.classes) {
    if (!known.mod.empty() && !registry.BackingOf(known.path).empty() && MayReferenceLocked(registry, from, known.path, nullptr)) paths.push_back(known.path);
  }
  return paths;
}

std::vector<ClassEventDecl> ClassEventsOf(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const std::vector<const Class*> chain = registry.Chain(path);
  std::vector<ClassEventDecl> events;
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    for (const ClassEventDecl& event : (*it)->events) {
      const auto named = [&event](const ClassEventDecl& listed) { return listed.event == event.event; };
      if (std::none_of(events.begin(), events.end(), named)) events.push_back(event);
    }
  }
  return events;
}

std::optional<DeclaredClassEvent> FindClassEvent(std::string_view event) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  for (size_t i = 0; i < registry.declared; ++i) {
    for (const ClassEventDecl& declared : registry.classes[i].events) {
      if (declared.event == event) return DeclaredClassEvent{.for_class = registry.classes[i].path, .decl = declared};
    }
  }
  return std::nullopt;
}

bool IsAvatarEvent(std::string_view event) {
  return event == kAvatarSpawned || event == kAvatarTick || event == kAvatarRemoved || IsComponentEvent(event) || FindClassEvent(event).has_value();
}

bool IsComponentEvent(std::string_view event) { return event == kComponentAttached || event == kComponentTick || event == kComponentDetached; }

bool IsComponentClass(std::string_view path) { return !Same(path, kComponentClass) && IsA(path, kComponentClass); }

bool MayReference(std::string_view from, std::string_view path, std::string* why) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  return MayReferenceLocked(registry, from, path, why);
}

std::string TypeOfClass(std::string_view path) {
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  for (const Class* at : registry.Chain(path)) {
    if (!at->type.empty()) return at->type;
  }
  return {};
}

bool IsType(std::string_view name) {
  if (FindType(name)) return true;
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  return registry.Find(name) != nullptr;
}

bool TypeIsA(std::string_view from, std::string_view to) {
  if (from == to) return true;
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  const Class* base = registry.Resolve(to);
  const Class* below = registry.Resolve(from);
  if (!base || !below) return false;
  const std::vector<const Class*> chain = registry.Chain(below->path);
  return std::find(chain.begin(), chain.end(), base) != chain.end();
}

std::vector<std::string> TypeNames(std::string_view from) {
  std::vector<std::string> names;
  for (const auto& space : Namespaces()) {
    for (const auto& type : space->types) names.push_back(type->name());
  }
  Registry& registry = Get();
  std::shared_lock lock(registry.mutex);
  for (const Class& known : registry.classes) {
    if (known.path != kObjectClass && known.type.empty() && MayReferenceLocked(registry, from, known.path, nullptr)) names.push_back(known.path);
  }
  return names;
}

bool IsOfClass(std::string_view path, const Object& object) {
  // The tests are copied out first: one calls into the game, which mustn't wait on the registry.
  std::vector<ClassTest> tests;
  {
    Registry& registry = Get();
    std::shared_lock lock(registry.mutex);
    // A class with no type above it (a data class) has no objects either.
    bool typed = false;
    for (const Class* at : registry.Chain(path)) {
      if (!at->mod.empty()) return false;
      if ((typed = !at->type.empty())) break;
      if (at->test) tests.push_back(at->test);
    }
    if (!typed) return false;
  }
  // From the type down, so a class's test only sees objects its parent's passed.
  return std::all_of(tests.rbegin(), tests.rend(), [&object](const ClassTest& test) { return test(object); });
}

}  // namespace detip::native::fabric::content
