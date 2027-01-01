#pragma once

// trap areas, native only: the scene ids of the game's two (Pinarctic 33 and the Dessert Desert 34) and of the areas mods
// add (docs/native_fabric_worlds.md 14.3). A mod's area has an id of its own and an area of the game's it is like: whose
// music, co-op slot and place in a photo it has, as those come in twos.
//
// An added area's id is only good for one run with one set of mods, so it never goes into a save.

#include <cstdint>
#include <span>

namespace detip::native::app {

// Past every id of the game's (they end at 48, the last with a budget exception).
inline constexpr int32_t kFirstModTrapArea = 64;

// Adds the mods' areas, each by the area of the game's it is like: the first has kFirstModTrapArea, the next one more. Once,
// before the game starts.
void AddTrapAreas(std::span<const int32_t> likes);

bool IsTrapArea(int32_t sceneId);
// Whether it is an area a mod adds.
bool IsModTrapArea(int32_t sceneId);
// The area of the game's a mod's area is like; any other id is its own.
int32_t TrapAreaLike(int32_t sceneId);
// The mod's area on the scene stack that is like `gameArea`; `gameArea` itself when there is none.
int32_t OpenTrapArea(int32_t gameArea);

}  // namespace detip::native::app
