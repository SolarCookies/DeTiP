// ui_xui_access_views, native: ui_xui_access.cpp's accessors for the show, which names a scene an instance.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

struct uiXuiInstance_s;  // a scene (uiXuiScene_s)

uiXuiInstance_s* uiXuiSystemGetXuiInstance(uiXuiHandleManager_s* manager, uint32_t handle) {
  return reinterpret_cast<uiXuiInstance_s*>(XuiSystem_c__GetInstance(manager, handle));
}

// The element it implements (+4).
uint32_t uiXuiInstanceGetElement(const uiXuiInstance_s* instance) {
  return reinterpret_cast<const uiXuiScene_s*>(instance)->handle;
}

}  // namespace detip::native::ui
