#pragma once

// ui_xui_ingame_shop_border, native: what the shop border calls that has no native version yet, besides the border
// files' pending header. Declared only, with the guest symbol each stands for.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::ui {

// uiGameGetButtonMenuProxy() (sub_825B38C0): the button menu's proxy, null without a button menu. (As in
// cursor_inst_pending.h.)
XuiButtonMenuProxy_s* uiGameGetButtonMenuProxy();

// XuiButtonMenuProxy::NotifyStateChange(proxy, id, a, b) (sub_825E4AF0). (As in ui_xui_ingame_competition_pending.h.)
void XuiButtonMenuProxy__NotifyStateChange(XuiButtonMenuProxy_s* proxy, uint32_t id, uint32_t a, uint32_t b);

}  // namespace detip::native::ui
