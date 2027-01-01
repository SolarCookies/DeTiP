#pragma once

// ui_xui_ingame, native: the in game XUI root scene IngameAll (vtbl_IngameAll 0x8215A5E0, scene 122, a plain
// XuiClass_Scene of 476 bytes holding the ids of its nested scenes), the vision scene's OnDestroy and OnTick, and the
// registration of every in game class (stage 1 game/ui/ui_xui/ui_xui_ingame.cpp).

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct uiVision_s;  // the vision scene (ui_xui_ingame/ui_xui_ingame_totemcursor_types.h)

// IngameAll (476 bytes): the handle manager ids of the scenes it nests.
struct uiIngameAll_s {
  uiXuiScene_s scene;
  uint32_t buttonMenu;     // +456 "scene_Ingame_ButtonMenu" (scene 125)
  uint32_t credits;        // +460 "scene_Ingame_Credits" (scene 123)
  uint32_t time;           // +464 "scene_Ingame_Time" (scene 136)
  uint32_t alertsBar;      // +468 "scene_Ingame_AlertsBar" (scene 127)
  uint32_t experienceBar;  // +472 "scene_Ingame_ExperienceBar" (scene 126), -1 in just for fun mode
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiIngameAll_s) == 476 && offsetof(uiIngameAll_s, buttonMenu) == 456);
#endif

void Vision__OnDestroy(uiVision_s* self);
void Vision__OnTick(uiVision_s* self);
int32_t IngameAll__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameAll__OnInit(uiIngameAll_s* self);
void IngameAll__OnDestroy(uiIngameAll_s* self);
void uiXuiIngameRegisterClasses();
void uiXuiIngameUnRegisterClasses();

}  // namespace detip::native::ui
