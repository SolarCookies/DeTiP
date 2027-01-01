#pragma once

// The picture the game shows a pinata by, in its journal, the shops and the alerts, drawn from an author's own model
// (docs/native_fabric_models.md, 9): its head from the front left as the game's own pictures have theirs, in two tones with an
// ink line around it.

#include <functional>
#include <optional>
#include <span>

#include "assets/authored/authored_mesh.h"
#include "game/modding/modding_pictures.h"

namespace detip::native::modding::models {

inline constexpr uint32_t kPortraitSide = 128;  // as every picture of the game's species

// The triangles held by the joints asked for, where they are bound. `colours` are the pictures of the pieces' materials, the last
// that of a piece without one; a piece whose picture is empty is left out. None when that leaves nothing to draw.
std::optional<Picture> DrawPortrait(std::span<const assets::authored::Piece> pieces, std::span<const Picture> colours, const std::function<bool(uint32_t joint)>& shown);

}  // namespace detip::native::modding::models
