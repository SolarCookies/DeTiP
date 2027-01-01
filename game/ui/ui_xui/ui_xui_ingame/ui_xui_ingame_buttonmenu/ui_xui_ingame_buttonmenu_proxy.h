#pragma once

// ui_xui_ingame_buttonmenu_proxy, native: XuiButtonMenuProxy's functions (stage 1
// ui_xui_ingame_buttonmenu/ui_xui_ingame_buttonmenu_proxy.cpp; each marked with its guest symbol where it is defined),
// how the xui system tells the button menu of focus, state and action changes of its scenes. The proxy's struct is in
// ui_xui_ingame_buttonmenu_types.h; ui_xui.h forward declares it.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_types.h"

namespace detip::native::ui {

void XuiButtonMenuProxy__NotifyFocusChange(XuiButtonMenuProxy_s* proxy, uint32_t from, uint32_t to);
void XuiButtonMenuProxy___MeSetTargetScene(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t scenePanel);
void XuiButtonMenuProxy__NotifyStateChange(XuiButtonMenuProxy_s* proxy, uint32_t id, uint32_t a, uint32_t b);
void XuiButtonMenuProxy__NotifyActionChange(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t action);
uint32_t XuiButtonMenuProxy___MeSceneHasActions(XuiButtonMenuProxy_s* proxy, uint32_t scene);

// The button menu the proxy speaks for (native only: the original inlines the lookup in each function).
uiButtonMenu_s* XuiButtonMenuProxyGetMenu(const XuiButtonMenuProxy_s* proxy);

}  // namespace detip::native::ui
