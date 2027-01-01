#pragma once

// ui_xui_ingame (journal, alerts, history, experience bar and speech bubble), native: what every scene class of this
// group shares (stage 1 ui_xui_support_xui1.h and ui_xui_support_xui2.h, the parts they use): making a class instance,
// building its vtable from its base class's, and registering it with the UI.

#include <cstdint>

#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// What every CreateInstance starts with: the out pointer cleared, then the instance allocated (glMemAlloc; the guest
// also asks glMemGetAllocSize about it and drops the answer). Null when out of memory.
template <typename T>
T* NewSceneInstance(void** out) {
  *out = nullptr;
  return static_cast<T*>(gl::glMemAlloc(sizeof(T)));
}

// What every CreateInstance ends with: the instance takes its element's handle and goes out. Returns S_OK.
inline int32_t BindSceneInstance(uiXuiScenePinata_s* instance, uiXuiHandle object, void** out) {
  instance->scene.handle = object;
  *out = instance;
  return kXuiOk;
}

// A scene class's vtable (an arena object, built once by the class's GetFuncs): a copy of XuiClass_Scene_Pinata's,
// whose slots the class then overrides. `Funcs` starts with uiXuiSceneFuncs_s.
template <typename Funcs>
Funcs* NewSceneFuncs() {
  Funcs* funcs = New<Funcs>();
  *reinterpret_cast<uiXuiSceneFuncs_s*>(funcs) = *XuiClass_Scene_PinataGetFuncs();
  return funcs;
}

// One class of a uiXui...RegisterClasses: an XUIClass with its name, the base class's name, the object procedure every
// game class has, its CreateInstance and the shared DestroyInstance, registered with the UI. The original then looks
// the class and its base class up by name into the statics its GetObjectFromHandle getter reads; natively each getter
// looks its class up itself, so the lookups are made and their answers dropped.
inline void RegisterSceneClass(const char16_t* name, uiXuiCreateInstanceFunc create, const char16_t* baseName = u"XuiScene") {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = baseName;
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = XuiShared_XuiClassDestroyInstance;
  uiXuiClass_s* handle = nullptr;
  uiXuiRegisterClass(&info, &handle);
  uiXuiFindClass(name);
  uiXuiFindClass(baseName);
}

}  // namespace detip::native::ui
