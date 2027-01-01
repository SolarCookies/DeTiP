// ui_xui_ingame_slotmachine_soldout, native: SlotMachineSoldOut (scene 45), the slot machine's "sold out" panel with one
// localised text.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneSoldOut = 45;

// vtbl_SlotMachineSoldOut (0x82158838): the pinata scene's table with the panel's OnInit.
const uiXuiSceneFuncs_s* SoldOutTable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return SlotMachineSoldOut__OnInit(SceneAs<uiSlotMachineSoldOut_s>(scene)); };
  });
}

}  // namespace

// SlotMachineSoldOut::CreateInstance(handle, out): a new panel (scene 45), drawn by hand, without its text yet. kXuiOk,
// or kXuiOutOfMemory.
int32_t SlotMachineSoldOut__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiSlotMachineSoldOut_s>(object, out, kSceneSoldOut, SoldOutTable(), [](uiSlotMachineSoldOut_s* panel) {
    panel->text = 0;
    panel->scene.scene.unknown_160 = 1;
  });
}
DETIP_NATIVE(sub_826338E8, SlotMachineSoldOut__CreateInstance);

// SlotMachineSoldOut::OnInit(this): never focused; the "text" child found and given its localised text through the
// shared text buffer. Returns 1.
uint32_t SlotMachineSoldOut__OnInit(uiSlotMachineSoldOut_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);  // 0x8214A220
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, &self->text, nullptr);
  XuiTextElementSetText(&self->text, uiTextBuffer());
  self->unknown_1DC = 0;
  return 1;
}
DETIP_NATIVE(sub_82633968, SlotMachineSoldOut__OnInit);

}  // namespace detip::native::ui
