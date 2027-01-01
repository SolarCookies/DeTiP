#include "game/modding/avatars/game_objects.h"

#include <algorithm>
#include <map>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/classes.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/interact.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/avatars/object_patches.h"
#include "game/modding/items/item_register.h"
#include "game/modding/modding_handles.h"
#include "game/modding/modding_world.h"
#include "game/scene/scene_types.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::Transform;

constexpr std::string_view kItemClass = "TiP/Item";
constexpr const char* kHideItem = "hide_item";

// One of the game's objects that is a mod's avatar.
struct Tracked {
  uint32_t avatar = 0;  // the fabric's id
  uint64_t handle = 0;
  bool entered = false;
  bool hidden = false;
  int32_t ticks = 0;  // the object's own count as the fabric was last told
  Transform at;
};

// In the order they came, so that a recording's playback tells the fabric of them in the same one.
std::vector<Tracked>& Objects() {
  static auto* const objects = new std::vector<Tracked>();
  return *objects;
}

std::map<int32_t, std::string>& ClassesByTag() {
  static auto* const classes = new std::map<int32_t, std::string>();
  return *classes;
}

Tracked* TrackedOf(uint64_t handle) {
  const auto found = std::ranges::find(Objects(), handle, &Tracked::handle);
  return found != Objects().end() ? &*found : nullptr;
}

// The object is an avatar of its tag's class from here on; false when the fabric refused it.
bool Adopt(const avatarInst_s& object, const std::string& path) {
  const uint64_t handle = HandleOf(object);
  const Transform at = PlaceOf(object);
  std::string why;
  const uint32_t id = fabric::content::ObjectOfClass(path, handle, at, WorldOfScene(object.scene), &why);
  if (id == 0) {
    platform::LogWarn("mods: an object of {} has none of the mod's parts: {}", path, why);
    return false;
  }
  const fabric::content::AvatarValues values = fabric::content::ClassValues(path).value_or(fabric::content::AvatarValues{});
  Objects().push_back({.avatar = id, .handle = handle, .hidden = ValueOf<bool>(values, kHideItem), .at = at});
  SetInteraction(id, handle, false, values);
  return true;
}

// It's out of the world for the fabric. Told of last, as the scripts may make and remove others.
void Leave(uint64_t handle, bool with_world) {
  const auto found = std::ranges::find(Objects(), handle, &Tracked::handle);
  if (found == Objects().end()) {
    return;
  }
  const uint32_t id = found->avatar;
  Objects().erase(found);
  fabric::content::AvatarLeft(id, with_world);
}

}  // namespace

uint64_t HandleOf(const avatarInst_s& object) {
  return modding::HandleOf(&object);
}

avatarInst_s* ObjectOfHandle(uint64_t handle) {
  return AvatarOfHandle(handle);
}

Transform PlaceOf(const avatarInst_s& object) {
  constexpr double kDegrees = 180.0 / std::numbers::pi;
  ml::mlVec position;
  avatar::avatarPosGet(&object, &position);
  return {
      .position = {position.x, position.y, position.z},
      .rotation = {object.rotation.p * kDegrees, object.rotation.y * kDegrees, object.rotation.r * kDegrees},
  };
}

void TakeFromDrawLists(avatarInst_s* object) {
  if (object->_draw.camera[0].listNode.prevPtr != nullptr) {
    avatar::avatarDrawRemoveFromLists(object, 0);
  }
}

avatarInst_s& HostOf(const fabric::content::ComponentContext& context) {
  avatarInst_s* host = Find(context.on != 0 ? context.on : context.avatar);
  if (host == nullptr && context.on == 0) {
    host = ObjectOfHandle(context.object.handle);
  }
  if (host == nullptr) {
    throw std::runtime_error("what it's on isn't in the world");
  }
  return *host;
}

void FindItemClasses() {
  for (const std::string& path : fabric::content::ClassPaths()) {
    if (!fabric::content::IsA(path, kItemClass)) {
      continue;
    }
    if (const int32_t tag = items::TagOf(path); tag != tags::kNoTag) {
      ClassesByTag()[tag] = path;
    }
  }
}

int32_t TagOfClass(std::string_view path) {
  const auto found = std::ranges::find_if(ClassesByTag(), [path](const auto& entry) { return entry.second == path; });
  return found != ClassesByTag().end() ? found->first : tags::kNoTag;
}

void Expect(const avatarInst_s& object, uint32_t id) {
  Objects().push_back({.avatar = id, .handle = HandleOf(object), .at = PlaceOf(object)});
}

uint32_t AvatarOfItem(uint64_t handle) {
  const Tracked* const tracked = TrackedOf(handle);
  return tracked != nullptr ? tracked->avatar : 0;
}

void ShowObject(uint64_t handle, bool shown) {
  Tracked* const tracked = TrackedOf(handle);
  if (tracked == nullptr || tracked->hidden == !shown) {
    return;
  }
  tracked->hidden = !shown;
  avatarInst_s* const object = ObjectOfHandle(handle);
  if (object == nullptr || object->scene == nullptr) {
    return;
  }
  if (shown) {
    avatar::avatarDrawAddToLists(object, object->scene);
  } else {
    TakeFromDrawLists(object);
  }
}

void ObjectEntered(avatarInst_s* object) {
  PatchedEntered(*object);
  if (ClassesByTag().empty()) {
    return;
  }
  const auto known = ClassesByTag().find(object->_pinata.tag);
  if (known == ClassesByTag().end() || WorldOfScene(object->scene).empty()) {
    return;
  }
  const uint64_t handle = HandleOf(*object);
  if (TrackedOf(handle) == nullptr && !Adopt(*object, known->second)) {
    return;
  }
  Tracked& tracked = *TrackedOf(handle);
  if (tracked.entered) {
    return;
  }
  tracked.entered = true;
  tracked.ticks = object->_lifetime.ticks;
  if (tracked.hidden) {
    TakeFromDrawLists(object);
  }
  fabric::content::AvatarEntered(tracked.avatar);
}

void ObjectsOfWorld([[maybe_unused]] std::string_view world) {
  PatchedOfWorld();
  app::appScene_s* const scene = CurrentScene();
  if (ClassesByTag().empty() || scene == nullptr) {
    return;
  }
  // By their handles, as what the fabric runs for one may take another out.
  std::vector<uint64_t> found;
  for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    if (const avatarInst_s& object = *avatar::avatarInstFromAvatarListNode(node); ClassesByTag().contains(object._pinata.tag)) {
      found.push_back(HandleOf(object));
    }
  }
  for (const uint64_t handle : found) {
    if (avatarInst_s* const object = ObjectOfHandle(handle)) {
      ObjectEntered(object);
    }
  }
}

void ObjectLeaves(const avatarInst_s* object) {
  PatchedLeaves(*object);
  if (!Objects().empty()) {
    Leave(HandleOf(*object), false);
  }
}

void ObjectsGoWith(const app::appScene_s* scene) {
  PatchedGoWith(scene);
  for (const Tracked& tracked : std::vector<Tracked>(Objects())) {
    if (const avatarInst_s* const object = ObjectOfHandle(tracked.handle); object == nullptr || object->scene == nullptr || object->scene == scene) {
      Leave(tracked.handle, true);
    }
  }
}

void TickObjects() {
  if (Objects().empty()) {
    return;
  }
  // A copy, as what the fabric runs may make and remove others.
  static auto* const now = new std::vector<Tracked>();
  *now = Objects();
  for (const Tracked& last : *now) {
    if (!last.entered) {
      continue;
    }
    avatarInst_s* const object = ObjectOfHandle(last.handle);
    if (object == nullptr) {
      Leave(last.handle, false);
      continue;
    }
    if (object->_lifetime.ticks == last.ticks) {
      continue;  // its scene stands still
    }
    const Transform at = PlaceOf(*object);
    Tracked* const tracked = TrackedOf(last.handle);
    if (tracked == nullptr) {
      continue;
    }
    tracked->ticks = object->_lifetime.ticks;
    tracked->at = at;
    if (tracked->hidden) {
      TakeFromDrawLists(object);
    }
    if (at != last.at) {
      fabric::content::AvatarMoved(last.avatar, at);
    }
    fabric::content::AvatarTicked(last.avatar, object->_timer.secs);
  }
}

}  // namespace detip::native::modding::avatars
