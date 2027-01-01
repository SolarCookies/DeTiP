// ui_xui_ingame_creditsborder, native: CreditsBorder, the border around the credits script scene, which pushes the
// credits scene on the way in and the front end on the way out, and counts itself among the open borders meanwhile.

#include <cstdint>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_creditsborder.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneCreditsBorder = 142;
constexpr uint32_t kCanDoBorders = 72;
constexpr uint32_t kCanDoTotal = 244;

// The next scene pushed as the garden's id, playing and active, not loaded now (the inlined appScenePush, whose
// garden id sets the tick when not active from the multiplayer game).
void PushNextScene(const char* aid) {
  app::appScenePush(nullptr, aid, app::kAppSceneIdGarden, app::kSceneModePlay, 0, 1, 0);
}

// CreditsBorder's table (0x82152B18): Border's with the credits border's handlers.
const uiBorderVtable_s* CreditsBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return CreditsBorder__OnInit(SceneAs<uiCreditsBorder_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { CreditsBorder__OnDestroy(SceneAs<uiCreditsBorder_s>(scene)); };
    table.appearSweptIn = +[](uiBorder_s* border) { CreditsBorder___MeAppearSweptIn(reinterpret_cast<uiCreditsBorder_s*>(border)); };
    table.loadingFinished = +[](uiBorder_s* border) { CreditsBorder___MeLoadingFinished(reinterpret_cast<uiCreditsBorder_s*>(border)); };
    table.finished = +[](uiBorder_s* border) { CreditsBorder___MeFinished(reinterpret_cast<uiCreditsBorder_s*>(border)); };
  });
}

}  // namespace

// CreditsBorder::CreateInstance(handle, out): a new 580 byte credits border (scene 142), no dummy button yet. kXuiOk,
// or kXuiOutOfMemory.
int32_t CreditsBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiCreditsBorder_s>(object, out, kSceneCreditsBorder, CreditsBorderVtable(), [](uiCreditsBorder_s* border) { border->dummyButton = 0; });
}
DETIP_NATIVE(sub_82600428, CreditsBorder__CreateInstance);

// CreditsBorder::OnInit(this, initData): the border set up, its dummy button found and disabled, not exiting. Returns 1.
uint32_t CreditsBorder__OnInit(uiCreditsBorder_s* self, void* initData) {
  Border__OnInit(&self->border, initData);
  uiXuiElementGetChildById(self->border.scene.scene.handle, u"dummyButton", &self->dummyButton);  // 0x82152AEC
  uiXuiControlSetEnable(self->dummyButton, 0);
  self->exiting = 0;
  return 1;
}
DETIP_NATIVE(sub_826004A0, CreditsBorder__OnInit);

// CreditsBorder::OnDestroy(this): the front buffer given back when the border held it, and the loading music stopped
// (the audio ticked once more). The border's own destroy does not run.
void CreditsBorder__OnDestroy(uiCreditsBorder_s* self) {
  uiBorder_s* border = &self->border;
  if (border->holdsFrontBuffer != 0) {
    *render::renderGetFrontBufferUsers() -= 1;
    border->holdsFrontBuffer = 0;
  }
  const uint32_t cue = border->loadingCue;
  if (cue == 0) {
    return;
  }
  audio::audioCueStop(cue, 0);
  border->loadingCue = 0;
  audio::audioMainTick();
}
DETIP_NATIVE(sub_826004F8, CreditsBorder__OnDestroy);

// CreditsBorder::_MeAppearSweptIn(this): exiting, the open borders of the current can do set drop (not below 0), the
// credits scene pops and the front end is pushed; else the active scene pops, the credits script scene is pushed and
// the counts rise. Either way the loading loop plays.
void CreditsBorder___MeAppearSweptIn(uiCreditsBorder_s* self) {
  char aid[128];
  if (self->exiting != 0) {
    const int32_t set = uiGameCanDoGetCurrentSet();
    if (set == 0 || set == 1) {
      int32_t* borders = uiGameCanDoGetCount(set, kCanDoBorders);
      if (*borders > 0) {
        *borders -= 1;
      }
      int32_t* total = uiGameCanDoGetCount(set, kCanDoTotal);
      if (*total > 0) {
        *total -= 1;
      }
    }
    app::appScenePop(self->border.scene.scene.system->scene, 0);
    game::gameAssetRefGetAidString("newFrontend", aid);  // 0x8214A1C0
    PushNextScene(aid);
    Border___MePlayLoadingLoop(&self->border);
    return;
  }
  game::gameAssetRefGetAidString("creditsBorderScript", aid);  // 0x82152B04
  app::appScenePop(BorderActiveScene(), 0);
  PushNextScene(aid);
  Border___MePlayLoadingLoop(&self->border);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, kCanDoBorders) += 1;
    *uiGameCanDoGetCount(set, kCanDoTotal) += 1;
  }
}
DETIP_NATIVE(sub_82600570, CreditsBorder___MeAppearSweptIn);

// CreditsBorder::_MeLoadingFinished(this): the dummy button enabled and the swoop out played.
void CreditsBorder___MeLoadingFinished(uiCreditsBorder_s* self) {
  uiXuiControlSetEnable(self->dummyButton, 1);
  Border___MePlayDisappearSwoopOut(&self->border);
}
DETIP_NATIVE(sub_82600808, CreditsBorder___MeLoadingFinished);

// CreditsBorder::_MeFinished(this): an exiting border closes.
void CreditsBorder___MeFinished(uiCreditsBorder_s* self) {
  if (self->exiting == 0) {
    return;
  }
  XuiClass_Scene__Close(&self->border.scene.scene);
}
DETIP_NATIVE(sub_82600848, CreditsBorder___MeFinished);

}  // namespace detip::native::ui
