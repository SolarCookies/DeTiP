#pragma once

// ui xui system (from the IDB), native (stage 2): CXuiModule::ProcessInput (retail 0x8229A968, the XDK's own and never
// decompiled in stage 1 game/ui/ui_xui/ui_xui_system.cpp, converted straight from the IDB), and the input calls it
// makes. (The pending declarations as in ui_system_pending.h.)

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "game/ui/ui_xui/ui_xui_system_types.h"

namespace detip::native::ui {

int32_t CXuiModule__ProcessInput(uiXuiSystem_s* self, float seconds);

// XuiProcessInput(keystroke) (rex_XuiProcessInput_826B2DE0): a pad keystroke handed to the UI.
void uiXuiProcessInput(const uiXuiKeystroke_s* keystroke);

}  // namespace detip::native::ui

namespace detip::native::platform::input {

// XInputGetKeystroke(user, flags, keystroke) (rex_XInputGetKeystroke_82B0A740): the next keystroke of a pad (flags 1:
// the pads, not the keyboard). 0 when there was one, else an error code (ERROR_EMPTY, ERROR_DEVICE_NOT_CONNECTED).
uint32_t GetKeystroke(uint32_t user, uint32_t flags, ui::uiXuiKeystroke_s* keystroke);

}  // namespace detip::native::platform::input
