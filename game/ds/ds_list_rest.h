#pragma once

// ds list (the rest), native (stage 2): XuiHandleManager_c::GetObj, which stage 1 keeps in game/ds/ds_list.cpp as the
// linker put it there; it is the UI's handle manager's, so its native version takes the UI's types.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

}  // namespace detip::native::ui
