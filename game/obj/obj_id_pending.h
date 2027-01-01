#pragma once

// obj_id, native: what the session group functions the linker placed in obj_id.cpp call that has no native version
// yet.

#include <cstdint>

#include "game/fs/fs_pending.h"

namespace detip::native::platform::online {

// XSessionModify(session, flags, maxPublicSlots, maxPrivateSlots, async) (the console's): the session's joinability
// flags and slots changed; 0 or 997 while it runs.
uint32_t SessionModify(Handle session, uint32_t flags, uint32_t maxPublicSlots, uint32_t maxPrivateSlots, AsyncResult_s* async);

}  // namespace detip::native::platform::online
