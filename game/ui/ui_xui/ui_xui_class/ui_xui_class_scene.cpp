// ui_xui_class_scene, native: XuiClass_Scene, the game's base scene class: its states and transitions, nesting,
// navigation, closing, rendering and the XDK element and scene helpers stage 1 inlined (now calls of the UI service).
//
// The XDK helpers that reached into XUI's own objects (CXuiElement::SetScale, GetTimeline, CXuiTabScene::GetCount,
// XUITimeline::FindNamedFrame and the named frame player) keep their checks and results, with the object's fields read
// through the UI service instead.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;  // a handle of freed memory
constexpr uint32_t kHandleLimit = 0x00960000u;  // handles from here on are not scene handles
constexpr uint32_t kNavigateUser = 253;
constexpr uint32_t kMsgSceneDestroyed = 243;    // the objMsg the scene's owner gets when the scene goes
constexpr uint32_t kNoId = 0xFFFFFFFFu;

constexpr float kShortScale = 0.75f;  // 0x8212BF74
constexpr float kRaise = 90.0f;       // 0x82133594

// SUCCEEDED as the code computes it: 1 for a result of 0 or more.
uint32_t Succeeded(int32_t result) {
  return result >= 0 ? 1u : 0u;
}

// The handle of an element handle as an element of `xuiClass`, the inlined pattern of the CXuiElement wrappers: 0
// when the handle is null, the class is not known, the cast fails or the handle has no object.
uiXuiHandle ElementOfClass(uiXuiHandle handle, const uiXuiClass_s* xuiClass) {
  if (handle == 0 || xuiClass == nullptr) {
    return 0;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, xuiClass);
  if (cast == 0) {
    return 0;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return 0;
  }
  return cast;
}

// The handle of scene id `id` in the scene's system.
uiXuiHandle HandleOfId(const uiXuiScene_s* scene, uint32_t id) {
  return uiXuiHandleManagerGetObj(scene->system->handleManager, id);
}

// Whether a nested scene id names a real scene.
bool IsSceneId(uint32_t id) {
  return static_cast<int32_t>(id) != -1 && id != kFreedHandle && (id & 0xFFFF0000u) < kHandleLimit;
}

// The do nothing slots the guest shares: nullsub_1, ReturnOne and rex_Null (which answers 0).
void NullStateChange(uiXuiScene_s*, uint32_t, uint32_t) {}
void NullOwner(uiXuiScene_s*, obj::objInst_s*) {}
uint32_t OneInit(uiXuiScene_s*, void*) {
  return 1;
}
void NullScene(uiXuiScene_s*) {}
void NullTick(uiXuiScene_s*, float) {}
uint32_t OneAnswer(uiXuiScene_s*) {
  return 1;
}
uint32_t ZeroAnswer(uiXuiScene_s*) {
  return 0;
}
uint32_t OneButton(uiXuiScene_s*, uiXuiHandle, uint32_t, uint32_t) {
  return 1;
}
uint32_t ZeroWord(uiXuiScene_s*, uint32_t) {
  return 0;
}
void NullGameMessage(uiXuiScene_s*, obj::objMsg_s*) {}
uint32_t ZeroFrameName(uiXuiScene_s*, const char16_t*) {
  return 0;
}

// The slots XuiClass_Scene's vtable gives a scene's own handlers.
uiXuiScene_s* DeletingDestructorSlot(uiXuiScene_s* self, uint32_t flags) {
  return XuiClass_Scene__scalar_deleting_dtor(self, flags);
}

}  // namespace

const uiXuiSceneFuncs_s* XuiClass_SceneGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = New<uiXuiSceneFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClass_Scene__DispatchMessageMap;
    funcs->onStateChange = NullStateChange;
    funcs->canHandleButton = XuiClass_Scene___MeCanHandleButton;
    funcs->deletingDestructor = DeletingDestructorSlot;
    funcs->setOwner = NullOwner;
    funcs->onInit = OneInit;
    funcs->onDestroy = NullScene;
    funcs->onTick = NullTick;
    funcs->onRender = NullScene;
    funcs->wantsRender = OneAnswer;
    funcs->onOpenStart = XuiClass_Scene__OnOpenShow;
    funcs->onCloseStart = XuiClass_Scene__OnClosing;
    funcs->onClosed = NullScene;
    funcs->onObjectRemoved = NullScene;
    funcs->onOpened = NullScene;
    funcs->slot40 = OneAnswer;
    funcs->slot44 = OneAnswer;
    funcs->onNotifyPress = OneButton;
    funcs->onNotifyKeyCancel = OneButton;
    funcs->onNotifyKeyUp = OneButton;
    funcs->onKeyUp = OneButton;
    funcs->onSetFocus = ZeroWord;
    funcs->onKillFocus = ZeroWord;
    funcs->onKeyRepeat = ZeroWord;
    funcs->onControlNavigate = XuiClass_Scene__OnControlNavigate;
    funcs->gameMessageHandler = NullGameMessage;
    funcs->onNamedFrameEnd = ZeroFrameName;
    funcs->onNamedFrameStart = ZeroFrameName;
    funcs->show = XuiClass_Scene__Show;
    funcs->hide = XuiClass_Scene__Hide;
    funcs->slot7C = ZeroAnswer;
    funcs->slot80 = ZeroAnswer;
    funcs->slot84 = NullScene;
    return funcs;
  }();
  return table;
}

uiXuiSceneFuncs_s* uiXuiSceneFuncsDerive(const uiXuiSceneFuncs_s* base) {
  uiXuiSceneFuncs_s* funcs = New<uiXuiSceneFuncs_s>();
  *funcs = *base;
  return funcs;
}

uiXuiScene_s* XuiClass_Scene__GetObjectFromHandle(uiXuiHandle handle) {
  XuiClass_Scene___MeEnsureXuiClass_Scene();
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiScene_s*>(object);
}

// XuiClass_Scene::XuiClass_Scene(this, scene): a closed scene (state 5) of the scene id with its descriptor copied, no
// ids, any user (255), full scale, the xui system's; scenes 77 and 114 are raised, and scenes 70, 30 and 90 are marked
// unless the scenes are not scaled. Returns this.
uiXuiScene_s* XuiClass_Scene__XuiClass_Scene(uiXuiScene_s* self, int32_t scene) {
  self->handle = 0;
  self->sceneId = scene;
  self->vtable = XuiClass_SceneGetFuncs();
  self->state = 5;
  self->id = kNoId;
  self->childScene = kNoId;
  self->user = 255;
  self->resultOk = 0;
  self->navigationA = 0;
  self->navigationB = 0;
  self->children = nullptr;
  self->rendersToTexture = 0;
  self->d3dTexture = render::TextureId{};
  self->dbTexture = nullptr;
  self->textureWidth = 0;
  self->textureHeight = 0;
  self->focusGiven = 0;
  self->unknown_19C = 0;
  self->unknown_1A0 = 0;
  self->lastFocus = 0;
  self->navigateLocked = 0;
  self->unknown_160 = 0;
  self->owner = nullptr;
  self->active = 0;
  self->skipRender = 0;
  self->raised = 0;
  self->unknown_014 = 0;
  self->wantsInput = 0;
  self->pauseSceneTimer = 0;
  self->pausedTimer = 0;
  self->unknown_1B8 = 1;
  self->takesFocus = 1;
  self->scaled = 1;
  self->unknown_1AC = 0.0f;
  self->unknown_1A8 = 0.0f;
  self->unknown_1A4 = 0.0f;
  self->unknown_1B0 = 1.0f;
  self->unknown_1B4 = 1.0f;
  const uiXuiSceneDesc_s* desc = uiXuiSceneDescGet(static_cast<uint32_t>(self->sceneId));
  if (&self->desc != desc) {
    self->desc = *desc;
  }
  const int32_t id = self->sceneId;
  self->hasRenderTarget = 0;
  self->hasActions = 0;
  self->system = uiSystemInstGetXuiSystem();
  if (id == 77 || id == 114) {
    self->raised = 1;
  }
  self->widescreenScaled = uiXuiScenesNotScaled() == 0 && (id == 70 || id == 30 || id == 90) ? 1u : 0u;
  return self;
}
DETIP_NATIVE(sub_822924D0, XuiClass_Scene__XuiClass_Scene);

namespace {

// The scale a scaled scene takes: 0.75 high when it is short.
void ScaleScene(uiXuiScene_s* self, bool shortScale) {
  ml::mlVec scale{1.0f, shortScale ? kShortScale : 1.0f, 1.0f};
  CXuiElement__SetScale(&self->handle, &scale);
}

}  // namespace

// XuiClass_Scene::_MeOnInit(this, init, handled): the scene's handle added to its id's handle list (the list made at
// first), its create params taken (the nested scene, user, render to texture flag, owner and the data for its init),
// the owner set; then scaled (and raised) for the screen or given a render texture of its size, its tab children found
// ("Tab1" on) and told of it, and its init run. Handled; S_OK when its init answered, else E_FAIL.
int32_t XuiClass_Scene___MeOnInit(uiXuiScene_s* self, const uiXuiInit_s* init, uint32_t* handled) {
  const uint32_t id = static_cast<uint32_t>(self->sceneId);
  const uiXuiHandle handle = self->handle;
  uiXuiHandleManager_s* lists = self->system->handleManager;
  if (lists->lists[id] == nullptr) {
    uiXuiHandleList_s* list = static_cast<uiXuiHandleList_s*>(gl::glMemAlloc(sizeof(uiXuiHandleList_s)));
    gl::glMemGetAllocSize(list);
    if (list != nullptr) {
      list->list = nullptr;
      list->safeInsertList = nullptr;
      list->allocSize = 5;
      list->growSize = 10;
      list->safeDeleteList = nullptr;
      list->iterating = 0;
      list->binarySearch = 1;
      list->nextId = 0;
    }
    lists->lists[id] = list;
  }
  uint32_t slot = id << 16;
  uiXuiSystemHandleList_c__AddItem(lists->lists[id], handle, &slot);
  self->id = slot;
  const uiXuiSceneCreateInit_s* params = init->params;
  void* initValue = nullptr;
  if (params != nullptr) {
    self->childScene = params->parent;
    self->user = params->user;
    self->rendersToTexture = params->rendersToTexture;
    self->owner = params->owner;
    initValue = params->data;
  }
  self->active = 1;
  self->vtable->setOwner(self, self->owner);

  if (self->rendersToTexture != 0) {
    float width = 0.0f;
    float height = 0.0f;
    uiXuiElementGetBounds(self->handle, &width, &height);
    if (uiXuiScenesNotScaled() == 0 && self->scaled != 0) {
      ScaleScene(self, self->desc.shortScale != 0 && self->sceneId != 77);
    }
    uiSceneCreateRenderTexture(self, width, height);
  } else if (uiXuiScenesNotScaled() == 0) {
    if (self->scaled != 0) {
      ScaleScene(self, self->desc.shortScale != 0);
    }
    if (self->raised != 0) {
      ml::mlVec position;
      uiXuiElementGetPosition(self->handle, &position);
      position.y += kRaise;
      uiXuiElementSetPosition(self->handle, &position);
    }
  }

  // The tab scene's children, "Tab1" to "Tab<count>": their ids kept, each told this scene is its parent.
  const uint32_t count = CXuiTabScene__GetCount(&self->handle);
  if (count != 0) {
    uint32_t* children = static_cast<uint32_t*>(gl::glMemAlloc(count << 2));
    gl::glMemGetAllocSize(children);
    self->children = children;
    char16_t* text = uiTextBuffer();
    text[0] = 0;
    for (uint32_t index = 0; index < count; ++index) {
      const uint32_t number = index + 1;
      gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"Tab%u", number);
      uiXuiHandle tab = 0;
      uiXuiElementGetChildById(self->handle, text, &tab);
      uiXuiScene_s* child = XuiClass_Scene__GetObjectFromHandle(tab);
      self->children[index] = child->id;
      child->childScene = self->id;
    }
  }

  self->resultOk = self->vtable->onInit(self, initValue);
  uiXuiSystem_s* system = self->system;
  ++system->sceneCount;
  self->hasRenderTarget = 1;
  *handled = 1;
  return self->resultOk != 0 ? kXuiOk : kXuiFail;
}
DETIP_NATIVE(sub_822926F0, XuiClass_Scene___MeOnInit);

// CXuiElement::SetScale(element, scale): the element's scale set. Its result, or kXuiNoElement without an element.
int32_t CXuiElement__SetScale(const uiXuiHandle* element, const ml::mlVec* scale) {
  const uiXuiHandle object = ElementOfClass(*element, uiXuiElementClass());
  if (object == 0) {
    return kXuiNoElement;
  }
  return uiXuiElementSetScale(object, scale);
}
DETIP_NATIVE(sub_822906C8, CXuiElement__SetScale);

// XuiClass_Scene::dtor(this): its render textures released (after the graphics thread went idle) and its render
// texture flag cleared.
void XuiClass_Scene__dtor(uiXuiScene_s* self) {
  db::dbTexture_s* dbTexture = self->dbTexture;
  self->vtable = XuiClass_SceneGetFuncs();
  if (dbTexture == nullptr) {
    self->hasRenderTarget = 0;
    return;
  }
  app::appScene_s* sceneMain = self->system->scene;
  if (sceneMain != nullptr) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(sceneMain);
  }
  db::dbTextureReleaseDbTexture(self->dbTexture);
  const render::TextureId texture = self->d3dTexture;
  self->dbTexture = nullptr;
  render::Release(texture);
  self->d3dTexture = render::TextureId{};
  self->hasRenderTarget = 0;
}
DETIP_NATIVE(sub_82292668, XuiClass_Scene__dtor);

// XuiClass_Scene::_MeOnDestroy(this): the owner told (message 243), the scene's own destroy, its focus handle given
// back, its package told, the system's scene count dropped, its id removed from the handle list and its children's ids
// freed. S_OK.
int32_t XuiClass_Scene___MeOnDestroy(uiXuiScene_s* self) {
  if (self->owner != nullptr) {
    uiXuiSceneDestroyedMsg_s msg;
    obj::objMsgInit(reinterpret_cast<obj::objMsg_s*>(&msg), kMsgSceneDestroyed);
    msg.scene = self;
    obj::objInst_s* owner = self->owner;
    owner->func->message(owner, reinterpret_cast<obj::objMsg_s*>(&msg));
  }
  self->vtable->onDestroy(self);
  const uint32_t focusGiven = self->focusGiven;
  self->hasRenderTarget = 0;
  if (focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(self->system->focusManager, self->id);
    self->focusGiven = 0;
  }
  const uint32_t id = self->id;
  uiXuiSystem_s* system = self->system;
  uiXuiPackageManagerHandleSceneRemoved(uiXuiSceneDescGet(id >> 16)->package, nullptr, id);
  --system->sceneCount;
  uiXuiHandleManager_s* manager = self->system->handleManager;
  if (static_cast<int32_t>(self->id) != -1) {
    uiXuiHandleList_s* list = manager->lists[self->id >> 16];
    if (list != nullptr) {
      uiXuiSystemHandleList_c__RemoveItem(list, &self->id);
    }
  }
  uint32_t* children = self->children;
  self->active = 0;
  self->id = kNoId;
  // The original stores -1 as the owner; natively a pointer field cannot hold it, so the owner is cleared.
  self->owner = nullptr;
  if (children != nullptr) {
    gl::glMemFree(children);
    self->children = nullptr;
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82292A70, XuiClass_Scene___MeOnDestroy);

// XuiClass_Scene::_MeSetState(this, state): the scene's state set (its state change hears the new and old state), then
// every child scene of the tab scene set to it as well.
void XuiClass_Scene___MeSetState(uiXuiScene_s* self, int32_t state) {
  const int32_t old = self->state;
  self->state = state;
  self->vtable->onStateChange(self, static_cast<uint32_t>(state), static_cast<uint32_t>(old));
  const uint32_t count = CXuiTabScene__GetCount(&self->handle);
  for (uint32_t index = 0; index < count; ++index) {
    const uint32_t id = self->children[index];
    uiXuiHandleManager_s* manager = self->system->handleManager;
    uiXuiScene_s* child = nullptr;
    if (static_cast<int32_t>(id) != -1) {
      uiXuiHandleList_s* list = manager->lists[id >> 16];
      const uiXuiHandleNode_s* node = list != nullptr ? uiXuiSystemHandleList_c__meGetNode(list, id) : nullptr;
      const uiXuiHandle handle = node != nullptr ? node->object : 0u;
      if (handle != 0) {
        child = XuiClass_Scene__GetObjectFromHandle(handle);
      }
    }
    XuiClass_Scene___MeSetState(child, state);
  }
}
DETIP_NATIVE(sub_82292B98, XuiClass_Scene___MeSetState);

// XuiClass_Scene::_MeOnTransitionStart(this, data): a transition starts: in and back in set states 1 and 2 and tell the
// scene it opens; out and back out set states 3 and 4 and tell it it closes (going back when the action is 2). S_OK.
int32_t XuiClass_Scene___MeOnTransitionStart(uiXuiScene_s* self, const uiXuiTransition_s* data) {
  switch (data->type) {
    case kXuiTransitionTo:
      XuiClass_Scene___MeSetState(self, 1);
      self->vtable->onOpenStart(self);
      break;
    case kXuiTransitionBackTo:
      XuiClass_Scene___MeSetState(self, 2);
      self->vtable->onOpenStart(self);
      break;
    case kXuiTransitionFrom:
    case kXuiTransitionBackFrom:
      XuiClass_Scene___MeSetState(self, data->type == kXuiTransitionFrom ? 3 : 4);
      self->vtable->onCloseStart(self, data->action == 2 ? 1u : 0u);
      break;
    default:
      break;
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82292C60, XuiClass_Scene___MeOnTransitionStart);

// XuiClass_Scene::OnOpenShow(this): a scene that takes focus gets it once.
void XuiClass_Scene__OnOpenShow(uiXuiScene_s* self) {
  if (self->takesFocus != 0 && self->focusGiven == 0) {
    XuiFocusManager__GiveFocusTo(self->system->focusManager, self->id);
    self->focusGiven = 1;
  }
}
DETIP_NATIVE(sub_82292D50, XuiClass_Scene__OnOpenShow);

// XuiClass_Scene::_MeOnNotifyKeyUp(this, hObj, key, user): a key release the scene takes goes to its key up; 1 when it
// does not take it.
uint32_t XuiClass_Scene___MeOnNotifyKeyUp(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user) {
  if (self->vtable->canHandleButton(self, object, key, user) == 0) {
    return 1;
  }
  return self->vtable->onKeyUp(self, object, key, user);
}
DETIP_NATIVE(sub_82292DA8, XuiClass_Scene___MeOnNotifyKeyUp);

// XuiClass_Scene::_MeOnNotifyKeyCancel (name proposed)(this, hObj, key, user): a key state reset the scene takes goes
// to its handler; 1 when the scene does not take it.
uint32_t XuiClass_Scene___MeOnNotifyKeyCancel(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user) {
  if (self->vtable->canHandleButton(self, object, key, user) == 0) {
    return 1;
  }
  return self->vtable->onNotifyKeyCancel(self, object, key, user);
}
DETIP_NATIVE(sub_82292E10, XuiClass_Scene___MeOnNotifyKeyCancel);

// XuiClass_Scene::_MeOnControlNavigate(this, data, handled): navigation is refused while the scene is busy or not
// idle; otherwise the control's neighbour in the direction (which the scene may change) becomes the target, and the
// scene's own last focus when the target is one of its children. S_OK.
int32_t XuiClass_Scene___MeOnControlNavigate(uiXuiScene_s* self, uiXuiControlNavigate_s* data, uint32_t* handled) {
  if (self->navigateLocked != 0 && self->desc.busy != 0) {
    return kXuiOk;
  }
  if (self->state != 0) {
    data->refused = 1;
    *handled = 1;
    return kXuiOk;
  }
  const uiXuiHandle control = data->control;
  uiXuiHandle next = 0;
  if (control != 0) {
    next = uiXuiControlGetNavigation(control, data->direction, self->navigationA, self->navigationB);
  }
  data->target = next;
  const uiXuiHandle target = self->vtable->onControlNavigate(self, next, data->control);
  data->target = target;
  if (target == 0) {
    data->refused = 1;
    *handled = 1;
    return kXuiOk;
  }
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(target, &parent);
  if (parent == self->handle) {
    self->lastFocus = data->target;
  }
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_82292E78, XuiClass_Scene___MeOnControlNavigate);

// XuiClass_Scene::_MeGetLastFrameName(this, hObj): the name of the last named frame the object's timeline (or its
// visual's) passed, null without one.
const char16_t* XuiClass_Scene___MeGetLastFrameName([[maybe_unused]] uiXuiScene_s* self, uiXuiHandle object) {
  uiXuiHandle element = object;
  uiXuiTimeline_s* timeline = nullptr;
  if (CXuiElement__GetTimeline(&element, &timeline) < 0) {
    uiXuiHandle visual = 0;
    if (uiXuiControlGetVisual(element, &visual) < 0) {
      return nullptr;
    }
    if (CXuiElement__GetTimeline(&visual, &timeline) < 0) {
      return nullptr;
    }
  }
  const int32_t last = uiXuiTimelineGetLastNamedFrame(timeline);
  if (last < 0) {
    return nullptr;
  }
  return uiXuiTimelineGetNamedFrame(timeline, static_cast<uint32_t>(last))->name;
}
DETIP_NATIVE(sub_82292F58, XuiClass_Scene___MeGetLastFrameName);

// uiSceneCreateRenderTexture(scene, width, height): the scene's texture to be drawn into (docs/re/ui.md 8.1): its
// rectangle (its position, its size rounded to whole pixels) aligned out to 32 pixels on each side gives the size
// (+404, +408), an A8R8G8B8 render texture of one level (+396) and a game dbTexture over it (+392).
void uiSceneCreateRenderTexture(uiXuiScene_s* scene, float width, float height) {
  constexpr uint32_t kTextureFormat = 0x18280186;  // A8R8G8B8
  constexpr uint32_t kTextureTypeTexture = 3;
  constexpr int32_t kAlignMask = 31;
  ml::mlVec position;
  uiXuiElementGetPosition(scene->handle, &position);
  const int32_t wholeWidth = ml::fpu::ConvertToInt32TowardZero(width + 0.5f);
  const int32_t wholeHeight = ml::fpu::ConvertToInt32TowardZero(height + 0.5f);
  const int32_t left = ml::fpu::ConvertToInt32TowardZero(position.x) & ~kAlignMask;
  const int32_t top = ml::fpu::ConvertToInt32TowardZero(position.y) & ~kAlignMask;
  const int32_t right = (ml::fpu::ConvertToInt32TowardZero(position.x + static_cast<float>(wholeWidth)) + kAlignMask) & ~kAlignMask;
  const int32_t bottom = (ml::fpu::ConvertToInt32TowardZero(position.y + static_cast<float>(wholeHeight)) + kAlignMask) & ~kAlignMask;
  scene->textureWidth = static_cast<uint32_t>(right - left);
  scene->textureHeight = static_cast<uint32_t>(bottom - top);
  scene->d3dTexture = render::CreateGameTexture(scene->textureWidth, scene->textureHeight, 1, 1, 0, kTextureFormat, 0, kTextureTypeTexture);
  scene->dbTexture = db::dbTextureCreateDbTextureFromExistingD3DTexture(scene->d3dTexture, nullptr);
}
DETIP_NATIVE(sub_82293010, uiSceneCreateRenderTexture);

// XuiClass_Scene::NavigateToScene(this, id): the scene navigates forward to scene `id`. Whether it succeeded.
uint32_t XuiClass_Scene__NavigateToScene(uiXuiScene_s* self, uint32_t id) {
  const uiXuiHandle next = HandleOfId(self, id);
  XuiClass_Scene__GetObjectFromHandle(next);
  return Succeeded(uiXuiSceneNavigateForward(self->handle, 0, next, kNavigateUser));
}
DETIP_NATIVE(sub_82293158, XuiClass_Scene__NavigateToScene);

// XuiClass_Scene::NavigateBackToScene(this, id): the scene goes back to scene `id` (made its back scene first); a
// scene without a valid one closes. Whether it succeeded (1 when it closed).
uint32_t XuiClass_Scene__NavigateBackToScene(uiXuiScene_s* self, uint32_t id) {
  const uiXuiHandle back = HandleOfId(self, id);
  if (uiXuiHandleIsValid(back) == 0) {
    XuiClass_Scene__Close(self);
    return 1;
  }
  XuiClass_Scene__GetObjectFromHandle(back);
  XuiSceneSetBackScene(self->handle, back);
  const uiXuiHandle current = XuiSceneGetBackScene(self->handle);
  if (current == 0) {
    return Succeeded(1);
  }
  return Succeeded(uiXuiSceneNavigateBack(self->handle, current, kNavigateUser));
}
DETIP_NATIVE(sub_822931D0, XuiClass_Scene__NavigateBackToScene);

// XuiClass_Scene::Close(this): its nested scene closed, then a scene in a transition out (3, 4) is left alone, a closed
// scene (5) is destroyed, and any other plays back out of its transition. Whether it succeeded.
uint32_t XuiClass_Scene__Close(uiXuiScene_s* self) {
  XuiClass_Scene___MeCloseFromHandle(self);
  const int32_t state = self->state;
  if (state == 3 || state == 4) {
    return Succeeded(0);
  }
  if (state == 5) {
    const uiXuiHandle scene = HandleOfId(self, self->id);
    if (scene == 0) {
      return Succeeded(1);
    }
    uiXuiSceneInterruptTransitions(scene);
    uiXuiDestroyObject(scene);
    return Succeeded(0);
  }
  uiXuiSceneInterruptTransitions(self->handle);
  return Succeeded(uiXuiScenePlayBackFromTransition(self->handle));
}
DETIP_NATIVE(sub_82293290, XuiClass_Scene__Close);

// XuiClass_Scene::CloseImmediately(this, fromHandle): its nested scene closed (or forgotten), then the scene's object
// destroyed at once.
void XuiClass_Scene__CloseImmediately(uiXuiScene_s* self, uint32_t fromHandle) {
  if (fromHandle != 0) {
    XuiClass_Scene___MeCloseFromHandle(self);
  } else {
    self->childScene = kNoId;
  }
  const uiXuiHandle scene = HandleOfId(self, self->id);
  if (scene != 0) {
    uiXuiSceneInterruptTransitions(scene);
    uiXuiDestroyObject(scene);
  }
}
DETIP_NATIVE(sub_82293350, XuiClass_Scene__CloseImmediately);

// XuiClass_Scene::_MeCloseFromHandle(this): the nested scene (a real scene id) closed immediately; the scene then has
// none.
void XuiClass_Scene___MeCloseFromHandle(uiXuiScene_s* self) {
  const uint32_t id = self->childScene;
  if (!IsSceneId(id)) {
    return;
  }
  const uiXuiHandle child = HandleOfId(self, id);
  if (uiXuiHandleIsValid(child) != 0) {
    XuiClass_Scene__CloseImmediately(XuiClass_Scene__GetObjectFromHandle(child), 1);
  }
  self->childScene = kNoId;
}
DETIP_NATIVE(sub_822933B8, XuiClass_Scene___MeCloseFromHandle);

// XuiClass_Scene::Show(this): the scene plays to its transition. Whether it succeeded.
uint32_t XuiClass_Scene__Show(uiXuiScene_s* self) {
  uiXuiSceneInterruptTransitions(self->handle);
  return Succeeded(uiXuiScenePlayToTransition(self->handle));
}
DETIP_NATIVE(sub_82293458, XuiClass_Scene__Show);

// XuiClass_Scene::Hide(this): the scene plays from its transition. Whether it succeeded.
uint32_t XuiClass_Scene__Hide(uiXuiScene_s* self) {
  uiXuiSceneInterruptTransitions(self->handle);
  return Succeeded(uiXuiScenePlayFromTransition(self->handle));
}
DETIP_NATIVE(sub_822934A0, XuiClass_Scene__Hide);

// XuiClass_Scene::_MeNestSceneInHolder(this, holder, sceneId, navigate, out, user, owner, data): a scene made (its id
// into out) and added to the holder (the scene itself without one); with navigate it becomes the root's first scene
// for the user. The create block's system is filled in by CreateScene.
void XuiClass_Scene___MeNestSceneInHolder(uiXuiScene_s* self, const uiXuiHandle* holder, uint32_t sceneId, uint32_t navigate, uint32_t* out, uint32_t user, obj::objInst_s* owner, void* data) {
  uiXuiSceneCreateInit_s params;
  const uint8_t userByte = static_cast<uint8_t>(user);
  params.data = data;
  params.owner = owner;
  params.rendersToTexture = 0;
  params.user = userByte;
  params.parent = self->childScene;
  uiXuiHandle scene = 0;
  const uint32_t id = XuiSystem_c__CreateScene(self->system, sceneId, &scene, &params, 0, 0);
  *out = id;
  if (static_cast<int32_t>(id) == -1) {
    return;
  }
  CXuiElement__AddChild(holder != nullptr ? holder : &self->handle, scene);
  if (navigate != 0) {
    uiXuiSceneNavigateFirst(self->system->root, scene, userByte);
  }
}
DETIP_NATIVE(sub_822934F0, XuiClass_Scene___MeNestSceneInHolder);

// XuiClass_Scene::_MeNestScene(this, holderId, sceneId, navigate, out, user, owner, data): the scene nested in the
// child called `holderId` (in the scene itself when none is named).
void XuiClass_Scene___MeNestScene(uiXuiScene_s* self, const char16_t* holderId, uint32_t sceneId, uint32_t navigate, uint32_t* out, uint32_t user, obj::objInst_s* owner, void* data) {
  uiXuiHandle holder = 0;
  const uiXuiHandle* holderArgument = nullptr;
  if (holderId != nullptr && holderId[0] != 0) {
    uiXuiElementGetChildById(self->handle, holderId, &holder);
    holderArgument = &holder;
  }
  XuiClass_Scene___MeNestSceneInHolder(self, holderArgument, sceneId, navigate, out, user, owner, data);
}
DETIP_NATIVE(sub_82293598, XuiClass_Scene___MeNestScene);

// XuiClass_Scene::_MePlayNamedFrames(this, hObj, start, end, loop): the object's timeline (none for a handle that is
// not an element) set to play from the frame named `start` to the one named `end`, every one of its tracks as well. A
// frame that is not found reads as frame 0, as the guest's read of address 0 did; without a timeline the guest wrote
// to address 0, which the UI ignores.
void XuiClass_Scene___MePlayNamedFrames([[maybe_unused]] uiXuiScene_s* self, uiXuiHandle object, const char16_t* start, const char16_t* end, uint32_t loop) {
  uiXuiTimeline_s* timeline = nullptr;
  const uiXuiHandle element = ElementOfClass(object, uiXuiElementClass());
  if (element != 0) {
    timeline = uiXuiElementGetTimeline(element);
  }
  const uiXuiNamedFrame_s* startFrame = XUITimeline__FindNamedFrame(timeline, start);
  const uiXuiNamedFrame_s* endFrame = XUITimeline__FindNamedFrame(timeline, end);
  const uint32_t from = startFrame != nullptr ? startFrame->time : 0u;
  const uint32_t to = endFrame != nullptr ? endFrame->time : 0u;
  uiXuiTimelinePlayRange(timeline, from, to, loop);
}
DETIP_NATIVE(sub_82293800, XuiClass_Scene___MePlayNamedFrames);

// XuiClass_Scene::_MeSetProperty(this, hObj, name, value): the object's property `name` set from the string value
// (read as a string over its current value).
void XuiClass_Scene___MeSetProperty([[maybe_unused]] uiXuiScene_s* self, uiXuiHandle object, const char16_t* name, const char16_t* value) {
  uiXuiPropValue_s propValue{};
  uint32_t id = 0;
  uiXuiObjectGetPropertyId(object, name, &id);
  const uint32_t propertyId = id;
  uiXuiObjectGetProperty(object, propertyId, 0, &propValue);
  uiXuiPropValueFromString(value, kXuiPropTypeString, &propValue);
  uiXuiObjectSetProperty(object, propertyId, 0, &propValue);
  uiXuiPropValueClear(&propValue);
}
DETIP_NATIVE(sub_82293928, XuiClass_Scene___MeSetProperty);

// XuiClass_Scene::_MeCanHandleButton(this, hObj, key, user): whether an idle, active (or input wanting) scene takes a
// button of the user (any user for a scene of user 255).
uint32_t XuiClass_Scene___MeCanHandleButton(uiXuiScene_s* self, [[maybe_unused]] uiXuiHandle object, [[maybe_unused]] uint32_t key, uint32_t user) {
  if (self->active == 0 && self->wantsInput == 0) {
    return 0;
  }
  if (self->state != 0) {
    return 0;
  }
  const uint32_t sceneUser = self->user;
  if (sceneUser == 255) {
    return 1;
  }
  return user == sceneUser ? 1u : 0u;
}
DETIP_NATIVE(sub_822939A8, XuiClass_Scene___MeCanHandleButton);

// XuiClass_MessageBox::OnInit(this): the box opens. Answers 1.
uint32_t XuiClass_MessageBox__OnInit(uiXuiScene_s* self, [[maybe_unused]] void* initValue) {
  self->vtable->onOpenStart(self);
  return 1;
}
DETIP_NATIVE(sub_822939F8, XuiClass_MessageBox__OnInit);

// XuiClass_MessageBox::OnDestroy(this): the box closes, going back.
void XuiClass_MessageBox__OnDestroy(uiXuiScene_s* self) {
  self->vtable->onCloseStart(self, 1);
}
DETIP_NATIVE(sub_82293A28, XuiClass_MessageBox__OnDestroy);

// XUITimeline::FindNamedFrame(timeline, name): the named frame called `name`, null when there is none.
const uiXuiNamedFrame_s* XUITimeline__FindNamedFrame(const uiXuiTimeline_s* timeline, const char16_t* name) {
  for (uint32_t index = 0; index < uiXuiTimelineGetNamedFrameCount(timeline); ++index) {
    const uiXuiNamedFrame_s* frame = uiXuiTimelineGetNamedFrame(timeline, index);
    if (libcmt::wcscmp(name, frame->name) == 0) {
      return frame;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82294018, XUITimeline__FindNamedFrame);

// uiBuildRenderMessage(msg, data, device): a render message with its 20 bytes of data: the device, -1, 1 and two
// zeros.
void uiBuildRenderMessage(uiXuiMessage_s* msg, uiXuiRenderData_s* data, uiXuiRenderDc_s* device) {
  uiXuiMessageInit(msg, kXmRender);
  uiXuiMessageExtra(msg, data, sizeof(uiXuiRenderData_s));
  data->dc = device;
  data->unknown_0C = 0;
  data->colourFactor = 0xFFFFFFFFu;
  data->blendMode = 1;
  data->unknown_10 = 0;
}
DETIP_NATIVE(sub_82294090, uiBuildRenderMessage);

// CXuiElement::AddChild(element, child): the child added to the element. Its result, or kXuiNoElement without an
// element.
int32_t CXuiElement__AddChild(const uiXuiHandle* element, uiXuiHandle child) {
  const uiXuiHandle object = ElementOfClass(*element, uiXuiElementClass());
  if (object == 0) {
    return kXuiNoElement;
  }
  return uiXuiElementAddChild(object, child);
}
DETIP_NATIVE(sub_82294100, CXuiElement__AddChild);

// XuiSceneSetBackScene(hScene, hBack): an XM_SET_BACKSCENE sent to the scene. The data's second word.
uint32_t XuiSceneSetBackScene(uiXuiHandle scene, uiXuiHandle back) {
  uiXuiMessage_s msg;
  uint32_t data[2];
  XuiMessageSetBackScene(&msg, data, back);
  uiXuiSendMessage(scene, &msg);
  return data[1];
}
DETIP_NATIVE(sub_82294190, XuiSceneSetBackScene);

// XuiMessageSetBackScene(msg, data, hBack): an XM_SET_BACKSCENE message with its 8 bytes of data.
void XuiMessageSetBackScene(uiXuiMessage_s* msg, uint32_t* data, uiXuiHandle back) {
  uiXuiMessageInit(msg, kXmSetBackScene);
  uiXuiMessageExtra(msg, data, 8);
  data[0] = back;
}
DETIP_NATIVE(sub_822941D8, XuiMessageSetBackScene);

// XuiSceneGetBackScene(hScene): the scene's back scene, through an XM_GET_BACKSCENE.
uiXuiHandle XuiSceneGetBackScene(uiXuiHandle scene) {
  uiXuiMessage_s msg;
  uint32_t data = 0;
  XuiMessageGetBackScene(&msg, &data);
  uiXuiSendMessage(scene, &msg);
  return data;
}
DETIP_NATIVE(sub_82294228, XuiSceneGetBackScene);

// XuiMessageGetBackScene(msg, data): an XM_GET_BACKSCENE message with its 4 bytes of data.
void XuiMessageGetBackScene(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmGetBackScene);
  uiXuiMessageExtra(msg, data, 4);
}
DETIP_NATIVE(sub_82294270, XuiMessageGetBackScene);

// CXuiElement::GetTimeline(element, timeline): the element's timeline into timeline (cleared first). S_OK, or
// kXuiNoElement without an element.
int32_t CXuiElement__GetTimeline(const uiXuiHandle* element, uiXuiTimeline_s** timeline) {
  const uiXuiHandle handle = *element;
  *timeline = nullptr;
  const uiXuiHandle object = ElementOfClass(handle, uiXuiElementClass());
  if (object == 0) {
    return kXuiNoElement;
  }
  *timeline = uiXuiElementGetTimeline(object);
  return kXuiOk;
}
DETIP_NATIVE(sub_822942A8, CXuiElement__GetTimeline);

// CXuiTabScene::GetCount(element): the tab scene's child count, 0 when the element is not a tab scene.
uint32_t CXuiTabScene__GetCount(const uiXuiHandle* element) {
  const uiXuiHandle object = ElementOfClass(*element, uiXuiTabSceneClass());
  if (object == 0) {
    return 0;
  }
  return uiXuiTabSceneGetCount(object);
}
DETIP_NATIVE(sub_82294340, CXuiTabScene__GetCount);

// XuiClass_Scene::scalar_deleting_dtor(this, flags): the scene destroyed, and freed when bit 0 of flags is set.
// Returns this.
uiXuiScene_s* XuiClass_Scene__scalar_deleting_dtor(uiXuiScene_s* self, uint32_t flags) {
  XuiClass_Scene__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82295670, XuiClass_Scene__scalar_deleting_dtor);

// XuiClass_Scene::OnClosing(this): a scene that has taken focus gives it back.
void XuiClass_Scene__OnClosing(uiXuiScene_s* self, [[maybe_unused]] uint32_t back) {
  if (self->takesFocus != 0 && self->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(self->system->focusManager, self->id);
    self->focusGiven = 0;
  }
}
DETIP_NATIVE(sub_82622C90, XuiClass_Scene__OnClosing);

// XuiClass_Scene::OnControlNavigate(this, target, control): the target unchanged.
uiXuiHandle XuiClass_Scene__OnControlNavigate([[maybe_unused]] uiXuiScene_s* self, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) {
  return target;
}
DETIP_NATIVE(sub_826417B8, XuiClass_Scene__OnControlNavigate);

namespace {

constexpr uint32_t kKeyNone = 22592;       // the key passed for a notification without one
constexpr int32_t kGameMsgPress = 159;     // the game messages a scene that takes no input still gets
constexpr int32_t kGameMsgRelease = 160;

}  // namespace

// XuiClass_Scene::DispatchMessageMap(this, msg): the scene's message map: init, destroy and transitions to their
// handlers, render and notifications to the scene's handlers (pressed buttons only from scenes that are idle and not
// themselves buttons), a resize remakes the render texture, focus questions answered, the game's tick and messages
// passed on. Returns 0, or the handler's result for init, destroy, transition start and navigation.
int32_t XuiClass_Scene__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiScene_s* self = static_cast<uiXuiScene_s*>(instance);
  const uint32_t id = msg->id;
  uint32_t* handled = &msg->handled;
  switch (id) {
    case kXmInit:
      return XuiClass_Scene___MeOnInit(self, static_cast<const uiXuiInit_s*>(msg->data.get()), handled);
    case kXmDestroy:
      return XuiClass_Scene___MeOnDestroy(self);
    case kXmTransitionStart:
      return XuiClass_Scene___MeOnTransitionStart(self, static_cast<const uiXuiTransition_s*>(msg->data.get()));
    case kXmControlNavigate:
      return XuiClass_Scene___MeOnControlNavigate(self, static_cast<uiXuiControlNavigate_s*>(msg->data.get()), handled);
    case kXmTransitionEnd: {
      // The ins end an opening transition (state 0, opened), the outs a closing one (state 5, closed).
      const uint32_t kind = static_cast<const uiXuiTransition_s*>(msg->data.get())->type - 1;
      if (kind > 3) {
        return 0;
      }
      const bool closing = (kind & 1) != 0;
      XuiClass_Scene___MeSetState(self, closing ? 5 : 0);
      if (closing) {
        self->vtable->onClosed(self);
      } else {
        self->vtable->onOpened(self);
      }
      return 0;
    }
    case kXmRender: {
      if ((self->active == 0 && self->wantsInput == 0) || self->skipRender != 0) {
        break;
      }
      if (self->state == 5) {
        *handled = 1;
      }
      self->vtable->onRender(self);
      if (*handled != 0) {
        return 0;
      }
      *handled = self->vtable->wantsRender(self) == 0 ? 1u : 0u;
      return 0;
    }
    case kXmNotify: {
      const uiXuiNotify_s* data = static_cast<const uiXuiNotify_s*>(msg->data.get());
      const uint32_t kind = data->action;
      if (kind != kXuiNotifyPress && kind != kXuiNotifyKeyUp) {
        return 0;
      }
      uint32_t* keyUpData = kind == kXuiNotifyKeyUp ? static_cast<uint32_t*>(data->extra.get()) : nullptr;
      const uiXuiHandle source = data->source;
      bool fromButton = self->state != 0;
      if (!fromButton) {
        XuiClass_Button_c___MeEnsureXuiClass_Button_c();
        fromButton = XuiClass_Button_cClass() == uiXuiGetObjectClass(source);
      }
      if (fromButton) {
        if (kind == kXuiNotifyPress) {
          break;
        }
        keyUpData[1] = 1;
        *handled = 1;
        return 0;
      }
      if (kind == kXuiNotifyPress) {
        *handled = self->vtable->onNotifyPress(self, source, kKeyNone, self->user);
      } else {
        *handled = self->vtable->onNotifyKeyUp(self, source, kKeyNone, self->user);
      }
      return 0;
    }
    case kXmSize: {
      const uiXuiSize_s* size = static_cast<const uiXuiSize_s*>(msg->data.get());
      if (self->dbTexture == nullptr) {
        return 0;
      }
      if (!(size->width > size->oldWidth) && !(size->height > size->oldHeight)) {
        return 0;
      }
      scene::sceneMainPinataStallUntilGraphicsThreadIdle(self->system->scene);
      db::dbTextureReleaseDbTexture(self->dbTexture);
      const render::TextureId texture = self->d3dTexture;
      self->dbTexture = nullptr;
      render::Release(texture);
      self->d3dTexture = render::TextureId{};
      uiSceneCreateRenderTexture(self, size->width, size->height);
      return 0;
    }
    case kXmGetFocusable: {
      uint32_t* out = static_cast<uint32_t*>(msg->data.get());
      *out = 0;
      if (self->takesFocus != 0) {
        *out = XuiFocusManager__CanGetFocus(self->system->focusManager, self->id);
      }
      break;
    }
    case kXmSetFocus:
      *handled = self->vtable->onSetFocus(self, *static_cast<const uint32_t*>(msg->data.get()));
      return 0;
    case kXmKillFocus:
      *handled = self->vtable->onKillFocus(self, *static_cast<const uint32_t*>(msg->data.get()));
      return 0;
    case kXmKeyRepeat:
      *handled = self->vtable->onKeyRepeat(self, *static_cast<const uint32_t*>(msg->data.get()));
      return 0;
    case kXmNamedFrameEnd:
    case kXmNamedFrameStart: {
      const char16_t* name = XuiClass_Scene___MeGetLastFrameName(self, *static_cast<const uiXuiHandle*>(msg->data.get()));
      if (name != nullptr) {
        if (id == kXmNamedFrameEnd) {
          *handled = self->vtable->onNamedFrameEnd(self, name);
        } else {
          *handled = self->vtable->onNamedFrameStart(self, name);
        }
      }
      return 0;
    }
    case kXuiGameTick: {
      // The scene ticks with the frame's seconds unless it is idle without input or busy for a message that asks
      // so; navigation stays locked while it does not.
      const uiXuiGameMessage_s* game = reinterpret_cast<const uiXuiGameMessage_s*>(msg);
      const bool idle = self->active == 0 && self->wantsInput == 0;
      if (idle || (game->active != 0 && self->desc.busy != 0)) {
        self->navigateLocked = 1;
        *handled = 1;
        return 0;
      }
      self->navigateLocked = 0;
      self->vtable->onTick(self, app::appGetDeltaTick());
      *handled = 1;
      return 0;
    }
    case kXuiGameKeyUp:
    case kXuiGameKeyDown:
      return 0;
    case kXuiGameMessage: {
      // A scene that is idle and takes no input only gets the press and release messages.
      const uiXuiGameMessage_s* game = reinterpret_cast<const uiXuiGameMessage_s*>(msg);
      if (self->active == 0 && self->unknown_014 == 0 && self->wantsInput == 0) {
        const int32_t gameMsg = static_cast<int32_t>(game->gameMsg->id);
        if (gameMsg < kGameMsgPress || gameMsg > kGameMsgRelease) {
          return 0;
        }
      }
      self->vtable->gameMessageHandler(self, game->gameMsg);
      *handled = 1;
      return 0;
    }
    default:
      return 0;
  }
  *handled = 1;
  return 0;
}
DETIP_NATIVE(sub_82293A40, XuiClass_Scene__DispatchMessageMap);

// TagEditor_MainMenu::SetRandomColour(this): the tag being edited gets a random colour: marked changed (its flag
// cleared) and its six colour bytes each picked at random below the colour count, in the original's order.
void TagEditor_MainMenu__SetRandomColour(uiXuiScene_s* self) {
  uiTagEditorTag_s* tag = TagEditor_MainMenuGetTag(self);
  tag->changed = 1;
  tag = TagEditor_MainMenuGetTag(self);
  tag->flags = static_cast<uint8_t>(tag->flags & 0xFE);
  uint8_t* const colours[] = {&tag->colourA0, &tag->colourB0, &tag->colourC0, &tag->colourA1, &tag->colourB1, &tag->colourC1};
  for (uint8_t* colour : colours) {
    uint32_t* seed = ml::mlRndGetGlobalPtr();
    const int32_t count = TagEditor_MainMenuGetColourCount(self);
    const float unit = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
    const float range = static_cast<float>(count);
    *colour = static_cast<uint8_t>(ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * range)));
  }
}
DETIP_NATIVE(sub_826414E8, TagEditor_MainMenu__SetRandomColour);

}  // namespace detip::native::ui
