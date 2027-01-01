#pragma once

// Avatars of mods' classes in the world (docs/native_fabric.md, Avatars). The game's object leads: spawning one makes its
// backing, and everything after that happens as the game says it happened to the object (content.h, AvatarEntered and
// the three after it). As it enters the world its components attach in tree order, its ancestors' first; as it ticks they
// tick, each where the avatar and the components above it put it; as it leaves they detach in reverse order.
//
// An avatar an avatar patch adopted has no backing: the object is the game's own, so nothing is told of it and TickAvatars
// asks where it is.
//
// Each avatar fires the fabric's avatar events (content.h, kAvatarSpawned), which its class graph runs: spawned once its
// components are attached, tick after they ticked, and removed before they detach, whether it's removed or goes with its
// world. A reload of the mods' scripts removes the avatars it spawned without the event, as the scripts whose graphs
// would run it are gone; the ones it keeps are spawned again for the new scripts (AnnounceAvatars).
//
// An avatar keeps the class as it was when it was spawned: a class saved since changes the next one spawned. Its
// property values start as its class's and can be changed on it alone, for as long as it's there.
//
// Spawning, moving, removing and ticking are for the thread the game runs its backings on; reading what's there may
// be done from any thread.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include "fabric/content/content.h"

#include "fabric/content/components.h"

namespace detip::native::fabric::content {

// An avatar as it is now.
struct AvatarView {
  uint32_t id = 0;
  std::string path;  // its class
  // For a component's id (content.h, kComponentAttached): the avatar it's on; its view is otherwise its avatar's, its
  // class its type and its place its own. 0 for an avatar.
  uint32_t owner = 0;
  Transform at;
  Object object;  // the game's object its backing is, or none
  bool saved = false;  // saved with its world (SetAvatarSaved)
};

// One of the game's own objects, for an avatar patch to adopt (patches.h).
struct AdoptedObject {
  std::string path;  // the game's class it is
  std::string patched_by;  // the patch's kind (PatchTargetDecl::kind)
  Object object;
  // Where it is now; false once it's gone from the world.
  std::function<bool(Transform& at)> where;
};
// Adopts it as an avatar with `components`. Its id, or 0 with `why` when `where` finds it gone. An adopted avatar stays
// through a reload of the scripts, as a saved one does, is moved and removed by the game alone and never saved.
uint32_t AdoptAvatar(AdoptedObject adopted, const std::vector<Component>& components, std::string* why);
// Removes the avatars the scripts spawned, as a reload of them does: they're gone at once, and detached and their
// backings removed on the next tick, on the game's thread. A saved avatar and one of its level's belong to their world
// rather than to a script, so they stay until they're removed or their world goes. Any thread.
void RemoveAllAvatars();
bool MoveAvatar(uint32_t id, const Transform& to, std::string* why);

std::optional<AvatarView> FindAvatar(uint32_t id);
// FindAvatar, AvatarValue and SetAvatarValue take a component's id too, its values being the component's; SpawnAvatar,
// RemoveAvatar, ClassOfAvatar, AvatarOfObject and SetAvatarSaved are content.h's (Avatars for the game).
// Every avatar of the class or a class below it, every one for an empty path, oldest first.
std::vector<uint32_t> AvatarsOf(std::string_view path);

// A property's value on the avatar, or none for an avatar or property it doesn't have.
std::optional<nlohmann::json> AvatarValue(uint32_t id, std::string_view property);
// Sets it on the avatar alone, fitted to the property's type, and has its backing show it; false with `why` when it
// doesn't fit. On the thread the avatars tick on.
bool SetAvatarValue(uint32_t id, std::string_view property, const nlohmann::json& value, std::string* why);

// A component of an avatar, by its name in the avatar's class: its type ("TiP/FxEmitter"), empty for an avatar or
// component that isn't there. On the thread the avatars tick on.
std::string ComponentTypeOf(uint32_t id, std::string_view component);
// One of a component's property values on the avatar: set on it, or else the class's; none for an avatar, component or
// property that isn't there.
std::optional<nlohmann::json> ComponentValue(uint32_t id, std::string_view component, std::string_view property);
// Sets one on that avatar's component alone, fitted to the property's type: its type's apply shows it, or the component
// is detached and attached again with it. False with `why` for what isn't there or doesn't fit. On the thread the
// avatars tick on.
bool SetComponentValue(uint32_t id, std::string_view component, std::string_view property, const nlohmann::json& value, std::string* why);

// A saved avatar as its world's save keeps it: its class, the world it's in, where it is, and the values it has that its class doesn't
// give it, by property, so a class whose defaults change gives the new ones to the avatars that kept its own.
struct SavedAvatar {
  std::string path;
  std::string world;
  Transform at;
  nlohmann::json values = nlohmann::json::object();
};

// Every saved avatar there is, oldest first.
std::vector<SavedAvatar> SavedAvatars();

// Whoever keeps something of its own for each avatar (the Lua VM, the tables of its class graphs) is told here once an
// avatar is gone for good, after its removed event: once per avatar, on the thread it went on. One listener, which a new
// one replaces; an empty one stops it.
void OnAvatarGone(std::function<void(uint32_t id)> listener);

// The avatars there are now are new to the scripts about to load (the scripts are loaded again): each still there on the
// next tick fires its spawned event again then, so the new scripts' class graphs start each one's own. An avatar the
// scripts spawn as they load fires its own. Any thread.
void AnnounceAvatars();

// The player is in another world (SetWorld): the avatars waiting in it start their scripts, each one's spawned event
// fired.
void WorldEntered();

// Finishes what a reload of the scripts left, and ticks the adopted avatars, forgetting the ones whose object is gone.
// Each frame, before the frame event. The others tick with their objects (AvatarTicked).
void TickAvatars(double seconds);

}  // namespace detip::native::fabric::content
