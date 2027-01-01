#pragma once

// The game's own objects as mods' avatars (docs/native_fabric_worlds.md 3.3). A class below TiP/Item has a tag of its own
// (game/modding/items), and whatever the game makes of that tag, out of a save, bought, grown or spawned, is an avatar of the
// class for as long as it's in a garden. The object stays the game's in every way: it's made, moved, saved and taken out as
// the game does, and the fabric is told of each (fabric/content/content.h, ObjectOfClass).
//
// An object is known by its game id, never by its address, so one that went without a word is only not found any more.

#include <cstdint>
#include <string_view>

#include "fabric/content/content.h"
#include "game/avatar/avatar_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::modding::avatars {

// An object as the fabric, Lua and the graphs name it (fabric::Object::handle, tip.Avatar): its game id, with a bit of its
// own so none is 0.
uint64_t HandleOf(const avatar::avatarInst_s& object);
// The object, while it's there; null for none, or one on its way out.
avatar::avatarInst_s* ObjectOfHandle(uint64_t handle);

// Where an object is in the world, as an avatar's place. The scale it's drawn at is its species' or its kind's, no part of
// the avatar's.
fabric::content::Transform PlaceOf(const avatar::avatarInst_s& object);
// Keeps an object from being drawn until it's added to the lists again: the game draws what is in its lists, and puts an
// object in them again as it's given another model, so this is asked each frame.
void TakeFromDrawLists(avatar::avatarInst_s* object);

// What a component hangs on: the object of the component above it that places itself (a bone), or else its avatar's, a mod's
// or the game's own. Throws when it's gone.
avatar::avatarInst_s& HostOf(const fabric::content::ComponentContext& context);

// The tags the item classes have. Once, when every tag is there.
void FindItemClasses();
// The tag of a class; tags::kNoTag for none.
int32_t TagOfClass(std::string_view path);

// The game made `object` for the avatar `id`, as its backing asked (backings.cpp); it enters its scene later.
void Expect(const avatar::avatarInst_s& object, uint32_t id);
// The fabric's id of the avatar an object of the game's is, or 0.
uint32_t AvatarOfItem(uint64_t handle);
// Whether the game draws the object or only the avatar's components are seen (TiP/Item, hide_item).
void ShowObject(uint64_t handle, bool shown);

// From the game as it happens, for every object: one entered its scene (scene/scene_obj.cpp), and one is about to leave it,
// still whole (scene/scene_avatar.cpp). Nothing is done for one of no class of a mod's that no patch names (object_patches.h).
void ObjectEntered(avatar::avatarInst_s* object);
void ObjectLeaves(const avatar::avatarInst_s* object);
// The player is in a garden from here on. What its save brought is in the scene without having entered it.
void ObjectsOfWorld(std::string_view world);
// Every object of a mod's class in a scene that goes.
void ObjectsGoWith(const app::appScene_s* scene);

// One frame: the fabric told where each is, and that it ticked.
void TickObjects();

}  // namespace detip::native::modding::avatars
