#include "fabric/content/patches.h"

#include <algorithm>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/content/avatars.h"
#include "fabric/content/classes.h"
#include "fabric/content/components.h"
#include "fabric/content/content.h"
#include "fabric/content/types.h"
#include "fabric/content/values.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

std::vector<std::string> LowerAll(const std::vector<std::string>& texts) {
  std::vector<std::string> lower;
  for (const std::string& text : texts) lower.push_back(Lower(text));
  return lower;
}

// A loaded patch: its target's kind, the keys it names (lower case, and as its file has them), what it changes of the
// object by the names of the target's properties, and its components.
struct Patch {
  std::string mod;
  std::string path;
  std::string kind;
  std::vector<std::string> keys;
  std::vector<std::string> named;
  nlohmann::json values;
  std::vector<Component> components;
};

// One of the game's objects in the world with keys of one kind, as the game said, and the avatars that kind's patches
// gave it. An object can be seen under several kinds at once (a pinata by its tag, and by the pattern it wears).
struct Seen {
  Object object;
  std::string kind;
  std::vector<std::string> keys;  // lower case
  std::map<std::string, std::string> values;  // its own values for exposed properties, by lower case key, JSON text
  std::vector<uint32_t> avatars;
  std::vector<std::string> patches;  // the patch each of `avatars` is, by its path
  // Its patches have adopted it since it was last said or the patches were loaded.
  bool adopted = false;
  // Patches changed something of the object itself.
  bool dressed = false;
  // Goes up each time it's said again, so an adoption that started before is known to be stale.
  uint64_t said = 0;
};

// What an object is seen as: its handle and the kind, lower case.
using SeenKey = std::pair<uint64_t, std::string>;

struct Registry {
  std::mutex mutex;
  std::vector<std::shared_ptr<const PatchTargetDecl>> targets;
  std::vector<Patch> patches;
  std::map<SeenKey, Seen> seen;  // an object's kinds next to each other
  // Avatars to remove on the next tick: an object said again with other keys had them.
  std::vector<uint32_t> releasing;
  // Objects no patch of a kind changes any more, by what they were seen as, to be shown so on the next tick.
  std::map<SeenKey, Object> undressing;
  // The patches were loaded again: every object is adopted again.
  bool reload = false;
  uint64_t loads = 0;
  uint64_t next_said = 1;
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

std::shared_ptr<const PatchTargetDecl> FindTarget(Registry& registry, std::string_view kind) {
  const auto found = std::find_if(registry.targets.begin(), registry.targets.end(), [kind](const auto& target) { return Same(target->kind, kind); });
  return found != registry.targets.end() ? *found : nullptr;
}

// The object of a handle, while the game says it's in the world.
std::optional<Object> SeenObject(uint64_t handle) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = registry.seen.lower_bound({handle, std::string()});
  return found != registry.seen.end() && found->first.first == handle ? std::optional<Object>(found->second.object) : std::nullopt;
}

std::shared_ptr<const PatchTargetDecl> TargetOf(std::string_view kind) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return FindTarget(registry, kind);
}

// An exposed property's key: its patch, its component and its own name.
std::string ExposedKey(std::string_view patch, std::string_view component, std::string_view property) { return std::string(patch) + "/" + std::string(component) + "/" + std::string(property); }

// A patch's components with an object's own values for their exposed properties in place of the patch's.
std::vector<Component> WithValues(const std::string& patch, std::vector<Component> components, const std::map<std::string, std::string>& values) {
  if (values.empty()) return components;
  for (Component& component : components) {
    for (const std::string& name : component.exposed) {
      const auto found = values.find(Lower(ExposedKey(patch, component.name, name)));
      if (found == values.end()) continue;
      nlohmann::json value = nlohmann::json::parse(found->second, nullptr, false);
      if (value.is_discarded()) continue;
      std::string key = name;
      for (const auto& [held, ignored] : component.properties.items()) {
        if (Same(held, name)) key = held;
      }
      component.properties[key] = std::move(value);
    }
    component.children = WithValues(patch, std::move(component.children), values);
  }
  return components;
}

std::map<std::string, std::string> LowerKeys(const std::map<std::string, std::string>& values) {
  std::map<std::string, std::string> lower;
  for (const auto& [key, value] : values) lower[Lower(key)] = value;
  return lower;
}

bool Names(const Patch& patch, const Seen& seen) {
  return Same(patch.kind, seen.kind) && std::any_of(seen.keys.begin(), seen.keys.end(), [&patch](const std::string& key) { return std::find(patch.keys.begin(), patch.keys.end(), key) != patch.keys.end(); });
}

// What an object's patches change of it, to be shown outside the lock.
struct Dressing {
  Object object;
  std::shared_ptr<const PatchTargetDecl> target;
  nlohmann::json values;
};

// The target's properties as these values have them, the others as they're declared.
AvatarValues Dressed(const PatchTargetDecl& target, const nlohmann::json& values) {
  AvatarValues dressed;
  for (const PropertyDecl& property : target.properties) {
    const auto set = values.find(property.name);
    PutValue(dressed, property.name, property.type, set != values.end() ? *set : ToJson(property.value));
  }
  return dressed;
}

// A patch's values under the names and of the types its target declares; what doesn't fit is said and left out.
nlohmann::json FitPatchValues(const Asset& asset, const PatchTargetDecl& target, const nlohmann::json& values) {
  nlohmann::json fitted = nlohmann::json::object();
  for (const auto& [name, value] : values.items()) {
    const auto known = std::ranges::find_if(target.properties, [&name](const PropertyDecl& property) { return Same(property.name, name); });
    if (known == target.properties.end()) {
      Warn(asset.mod, asset.path, "a patch can't change {} of the game's objects by their {}, so it's left out", name, target.kind);
      continue;
    }
    std::string why;
    std::vector<std::string> notes;
    if (nlohmann::json fits; FitValue(LoadedTypes(), known->type, value, &fits, &why, &notes)) {
      fitted[known->name] = std::move(fits);
    } else {
      Warn(asset.mod, asset.path, "its {} is left out: {}", known->name, why);
    }
    for (const std::string& note : notes) Warn(asset.mod, asset.path, "{}: {}", known->name, note);
  }
  return fitted;
}

// Says each value a patch has another of than an earlier patch of the same key: the later one's is shown.
void ReportOverrides(const std::vector<Patch>& patches) {
  for (size_t later = 1; later < patches.size(); ++later) {
    const Patch& patch = patches[later];
    for (size_t earlier = 0; earlier < later; ++earlier) {
      const Patch& before = patches[earlier];
      const auto both = std::ranges::find_if(patch.keys, [&before](const std::string& key) { return std::ranges::find(before.keys, key) != before.keys.end(); });
      if (!Same(patch.kind, before.kind) || both == patch.keys.end()) continue;
      for (const auto& [name, value] : patch.values.items()) {
        const auto held = before.values.find(name);
        if (held != before.values.end() && *held != value) Warn(patch.mod, patch.path, "it changes the {} of {}, as {} does; this one's is shown, as it's loaded later", name, patch.named[static_cast<size_t>(both - patch.keys.begin())], before.path);
      }
    }
  }
}

// One adoption to make outside the lock, as adopting runs the components and their events.
struct Adoption {
  SeenKey seen;
  uint64_t said = 0;
  std::string patch;
  std::shared_ptr<const PatchTargetDecl> target;
  std::vector<Component> components;
};

}  // namespace

bool DeclarePatchTarget(PatchTargetDecl decl) {
  if (decl.kind.empty() || !decl.keys || !decl.where || (!decl.properties.empty() && !decl.apply)) {
    GameError("the game's patch target {} lacks a kind, keys, where or the apply its properties need", decl.kind);
    return false;
  }
  const std::optional<Class> for_class = FindClass(decl.for_class);
  if (!for_class || !for_class->mod.empty()) {
    GameError("the game's patch target {} is for {}, which isn't one of the game's classes", decl.kind, decl.for_class);
    return false;
  }
  decl.for_class = for_class->path;
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (FindTarget(registry, decl.kind)) {
    GameError("the game's patch target {} is declared twice", decl.kind);
    return false;
  }
  registry.targets.push_back(std::make_shared<const PatchTargetDecl>(std::move(decl)));
  return true;
}

std::vector<std::string> PatchTargetKinds() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<std::string> kinds;
  for (const auto& target : registry.targets) kinds.push_back(target->kind);
  return kinds;
}

std::vector<std::string> PatchTargetKeys(std::string_view kind) {
  std::function<std::vector<std::string>()> keys;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const auto& target : registry.targets) {
      if (Same(target->kind, kind)) keys = target->keys;
    }
  }
  return keys ? keys() : std::vector<std::string>();
}

std::vector<PropertyDecl> PatchTargetProperties(std::string_view kind) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const std::shared_ptr<const PatchTargetDecl> target = FindTarget(registry, kind);
  return target ? target->properties : std::vector<PropertyDecl>();
}

std::vector<PatchedKey> PatchedKeys(std::string_view kind) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  std::vector<PatchedKey> keys;
  for (const Patch& patch : registry.patches) {
    if (!Same(patch.kind, kind)) continue;
    for (const std::string& key : patch.named) keys.push_back({.patch = patch.path, .key = key});
  }
  return keys;
}

uint64_t PatchesLoaded() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.loads;
}

void ObjectEntered(std::string_view kind, const Object& object, std::vector<std::string> keys, std::map<std::string, std::string> values) {
  if (!object) return;
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (!FindTarget(registry, kind)) return;
  keys = LowerAll(keys);
  values = LowerKeys(values);
  const SeenKey key{object.handle, Lower(kind)};
  const auto found = registry.seen.find(key);
  bool dressed = false;
  if (found != registry.seen.end()) {
    Seen& seen = found->second;
    if (seen.object == object && seen.keys == keys && seen.values == values) return;
    registry.releasing.insert(registry.releasing.end(), seen.avatars.begin(), seen.avatars.end());
    dressed = seen.dressed;
  }
  // No keys of the kind: it's no longer seen as one, and its patches of the kind come off.
  if (keys.empty()) {
    if (dressed) registry.undressing.insert_or_assign(key, object);
    if (found != registry.seen.end()) registry.seen.erase(found);
    return;
  }
  registry.seen[key] = Seen{.object = object, .kind = std::string(kind), .keys = std::move(keys), .values = std::move(values), .dressed = dressed || registry.undressing.erase(key) != 0, .said = registry.next_said++};
}

void ObjectLeft(const Object& object) {
  std::vector<uint32_t> avatars;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    auto it = registry.seen.lower_bound({object.handle, std::string()});
    while (it != registry.seen.end() && it->first.first == object.handle) {
      avatars.insert(avatars.end(), it->second.avatars.begin(), it->second.avatars.end());
      it = registry.seen.erase(it);
    }
    std::erase_if(registry.undressing, [&object](const auto& held) { return held.first.first == object.handle; });
  }
  for (auto it = avatars.rbegin(); it != avatars.rend(); ++it) RemoveAvatar(*it);
}

void LoadPatches() {
  std::vector<Patch> loaded;
  for (const Asset& asset : ReadableAssets(AssetKind::kAvatarPatch)) {
    std::optional<AvatarPatchAsset> read = ReadAsset(asset, ReadAvatarPatchAsset);
    if (!read) continue;
    const std::shared_ptr<const PatchTargetDecl> target = TargetOf(read->target);
    if (!target) {
      RefuseAsset(asset, "the game has no patch target \"" + read->target + "\"");
      continue;
    }
    std::vector<std::string> taken;
    std::vector<std::string> notes;
    std::string why;
    const bool works = CheckComponents(read->components, taken, FindComponentType, &why, notes);
    for (const std::string& note : notes) Warn(asset.mod, asset.path, "{}", note);
    if (!works) {
      RefuseAsset(asset, why);
      continue;
    }
    std::vector<std::string> keys = LowerAll(read->keys);
    loaded.push_back({.mod = asset.mod, .path = asset.path, .kind = target->kind, .keys = std::move(keys), .named = std::move(read->keys), .values = FitPatchValues(asset, *target, read->values), .components = std::move(read->components)});
  }
  ReportOverrides(loaded);
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.patches = std::move(loaded);
  registry.reload = true;
  ++registry.loads;
}

namespace {

// Each exposed property of a patch's components, their children's after them.
void AddExposed(const std::string& patch, const std::vector<Component>& components, std::vector<ExposedProperty>& out) {
  for (const Component& component : components) {
    const std::shared_ptr<const ComponentType> type = FindComponentType(component.type);
    for (const std::string& name : component.exposed) {
      if (!type) continue;
      const auto property = std::find_if(type->properties.begin(), type->properties.end(), [&name](const Property& held) { return Same(held.name, name); });
      if (property == type->properties.end()) continue;
      nlohmann::json value = property->value;
      for (const auto& [held, set] : component.properties.items()) {
        if (Same(held, name)) value = set;
      }
      out.push_back({.key = ExposedKey(patch, component.name, property->name), .patch = patch, .component = component.name, .name = property->name, .type = property->type, .value = value.dump(), .help = property->help});
    }
    AddExposed(patch, component.children, out);
  }
}

}  // namespace

std::vector<ExposedProperty> PatchExposedProperties(std::string_view kind, const std::vector<std::string>& keys) {
  const std::vector<std::string> wanted = LowerAll(keys);
  std::vector<Patch> patches;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const Patch& patch : registry.patches) {
      const bool names = Same(patch.kind, kind) && std::any_of(wanted.begin(), wanted.end(), [&patch](const std::string& key) { return std::find(patch.keys.begin(), patch.keys.end(), key) != patch.keys.end(); });
      if (names) patches.push_back(patch);
    }
  }
  std::vector<ExposedProperty> exposed;
  for (const Patch& patch : patches) AddExposed(patch.path, patch.components, exposed);
  return exposed;
}

namespace {

// The component of a patch's components named so, any case, among their children too; null for none.
const Component* FindComponent(const std::vector<Component>& components, std::string_view name) {
  for (const Component& component : components) {
    if (Same(component.name, name)) return &component;
    if (const Component* below = FindComponent(component.children, name)) return below;
  }
  return nullptr;
}

}  // namespace

bool SetExposedValue(std::string_view kind, const Object& object, std::string_view key, std::string_view value, std::string* why) {
  const auto fail = [why](std::string reason) {
    if (why) *why = std::move(reason);
    return false;
  };
  // The key's parts: the patch (none for any), the component and the property, its last two.
  const size_t last = key.rfind('/');
  const size_t before = last == std::string_view::npos || last == 0 ? std::string_view::npos : key.rfind('/', last - 1);
  if (last == std::string_view::npos) return fail("\"" + std::string(key) + "\" isn't a component and a property (\"Fire/colour\")");
  const std::string property(key.substr(last + 1));
  const std::string component(before == std::string_view::npos ? key.substr(0, last) : key.substr(before + 1, last - before - 1));
  const std::string patch(before == std::string_view::npos ? std::string_view() : key.substr(0, before));
  // The object's avatars of that kind's patches, with the patches they are.
  std::vector<std::pair<uint32_t, Patch>> adopted;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    const auto found = registry.seen.find({object.handle, Lower(kind)});
    if (found == registry.seen.end()) return fail("no " + std::string(kind) + " patch has it");
    const Seen& seen = found->second;
    for (size_t i = 0; i < seen.avatars.size() && i < seen.patches.size(); ++i) {
      if (!patch.empty() && Lower(seen.patches[i]) != Lower(patch)) continue;
      const auto held = std::find_if(registry.patches.begin(), registry.patches.end(), [&seen, i](const Patch& loaded) { return Same(loaded.path, seen.patches[i]); });
      if (held != registry.patches.end()) adopted.emplace_back(seen.avatars[i], *held);
    }
  }
  nlohmann::json parsed = nlohmann::json::parse(value, nullptr, false);
  if (parsed.is_discarded()) parsed = std::string(value);
  for (const auto& [avatar, held] : adopted) {
    const Component* found = FindComponent(held.components, component);
    if (!found) continue;
    const bool exposed = std::any_of(found->exposed.begin(), found->exposed.end(), [&property](const std::string& name) { return Same(name, property); });
    if (!exposed) return fail(component + "'s " + property + " isn't exposed in " + held.path);
    return SetComponentValue(avatar, found->name, property, parsed, why);
  }
  return fail("none of its " + std::string(kind) + " patches has a component " + component);
}

void TickPatches() {
  std::vector<uint32_t> releasing;
  std::vector<Adoption> adoptions;
  std::vector<Dressing> dressings;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    if (registry.reload) {
      for (auto& [key, seen] : registry.seen) {
        releasing.insert(releasing.end(), seen.avatars.begin(), seen.avatars.end());
        seen.avatars.clear();
        seen.patches.clear();
        seen.adopted = false;
      }
      registry.reload = false;
    }
    releasing.insert(releasing.end(), registry.releasing.begin(), registry.releasing.end());
    registry.releasing.clear();
    for (const auto& [key, object] : registry.undressing) dressings.push_back({.object = object, .target = FindTarget(registry, key.second), .values = nlohmann::json::object()});
    registry.undressing.clear();
    for (auto& [key, seen] : registry.seen) {
      if (seen.adopted) continue;
      seen.adopted = true;
      const std::shared_ptr<const PatchTargetDecl> target = FindTarget(registry, seen.kind);
      if (!target) continue;
      nlohmann::json changed = nlohmann::json::object();
      for (const Patch& patch : registry.patches) {
        if (!Names(patch, seen)) continue;
        changed.update(patch.values);
        if (!patch.components.empty()) adoptions.push_back({.seen = key, .said = seen.said, .patch = patch.path, .target = target, .components = WithValues(patch.path, patch.components, seen.values)});
      }
      const bool was_dressed = std::exchange(seen.dressed, !changed.empty());
      if (seen.dressed || was_dressed) dressings.push_back({.object = seen.object, .target = target, .values = std::move(changed)});
    }
  }
  for (const uint32_t id : releasing) RemoveAvatar(id);
  for (const Dressing& dressing : dressings) {
    try {
      if (Transform at; dressing.target->where(dressing.object, at)) dressing.target->apply(dressing.object, Dressed(*dressing.target, dressing.values));
    } catch (const std::exception& error) {
      GameWarn("the patches' values can't be shown on an object by its {}: {}", dressing.target->kind, error.what());
    }
  }
  for (const Adoption& adoption : adoptions) {
    std::string why;
    const uint64_t handle = adoption.seen.first;
    const auto where = [handle, target = adoption.target](Transform& at) {
      const std::optional<Object> object = SeenObject(handle);
      return object && target->where(*object, at);
    };
    const uint32_t id = AdoptAvatar({.path = adoption.target->for_class, .patched_by = adoption.target->kind, .object = SeenObject(handle).value_or(Object{}), .where = where}, adoption.components, &why);
    if (id == 0) {
      GameWarn("{} couldn't adopt an object: {}", adoption.patch, why);
      continue;
    }
    bool kept = false;
    {
      Registry& registry = Get();
      std::lock_guard lock(registry.mutex);
      // It left, or was said again, while its components attached.
      const auto found = registry.seen.find(adoption.seen);
      if (found != registry.seen.end() && found->second.said == adoption.said) {
        found->second.avatars.push_back(id);
        found->second.patches.push_back(adoption.patch);
        kept = true;
      }
    }
    if (!kept) RemoveAvatar(id);
  }
}

}  // namespace detip::native::fabric::content
