// ui_xui_system_wrapper, native: the xui system's start (the renderer, the module, the packages, the resource
// transport, the font, the skin and the pads), its scene close helpers, the shared video's frame callback and the pip
// scene's object getter.

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_system_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kPadKind = 4;    // the kind of virtual pad the ui reads
constexpr uint32_t kPadFlags = 1;

// Pip's class and its base class, looked up by name once (0x83D215D8 and 0x83D215D4).
uiXuiClass_s* g_pipClass = nullptr;
uiXuiClass_s* g_pipBaseClass = nullptr;

}  // namespace

// sharedVideoFrameCallback(video): a playing video's frame counted, when the block has an owner and a playing player.
// The movie player's callback of kind 1, given the shared video's callback block.
void sharedVideoFrameCallback(uiSharedVideo_s* video) {
  if (video == nullptr) {
    return;
  }
  movie::moviePlayerWmv_s* player = video->player;
  if (player == nullptr || video->owner == nullptr || *movie::moviePlayerWmvGetPlaying(player) == 0) {
    return;
  }
  ++video->frame;
}
DETIP_NATIVE(sub_82298040, sharedVideoFrameCallback);

// uiXuiSystemSceneClose(system, handle): the scene of *handle played back from its transition (its transitions
// interrupted first). 1, 0 without an object.
uint32_t uiXuiSystemSceneClose(uiXuiSystem_s* system, uint32_t* handle) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, *handle);
  if (object == 0) {
    return 0;
  }
  uiXuiSceneInterruptTransitions(object);
  uiXuiScenePlayBackFromTransition(object);
  return 1;
}
DETIP_NATIVE(sub_82298080, uiXuiSystemSceneClose);

// Pip::GetObjectFromHandle(handle): the Pip object of a handle (the class looked up on the first call).
uiXuiPip_s* Pip__GetObjectFromHandle(uiXuiHandle handle) {
  if (g_pipClass == nullptr) {
    g_pipClass = uiXuiFindClass(u"Pip");
    g_pipBaseClass = uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiPip_s*>(object);
}
DETIP_NATIVE(sub_822980E8, Pip__GetObjectFromHandle);

// uiXuiSystemInit(system): the UI renderer started with the system's texture loader, the module started (a failure
// lets the renderer go), the root told the back buffer's size, the loaded packages purged and cached again, the
// resource manager registered as a transport (freed when that fails), the font of the game mode registered, the video
// class registered, the skin loaded, the system's own init run and its pads set up. 1 when the video class and the skin
// are there.
uint32_t uiXuiSystemInit(uiXuiSystem_s* system) {
  if (uiXuiRenderInitShared(meXuiSystemTextureLoader) >= 0 && CXuiModule__InitCommon(system) < 0) {
    uiXuiRenderRelease();
  }
  const float width = static_cast<float>(static_cast<uint32_t>(render::renderGetBackBufferWidth()));
  const float height = static_cast<float>(static_cast<uint32_t>(render::renderGetBackBufferHeight()));
  void* object = nullptr;
  const uiXuiHandle root = system->root;
  if (root != 0 && uiXuiElementClass() != nullptr) {
    const uiXuiHandle element = uiXuiDynamicCast(root, uiXuiElementClass());
    if (element != 0) {
      if (uiXuiObjectFromHandle(element, &object) >= 0 && object != nullptr) {
        uiXuiElementNotifySizeChanging(element, width, height, 3);
      }
    }
  }
  for (uint32_t index = 0; index < kXuiPackageCount; ++index) {
    uiXuiPackage_s* package = uiXuiPackageGet(index);
    if (package->data != nullptr) {
      uiXuiPackageManagerPurge(package, 0);
      meCachePackage(package);
    }
  }
  uiXuiResourceManager_s* manager = static_cast<uiXuiResourceManager_s*>(gl::glMemAlloc(sizeof(uiXuiResourceManager_s)));
  gl::glMemGetAllocSize(manager);
  if (manager != nullptr) {
    manager->vtable = XuiResourceManagerGetFuncs();
    if (uiXuiRegisterResourceTransport(manager, &object) < 0) {
      gl::glMemFree(manager);
    }
  }
  XuiSystem_c___MeRegisterFont(system, static_cast<uint32_t>(loc::locGetLanguage()));
  const int32_t video = uiXuiVideoRegister();
  const uint32_t skin = XuiSystem_c__LoadSkin(system);
  system->vtable->onInit(system);
  system->padInfo = {};
  pad::padInfoInit(&system->padInfo.pad, kPadKind, kPadFlags);
  pad::padManagerPush(system->padInfo.pad, "Xui ReadAll");
  if (video < 0 || skin == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82298700, uiXuiSystemInit);

// uiXuiSystemSceneCloseEx(system, handle, a, destroy): as uiXuiSystemSceneClose, or the object destroyed at once. 1, 0
// without an object.
uint32_t uiXuiSystemSceneCloseEx(uiXuiSystem_s* system, uint32_t* handle, [[maybe_unused]] uint32_t a, uint32_t destroy) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, *handle);
  if (object == 0) {
    return 0;
  }
  uiXuiSceneInterruptTransitions(object);
  if (destroy != 0) {
    uiXuiDestroyObject(object);
  } else {
    uiXuiScenePlayBackFromTransition(object);
  }
  return 1;
}
DETIP_NATIVE(sub_8229A078, uiXuiSystemSceneCloseEx);

// meDestroyScenesOfIdCallback(node, owner) (name proposed): a handle list walk's step: a live scene of the owner is told
// its object is removed, loses its nested scene and its object is destroyed with its transitions interrupted.
void meDestroyScenesOfIdCallback(void* node, void* owner) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  if (uiXuiHandleIsValid(handleNode->object) == 0 || handleNode->removed != 0) {
    return;
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(handleNode->object);
  if (owner != static_cast<void*>(scene->owner.get())) {
    return;
  }
  scene->vtable->onObjectRemoved(scene);
  scene->childScene = kNoHandle;
  const uiXuiHandle object = uiXuiHandleManagerGetObj(scene->system->handleManager, scene->id);
  if (object == 0) {
    return;
  }
  uiXuiSceneInterruptTransitions(object);
  uiXuiDestroyObject(object);
}
DETIP_NATIVE(sub_8229A0F0, meDestroyScenesOfIdCallback);

}  // namespace detip::native::ui
