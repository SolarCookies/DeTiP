// ui_xui_ingame_subgarden_border_arctic, native: SubGardenBorderArctic, the border scene of the arctic sub garden.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneArctic = 118;

}  // namespace

// SubGardenBorderArctic::CreateInstance(handle, out): a new 600 byte sub garden border of scene 118. kXuiOk, or
// kXuiOutOfMemory.
int32_t SubGardenBorderArctic__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiSubGardenBorder_s>(object, out, kSceneArctic, SubGardenBorderArctic_GetVtable());
}
DETIP_NATIVE(sub_8263F8D8, SubGardenBorderArctic__CreateInstance);

}  // namespace detip::native::ui
