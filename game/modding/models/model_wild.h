#pragma once

// From where on the coat of an author's pinata is white on a wild one, by its own pictures
// (docs/native_fabric_models.md, 4, Wild).

#include <optional>
#include <span>

#include "assets/authored/authored_mesh.h"
#include "game/modding/modding_pictures.h"

namespace detip::native::modding::models {

// `colours` are the pictures of the pieces' materials, the last that of a piece without one, null for what is no coat.
// `white` is the share of the coat that is to be white, by itself when there is none.
double WildCutOf(std::span<const assets::authored::Piece> pieces, std::span<const Picture* const> colours, std::optional<double> white);

}  // namespace detip::native::modding::models
