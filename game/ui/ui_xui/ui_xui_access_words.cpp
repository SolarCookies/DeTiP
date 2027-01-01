// ui_xui_access_words, native: more of ui_xui_access.cpp's accessors, for the modules that hold a handle as a pointer or
// know the handle manager by their own name for it.

#include <cstdint>

#include "game/ds/ds_list_rest.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

struct uiHandleManager_s;  // the handle manager (uiXuiHandleManager_s)

uiHandleManager_s* uiXuiSystemGetUiHandleManager(uiXuiSystem_s* system) {
  return reinterpret_cast<uiHandleManager_s*>(system->handleManager.get());
}

// The ui system's scene (+0x38) as the scene control reads and writes it: the "controller" of a stack promotion
// message is the promoted scene itself (mePromoteCurrentScene, sub_821CA118, sends the active scene).
obj::objInst_s* uiSystemGetFocusController() {
  return reinterpret_cast<obj::objInst_s*>(uiSystemGetInst()->scene.get());
}

void uiSystemSetFocusController(obj::objInst_s* controller) {
  uiSystemGetInst()->scene = reinterpret_cast<app::appScene_s*>(controller);
}

// Handles as the pointers the mating mini game keeps them in.
void* uiXuiSystemGetRootPointer(uiXuiSystem_s* system) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(system->root));
}

void* uiXuiSceneGetOwnObject(void* scene) {
  const uiXuiScene_s* const self = static_cast<const uiXuiScene_s*>(scene);
  return reinterpret_cast<void*>(static_cast<uintptr_t>(uiXuiHandleManagerGetObj(self->system->handleManager, self->id)));
}

void* uiXuiSystemGetObject(uiXuiSystem_s* system, uint32_t handle) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(uiXuiHandleManagerGetObj(system->handleManager, handle)));
}

}  // namespace detip::native::ui
