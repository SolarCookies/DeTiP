#pragma once

// actor net sync, native: what the actor's net sync files call that has no native version yet, besides what
// actor_pending.h declares. Declared only.

#include <cstdint>

#include "game/actor/actor_types.h"

namespace detip::native::pad {

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its buttons (+16). Read
// inline. (Its sticks and triggers are actor_pending.h's padInfoGetCurrentFrameSticks and Triggers.)
uint32_t padInfoGetCurrentFrameButtons(padInfo_s* pad);

}  // namespace detip::native::pad
