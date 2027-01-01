// ui_xui_ingame_buttonmenu_proxy, native: XuiButtonMenuProxy, how the xui system tells the ButtonMenu about focus, state
// and action changes of the scenes. The proxy holds the button menu's id (+0) and the xui system (+4); the menu has two
// panels, the player's (0) and the couch player's or focused scene's (1), each with its target scene (-1 none), its kind
// (1 a scene) and the avatar and mode it shows.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu/ui_xui_ingame_buttonmenu_proxy.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

uiXuiHandleManager_s* Handles(const XuiButtonMenuProxy_s* proxy) {
  return proxy->system->handleManager;
}

// The button menu the proxy speaks for.
uiButtonMenu_s* Menu(const XuiButtonMenuProxy_s* proxy) {
  return ButtonMenu__GetObjectFromHandle(uiXuiHandleManagerGetObj(Handles(proxy), proxy->menu));
}

// The menu's panel for a scene with actions (1) or without (0).
uiButtonMenuPanel_s* PanelOf(uiButtonMenu_s* menu, bool scenePanel) {
  return &menu->panels[scenePanel ? 1 : 0];
}

bool SceneHasActions(XuiButtonMenuProxy_s* proxy, uint32_t scene) {
  return XuiButtonMenuProxy___MeSceneHasActions(proxy, scene) != 0;
}

// A panel's target scene cleared and the panel back to showing its avatar.
void ResetPanel(uiButtonMenu_s* menu, uiButtonMenuPanel_s* panel) {
  panel->scene = 0xFFFFFFFFu;
  panel->sceneCommands = nullptr;
  ButtonMenu___MeUpdateInterfaceForAvatar(menu, panel, panel->mode, panel->avatar);
}

}  // namespace

// XuiButtonMenuProxy::_MeSceneHasActions(proxy, scene): whether the scene's instance has actions (+444) and its table's
// +0x98 answers nonzero.
uint32_t XuiButtonMenuProxy___MeSceneHasActions(XuiButtonMenuProxy_s* proxy, uint32_t scene) {
  uiXuiScene_s* instance = XuiSystem_c__GetInstance(Handles(proxy), scene);
  if (instance == nullptr || instance->hasActions == 0) {
    return 0;
  }
  return instance->vtable->getField468(instance) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825E4C18, XuiButtonMenuProxy___MeSceneHasActions);

// XuiButtonMenuProxy::NotifyFocusChange(proxy, from, to): the focus moved from one scene to another. The panel that
// targeted the old scene lets go of it unless the new scene is a pinata scene with actions (+456) that fits the panel,
// and such a new scene becomes the panel's target.
void XuiButtonMenuProxy__NotifyFocusChange(XuiButtonMenuProxy_s* proxy, uint32_t from, uint32_t to) {
  bool toHasActions = SceneHasActions(proxy, to);
  const bool fromHasActions = static_cast<int32_t>(from) != -1 && SceneHasActions(proxy, from);
  bool scenePanel = toHasActions || fromHasActions;
  if (to == proxy->system->unknown_60) {
    toHasActions = false;
    scenePanel = false;
  }
  const uiButtonMenuPanel_s* panel = PanelOf(Menu(proxy), scenePanel);
  bool targetedFrom = false;
  if (panel->kind == kButtonMenuPanelScene && static_cast<int32_t>(from) != -1) {
    targetedFrom = panel->scene == from;
  }
  bool toHasButtons = false;
  const uiXuiScene_s* instance = XuiSystem_c__GetInstance(Handles(proxy), to);
  if (instance != nullptr && instance->hasActions != 0) {
    const auto* scene = static_cast<const uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(uiXuiHandleManagerGetObj(Handles(proxy), to)));
    toHasButtons = scene->actions != nullptr;
  }
  const bool fits = !scenePanel || toHasActions;
  if (targetedFrom && !(toHasButtons && fits)) {
    uiButtonMenu_s* menu = Menu(proxy);
    ResetPanel(menu, PanelOf(menu, scenePanel));
    return;
  }
  if (toHasButtons && fits) {
    XuiButtonMenuProxy___MeSetTargetScene(proxy, to, scenePanel ? 1u : 0u);
  }
}
DETIP_NATIVE(sub_825E48A0, XuiButtonMenuProxy__NotifyFocusChange);

// XuiButtonMenuProxy::_MeSetTargetScene(proxy, scene, scenePanel): a scene on top of the focus stack becomes the panel's
// target and the panel shows its actions.
void XuiButtonMenuProxy___MeSetTargetScene(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t scenePanel) {
  uiXuiSystem_s* system = proxy->system;
  const ds::dsList_s* stack = system->focusManager->focusStack;
  const uint32_t top = stack->top != stack->base ? *reinterpret_cast<const uint32_t*>(stack->top.get() - stack->blockSize) : 0xFFFFFFFFu;
  if (top != scene) {
    return;
  }
  uiButtonMenu_s* menu = ButtonMenu__GetObjectFromHandle(uiXuiHandleManagerGetObj(system->handleManager, proxy->menu));
  uiButtonMenuPanel_s* panel = PanelOf(menu, scenePanel != 0);
  panel->scene = scene;
  panel->sceneCommands = nullptr;
  panel->kind = kButtonMenuPanelScene;
  ButtonMenu___MeUpdateGameSceneness(menu, panel);
  ButtonMenu___MeUpdateInterfaceForScene(menu, panel);
}
DETIP_NATIVE(sub_825E4A40, XuiButtonMenuProxy___MeSetTargetScene);

// XuiButtonMenuProxy::NotifyStateChange(proxy, scene, a, gone): a targeted scene that went lets its panel go.
void XuiButtonMenuProxy__NotifyStateChange(XuiButtonMenuProxy_s* proxy, uint32_t id, [[maybe_unused]] uint32_t a, uint32_t b) {
  uiButtonMenu_s* menu = Menu(proxy);
  uiButtonMenuPanel_s* panel = PanelOf(menu, SceneHasActions(proxy, id));
  if (panel->kind == kButtonMenuPanelScene && panel->scene == id && b != 0) {
    ResetPanel(menu, panel);
  }
}
DETIP_NATIVE(sub_825E4AF0, XuiButtonMenuProxy__NotifyStateChange);

// XuiButtonMenuProxy::NotifyActionChange(proxy, scene, action): a targeted scene's actions changed and its panel is
// refreshed.
void XuiButtonMenuProxy__NotifyActionChange(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t action) {
  uiButtonMenu_s* menu = Menu(proxy);
  const uint32_t scenePanel = SceneHasActions(proxy, scene) ? 1u : 0u;
  const uiButtonMenuPanel_s* panel = PanelOf(menu, scenePanel != 0);
  if (panel->kind == kButtonMenuPanelScene && panel->scene == scene) {
    ButtonMenu__RefreshPanel(menu, scene, scenePanel, action);
  }
}
DETIP_NATIVE(sub_825E4B90, XuiButtonMenuProxy__NotifyActionChange);

uiButtonMenu_s* XuiButtonMenuProxyGetMenu(const XuiButtonMenuProxy_s* proxy) {
  return Menu(proxy);
}

}  // namespace detip::native::ui
