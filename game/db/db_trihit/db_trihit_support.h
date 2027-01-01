#pragma once

// db_trihit, native: what the tri hit files share: the hit result's triangle and surface fields a primitive gives it.

#include <cstdint>

#include "game/db/db_types.h"
#include "game/hit/hit_types.h"

namespace detip::native::db {

// The size a triangle primitive of a hit result records.
inline constexpr uint8_t kPrimTriSize = 40;

// The primitive's triangle (its corners from the vertex array) as the primitive of a hit result.
void SetTriHitTriangle(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlVec* verts);

// The fields a tri hit result takes from its primitive after the transform: its surface, group and type, no part, no
// label, the primitive as what the hit was on, and the hit made valid.
void SetTriHitFields(hit::HitResult_s* result, const dbTriHitPrim_s* prim);

}  // namespace detip::native::db
