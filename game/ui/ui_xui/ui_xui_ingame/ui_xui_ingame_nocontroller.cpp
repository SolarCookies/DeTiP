// ui_xui_ingame_nocontroller, native: the scene asking for a controller when the player's has gone (scene 146).

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_nocontroller.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 146;

// vtbl_NoController: the pinata scene's table with the no controller scene's OnInit.
const uiXuiSceneFuncs_s* NoControllerVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return NoController__OnInit(SceneAs<uiXuiScenePinata_s>(scene)); };
  });
}

}  // namespace

// NoController::CreateInstance(handle, out): a new no controller scene (scene 146, a plain pinata scene). kXuiOk, or
// kXuiOutOfMemory.
int32_t NoController__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiScenePinata_s>(object, out, kSceneId, NoControllerVtable());
}
DETIP_NATIVE(sub_826214A0, NoController__CreateInstance);

// NoController::OnInit(this): the scene does not take the focus, and its text label gets its loc text. Returns 1.
uint32_t NoController__OnInit(uiXuiScenePinata_s* self) {
  self->scene.takesFocus = 0;
  XuiClass_Scene_Pinata__SetElementLocTextById(self, u"text_Label", nullptr);
  return 1;
}
DETIP_NATIVE(sub_82621518, NoController__OnInit);

}  // namespace detip::native::ui
