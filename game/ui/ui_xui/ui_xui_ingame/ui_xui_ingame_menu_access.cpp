// ui_xui_ingame_menu_access, native: the star menu's, the button menu's and the title screen's fields as the front end
// and the cursor read and write them inline, under the names their pending headers declare.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_frontend_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"

namespace detip::native::ui {

// A star menu's state (+28, 0 idle), its late refresh (+852) and its rebuild for the front end, which has no avatar.
int32_t uiStarMenuGetBusy(const uiStarMenu_s* menu) {
  return menu->scene.scene.state;
}

void uiStarMenuSetRefresh(uiStarMenu_s* menu, uint32_t refresh) {
  menu->refreshLater = static_cast<int32_t>(refresh);
}

void uiStarMenuMeRefreshOrBuildMenu(uiStarMenu_s* menu, [[maybe_unused]] uint32_t target, uint32_t wantedLeaf, uint32_t changeFocus) {
  StarMenu___MeRefreshOrBuildMenu(menu, nullptr, wantedLeaf, changeFocus);
}

// The scene the title screen opened (+484), which the front end reaches through the title's class.
uint32_t uiStarMenuGetChildScene(const uiStarMenu_s* menu) {
  return reinterpret_cast<const uiTitleScreen_s*>(menu)->attractScene;
}

// How many save games the front end listed last (0x83DC35C0).
uint32_t* uiStarMenuGetSaveGameCount() {
  static uint32_t count = 0;
  return &count;
}

// A button menu by its element, and its proxy (+632).
uiButtonMenu_s* uiButtonMenuGetObjectFromHandle(uint32_t object) {
  return ButtonMenu__GetObjectFromHandle(object);
}

XuiButtonMenuProxy_s* uiButtonMenuGetProxy(uiButtonMenu_s* menu) {
  return menu->proxy;
}

// A game message to the button menu, through its class table's handler (+104), as the cursor tools send it inline.
void uiButtonMenuMessage(uiButtonMenu_s* menu, obj::objMsg_s* msg) {
  menu->scene.scene.vtable->gameMessageHandler(&menu->scene.scene, msg);
}

// What a panel shows (+40, kButtonMenuPanel*) and the scene it shows (+52).
int32_t uiButtonMenuPanelGetState(const uiButtonMenuPanel_s* panel) {
  return static_cast<int32_t>(panel->kind);
}

uint32_t uiButtonMenuPanelGetScene(const uiButtonMenuPanel_s* panel) {
  return panel->scene;
}

}  // namespace detip::native::ui
