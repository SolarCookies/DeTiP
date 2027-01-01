// ui_xui_common_shared_loading, native: Common_Shared_Loading, the shared loading scene: an XuiClass_Scene of scene 149
// whose init gives up the focus.

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneLoading = 149;

// The init the guest's table shares with other scenes (0x825E8868, named Cheque::ClearFocusHold): the scene does not
// take the focus. Returns 1.
uint32_t ClearFocusHoldInit(uiXuiScene_s* self, [[maybe_unused]] void* initValue) {
  self->takesFocus = 0;
  return 1;
}

}  // namespace

const uiXuiSceneFuncs_s* Common_Shared_LoadingGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_SceneGetFuncs());
    funcs->onInit = ClearFocusHoldInit;
    return funcs;
  }();
  return table;
}

// Common_Shared_Loading::CreateInstance(hObj, out): a new loading scene (scene 149). S_OK, or E_OUTOFMEMORY.
int32_t Common_Shared_Loading__CreateInstance(uiXuiHandle object, void** out) {
  *out = nullptr;
  // Cleared, as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h).
  uiXuiScene_s* scene = static_cast<uiXuiScene_s*>(gl::glMemAllocCleared(sizeof(uiXuiScene_s)));
  gl::glMemGetAllocSize(scene);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene__XuiClass_Scene(scene, kSceneLoading);
  scene->vtable = Common_Shared_LoadingGetFuncs();
  scene->handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_822955F8, Common_Shared_Loading__CreateInstance);

}  // namespace detip::native::ui
