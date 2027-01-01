#pragma once

// The pattern of the egg a pinata of an author's own model hatches from (docs/native_fabric_models.md, 9), in the model's own
// main colours and laid out as the game's egg patterns are: a band around the egg on top, plain colours for its ends below.

#include <span>

#include "assets/authored/authored_mesh.h"
#include "game/modding/modding_pictures.h"

namespace detip::native::modding::models {

inline constexpr uint32_t kEggSide = 128;  // as every egg pattern of the game's

// `colours` are the pictures of the pieces' materials, the last that of a piece without one; a piece whose picture is empty
// has no part in it.
Picture DrawEgg(std::span<const assets::authored::Piece> pieces, std::span<const Picture> colours);

}  // namespace detip::native::modding::models
