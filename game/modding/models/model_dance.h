#pragma once

// The dance of a romance for pinatas of a mod's own model (docs/native_fabric_models.md, 10). A dance is a film of one of the
// game's species: each dancer's movements in it are made for that species' own bones, so another body can't be put in its
// place. Its dancers are hidden instead, and the couple's own bodies hang on them: they go where the film's dancers go and
// turn as they turn, in clips of their own.
//
// Films whose dancers have the couple's own bodies, as all of the game's have, are left alone. The game's thread.

#include <array>
#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}
namespace detip::native::cutscene {
struct cutsceneStackNode_s;
}

namespace detip::native::modding::models {

// The film's scene begins. `bodies` are the models the couple have as residents, `dancers` who dances for each of them, null
// where the film has no such body: a dancer of the mod's own model is made for those, for the game to dress as any other.
void DanceBegins(cutscene::cutsceneStackNode_s* film, const std::array<const uint8_t*, 2>& bodies, std::array<avatar::avatarInst_s*, 2>& dancers);
// The film went on by `seconds`.
void DanceGoesOn(const cutscene::cutsceneStackNode_s* film, float seconds);
// The film is about to be freed. Its dancers take those that hang on them with them.
void DanceEnds(const cutscene::cutsceneStackNode_s* film);

}  // namespace detip::native::modding::models
