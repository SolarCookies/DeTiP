#include "fabric/content/avatars.h"

#include <algorithm>
#include <exception>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <utility>
#include <unordered_map>

#include "fabric/content/classes.h"
#include "fabric/content/components.h"
#include "fabric/content/map_edits.h"
#include "fabric/content/types.h"
#include "fabric/content/world_saves.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

// A component of a spawned avatar: its type, where it hangs, its values as content keeps them and as its type's
// functions are given them, and its own state.
struct Part {
  uint32_t id = 0;  // its own, as its events are fired with
  std::shared_ptr<const ComponentType> type;
  std::string name;
  int parent = -1;  // the part it's on, or -1 for the avatar
  Transform local;
  nlohmann::json set = nlohmann::json::object();
  std::map<std::string, PropertyValue> values;
  std::any state;
  bool ticking = true;
  // Where its type's socket (ComponentDecl::socket) put it when last asked, under the registry's lock; none for a part
  // its avatar places.
  std::optional<Transform> socket;
};

// Where an avatar is in its life: made but not in the world yet, in it, or on its way out (its removed event has started).
enum class Stage { kWaiting, kThere, kLeaving };

struct Avatar {
  uint32_t id = 0;
  std::string path;
  std::string world;
  // What the game made for it, and the handle that made; none for an adopted avatar.
  std::shared_ptr<const BackingDecl> backing;
  uint64_t handle = 0;
  // Where an adopted one's object is (AdoptedObject::where); unset for one with a backing.
  std::function<bool(Transform& at)> where;
  std::string patched_by;  // for an adopted one, its patch's kind
  // The game's object it is, or none.
  Object object;
  bool of_level = false;
  // Under the registry's lock: where it is, its property values, whether it's saved with its world, and whether it was
  // removed.
  Transform at;
  std::vector<Property> properties;
  bool saved = false;
  bool removed = false;
  // Only on the game's thread.
  Stage stage = Stage::kWaiting;
  // The game said it's in the world while it was still being made.
  bool entered = false;
  // Its scripts run: it's in the world and the player is too (Announce).
  bool announced = false;
  std::vector<Part> parts;

  // What the game saves and makes again on its own (BackingDecl::of_the_game).
  bool OfTheGame() const { return where || (backing && backing->of_the_game); }
  // It's its world's rather than a script's, so a reload of the scripts leaves it.
  bool OfWorld() const { return saved || of_level || OfTheGame(); }
};

using AvatarPtr = std::shared_ptr<Avatar>;

struct Registry {
  std::mutex mutex;
  // By id, which is oldest first: ids go up and are never used twice.
  std::map<uint32_t, AvatarPtr> avatars;
  // How many of them were adopted, which TickAvatars ticks.
  size_t adopted = 0;
  // Removed by RemoveAllAvatars, to dispose of on the next tick.
  std::vector<AvatarPtr> leaving;
  uint32_t next_id = 1;
  // Told once an avatar is gone for good (OnAvatarGone).
  std::function<void(uint32_t id)> gone;
  // The avatars that fire their spawned event again on the next tick (AnnounceAvatars).
  std::vector<uint32_t> announce;
  // The parts of the avatars there, by their own ids: the avatar and the part's index in it.
  std::unordered_map<uint32_t, std::pair<std::weak_ptr<Avatar>, size_t>> parts;

  AvatarPtr Find(uint32_t id) const {
    const auto found = avatars.find(id);
    return found != avatars.end() ? found->second : nullptr;
  }

  // Gives it its id and its parts theirs.
  void Add(const AvatarPtr& avatar) {
    avatar->id = next_id++;
    for (size_t i = 0; i < avatar->parts.size(); ++i) {
      avatar->parts[i].id = next_id++;
      parts[avatar->parts[i].id] = {avatar, i};
    }
    avatars.emplace(avatar->id, avatar);
    adopted += avatar->where != nullptr;
  }

  // Takes it out, as one that's gone; null for one that isn't there.
  AvatarPtr Take(uint32_t id) {
    const auto found = avatars.find(id);
    if (found == avatars.end()) return nullptr;
    AvatarPtr taken = std::move(found->second);
    taken->removed = true;
    adopted -= taken->where != nullptr;
    avatars.erase(found);
    return taken;
  }

  // Takes one a reload of the scripts removed out of those to dispose of; null for one that isn't among them.
  AvatarPtr TakeLeaving(uint32_t id) {
    const auto found = std::find_if(leaving.begin(), leaving.end(), [id](const AvatarPtr& avatar) { return avatar->id == id; });
    if (found == leaving.end()) return nullptr;
    AvatarPtr taken = std::move(*found);
    leaving.erase(found);
    return taken;
  }
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

// The fabric's own avatar events (content.h), each fired with the avatar's id first.
struct AvatarEvents {
  Event spawned{kAvatarSpawned};
  Event tick{kAvatarTick};
  Event removed{kAvatarRemoved};
  Event attached{kComponentAttached};
  Event part_tick{kComponentTick};
  Event detached{kComponentDetached};
};

const AvatarEvents& Events() {
  static const AvatarEvents events;
  return events;
}

AvatarValues ValuesOf(const std::vector<Property>& properties) {
  AvatarValues values;
  for (const Property& property : properties) PutValue(values, property.name, property.type, property.value);
  return values;
}

AvatarPtr Find(uint32_t id) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.Find(id);
}

// Puts one of an avatar's own values in its class's place, fitted to the property's type; false with `why`.
bool PutOwn(std::vector<Property>& properties, const std::string& path, std::string_view name, const nlohmann::json& value, std::string* why) {
  const auto known = std::find_if(properties.begin(), properties.end(), [name](const Property& at) { return Same(at.name, name); });
  if (known == properties.end()) {
    if (why) *why = path + " has no property " + std::string(name);
    return false;
  }
  nlohmann::json fitted;
  if (!FitValue(LoadedTypes(), known->type, value, &fitted, why)) return false;
  known->value = std::move(fitted);
  return true;
}

// Runs one of the game's functions, logging a throw; false when it threw.
bool Guarded(const Avatar& avatar, std::string_view what, const std::function<void()>& run) {
  try {
    run();
    return true;
  } catch (const std::exception& error) {
    GameWarn("avatar {} of {}: {}: {}", avatar.id, avatar.path, what, error.what());
    return false;
  }
}

// What a part hangs on (ComponentContext::on), and where it is on that: on the parts between them.
struct Hanging {
  uint32_t on = 0;
  Transform local;
};

Hanging HangingOf(const Avatar& avatar, size_t index) {
  Hanging hanging{.local = avatar.parts[index].local};
  for (int above = avatar.parts[index].parent; above >= 0; above = avatar.parts[static_cast<size_t>(above)].parent) {
    const Part& part = avatar.parts[static_cast<size_t>(above)];
    if (part.type->socket) {
      hanging.on = part.id;
      break;
    }
    hanging.local = Compose(part.local, hanging.local);
  }
  return hanging;
}

// Calls `function` (attach, tick or detach) of one part, where the avatar and the parts above it put it now.
void RunPart(Avatar& avatar, size_t index, const std::vector<Transform>& world, double seconds, const std::function<void(ComponentContext&)>& function, std::string_view what) {
  Part& part = avatar.parts[index];
  if (!function) return;
  const Hanging hanging = HangingOf(avatar, index);
  const uint32_t above = part.parent >= 0 ? avatar.parts[static_cast<size_t>(part.parent)].id : 0;
  ComponentContext context{.avatar = avatar.id, .id = part.id, .type = part.type->path, .avatar_class = avatar.path, .object = avatar.object, .patched_by = avatar.patched_by, .name = part.name, .world = world[index], .on = hanging.on, .local = hanging.local, .above = above, .own = part.local, .properties = part.values, .seconds = seconds, .state = std::move(part.state)};
  const bool ran = Guarded(avatar, std::string(what) + " of " + part.name, [&] { function(context); });
  part.state = std::move(context.state);
  if (what == "tick" && (!ran || context.idle)) part.ticking = false;
}

// Where each part is in the world, the avatar being at `at`: on the part above it, or where its socket last put it.
std::vector<Transform> PartPlaces(const Avatar& avatar, const Transform& at) {
  std::vector<Transform> world;
  world.reserve(avatar.parts.size());
  for (const Part& part : avatar.parts) {
    const Transform& base = part.socket ? *part.socket : part.parent < 0 ? at : world[static_cast<size_t>(part.parent)];
    world.push_back(Compose(base, part.local));
  }
  return world;
}

// Asks each socketed part's type where the game puts it now. On the thread avatars tick on.
void FindSockets(Avatar& avatar) {
  for (Part& part : avatar.parts) {
    if (!part.type->socket) continue;
    std::optional<Transform> at;
    Guarded(avatar, "the socket of " + part.name, [&] { at = part.type->socket(part.id); });
    std::lock_guard lock(Get().mutex);
    part.socket = std::move(at);
  }
}

Transform PlaceOf(const Avatar& avatar) {
  std::lock_guard lock(Get().mutex);
  return avatar.at;
}

// Fires one of a part's events, with its id first and then `more`.
void FirePart(const Avatar& avatar, const Part& part, const Event& event, std::span<const Value> more = {}) {
  if (!event.HasListeners()) return;
  std::vector<Value> args{Value(static_cast<int64_t>(part.id))};
  args.insert(args.end(), more.begin(), more.end());
  Guarded(avatar, "the " + event.name() + " event of " + part.name, [&] { event.Fire(std::span<const Value>(args)); });
}

void Forget(uint32_t id);

// Detaches the parts of an avatar that's gone, when they were attached.
void Detach(Avatar& avatar) {
  if (avatar.stage != Stage::kWaiting) {
    const std::vector<Transform> world = PartPlaces(avatar, PlaceOf(avatar));
    for (size_t i = avatar.parts.size(); i-- > 0;) RunPart(avatar, i, world, 0.0, avatar.parts[i].type->detach, "detach");
  }
  // The parts are gone for good: whoever keeps something for each (a component class graph's own table) is told.
  {
    std::lock_guard lock(Get().mutex);
    for (const Part& part : avatar.parts) Get().parts.erase(part.id);
  }
  for (const Part& part : avatar.parts) Forget(part.id);
}

// A part by its own id, while its avatar is there: its avatar and its index.
std::pair<std::shared_ptr<Avatar>, size_t> PartById(uint32_t id) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = registry.parts.find(id);
  if (found == registry.parts.end()) return {};
  std::shared_ptr<Avatar> avatar = found->second.first.lock();
  if (!avatar || avatar->removed || found->second.second >= avatar->parts.size()) return {};
  return {avatar, found->second.second};
}

// Finishes a taken avatar: its parts detached, its backing removed and whoever keeps something for it told.
void Dispose(Avatar& avatar) {
  Detach(avatar);
  if (avatar.backing && avatar.handle != 0) Guarded(avatar, "removing its backing", [&] { avatar.backing->remove(avatar.handle); });
  Forget(avatar.id);
}

// Fires one of its events, with its id first and then `more`. A listener that throws is logged.
void Fire(const Avatar& avatar, const Event& event, std::span<const Value> more = {}) {
  if (!event.HasListeners()) return;
  std::vector<Value> args{Value(static_cast<int64_t>(avatar.id))};
  args.insert(args.end(), more.begin(), more.end());
  Guarded(avatar, "its " + event.name() + " event", [&] { event.Fire(std::span<const Value>(args)); });
}

// Starts an avatar's leaving: its removed event, then its components' detached events, last first, fired while it's
// still there to be read; none for one whose scripts never started. False when it has started already, as for a remove
// from inside its own removed event.
bool StartLeaving(Avatar& avatar) {
  if (avatar.stage == Stage::kLeaving) return false;
  if (avatar.stage == Stage::kWaiting) return true;
  avatar.stage = Stage::kLeaving;
  if (!avatar.announced) return true;
  Fire(avatar, Events().removed);
  for (size_t i = avatar.parts.size(); i-- > 0;) FirePart(avatar, avatar.parts[i], Events().detached);
  return true;
}

// Tells whoever keeps something for each avatar that this one is gone for good.
void Forget(uint32_t id) {
  std::function<void(uint32_t)> gone;
  {
    std::lock_guard lock(Get().mutex);
    gone = Get().gone;
  }
  if (gone) gone(id);
}

// A class's components as the parts of an avatar, each after the one it's on. A component of a type no longer there is
// left out, with those on it.
void AddParts(const std::vector<Component>& components, int parent, std::vector<Part>& parts) {
  for (const Component& component : components) {
    std::shared_ptr<const ComponentType> type = FindComponentType(component.type);
    if (!type) continue;
    std::map<std::string, PropertyValue> values = ComponentValues(*type, component);
    parts.push_back({.type = std::move(type), .name = component.name, .parent = parent, .local = component.transform, .set = component.properties, .values = std::move(values), .state = {}, .socket = {}});
    AddParts(component.children, static_cast<int>(parts.size()) - 1, parts);
  }
}

// Fires what an avatar's scripts start with: each of its components' attached event, then its spawned.
void FireSpawned(Avatar& avatar) {
  for (size_t i = 0; i < avatar.parts.size() && !avatar.removed; ++i) FirePart(avatar, avatar.parts[i], Events().attached);
  if (!avatar.removed) Fire(avatar, Events().spawned);
}

// Starts its scripts, once the player is in its world: a level's avatars are made while it still loads, when neither the
// world nor what its save has for the scripts is there.
void Announce(Avatar& avatar) {
  if (avatar.announced || avatar.stage != Stage::kThere || (!avatar.world.empty() && !Same(avatar.world, CurrentWorld()))) return;
  avatar.announced = true;
  FireSpawned(avatar);
}

// An avatar is in the world: its parts attach, then its events fire.
void Enter(Avatar& avatar) {
  avatar.stage = Stage::kThere;
  std::vector<Transform> world = PartPlaces(avatar, PlaceOf(avatar));
  for (size_t i = 0; i < avatar.parts.size() && !avatar.removed; ++i) {
    RunPart(avatar, i, world, 0.0, avatar.parts[i].type->attach, "attach");
    if (!avatar.parts[i].type->socket) continue;
    FindSockets(avatar);
    world = PartPlaces(avatar, PlaceOf(avatar));
  }
  Announce(avatar);
}

// Ticks its parts, then fires its tick event. Where the parts are is only worked out when something of theirs ticks.
void TickOne(Avatar& avatar, double seconds) {
  const Value elapsed[] = {Value(seconds)};
  const bool told = avatar.announced && Events().part_tick.HasListeners();
  if (told || std::any_of(avatar.parts.begin(), avatar.parts.end(), [](const Part& part) { return part.type->socket || (part.ticking && part.type->tick); })) {
    FindSockets(avatar);
    const std::vector<Transform> world = PartPlaces(avatar, PlaceOf(avatar));
    for (size_t i = 0; i < avatar.parts.size() && !avatar.removed; ++i) {
      if (avatar.parts[i].ticking) RunPart(avatar, i, world, seconds, avatar.parts[i].type->tick, "tick");
      if (told && !avatar.removed) FirePart(avatar, avatar.parts[i], Events().part_tick, elapsed);
    }
  }
  if (avatar.announced && !avatar.removed) Fire(avatar, Events().tick, elapsed);
}

// A saved avatar as its world's save keeps it: the values its class doesn't give it are its own.
SavedAvatar RecordOf(const Avatar& avatar) {
  SavedAvatar record;
  std::vector<Property> properties;
  {
    std::lock_guard lock(Get().mutex);
    record = {.path = avatar.path, .world = avatar.world, .at = avatar.at};
    properties = avatar.properties;
  }
  // Outside the lock: the class's defaults come from the class registry.
  const std::vector<Property> defaults = Properties(avatar.path);
  for (const Property& property : properties) {
    const auto by_class = std::find_if(defaults.begin(), defaults.end(), [&property](const Property& known) { return known.name == property.name; });
    if (by_class == defaults.end() || by_class->value != property.value) record.values[property.name] = property.value;
  }
  return record;
}

}  // namespace

uint32_t SpawnAvatar(const SpawnRequest& request, std::string* why, std::vector<std::string>* dropped) {
  const auto refuse = [why](std::string reason) {
    if (why) *why = std::move(reason);
    return uint32_t{0};
  };
  const std::optional<Class> found = FindClass(request.path);
  if (!found) return refuse("there's no class " + request.path);
  const std::string backing_path = BackingOf(found->path);
  if (backing_path.empty()) return refuse(found->path + " isn't an avatar class: nothing gives it a backing");
  auto avatar = std::make_shared<Avatar>();
  avatar->path = found->path;
  avatar->world = request.world.empty() ? CurrentWorld() : request.world;
  avatar->backing = FindBacking(backing_path);
  if (!avatar->backing) return refuse("the game has no backing " + backing_path);
  avatar->at = request.at;
  avatar->of_level = request.of_level;
  avatar->saved = request.saved && !request.of_level && !avatar->OfTheGame();
  avatar->properties = Properties(found->path);
  nlohmann::json own = request.values.empty() ? nlohmann::json::object() : nlohmann::json::parse(request.values, nullptr, false);
  if (!own.is_object()) {
    if (dropped) dropped->push_back("its values aren't a JSON object");
    own = nlohmann::json::object();
  }
  for (const auto& [name, value] : own.items()) {
    if (std::string refused; !PutOwn(avatar->properties, avatar->path, name, value, &refused) && dropped) dropped->push_back(std::move(refused));
  }
  AddParts(ComponentsOf(found->path), -1, avatar->parts);
  {
    std::lock_guard lock(Get().mutex);
    Get().Add(avatar);
  }
  std::string reason = "its backing " + backing_path + " couldn't be made";
  try {
    avatar->handle = avatar->backing->make({.avatar = avatar->id, .path = avatar->path, .at = request.at, .values = ValuesOf(avatar->properties)});
  } catch (const std::exception& error) {
    reason = error.what();
  }
  if (avatar->handle == 0) {
    {
      std::lock_guard lock(Get().mutex);
      Get().Take(avatar->id);
    }
    Detach(*avatar);
    return refuse(std::move(reason));
  }
  if (avatar->backing->object) Guarded(*avatar, "its object", [&] { avatar->object = avatar->backing->object(avatar->handle); });
  if (avatar->entered) Enter(*avatar);
  return avatar->id;
}

uint32_t ObjectOfClass(std::string_view path, uint64_t handle, const Transform& at, std::string_view world, std::string* why) {
  const auto refuse = [why](std::string reason) {
    if (why) *why = std::move(reason);
    return uint32_t{0};
  };
  const std::optional<Class> found = FindClass(path);
  if (!found) return refuse("there's no class " + std::string(path));
  auto avatar = std::make_shared<Avatar>();
  avatar->path = found->path;
  avatar->world = world;
  avatar->backing = FindBacking(BackingOf(found->path));
  if (!avatar->backing) return refuse("nothing gives " + found->path + " a backing");
  avatar->handle = handle;
  avatar->at = at;
  avatar->properties = Properties(found->path);
  AddParts(ComponentsOf(found->path), -1, avatar->parts);
  if (avatar->backing->object) Guarded(*avatar, "its object", [&] { avatar->object = avatar->backing->object(handle); });
  std::lock_guard lock(Get().mutex);
  Get().Add(avatar);
  return avatar->id;
}

void AvatarEntered(uint32_t id) {
  const AvatarPtr avatar = Find(id);
  if (!avatar || avatar->stage != Stage::kWaiting) return;
  if (avatar->handle == 0) avatar->entered = true;
  else Enter(*avatar);
}

void WorldEntered() {
  std::vector<AvatarPtr> held;
  {
    std::lock_guard lock(Get().mutex);
    for (const auto& [id, avatar] : Get().avatars) {
      if (!avatar->announced) held.push_back(avatar);
    }
  }
  for (const AvatarPtr& avatar : held) {
    if (!avatar->removed) Announce(*avatar);
  }
}

void AvatarMoved(uint32_t id, const Transform& at) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  if (const AvatarPtr avatar = registry.Find(id)) avatar->at = at;
}

void AvatarTicked(uint32_t id, double seconds) {
  const AvatarPtr avatar = Find(id);
  if (avatar && avatar->stage == Stage::kThere) TickOne(*avatar, seconds);
}

void AvatarLeft(uint32_t id, bool with_world) {
  Registry& registry = Get();
  AvatarPtr avatar = Find(id);
  if (!avatar) {
    // One a reload of the scripts removed goes now, while its object is still whole.
    {
      std::lock_guard lock(registry.mutex);
      avatar = registry.TakeLeaving(id);
    }
    if (!avatar) return;
    Detach(*avatar);
    Forget(id);
    return;
  }
  if (!StartLeaving(*avatar)) return;
  if (with_world && avatar->saved) KeepSavedAvatar(RecordOf(*avatar));
  {
    std::lock_guard lock(registry.mutex);
    registry.Take(id);
    registry.TakeLeaving(id);
  }
  Detach(*avatar);
  Forget(id);
}

std::optional<AvatarValues> ClassValues(std::string_view path) {
  const std::optional<Class> found = FindClass(path);
  if (!found) return std::nullopt;
  return ValuesOf(Properties(found->path));
}

uint32_t AdoptAvatar(AdoptedObject adopted, const std::vector<Component>& components, std::string* why) {
  auto avatar = std::make_shared<Avatar>();
  avatar->path = std::move(adopted.path);
  avatar->patched_by = std::move(adopted.patched_by);
  avatar->object = adopted.object;
  avatar->where = std::move(adopted.where);
  avatar->properties = Properties(avatar->path);
  bool there = false;
  if (!Guarded(*avatar, "where it is", [&] { there = avatar->where(avatar->at); }) || !there) {
    if (why) *why = "the object isn't in the world";
    return 0;
  }
  AddParts(components, -1, avatar->parts);
  {
    std::lock_guard lock(Get().mutex);
    Get().Add(avatar);
  }
  Enter(*avatar);
  return avatar->id;
}

bool RemoveAvatar(uint32_t id) {
  Registry& registry = Get();
  const AvatarPtr avatar = Find(id);
  if (!avatar || !StartLeaving(*avatar)) return false;
  {
    std::lock_guard lock(registry.mutex);
    // A reload while its event ran took it already, to dispose of on the next tick.
    if (!registry.Take(id)) return true;
  }
  Dispose(*avatar);
  return true;
}

void RemoveAllAvatars() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  for (auto it = registry.avatars.begin(); it != registry.avatars.end();) {
    if (it->second->OfWorld()) {
      ++it;
      continue;
    }
    it->second->removed = true;
    registry.leaving.push_back(std::move(it->second));
    it = registry.avatars.erase(it);
  }
}

bool MoveAvatar(uint32_t id, const Transform& to, std::string* why) {
  const AvatarPtr avatar = Find(id);
  if (!avatar || !avatar->backing) {
    if (why) *why = avatar ? "it's one of the game's own objects, which the game moves" : "the avatar is gone";
    return false;
  }
  try {
    avatar->backing->move(avatar->handle, to);
  } catch (const std::exception& error) {
    if (why) *why = error.what();
    return false;
  }
  AvatarMoved(id, to);
  return true;
}

std::optional<AvatarView> FindAvatar(uint32_t id) {
  std::shared_ptr<Avatar> avatar;
  AvatarView view;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    avatar = registry.Find(id);
    if (avatar) view = {.id = avatar->id, .path = avatar->path, .at = avatar->at, .object = avatar->object, .saved = avatar->saved};
  }
  if (!avatar) {
    // A component's: its avatar's view, with its own id, its type as its class and its own place.
    const auto [owner, index] = PartById(id);
    if (!owner) return std::nullopt;
    std::optional<AvatarView> of = FindAvatar(owner->id);
    if (!of) return std::nullopt;
    of->owner = of->id;
    of->id = id;
    of->path = owner->parts[index].type->path;
    of->at = PartPlaces(*owner, of->at)[index];
    of->saved = false;
    return of;
  }
  return view;
}

std::string ClassOfAvatar(uint32_t id) {
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    if (const std::shared_ptr<Avatar> avatar = registry.Find(id)) return avatar->path;
  }
  const auto [owner, index] = PartById(id);
  return owner ? owner->parts[index].type->path : std::string();
}

std::vector<uint32_t> AvatarsOf(std::string_view path) {
  std::vector<std::pair<uint32_t, std::string>> all;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const auto& [id, avatar] : registry.avatars) all.emplace_back(id, avatar->path);
  }
  std::vector<uint32_t> ids;
  for (const auto& [id, of] : all) {
    if (path.empty() || IsA(of, path)) ids.push_back(id);
  }
  return ids;
}

uint32_t AvatarOfObject(const Object& object) {
  if (!object) return 0;
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.avatars.begin(), registry.avatars.end(), [&object](const auto& avatar) { return avatar.second->object == object; });
  return found != registry.avatars.end() ? found->first : 0;
}

std::optional<nlohmann::json> AvatarValue(uint32_t id, std::string_view property) {
  if (const auto [owner, index] = PartById(id); owner) return ComponentValue(owner->id, owner->parts[index].name, property);
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const std::shared_ptr<Avatar> avatar = registry.Find(id);
  if (!avatar) return std::nullopt;
  for (const Property& known : avatar->properties) {
    if (Same(known.name, property)) return std::make_optional(known.value);
  }
  return std::nullopt;
}

bool SetAvatarValue(uint32_t id, std::string_view property, const nlohmann::json& value, std::string* why) {
  if (const auto [owner, index] = PartById(id); owner) return SetComponentValue(owner->id, owner->parts[index].name, property, value, why);
  std::shared_ptr<Avatar> avatar;
  AvatarValues values;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    avatar = registry.Find(id);
    if (!avatar) {
      if (why) *why = "the avatar is gone";
      return false;
    }
    if (!PutOwn(avatar->properties, avatar->path, property, value, why)) return false;
    values = ValuesOf(avatar->properties);
  }
  // Outside the lock: the backing calls into the game.
  if (avatar->backing && avatar->backing->apply) Guarded(*avatar, "showing its values", [&] { avatar->backing->apply(avatar->handle, values); });
  return true;
}

namespace {

// A live avatar and one of its parts by name, or nulls with `why`.
std::pair<std::shared_ptr<Avatar>, Part*> FindPart(uint32_t id, std::string_view component, std::string* why) {
  std::shared_ptr<Avatar> avatar;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    avatar = registry.Find(id);
  }
  if (!avatar || avatar->removed) {
    if (why) *why = "the avatar is gone";
    return {};
  }
  for (Part& part : avatar->parts) {
    if (Same(part.name, component)) return {avatar, &part};
  }
  if (why) *why = avatar->path + " has no component " + std::string(component);
  return {};
}

const Property* PartProperty(const Part& part, std::string_view property) {
  for (const Property& known : part.type->properties) {
    if (Same(known.name, property)) return &known;
  }
  return nullptr;
}

}  // namespace

std::string ComponentTypeOf(uint32_t id, std::string_view component) {
  const auto [avatar, part] = FindPart(id, component, nullptr);
  return part ? part->type->path : std::string();
}

std::optional<nlohmann::json> ComponentValue(uint32_t id, std::string_view component, std::string_view property) {
  const auto [avatar, part] = FindPart(id, component, nullptr);
  const Property* known = part ? PartProperty(*part, property) : nullptr;
  if (!known) return std::nullopt;
  return part->set.value(known->name, known->value);
}

bool SetComponentValue(uint32_t id, std::string_view component, std::string_view property, const nlohmann::json& value, std::string* why) {
  const auto [avatar, part] = FindPart(id, component, why);
  if (!part) return false;
  const Property* known = PartProperty(*part, property);
  if (!known) {
    if (why) *why = "a " + part->type->path + " has no property " + std::string(property);
    return false;
  }
  nlohmann::json fitted;
  if (!FitValue(LoadedTypes(), known->type, value, &fitted, why)) return false;
  part->set[known->name] = std::move(fitted);
  part->values.clear();
  for (const Property& each : part->type->properties) PutValue(part->values, each.name, each.type, part->set.value(each.name, each.value));
  // One that isn't in the world yet attaches with it.
  if (avatar->stage == Stage::kWaiting) return true;
  part->ticking = true;
  const size_t index = static_cast<size_t>(part - avatar->parts.data());
  const std::vector<Transform> world = PartPlaces(*avatar, PlaceOf(*avatar));
  if (part->type->apply) {
    RunPart(*avatar, index, world, 0.0, part->type->apply, "apply");
    return true;
  }
  // Without an apply of its own: as new, with the new values, and those on it with it, as they may hang on what it made.
  std::vector<size_t> again = {index};
  for (size_t i = index + 1; i < avatar->parts.size(); ++i) {
    if (std::ranges::find(again, static_cast<size_t>(avatar->parts[i].parent)) != again.end()) again.push_back(i);
  }
  for (auto it = again.rbegin(); it != again.rend(); ++it) {
    RunPart(*avatar, *it, world, 0.0, avatar->parts[*it].type->detach, "detach");
    avatar->parts[*it].state.reset();
  }
  for (const size_t i : again) {
    avatar->parts[i].ticking = true;
    RunPart(*avatar, i, world, 0.0, avatar->parts[i].type->attach, "attach");
  }
  return true;
}

bool SetAvatarSaved(uint32_t id, bool saved) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const std::shared_ptr<Avatar> avatar = registry.Find(id);
  // What is the game's is the game's to save, and a level's is made again with its level.
  if (!avatar || avatar->OfTheGame() || avatar->of_level) return false;
  avatar->saved = saved;
  return true;
}

std::vector<SavedAvatar> SavedAvatars() {
  std::vector<AvatarPtr> held;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const auto& [id, avatar] : registry.avatars) {
      if (avatar->saved) held.push_back(avatar);
    }
  }
  std::vector<SavedAvatar> saved;
  saved.reserve(held.size());
  for (const AvatarPtr& avatar : held) saved.push_back(RecordOf(*avatar));
  return saved;
}

void OnAvatarGone(std::function<void(uint32_t id)> listener) {
  std::lock_guard lock(Get().mutex);
  Get().gone = std::move(listener);
}

void AnnounceAvatars() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.announce.clear();
  for (const auto& [id, avatar] : registry.avatars) registry.announce.push_back(id);
}

void TickAvatars(double seconds) {
  Registry& registry = Get();
  std::vector<AvatarPtr> leaving;
  std::vector<uint32_t> announce;
  std::vector<AvatarPtr> adopted;
  {
    std::lock_guard lock(registry.mutex);
    leaving.swap(registry.leaving);
    announce.swap(registry.announce);
    if (registry.adopted != 0) {
      for (const auto& [id, avatar] : registry.avatars) {
        if (avatar->where) adopted.push_back(avatar);
      }
    }
  }
  for (auto it = leaving.rbegin(); it != leaving.rend(); ++it) Dispose(**it);
  // One whose scripts haven't started fires its own as they do.
  for (const uint32_t id : announce) {
    if (const AvatarPtr avatar = Find(id); avatar && avatar->announced && avatar->stage == Stage::kThere) FireSpawned(*avatar);
  }
  for (const AvatarPtr& avatar : adopted) {
    if (avatar->removed) continue;
    Transform now;
    bool there = false;
    Guarded(*avatar, "where it is", [&] { there = avatar->where(now); });
    if (!there) {
      AvatarLeft(avatar->id, true);
      continue;
    }
    AvatarMoved(avatar->id, now);
    TickOne(*avatar, seconds);
  }
}

}  // namespace detip::native::fabric::content
