#pragma once

// background, native: what the background calls that has no native version yet, declared with the guest symbol each
// stands for.

#include <cstdint>

#include "game/db/db_types.h"

namespace detip::native::db {

struct dbTexture_s;

// dbTextureInitTexture(texture) (sub_821FC308). (Native in db_texture.cpp, declared in db.h.)
void dbTextureInitTexture(dbTexture_s* texture);

// The triangle walk of a hit unit type (the word at +16 of its 24 byte row of the hit function table at 0x82109688):
// (unit, mask, a, b, callback, user), each triangle (three vertex indices) given to the callback with user until it
// answers 0; 0 when the walk was stopped. Null when the type has none. Natively the table is the db module's. (As
// dbTriHitGetStaticSphereTest in avatar_pending.h.)
using dbTriHitTriangleCallback = int32_t (*)(const uint32_t* triangle, void* user);
using dbTriHitForEachTriangleFunc = int32_t (*)(const dbTriHitUnit_s* unit, uint32_t mask, uint32_t a, uint32_t b, dbTriHitTriangleCallback callback, void* user);
dbTriHitForEachTriangleFunc dbTriHitGetForEachTriangle(uint32_t type);

}  // namespace detip::native::db
