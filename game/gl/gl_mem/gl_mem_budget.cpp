// gl_mem_budget, native: what the garden budget reads from the guest's allocator bookkeeping (gardenBudgetTick): whether
// one of the four arenas of the gl memory workspace is set up (Me_glMemWorkspace_s +52, 0x83E9C280, 68 bytes each), the
// bytes in use in it (+64) and the virtual allocation sizes kept by id (MeGlMemSystemDebug.virtualAllocationSizeById,
// the words at 0x83D2F620). The guest reads them inline.
//
// Rule D5 (docs/native_assets.md 4.2, docs/native_budget.md 4.6): the budget's memory rule may only ever see an
// emulation of the console's accounting of what the game holds (the disc's bundle sizes, the game's own calls), never
// the host's memory, the native allocator's totals or the asset cache's residency: a figure that moves with the host
// would let the same garden allow different things on different machines and break replays. There is no such
// emulation yet, so no arena counts as set up and every size is 0: the budget's memory rule never refuses, as before.

#include <cstdint>

#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::gl {

int32_t glMemArenaIsSetUp([[maybe_unused]] uint32_t arena) {
  return 0;
}

uint32_t glMemArenaGetBytesInUse([[maybe_unused]] uint32_t arena) {
  return 0;
}

uint32_t glMemDebugGetVirtualAllocationSize([[maybe_unused]] uint32_t slot) {
  return 0;
}

}  // namespace detip::native::gl
