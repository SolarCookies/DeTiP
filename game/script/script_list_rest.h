#pragma once

// script list (the rest), native (stage 2): scriptListTick (stage 1 game/script/script_list.cpp), a scene's list of
// running scripts, and the op handler table it offers each op to. A running script is a scriptListEntry_s and a script
// its op records (script_types.h).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/script/script_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::script {

// An op handler of the script lists: handler(entry, scene, 0, 0) answers 1 (the script ended), 2 (go on), 3 (not mine,
// pass it on) or 4 (wait). (As app_pending.h declares it.)
using scriptOpHandlerFunc = uint32_t (*)(scriptListEntry_s* entry, app::appScene_s* scene, int32_t a, int32_t b);

// The op handlers (0x82C4FD80) and how many are registered (0x83DBD384), as app_pending.h declares them. Native only.
inline constexpr int32_t kScriptOpHandlers = 32;
Fn<scriptOpHandlerFunc>* scriptListGetOpHandlers();
int32_t* scriptListGetOpHandlerCount();

int32_t scriptListTick(app::appScene_s* scene);

}  // namespace detip::native::script
