#pragma once

// base_script, native: a script's opcode classed, and the main camera's reset the linker placed beside it (stage 1
// game/base/base_script.cpp).

#include <cstdint>

namespace detip::native::script {

struct scriptListEntry_s;  // an entry of a script stack: its op, then its script (scene_misc_pending.h)

}  // namespace detip::native::script

namespace detip::native::base {

uint32_t meExecuteScriptOpcode(script::scriptListEntry_s* entry);

}  // namespace detip::native::base

namespace detip::native::cam {

void camMainReset();

}  // namespace detip::native::cam
