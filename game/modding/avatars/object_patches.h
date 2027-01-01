#pragma once

// The mods' avatar patches on the game's own objects (docs/native_fabric_worlds.md 5): what a mod puts on every apple, or on
// every pinata that wears its pattern, however the game made the object: spawned, grown, out of a save or a crate, or placed
// by a level. Nothing of the object is changed that the game saves, so a save is the same with a patch and without.
//
// The fabric does the putting on (fabric/content/patches.h); this tells it of the objects patches name. An object is told by
// its tag as it enters its scene, or as the player enters the world for one its save brought, and as it leaves. A pinata is
// also told by the pattern it is drawn in, which is looked at each frame while a patch names one, as a look comes in and goes
// in many ways.
//
// Threads: the game's.

#include <cstdint>

#include "fabric/content/content.h"
#include "game/avatar/avatar_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::modding::avatars {

// From the game as it happens, for every object (game_objects.h, ObjectEntered and the three after it). Nothing is done for
// one no patch names.
void PatchedEntered(const avatar::avatarInst_s& object);
void PatchedLeaves(const avatar::avatarInst_s& object);
void PatchedOfWorld();
void PatchedGoWith(const app::appScene_s* scene);

// Reads which objects the loaded patches name when the mods' files were loaded since, and tells the patterns. Each frame, and
// once every tag is there.
void TickPatched();

// How far the look is drawn in that a component came with, 0 to 1: a component put on a pinata by its pattern comes in with
// it when its `ramp` is on. 1 for every other.
class ComesInWithLook {
 public:
  ComesInWithLook() = default;
  explicit ComesInWithLook(const fabric::content::ComponentContext& context);
  float Share() const;

 private:
  uint64_t object_ = 0;  // 0 for one that is there at once
};

}  // namespace detip::native::modding::avatars
