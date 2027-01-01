// ui_xui_ingame_saving, native: the "saving" message scene (scene 145), shown for at least three seconds while the game
// saves.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_saving.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_saving_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 145;

constexpr float kShowSeconds = 3.0f;   // 0x8212B3DC
constexpr float kNarrowShift = 40.0f;  // 0x820E6E9C

// vtbl_Saving: the pinata scene's table with the saving scene's OnInit, OnDestroy and OnDraw (the render slot).
const uiXuiSceneFuncs_s* SavingVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Saving__OnInit(SceneAs<uiSaving_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { Saving__OnDestroy(SceneAs<uiSaving_s>(scene)); };
    table.onRender = +[](uiXuiScene_s* scene) { Saving__OnDraw(SceneAs<uiSaving_s>(scene)); };
  });
}

}  // namespace

// Saving::CreateInstance(handle, out): a new saving scene (scene 145). kXuiOk, or kXuiOutOfMemory.
int32_t Saving__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiSaving_s>(object, out, kSceneId, SavingVtable());
}
DETIP_NATIVE(sub_82631070, Saving__CreateInstance);

// Saving::OnInit(this): never focused; of the message label's visual, the text label of the other alignment is hidden
// (the centred one for languages 8 to 11, else the left aligned one), the message localised, three seconds to show,
// the scene moved down 40 on a 4:3 screen, and the ui told a save is on. Returns 1.
uint32_t Saving__OnInit(uiSaving_s* self) {
  uiXuiScene_s* scene = &self->scene.scene;
  uiXuiHandle label = 0;
  // Stage 1 leaves the visual's frame slot as it was; natively it starts at 0.
  uiXuiHandle visual = 0;
  scene->takesFocus = 0;
  uiXuiElementGetChildById(scene->handle, u"label_SaveMessage", &label);
  CXuiControl__AttachVisual(&label);
  uiXuiControlGetVisual(label, &visual);
  const int32_t language = loc::locGetLanguage();
  uiXuiHandle hide;
  if (language >= 8 && language <= 11) {
    label = 0;
    uiXuiElementGetChildById(visual, u"text_Label", &label);
    hide = label;
  } else {
    const uiXuiHandle visualHandle = visual;
    visual = 0;
    uiXuiElementGetChildById(visualHandle, u"text_Label_left_aligned", &visual);
    hide = visual;
  }
  XuiElementSetShow(hide, 0);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"label_SaveMessage", nullptr);
  self->canClose = 0;
  self->timeLeft = kShowSeconds;
  if (video::videoMainIsWideScreen() == 0) {
    ml::mlVec position;
    uiXuiElementGetPosition(scene->handle, &position);
    position.y += kNarrowShift;
    uiXuiElementSetPosition(scene->handle, &position);
  }
  uiGameSetCreditsSaving(1);
  return 1;
}
DETIP_NATIVE(sub_826310E8, Saving__OnInit);

// Saving::OnDestroy(this): the ui told the save is over.
void Saving__OnDestroy([[maybe_unused]] uiSaving_s* self) {
  uiGameSetCreditsSaving(0);
}
DETIP_NATIVE(sub_82631200, Saving__OnDestroy);

// Saving::OnDraw(this): the time left counts down by the frame's seconds (the xui system's +112); once it is below 0
// and the save is done, the scene closes (a NaN never closes it).
void Saving__OnDraw(uiSaving_s* self) {
  self->timeLeft -= self->scene.scene.system->frameSeconds;
  if (!(self->timeLeft < 0.0f)) {
    return;
  }
  if (self->canClose == 0) {
    return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_82631208, Saving__OnDraw);

}  // namespace detip::native::ui
