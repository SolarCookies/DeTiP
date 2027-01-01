// ui_xui_ingame_loading, native: the loading scene (scene 138, a hidden button that unloads), the shared DestroyInstance
// every XUI class of the game registers, and the competition border's message map, which stage 1 keeps in this file.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loading.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_saving_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 138;

// The start of CompetitionBorder (scene 108) as ui_xui_ingame_competition_types.h lays out uiCompetitionBorder_s: the
// border, its sub state and close word, six tips of 1024 characters (+580) and the one showing (+12868). That header
// can not be included while its pending header clashes with ui_xui_module_pending.h (liveSearchResultsGetCount
// answers int32_t in one and int32_t* in the other); use it again once it compiles.
inline constexpr uint32_t kCompetitionBorderTipCount = 6;
inline constexpr uint32_t kCompetitionBorderTipLength = 1024;
struct CompetitionBorderTips_s {
  uiBorder_s border;
  int32_t subState;                                                           // +572
  int32_t closeWhenDone;                                                      // +576
  char16_t tips[kCompetitionBorderTipCount][kCompetitionBorderTipLength];     // +580
  int32_t tip;                                                                // +12868
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(CompetitionBorderTips_s, tips) == 580 && offsetof(CompetitionBorderTips_s, tip) == 12868);
#endif

// vtbl_Loading: the pinata scene's table with the loading scene's OnInit and OnPress.
const uiXuiSceneFuncs_s* LoadingVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Loading__OnInit(SceneAs<uiLoading_s>(scene)); };
    table.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t, uint32_t) { return Loading__OnPress(SceneAs<uiLoading_s>(scene), object); };
  });
}

}  // namespace

// XuiShared::XuiClassDestroyInstance(instance) (IDA names it SlotMachineItemPrice__DestroyInstance; every class
// registers it): the instance's scalar deleting destructor (its table's +0x10) with flags 1. Returns kXuiOk.
int32_t XuiShared_XuiClassDestroyInstance(void* instance) {
  if (instance != nullptr) {
    auto* scene = static_cast<uiXuiScene_s*>(instance);
    scene->vtable->deletingDestructor(scene, 1);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825E8C68, XuiShared_XuiClassDestroyInstance);

// CompetitionBorder::DispatchMessageMap(this, msg): the get source text message answers with the tip showing (flagged
// for the east Asian languages) and is handled; everything else goes to XuiClass_Scene's message map.
int32_t CompetitionBorder__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id != kXmGetSourceText) {
    return XuiClass_Scene__DispatchMessageMap(self, msg);
  }
  auto* border = static_cast<CompetitionBorderTips_s*>(self);
  auto* text = static_cast<uiLoadingBorderSourceText_s*>(msg->data.get());
  // The tip is indexed as stored, -1 before the first shows (stage 1 adds index << 11 to +580 unchecked).
  text->text = border->tips[border->tip];
  LoadingSourceTextFlagEastAsian(text, loc::locGetLanguage());
  msg->handled = 1;
  return 0;
}
DETIP_NATIVE(sub_825E8CA8, CompetitionBorder__DispatchMessageMap);

// Loading::CreateInstance(handle, out): a new loading scene (scene 138) without its button yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t Loading__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiLoading_s>(object, out, kSceneId, LoadingVtable(), [](uiLoading_s* loading) {
    loading->unloadingButton = 0;
  });
}
DETIP_NATIVE(sub_8261DB60, Loading__CreateInstance);

// Loading::OnInit(this): the hidden unloading button found. Returns 1.
uint32_t Loading__OnInit(uiLoading_s* self) {
  uiXuiElementGetChildById(self->scene.scene.handle, u"hidden_buttonUnloading", &self->unloadingButton);
  return 1;
}
DETIP_NATIVE(sub_8261DBD8, Loading__OnInit);

// Loading::OnPress(this, control): whether the press was on the hidden unloading button.
uint32_t Loading__OnPress(uiLoading_s* self, uiXuiHandle control) {
  return self->unloadingButton == control ? 1u : 0u;
}
DETIP_NATIVE(sub_8261DC10, Loading__OnPress);

}  // namespace detip::native::ui
