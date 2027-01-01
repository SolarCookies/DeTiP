#pragma once

// The mods' avatars in the game (docs/native_fabric_worlds.md 3): what the fabric's avatars are made as (mod_avatar.h),
// the ones a level's markers place, and what their components do.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/game_api.h"

namespace detip::native::modding::avatars {

// What names/names_classes.cpp declares with. A test without the game has its own (tests/avatars_stand_in.cpp).
//
// The backing TiP/Place, what an avatar of a mod's class is unless its class says otherwise: an object of modAvatar's.
uint64_t MakePlace(const fabric::content::BackingRequest& request);
void MovePlace(uint64_t handle, const fabric::content::Transform& to);
void RemovePlace(uint64_t handle);
fabric::Object ObjectOfPlace(uint64_t handle);
// The backing TiP/GameItem, what an avatar of a class below TiP/Item is: the game's own item of the class's tag
// (game_objects.h).
uint64_t MakeItem(const fabric::content::BackingRequest& request);
void MoveItem(uint64_t handle, const fabric::content::Transform& to);
void RemoveItem(uint64_t handle);
fabric::Object ObjectOfItem(uint64_t handle);
void ShowItem(uint64_t handle, const fabric::content::AvatarValues& values);
void ShowPlace(uint64_t handle, const fabric::content::AvatarValues& values);

// What a component's object hung on its avatar's (mod_avatar.h) shows is gone as the object is: every component that makes
// one is taken off so.
void RemovePart(fabric::content::ComponentContext& context);
// TiP/Model: the model shown where the component is.
void ShowModel(fabric::content::ComponentContext& context);
// TiP/FxEmitter: the effect played where the component is, and played otherwise as its values are set.
void AttachEmitter(fabric::content::ComponentContext& context);
void ApplyEmitter(fabric::content::ComponentContext& context);
// TiP/Bone: the place the components on it hang on, moved to another bone as its values are set, and where that is now.
void AttachBone(fabric::content::ComponentContext& context);
void ApplyBone(fabric::content::ComponentContext& context);
std::optional<fabric::content::Transform> PlaceOfBone(uint32_t id);
// TiP/Light: one of the scene's lights, carried where the component is.
void AttachLight(fabric::content::ComponentContext& context);
void ApplyLight(fabric::content::ComponentContext& context);
// TiP/Physics: how the item falls (item_fall.h).
void AttachPhysics(fabric::content::ComponentContext& context);
void TickPhysics(fabric::content::ComponentContext& context);
void ApplyPhysics(fabric::content::ComponentContext& context);
void DetachPhysics(fabric::content::ComponentContext& context);
// TiP/CursorColour: the cursor's colours while it targets the avatar (cursor_colour.h).
void ShowCursorColour(fabric::content::ComponentContext& context);
void HideCursorColour(fabric::content::ComponentContext& context);

// What a mod's avatar patch can be put on (object_patches.h): an object of a tag, by the tag's name, and a pinata by the
// pattern it's drawn in, by the pattern's path.
std::vector<std::string> TagNames();
std::vector<std::string> PatternPaths();
// Where one is now; false once it's gone.
bool PlaceOfPatched(const fabric::Object& object, fabric::content::Transform& at);
// Shows what the patches change of one: another material on it, or nothing of it but the patches' components.
void ShowPatched(const fabric::Object& object, const fabric::content::AvatarValues& values);

// Adds the avatars' class to the game's table, finds the tags of the item classes, has the markers of the mods' avatars
// place theirs, and reads what the patches are put on. Only with mods.
void Ready();
// Each frame: the game's own objects that are mods' avatars (game_objects.h) or patched (object_patches.h), and what the cursor did with an avatar
// (interact.h).
void Tick(float seconds);

}  // namespace detip::native::modding::avatars
