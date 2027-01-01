#pragma once

// garden, native: what the garden's budget, entry points, features, global effects and hidden items call that
// garden_pending.h and garden_geometry_pending.h do not declare. Declared only, with the guest symbol or address each
// stands for; where another pending header already declares one, the declaration here is the same.

#include <cstdint>

#include "game/garden/garden_geometry_pending.h"
#include "game/garden/garden_pending.h"

namespace detip::native::garden {

// gardenMainGetGardenScene() (rex_gardenMainGetGardenScene_824E1120, not decompiled in stage 1): the scene of the
// garden. (As in entity_avatar_pinata_crate_pending.h.)
app::appScene_s* gardenMainGetGardenScene();

}  // namespace detip::native::garden

namespace detip::native::gl {

// The memory the budget counts as in use, which the guest reads from its allocator's bookkeeping: whether one of the
// four arenas of the gl memory workspace (Me_glMemWorkspace_s, 0x83E9C280, 68 bytes each) is set up (+52) and the
// bytes in use in it (+64), and the virtual allocation sizes kept by id (MeGlMemSystemDebug.virtualAllocationSizeById,
// the word at 0x83D2F620 + slot * 4). Read inline; natively gl_mem_budget.cpp's (as in gl_mem.h).
//
// Rule D5 (docs/native_assets.md 4.2, docs/native_budget.md 4.6): the garden budget's rules read these, so when they
// are given a native meaning it must be an emulation of the console's accounting of what the game holds (the disc's
// bundle sizes, the game's own calls), never the host's memory, the native allocator's totals or the asset cache's
// residency. A figure that moves with the host would make the same garden allow different things on different
// machines and break replays. Until then they answer 0 and the budget's memory rule never refuses.
int32_t glMemArenaIsSetUp(uint32_t arena);
uint32_t glMemArenaGetBytesInUse(uint32_t arena);
uint32_t glMemDebugGetVirtualAllocationSize(uint32_t slot);

}  // namespace detip::native::gl
