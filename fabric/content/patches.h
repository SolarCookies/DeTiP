#pragma once

// Avatar patches (docs/native_fabric.md, Avatar patches): the targets the game declares (fabric/content/content.h,
// PatchTargetDecl), the enabled mods' patches as they were loaded, and the game's objects it said are in the world.
//
// On the fabric's tick, each object not yet adopted is adopted by every loaded patch of its target's kind naming one of
// its keys: an avatar of the target's game class (avatars.h, AdoptAvatar) with the patch's components, one per patch.
// Its backing is the target's: `where` is the target's own, nothing is made, and removing the avatar leaves the object
// be. When the object leaves, its avatars go; when the patches load again, every object is adopted again as they say.
//
// What the patches change of the object itself (their "values") is put together in load order, a later patch's value over
// an earlier one's, and given to the target's `apply`. Two patches that set one property of the same key differently are
// said as they load.

namespace detip::native::fabric::content {

// Loads the patches of the loaded mods (asset_registry.h), in load order, after their classes; every object is adopted
// again on the next tick.
void LoadPatches();

// Adopts the objects that came and releases what went. On the thread the fabric ticks on, before the avatars tick.
void TickPatches();

}  // namespace detip::native::fabric::content
