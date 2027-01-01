#pragma once

// pinatascript_main, native: what the pinata script system shares: its labels (stage 1
// game/pinatascript/pinatascript_main.cpp).

#include <cstdint>

#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::pinatascript {

int32_t pinatascriptLabel_Serialise(serialise::serialiseStream_s* stream, pinatascriptLabel_s* label);

}  // namespace detip::native::pinatascript
