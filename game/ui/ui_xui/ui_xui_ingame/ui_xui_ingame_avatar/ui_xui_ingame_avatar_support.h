#pragma once

// ui_xui_ingame_avatar, native: what the avatar, competition and party map scenes share in how a game class is made,
// registered and found: the inlined CreateInstance, RegisterBaseClasses and GetObjectFromHandle patterns of stage 1
// (ui_xui_support_xui1.h), on the UI service of ui_xui_pending.h.

#include <cstdint>
#include <type_traits>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"

namespace detip::native::ui {

// A game class's two statics: its class and its base class, looked up by name (by the class registration, or by the
// first GetObjectFromHandle).
struct uiXuiClassStatics_s {
  uiXuiClass_s* own = nullptr;
  uiXuiClass_s* base = nullptr;
};

// The scene base of a game scene struct (each begins with it, through its first members).
template <typename T>
uiXuiScene_s* SceneOf(T* scene) {
  static_assert(std::is_standard_layout_v<T>);
  return reinterpret_cast<uiXuiScene_s*>(scene);
}

// The game scene struct a scene base is the start of.
template <typename T>
T* SceneAs(uiXuiScene_s* scene) {
  static_assert(std::is_standard_layout_v<T>);
  return reinterpret_cast<T*>(scene);
}

// A class table built once on first use: a new table that `fill` sets up (native only; the guest's tables are constant
// data).
template <typename V, typename Fill>
const V* ClassTable(Fill fill) {
  static V* const table = [&fill] {
    V* built = static_cast<V*>(gl::glMemAlloc(sizeof(V)));
    fill(*built);
    return built;
  }();
  return table;
}

// What every CreateInstance starts with: the out pointer cleared, then the instance allocated cleared (the size the
// original then asks for goes unused). Null when out of memory. The guest allocates without clearing, but its
// constructors leave fields that are read before they are set (the star menu's first refresh reads its save game
// fields before StarMenu___MeFrontendInitSaveGame2 sets them), so natively an instance starts cleared, whatever the
// heap's reuse left in the block.
template <typename T>
T* AllocInstance(void** out) {
  *out = nullptr;
  return static_cast<T*>(gl::glMemAllocCleared(sizeof(T)));
}

// The scalar and vector deleting destructors' delete: glMemFree with no trim.
inline void FreeInstance(void* instance) {
  gl::glMemFree(instance);
}

// The CreateInstance of a scene class: an instance made by the pinata scene constructor for scene table entry
// `sceneId`, given its table and whatever fields `fill` sets, then its handle and the out pointer. kXuiOk, or
// kXuiOutOfMemory when the allocation fails.
template <typename T, typename Fill>
int32_t CreateSceneInstance(uiXuiHandle object, void** out, uint32_t sceneId, const void* vtable, Fill fill) {
  T* instance = AllocInstance<T>(out);
  if (instance == nullptr) {
    return kXuiOutOfMemory;
  }
  auto* pinata = reinterpret_cast<uiXuiScenePinata_s*>(instance);
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(pinata, static_cast<int32_t>(sceneId));
  pinata->scene.vtable = static_cast<const uiXuiSceneFuncs_s*>(vtable);
  fill(instance);
  pinata->scene.handle = object;
  *out = instance;
  return kXuiOk;
}

template <typename T>
int32_t CreateSceneInstance(uiXuiHandle object, void** out, uint32_t sceneId, const void* vtable) {
  return CreateSceneInstance<T>(object, out, sceneId, vtable, [](T*) {});
}

// The inlined _MeEnsureX of a class: on the first call the class and its base class are looked up by name.
inline void EnsureClass(uiXuiClassStatics_s& statics, const char16_t* name, const char16_t* baseName) {
  if (statics.own == nullptr) {
    statics.own = uiXuiFindClass(name);
    statics.base = uiXuiFindClass(baseName);
  }
}

// What every X::GetObjectFromHandle inlines: the class ensured, then the object of the handle. The original keeps the
// object in a frame slot it never clears, so a handle with no object answers what the slot held; natively that is null.
inline void* ObjectOfClass(uiXuiHandle handle, uiXuiClassStatics_s& statics, const char16_t* name, const char16_t* baseName) {
  EnsureClass(statics, name, baseName);
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return object;
}

// The object of an element handle as the class `elementClass`, the inlined pattern of the CXuiElement style wrappers:
// null when the handle is 0, the class is not known yet, the cast fails or the handle has no object.
inline void* ElementObjectOfClass(uiXuiHandle handle, uiXuiClass_s* elementClass) {
  if (handle == 0 || elementClass == nullptr) {
    return nullptr;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, elementClass);
  if (cast == 0) {
    return nullptr;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0) {
    return nullptr;
  }
  return object;
}

// One class a RegisterClasses function registers: its names, its CreateInstance and DestroyInstance, and the statics
// the registration fills afterwards with XuiFindClass.
struct uiXuiClassRegistration_s {
  const char16_t* name;
  const char16_t* baseName;
  uiXuiCreateInstanceFunc createInstance;
  uiXuiDestroyInstanceFunc destroyInstance;
  uiXuiClassStatics_s* statics;
};

// XuiRegisterClass of each class as the RegisterClasses functions inline it: the class's names, the shared object
// procedure, its CreateInstance and DestroyInstance (no properties), then its statics looked up.
template <uint32_t N>
void RegisterClasses(const uiXuiClassRegistration_s (&classes)[N]) {
  for (const uiXuiClassRegistration_s& registration : classes) {
    const uiXuiClassInfo_s info{registration.name, registration.baseName, CXuiElementImplBase___ObjectProc, registration.createInstance, registration.destroyInstance, nullptr, 0};
    uiXuiClass_s* handle = nullptr;
    uiXuiRegisterClass(&info, &handle);
    registration.statics->own = uiXuiFindClass(registration.name);
    registration.statics->base = uiXuiFindClass(registration.baseName);
  }
}

}  // namespace detip::native::ui
