// ui_xui_asset, native: the ui's XUI scene assets: a scene's index by name.

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"

namespace detip::native::ui {

// uiXuiSceneDbGetScene(name): the index of the scene called `name` in the scene table, 150 when there is none.
int32_t uiXuiSceneDbGetScene(const char* name) {
  int32_t index = 0;
  for (const char* const* entry = kXuiSceneNames;; ++entry) {
    if (gl::glStringCompare(*entry, name) == 0) {
      break;
    }
    ++index;
    if (index >= static_cast<int32_t>(kXuiSceneCount)) {
      return static_cast<int32_t>(kXuiSceneCount);
    }
  }
  // The original tests the found index against -1 as well, which it never is.
  return index == -1 ? static_cast<int32_t>(kXuiSceneCount) : index;
}
DETIP_NATIVE(sub_8228E360, uiXuiSceneDbGetScene);

}  // namespace detip::native::ui
