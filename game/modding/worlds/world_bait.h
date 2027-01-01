#pragma once

// The bait of a mod's world (docs/native_fabric_worlds.md 14.7), such as a gold nugget: the bag of bait opened there sells it
// whether or not the player has unlocked it. A world whose visitors all come for its own bait sells nothing else.
//
// Threads: the game's thread.

#include <cstdint>
#include <vector>

namespace detip::native::modding::worlds {

// Whether every visitor of the world the player is in names its bait, so any other would catch nobody.
bool IsBaitOnlyWorld();
// The baits its visitors name: all of them in such a world, else those the game's own bag of bait doesn't have. Empty anywhere
// else.
std::vector<int32_t> BaitsHere();
// Whether a tag is a bait the world's visitors name.
bool IsBaitHere(int32_t tag);

}  // namespace detip::native::modding::worlds
