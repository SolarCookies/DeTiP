// zlib_ghoulies_rest, native: the zlib hook of the game's compressed data (stage 1 game/zlib/zlib_ghoulies.cpp).

#include "game/zlib/zlib_ghoulies_rest.h"

#include <cstdint>

#include "core/native.h"

namespace detip::native::zlib {

namespace {

// The game's zlib workspace (0x83A561F8 on the guest), which ZlibUncompressMemory hands its inflate. The native inflate
// keeps its own state, so this is a stand in of the same role.
struct zlibWorkspace_s {
  uint8_t state[64];
};

zlibWorkspace_s g_workspace;

}  // namespace

// ZlibZfree() (IDA name; the body does not free): the address of the game's zlib workspace. It takes no pointer and
// changes nothing.
void* ZlibZfree() {
  return &g_workspace;
}
DETIP_NATIVE(sub_822A8988, ZlibZfree);

}  // namespace detip::native::zlib
