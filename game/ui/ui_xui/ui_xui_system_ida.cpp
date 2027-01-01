// ui_xui_system_ida, native: the XUI module's input step, one keystroke of any user handed to the UI. Retail
// 0x8229A968 (CXuiModule::ProcessInput, the XDK's own), never decompiled in stage 1 game/ui/ui_xui/ui_xui_system.cpp,
// so converted straight from the IDB.

#include "game/ui/ui_xui/ui_xui_system_ida.h"

#include "core/native.h"

namespace detip::native::ui {

namespace {

// XUSER_INDEX_ANY, and the flags word the original passes with it (every bit).
constexpr uint32_t kAnyUser = 0xFF;
constexpr uint32_t kAllFlags = 0xFF;

}  // namespace

// CXuiModule__ProcessInput(self, seconds): the next keystroke of any user, when there is one, handed to the UI. Always
// 0 (S_OK).
int32_t CXuiModule__ProcessInput(uiXuiSystem_s* self, float seconds) {
  uiXuiKeystroke_s keystroke;
  if (platform::input::GetKeystroke(kAnyUser, kAllFlags, &keystroke) == 0) {
    uiXuiProcessInput(&keystroke);
  }
  return 0;
}
DETIP_NATIVE(sub_8229A968, CXuiModule__ProcessInput);

}  // namespace detip::native::ui
