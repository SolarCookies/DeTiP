#pragma once

// Who comes to a mod's world and what catches them (docs/native_fabric_worlds.md 14.7): the `visitors` of its file, asked by
// the game where it would look at a species' own requirements, at what a pinata likes for bait, and at its table of what a trap
// catches while nobody is there. For a scene that is no mod's world, and for a world without a list, each answers nothing and
// the game goes on as it would.
//
// Threads: the game's thread.

#include <cstdint>
#include <optional>
#include <string>

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::worlds {

struct ModWorld;

// Whether a species comes to a scene now.
std::optional<bool> VisitorComes(int32_t sceneId, int32_t species);
// Whether anyone can come to a world now. True for one without a list, as the game's species come then.
bool AnyoneComes(const ModWorld& world);
// A pinata was made as a visitor of a scene: in a mod's world it gets the parts only an egg gives and is the variant its entry has.
void VisitorArrived(avatar::avatarInst_s* visitor, int32_t sceneId);

// Whether a visitor goes for a bait. No answer as well for an entry without `bait`: the species' own taste says it.
std::optional<bool> VisitorLikesBait(int32_t sceneId, int32_t species, int32_t baitTag);
// The species a trap nobody watches catches, the null tag for none.
std::optional<int32_t> VisitorForTrap(int32_t sceneId, int32_t baitTag);
// The variant a species has in a scene, empty for none. No answer for the game's own scenes.
std::optional<std::string> VisitorVariant(int32_t sceneId, int32_t species);

}  // namespace detip::native::modding::worlds
