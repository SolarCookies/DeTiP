#pragma once

// Which of the mods' worlds the player is in (docs/native_fabric.md, Worlds and saves), and what the mods keep in the
// garden's save.
//
// The world is looked at each frame rather than told by the places that change it: it is the title screen's garden, the
// player's, or the sub garden drawn over it, from the first frame it has its clock (its controllers are there then). As it
// changes the fabric is told, so the avatars the save has for the new one are back in it, and every feature (modding_features.h,
// worldEntered and worldLeft).
//
// The save holds what the mods keep of a garden (their saved avatars, their scripts' data and the features' own parts,
// fabric/content/content.h) as one block of JSON text, only when there is any. A part whose mod or feature is missing is
// kept and written back as it came, with mods off too.

#include <functional>
#include <string>
#include <string_view>

#include "game/app/app_scene_types.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::modding {

// The world the player is in, by its path ("TiP/Garden"); empty for none.
std::string_view CurrentWorld();
// Its scene, where what a mod makes goes; null for none.
app::appScene_s* CurrentScene();

// The world a scene is of, whether or not the player is in it yet; empty for a scene that is no garden's.
std::string_view WorldOfScene(const app::appScene_s* scene);

// One frame: the world looked at, and told when it is another. While mods are loaded.
void WorldTick();

// A garden's save read: what it holds of the mods', given back as the garden is entered; `root` null for a new garden,
// which has nothing. Before any of its objects is made.
void WorldSaveRead(serialise::serialiseTreeNode_s* root);
// What the mods keep written into a garden's save; nothing when there is nothing.
void WorldSaveWrite(serialise::serialiseStream_s* stream);
// With no mod on, one of the game's parts (fabric/content/content.h, DeclareWorldSavePart) changed in what is written back:
// `change` gets the part's JSON, empty for none, and gives the new one. For what the game does to a mod's things meanwhile.
void WorldSaveChangeKept(std::string_view part, const std::function<std::string(std::string_view json)>& change);

}  // namespace detip::native::modding
