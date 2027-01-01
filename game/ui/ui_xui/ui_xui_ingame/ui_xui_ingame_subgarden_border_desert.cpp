// ui_xui_ingame_subgarden_border_desert, native: SubGardenBorderDesert, the border scene of the desert sub garden.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneDesert = 119;

}  // namespace

// SubGardenBorderDesert::CreateInstance(handle, out): a new 600 byte sub garden border of scene 119, on the arctic's
// table (the two are identical). kXuiOk, or kXuiOutOfMemory.
int32_t SubGardenBorderDesert__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiSubGardenBorder_s>(object, out, kSceneDesert, SubGardenBorderArctic_GetVtable());
}
DETIP_NATIVE(sub_8263F978, SubGardenBorderDesert__CreateInstance);

}  // namespace detip::native::ui
