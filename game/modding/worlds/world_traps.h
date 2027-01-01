#pragma once

// The traps set in the mods' worlds, kept with the garden (docs/native_fabric_worlds.md 14.6). The game's own list of traps is
// saved without them, as a save never has a mod's scene id: they are in the mods' part of it, by the world's path. One whose
// world is not there waits in the save until it is.

namespace detip::native::modding::worlds {

// Declares their part of the save. Before the mods are read.
void DeclareWorldTraps();

}  // namespace detip::native::modding::worlds
