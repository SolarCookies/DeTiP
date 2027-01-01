// ui_xui_system, native: the game's xui system (XuiSystem_c over CXuiModule): its handle and focus managers, the scene
// descriptors' assets, the skin, fonts and textures, scene creation, the walks over its scenes and the module's frame.
//
// CXuiModule's render dc, its renderer and the XUI runtime are the UI service's (ui_xui_pending.h); the module's
// performance counter is the platform clock (nanoseconds, so the frequency it keeps is kTicksPerSecond).

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cutscene/cutscene_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_types.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_system_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"
#include "ml/ml_fpu.h"
#include "platform/platform_time.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kNameSize = 260;          // the frames' name and url buffers
constexpr uint32_t kUrlSize = 259;           // what the url and file printfs are given
constexpr uint32_t kClearColour = 0xFF000000u;
constexpr float kTypefaceBaselineAdjust = 0.06f;  // 0x82161880
constexpr double kMilliseconds = 1000.0;     // 0x82161218

constexpr uint32_t kSceneRemoteCameraCutscene = 33;  // IngameRemoteCameraCutscene's scene id
constexpr uint32_t kShowController = 158;            // the show's scene controller
constexpr int32_t kAppSceneIdJournal = 18;           // the app scene of the journal

constexpr char16_t kDbTexture[] = u"dbtexture://";   // 0x82129910
constexpr char16_t kHexDigits[] = u"0123456789ABCDEF";

// The texture a url names when it has no "aid" (the last package one was found in, kXuiPackageCount for none,
// 0x82BF7950) and the no texture warning texture, opened on first use (0x83E9CDE0).
int32_t g_lastTexturePackage = static_cast<int32_t>(kXuiPackageCount);
void* g_noTexture = nullptr;

// IngameRemoteCameraCutscene's class and its base class, looked up by name once (0x83D215E8 and 0x83D215E4).
uiXuiClass_s* g_remoteCameraCutsceneClass = nullptr;
uiXuiClass_s* g_remoteCameraCutsceneBaseClass = nullptr;

// Whether a class is the scene class or derives from it (the class chain stage 1 walks inline).
bool IsSceneClass(const uiXuiClass_s* xuiClass, const uiXuiClass_s* sceneClass) {
  if (xuiClass == sceneClass) {
    return true;
  }
  while (xuiClass != nullptr) {
    const uiXuiClass_s* base = uiXuiClassGetBase(xuiClass);
    if (base == sceneClass) {
      return true;
    }
    xuiClass = base;
  }
  return false;
}

// The handle of the first node of a handle list's node list, -1 when it has none (or there is no list).
uint32_t FirstHandle(const uiXuiHandleList_s* list) {
  if (list == nullptr) {
    return kNoHandle;
  }
  const ds::dsList_s* nodes = list->list;
  if (nodes == nullptr || nodes->top == nodes->base) {
    return kNoHandle;
  }
  const uiXuiHandleNode_s* first = reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get());
  return first != nullptr ? first->handle : kNoHandle;
}

// The handle of a handle list's first node when the list has nodes, -1 otherwise.
uint32_t FirstHandleOfNodes(const uiXuiHandleList_s* list) {
  const ds::dsList_s* nodes = list->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return kNoHandle;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle;
}

// A node a handle list walk may act on: its element valid and the node not removed during the walk.
bool NodeIsLive(const uiXuiHandleNode_s* node) {
  return uiXuiHandleIsValid(node->object) != 0 && node->removed == 0;
}

// The scene of the first of the app's scene units with an app scene id, null when none has it (the loop stage 1
// inlines).
app::appScene_s* SceneOfAppId(int32_t id) {
  app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (const app::appSceneUnit_s& unit : workspace->scenes) {
    if (unit.id == id) {
      return unit.scene;
    }
  }
  return nullptr;
}

// The do nothing slots of XuiSystem_c's vtable (nullsub_1 and ReturnOne).
void NullSystem(uiXuiSystem_s*) {}
void ReturnOneButtonPress(uiXuiSystem_s*, const void*) {}

// The slots whose native types differ from the functions the guest puts there: the frame step given the milliseconds
// answers XuiAnimRun's result, which the slot drops; the frame takes no seconds and answers nothing.
void RunFrameMillisecondsSlot(uiXuiSystem_s* self, float milliseconds) {
  CXuiModule__RunFrameSeconds(self, milliseconds);
}

int32_t RunFrameSlot(uiXuiSystem_s* self, [[maybe_unused]] float seconds) {
  CXuiModule__RunFrame(self);
  return kXuiOk;
}

// The pre render and render steps: the dc begun (black, the flag given), the message built and sent to the root, the
// dc ended. S_OK, E_INVALIDARG without a dc, or the dc's error.
using BuildMessageFunc = void (*)(uiXuiMessage_s* msg, uiXuiRenderData_s* data, uiXuiRenderDc_s* dc);
int32_t BeginSendEnd(uiXuiSystem_s* self, uint32_t preRender, BuildMessageFunc build) {
  uiXuiRenderDc_s* dc = self->dc;
  if (dc == nullptr) {
    return kXuiInvalidArg;
  }
  const int32_t result = uiXuiRenderBeginDraw(dc, kClearColour, preRender);
  if (result < 0) {
    return result;
  }
  uiXuiMessage_s msg = {};
  uiXuiRenderData_s data = {};
  build(&msg, &data, self->dc);
  uiXuiSendMessage(self->root, &msg);
  if (self->dc != nullptr) {
    uiXuiRenderEndDraw(self->dc);
  }
  return kXuiOk;
}

}  // namespace

const uiXuiSystemFuncs_s* XuiSystem_cGetFuncs() {
  static const uiXuiSystemFuncs_s* const table = [] {
    uiXuiSystemFuncs_s* funcs = New<uiXuiSystemFuncs_s>();
    funcs->deletingDestructor = XuiSystem_c__scalar_deleting_dtor;
    funcs->uninit = CXuiModule__Uninit;
    funcs->runFrame = RunFrameMillisecondsSlot;
    funcs->runFrameSeconds = RunFrameSlot;
    funcs->processInput = CXuiModule__ProcessInput;
    funcs->render = CXuiModule__Render;
    funcs->preRender = CXuiModule__PreRender;
    funcs->registerXuiClasses = XuiSystem_c__RegisterXuiClasses;
    funcs->unregisterXuiClasses = XuiSystem_c__UnregisterXuiClasses;
    funcs->createMainCanvas = CXuiModule__CreateMainCanvas;
    // registerProjectClasses and unregisterProjectClasses are pure (_purecall): left null.
    funcs->onGameButtonPress = ReturnOneButtonPress;
    funcs->onInit = NullSystem;
    funcs->onTick = NullSystem;
    funcs->onKill = NullSystem;
    return funcs;
  }();
  return table;
}

const uiXuiSystemFuncs_s* CXuiModuleGetFuncs() {
  static const uiXuiSystemFuncs_s* const table = [] {
    uiXuiSystemFuncs_s* funcs = New<uiXuiSystemFuncs_s>();
    funcs->deletingDestructor = CXuiModule__scalar_deleting_dtor;
    funcs->uninit = CXuiModule__Uninit;
    funcs->runFrame = RunFrameMillisecondsSlot;
    funcs->runFrameSeconds = RunFrameSlot;
    funcs->processInput = CXuiModule__ProcessInput;
    funcs->render = CXuiModule__Render;
    funcs->preRender = CXuiModule__PreRender;
    // registerXuiClasses and unregisterXuiClasses are pure (_purecall): left null. The module's vtable ends after
    // createMainCanvas.
    funcs->createMainCanvas = CXuiModule__CreateMainCanvas;
    return funcs;
  }();
  return table;
}

// XuiSystem_c::GetInstance(manager, handle): the scene object of a handle, null for -1 or a handle without one.
uiXuiScene_s* XuiSystem_c__GetInstance(uiXuiHandleManager_s* manager, uint32_t handle) {
  if (handle == kNoHandle) {
    return nullptr;
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(manager, handle);
  if (object == 0) {
    return nullptr;
  }
  return XuiClass_Scene__GetObjectFromHandle(object);
}
DETIP_NATIVE(sub_82297D28, XuiSystem_c__GetInstance);

// meDestroyScenesInList(manager, list) (name proposed): the objects of a handle list destroyed (transitions interrupted
// first), always its first handle again, until the list is empty or its first handle stays the same. The objects are
// looked up in the ui system's xui system's handle manager, as the original does. (Stage 1 reads a list that went
// away during the loop through guest address 0; natively that ends the loop.)
void meDestroyScenesInList(uiXuiHandleManager_s* manager, uint32_t list) {
  if (manager->lists[list] == nullptr) {
    return;
  }
  uint32_t handle = FirstHandle(manager->lists[list]);
  if (handle == kNoHandle) {
    return;
  }
  do {
    const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiDestroyObject(object);
    }
    const uint32_t next = FirstHandle(manager->lists[list]);
    if (next == handle) {
      return;
    }
    handle = next;
  } while (handle != kNoHandle);
}
DETIP_NATIVE(sub_82297D90, meDestroyScenesInList);

// XuiSystem_c::XuiSystem_c(this): the module's clock read, the handle manager (cleared) and the focus manager (a focus
// stack of 10) made, two lists of 5 and the rest cleared. Returns this.
uiXuiSystem_s* XuiSystem_c__XuiSystem_c(uiXuiSystem_s* self) {
  self->vtable = CXuiModuleGetFuncs();
  self->frequency = platform::kTicksPerSecond;
  self->lastCounter = platform::GameNow();
  self->root = 0;
  self->dc = nullptr;
  self->vtable = XuiSystem_cGetFuncs();
  self->initialised = 0;
  self->ownsRender = 1;
  self->unknown_18 = 0;
  self->skinLoaded = 0;
  self->fontRegistered = 0;
  self->unknown_38 = 0;
  uiXuiHandleManager_s* handleManager = static_cast<uiXuiHandleManager_s*>(gl::glMemAlloc(sizeof(uiXuiHandleManager_s)));
  gl::glMemGetAllocSize(handleManager);
  if (handleManager != nullptr) {
    gl::glMemClear1(handleManager, 0, sizeof(uiXuiHandleManager_s));
  }
  self->handleManager = handleManager;
  uiXuiFocusManager_s* focusManager = static_cast<uiXuiFocusManager_s*>(gl::glMemAlloc(sizeof(uiXuiFocusManager_s)));
  gl::glMemGetAllocSize(focusManager);
  if (focusManager != nullptr) {
    focusManager->xuiSystem = self;
    focusManager->modalMode = 0;
    focusManager->numModal = 0;
    focusManager->focusChangeCallback = nullptr;
    focusManager->focusChangeContext = nullptr;
    focusManager->lastFocusHandle = kNoHandle;
    focusManager->pausedSceneTimer = 0;
    focusManager->numPauseSceneTimer = 0;
    focusManager->blurEffect = nullptr;
    focusManager->focusStack = ds::dsListAllocX(sizeof(uint32_t), 10);
  }
  self->focusManager = focusManager;
  self->unknown_44 = ds::dsListAllocX(4, 5);
  self->unknown_48 = ds::dsListAllocX(4, 5);
  self->sceneCount = 0;
  self->skinPending = 1;
  self->unknown_5C = kNoHandle;
  self->unknown_60 = kNoHandle;
  self->unknown_6C = 0.0f;
  self->scene = nullptr;
  self->frameSeconds = 0.0f;
  self->unknown_68 = 0;
  self->unknown_74 = 0;
  return self;
}
DETIP_NATIVE(sub_82298160, XuiSystem_c__XuiSystem_c);

// XuiSystem_c::scalar_deleting_dtor(this, flags): destroyed, freed when bit 0 of flags is set. Returns this.
uiXuiSystem_s* XuiSystem_c__scalar_deleting_dtor(uiXuiSystem_s* self, uint32_t flags) {
  XuiSystem_c__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_822982B8, XuiSystem_c__scalar_deleting_dtor);

// XuiSystem_c::~XuiSystem_c(this): every handle list's objects destroyed, the two lists freed, each handle list
// destroyed and freed and the handle manager freed (its pointer left), the focus manager's stack and itself freed, two
// fields cleared and every package purged whole.
void XuiSystem_c__dtor(uiXuiSystem_s* self) {
  uiXuiHandleManager_s* first = self->handleManager;
  self->vtable = XuiSystem_cGetFuncs();
  for (uint32_t list = 0; list < kXuiSceneCount; ++list) {
    meDestroyScenesInList(first, list);
  }
  gl::glMemFree(self->unknown_44);
  self->unknown_44 = nullptr;
  gl::glMemFree(self->unknown_48);
  self->unknown_48 = nullptr;
  uiXuiHandleManager_s* manager = self->handleManager;
  if (manager != nullptr) {
    for (Ptr<uiXuiHandleList_s>& slot : manager->lists) {
      uiXuiHandleList_s* list = slot;
      if (list != nullptr) {
        uiXuiSystemHandleList_c__Destroy(list);
        gl::glMemFree(list);
        slot = nullptr;
      }
    }
    gl::glMemFree(manager);
  }
  uiXuiFocusManager_s* focusManager = self->focusManager;
  if (focusManager != nullptr) {
    gl::glMemFree(focusManager->focusStack);
    gl::glMemFree(focusManager);
  }
  self->unknown_68 = 0;
  self->unknown_6C = 0.0f;
  for (uint32_t package = 0; package < kXuiPackageCount; ++package) {
    uiXuiPackageManagerPurge(uiXuiPackageGet(package), 1);
  }
  self->vtable = CXuiModuleGetFuncs();
}
DETIP_NATIVE(sub_82298310, XuiSystem_c__dtor);

// meXuiSystemTextureLoader(context, url, info, texture): the texture a url names: an "aid" url looked up in the
// packages' cached files (the package the last one came from first, the no texture warning texture when none has it),
// a dbtexture:// url read for its texture; the texture's frame chosen, the texture handed out AddRef'd with its size,
// format and kind. S_OK.
//
// The original hands out the frame's D3D header; natively the db texture goes out (its frame chosen here, as
// dbTextureGetCurrentFrameHeader leaves it in currentFrameLoaded) and the UI draws its renderer texture.
int32_t meXuiSystemTextureLoader([[maybe_unused]] void* context, const char16_t* url, uiXuiImageInfo_s* info, void** texture) {
  db::dbTexture_s* dbTexture = nullptr;
  const char16_t* found = libcmt::wcsstr(url, u"aid");
  if (found != nullptr) {
    char tag[asset::kMaxAidString];
    uint8_t aid[8];
    asset::assetIdPrintf(tag, "%S", found);
    asset::statsCommonGetStatsAidFromTag(tag, aid);
    const uiXuiPackageFile_s* resource = nullptr;
    int32_t last = g_lastTexturePackage;
    if (last != static_cast<int32_t>(kXuiPackageCount)) {
      resource = uiXuiPackageManagerGetResource(static_cast<uint32_t>(last), aid);
      last = g_lastTexturePackage;
    }
    if (resource == nullptr) {
      for (int32_t index = 0; index < static_cast<int32_t>(kXuiPackageCount); ++index) {
        if (index == last) {
          continue;
        }
        resource = uiXuiPackageManagerGetResource(static_cast<uint32_t>(index), aid);
        if (resource != nullptr) {
          g_lastTexturePackage = index;
          break;
        }
        last = g_lastTexturePackage;
      }
    }
    void* data = resource != nullptr ? resource->data.get() : nullptr;
    if (data == nullptr) {
      data = g_noTexture;
      if (data == nullptr) {
        data = asset::assetManOpen("aid_texture_common_notexturewarning");
        g_noTexture = data;
      }
    }
    dbTexture = static_cast<db::dbTexture_s*>(data);
  } else {
    dbTexture = static_cast<db::dbTexture_s*>(uiXuiTextureUrlRead(url));
  }
  db::dbTextureGetCurrentFrameHeader(dbTexture);
  *texture = dbTexture;
  uiXuiTextureAddRef(dbTexture);
  info->width = dbTexture->width;
  info->height = dbTexture->height;
  info->format = db::dbTextureFormatLookup(dbTexture->format);
  info->depth = 1;
  info->mipLevels = 1;
  info->resourceType = 3;
  info->unknown_10 = 0;
  return kXuiOk;
}
DETIP_NATIVE(sub_82298430, meXuiSystemTextureLoader);

void uiXuiTextureUrlWrite(char16_t* dst, uint32_t size, const void* texture) {
  if (size == 0) {
    return;
  }
  char16_t url[sizeof(kDbTexture) / sizeof(char16_t) + 2 * sizeof(uintptr_t) + 2];
  uint32_t length = 0;
  for (const char16_t* c = kDbTexture; *c != 0; ++c) {
    url[length++] = *c;
  }
  char16_t digits[2 * sizeof(uintptr_t)];
  uint32_t count = 0;
  uintptr_t value = reinterpret_cast<uintptr_t>(texture);
  do {
    digits[count++] = kHexDigits[value & 0xF];
    value >>= 4;
  } while (value != 0);
  while (count != 0) {
    url[length++] = digits[--count];
  }
  url[length++] = u'#';
  const uint32_t copied = std::min(size - 1, length);
  std::memcpy(dst, url, copied * sizeof(char16_t));
  dst[copied] = 0;
}

void* uiXuiTextureUrlRead(const char16_t* url) {
  const char16_t* digit = url + (sizeof(kDbTexture) / sizeof(char16_t) - 1);
  uintptr_t value = 0;
  for (;; ++digit) {
    const char16_t c = *digit;
    uint32_t nibble = 0;
    if (c >= u'0' && c <= u'9') {
      nibble = static_cast<uint32_t>(c - u'0');
    } else if (c >= u'A' && c <= u'F') {
      nibble = static_cast<uint32_t>(c - u'A') + 10;
    } else if (c >= u'a' && c <= u'f') {
      nibble = static_cast<uint32_t>(c - u'a') + 10;
    } else {
      break;
    }
    value = (value << 4) | nibble;
  }
  return reinterpret_cast<void*>(value);
}

// uiXuiSystemGetTextureURL(texture, dst, size): dbtexture://<texture in hex># for a texture, an empty string without.
// Returns dst (stage 1 answers the printf's count with a texture).
const char16_t* uiXuiSystemGetTextureURL(const void* texture, char16_t* dst, uint32_t size) {
  if (texture == nullptr) {
    dst[0] = 0;
    return dst;
  }
  uiXuiTextureUrlWrite(dst, size, texture);
  return dst;
}
DETIP_NATIVE(sub_822985A0, uiXuiSystemGetTextureURL);

namespace {

// The texture url of a texture in the shared text buffer (empty without a texture).
const char16_t* TextureUrl(const void* texture) {
  char16_t* url = uiTextBuffer();
  url[0] = 0;
  if (texture != nullptr) {
    uiXuiTextureUrlWrite(url, kUiTextBufferSize, texture);
  } else {
    url[0] = 0;
  }
  return url;
}

}  // namespace

// uiXuiSystemImageElementSetTexture(element, texture): an image element shows the texture.
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture) {
  uiXuiImageElementSetImagePath(element, TextureUrl(texture));
}
DETIP_NATIVE(sub_82298600, uiXuiSystemImageElementSetTexture);

// uiXuiSystemControlSetTexture_Obj(control, texture): a control's image shows the texture. XuiControlSetImagePath's
// result.
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture) {
  return CXuiModule__XuiControlSetImagePath(control, TextureUrl(texture));
}
DETIP_NATIVE(sub_82298680, uiXuiSystemControlSetTexture_Obj);

// XuiSystem_c::Kill(this): the system's own kill step, the root told to discard its resources, the render device's
// state reset when idle, textures freed when the font renderer is idle, visuals freed, the assetMan transport released
// and removed, the fonts' typefaces unregistered, the video class unregistered and the module's uninit.
void XuiSystem_c__Kill(uiXuiSystem_s* self) {
  self->vtable->onKill(self);
  if (self->root != 0) {
    uiXuiMessage_s msg = {};
    uint32_t data[4] = {};
    uiXuiMessageDiscardResources(&msg, data, 0xFFFFFFFFu);
    uiXuiBroadcastMessage(self->root, &msg);
  }
  uiXuiRenderDeviceResetIfIdle();
  if (uiXuiFontRenderIsIdle() != 0) {
    uiXuiFreeUnusedTextures();
    uiXuiFontRenderAttemptRestart();
  }
  uiXuiFreeVisuals(nullptr);
  uiXuiUnregisterResourceTransport(u"assetMan");
  for (uint32_t font = 0; font < kXuiFontCount; ++font) {
    char16_t face[kNameSize];
    gl::glStringUnicodePrintf(face, kNameSize, u"%hs", uiXuiFontDesc(font).face);
    uiXuiUnregisterTypeface(face);
  }
  uiXuiVideoUnregister();
  self->vtable->uninit(self);
}
DETIP_NATIVE(sub_82298930, XuiSystem_c__Kill);

// XuiSystem_c::RegisterXuiClasses(this): the html, base and shared scene classes registered, then the system's own.
// S_OK.
int32_t XuiSystem_c__RegisterXuiClasses(uiXuiSystem_s* self) {
  uiXuiHtmlRegister();
  uiXuiClassRegisterBaseClasses();
  CommonSharedVideo__Register();
  self->vtable->registerProjectClasses(self);
  return kXuiOk;
}
DETIP_NATIVE(sub_82298AD8, XuiSystem_c__RegisterXuiClasses);

// XuiSystem_c::UnregisterXuiClasses(this): the html and base classes unregistered, then the system's own. S_OK.
int32_t XuiSystem_c__UnregisterXuiClasses(uiXuiSystem_s* self) {
  static constexpr const char16_t* kClasses[] = {
      u"XuiClass_Button_c",          // 0x82127BC8
      u"XuiClass_DynamicTexture_c",  // 0x82127F48
      u"XuiClassList_c",             // 0x82127F7C
      u"XuiClass_Scene",             // 0x82127A50
      u"XuiClass_MessageBox",        // 0x82127FD8
      u"XuiClass_SpeechBubble",      // 0x82127FAC
      u"Common_Shared_Loading",      // 0x82128020
      u"CommonSharedVideo",          // 0x821280D8
  };
  uiXuiHtmlUnregister();
  for (const char16_t* name : kClasses) {
    uiXuiUnregisterClass(name);
  }
  self->vtable->unregisterProjectClasses(self);
  return kXuiOk;
}
DETIP_NATIVE(sub_82298B28, XuiSystem_c__UnregisterXuiClasses);

// meSetRemoteCameraCutsceneValue(this, value) (name proposed): the IngameRemoteCameraCutscene scene of the first handle
// of its handle list has every avatar of its playing cutscene's objects set to the value (its _anim.forceNoTween).
// (Stage 1 reads the scene object a failed lookup leaves through guest memory; natively that stops here.)
void meSetRemoteCameraCutsceneValue(uiXuiSystem_s* self, uint32_t value) {
  uiXuiHandleManager_s* manager = self->handleManager;
  const uiXuiHandleList_s* list = manager->lists[kSceneRemoteCameraCutscene];
  if (list == nullptr) {
    return;
  }
  const uint32_t handle = FirstHandleOfNodes(list);
  if (handle == kNoHandle) {
    return;
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(manager, handle);
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  if (g_remoteCameraCutsceneClass == nullptr) {
    g_remoteCameraCutsceneClass = uiXuiFindClass(u"IngameRemoteCameraCutscene");
    g_remoteCameraCutsceneBaseClass = uiXuiFindClass(u"XuiScene");
  }
  void* scene = nullptr;
  uiXuiObjectFromHandle(object, &scene);
  if (scene == nullptr) {
    return;
  }
  const cutscene::cutsceneStackNode_s* inst = static_cast<const uiIngameRemoteCameraCutscene_s*>(scene)->inst;
  if (inst == nullptr || inst->numObjects <= 0) {
    return;
  }
  for (int32_t index = 0; index < inst->numObjects; ++index) {
    avatar::avatarInst_s* avatar = inst->objects[index].avInst;
    if (avatar != nullptr) {
      avatar->_anim.forceNoTween = static_cast<int32_t>(value);
    }
  }
}
DETIP_NATIVE(sub_822998E0, meSetRemoteCameraCutsceneValue);

// XuiSystem_c::_MeRegisterFont(this, font): a font descriptor's typeface registered: the face named by the descriptor,
// the file at assetMan://<its corrected asset name>, size 0.06. 1 when registered (the font then marked registered).
uint32_t XuiSystem_c___MeRegisterFont(uiXuiSystem_s* self, uint32_t font) {
  const uiXuiFontDesc_s* desc = &uiXuiFontDesc(font);
  char name[kNameSize];
  char16_t face[kNameSize];
  char16_t url[kNameSize];
  XuiSystem_c___MeGetCorrectedAssetName(self, uiXuiAssetDescOf(desc), name, kNameSize);
  gl::glStringUnicodePrintf(face, kNameSize, u"%hs", name);
  gl::glStringUnicodePrintf(url, kNameSize, u"%hs%hs", "assetMan://", name);
  gl::glStringUnicodePrintf(face, kNameSize, u"%hs", desc->face);
  uiXuiTypeface_s typeface = {};
  typeface.reserved = 0;
  typeface.face = face;
  typeface.url = url;
  typeface.baselineAdjust = kTypefaceBaselineAdjust;
  typeface.fallback = 0;
  int32_t result = uiXuiRegisterTypeface(&typeface, 1);
  if (result >= 0) {
    self->fontRegistered = 1;
    result = kXuiOk;
  }
  return result >= 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822999D8, XuiSystem_c___MeRegisterFont);

// XuiSystem_c::_MeGetCorrectedAssetName(this, desc, dst, size): the asset name of a scene, skin or font descriptor,
// aid_xui<kind>_<common or pinata>_<name>.<xur or ttf>; nothing for another kind. (The printf is given 260 whatever the
// size, as in the original.)
void XuiSystem_c___MeGetCorrectedAssetName([[maybe_unused]] uiXuiSystem_s* self, const uiXuiAssetDesc_s* desc, char* dst, [[maybe_unused]] uint32_t size) {
  const char* prefix = nullptr;
  const char* extension = nullptr;
  switch (static_cast<int32_t>(desc->kind)) {
    case kXuiDescScene:
      prefix = "aid_xuiscene";  // 0x82129958
      extension = "xur";        // 0x82129954
      break;
    case kXuiDescSkin:
      prefix = "aid_xuiskin";   // 0x82129974
      extension = "xur";
      break;
    case kXuiDescFont:
      prefix = "aid_xuifont";   // 0x82129984
      extension = "ttf";        // 0x82129980
      break;
    default:
      return;
  }
  const char* skin = desc->common != 0 ? "common" : "pinata";
  libcmt::sprintf_s(dst, kNameSize, "%s_%s_%s.%s", prefix, skin, desc->name, extension);
}
DETIP_NATIVE(sub_82299AB8, XuiSystem_c___MeGetCorrectedAssetName);

// XuiSystem_c::_MeGetURLAndFile(this, desc, unused, url, urlSize, file, fileSize): a descriptor's package url
// (memory://<data>,<size>#) and its asset file name, made wide; a skin or font gets the file appended to the url. The
// sizes the printfs are given are the original's, not the ones passed. Natively the data's whole address is written,
// so the url still names it in 64 bit (the UI's memory:// reader parses it the same way).
void XuiSystem_c___MeGetURLAndFile(uiXuiSystem_s* self, const uiXuiAssetDesc_s* desc, [[maybe_unused]] const void* unused, char16_t* url, [[maybe_unused]] uint32_t urlSize, char16_t* file, [[maybe_unused]] uint32_t fileSize) {
  char narrowUrl[kNameSize];
  char name[kNameSize];
  const uiXuiPackage_s* package = uiXuiPackageGet(desc->package);
  const unsigned long long data = reinterpret_cast<uintptr_t>(package->data.get());
  libcmt::sprintf_s(narrowUrl, kNameSize, "%s%llX,%X#", "memory://", data, package->dataSize);
  XuiSystem_c___MeGetCorrectedAssetName(self, desc, name, kNameSize);
  gl::glStringUnicodePrintf(url, kUrlSize, u"%hs", narrowUrl);
  gl::glStringUnicodePrintf(file, kUrlSize, u"%hs", name);
  const uint32_t kind = desc->kind;
  if (kind >= kXuiDescSkin && kind <= kXuiDescFont) {
    libcmt::wcsncat_s(url, kUrlSize, file, kUrlSize - 1);
  }
}
DETIP_NATIVE(sub_82299BA8, XuiSystem_c___MeGetURLAndFile);

// XuiSystem_c::LoadSkin(this): the skin's package cached (and kept), its visuals loaded from its url with the skin's
// face as the prefix, the root told of the change when the skin asks. 1 on success.
uint32_t XuiSystem_c__LoadSkin(uiXuiSystem_s* self) {
  const uiXuiFontDesc_s* skin = &uiXuiSkinDesc();
  char16_t url[kNameSize];
  char16_t prefix[kNameSize];
  char16_t file[kNameSize];
  uiXuiPackage_s* package = uiXuiPackageGet(skin->package);
  if (meCachePackage(package) != 0) {
    package->wanted = 1;
  }
  XuiSystem_c___MeGetURLAndFile(self, uiXuiAssetDescOf(skin), nullptr, url, kUrlSize, file, kUrlSize);
  gl::glStringUnicodePrintf(prefix, kNameSize, u"%hs", skin->face);
  uiXuiFreeVisuals(nullptr);
  int32_t result = uiXuiLoadVisualFromBinary(url, prefix);
  if (result >= 0) {
    result = kXuiOk;
    self->skinLoaded = 1;
  }
  if (skin->notify != 0 && result >= 0) {
    result = CXuiModule__XuiElementSkinChanged(self->root);
  }
  if (self->skinLoaded != 0) {
    self->skinPending = 0;
  }
  return result >= 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82299C70, XuiSystem_c__LoadSkin);

// XuiSystem_c::CreateScene(this, sceneId, outHandle, initData, a, b): a scene of a descriptor made from its package (a
// create block of its own when none is given, freed after), the package's user given the scene's id; a and b set on
// the runtime's scene object when given; while the happy meter's events are frozen, a scene made to render to a
// texture in a scene with the show's controller is set back to full scale and put where it is. Returns the scene's id,
// -1 when it was not made (the package's user then gets a bad handle of the scene id and is removed). Stage 1 writes the
// user's handle through guest address 4 when the package could not be cached, and reads a missing create block at guest
// address 12; natively neither happens.
uint32_t XuiSystem_c__CreateScene(uiXuiSystem_s* self, uint32_t sceneId, uiXuiHandle* outHandle, uiXuiSceneCreateInit_s* initData, uint32_t a, uint32_t b) {
  const uiXuiSceneDesc_s* desc = uiXuiSceneDescGet(sceneId);
  uiXuiSceneCreateInit_s* init = initData;
  if (initData == nullptr) {
    init = static_cast<uiXuiSceneCreateInit_s*>(gl::glMemAlloc(sizeof(uiXuiSceneCreateInit_s)));
    gl::glMemGetAllocSize(init);
    init->parent = 0;
    init->data = nullptr;
    init->user = 255;
    init->owner = nullptr;
    init->rendersToTexture = 0;
  }
  init->system = self;
  uiXuiPackage_s* package = uiXuiPackageGet(desc->package);
  uint32_t* userHandle = nullptr;
  if (meCachePackage(package) != 0) {
    meEnsureUserList(package);
    uiXuiPackageUser_s* user = static_cast<uiXuiPackageUser_s*>(ds::dsList2Insert(package->users));
    userHandle = &user->handle;
    user->owner = nullptr;
    user->handle = kNoHandle;
  }
  char16_t file[kNameSize];
  char16_t url[kNameSize];
  XuiSystem_c___MeGetURLAndFile(self, uiXuiAssetDescOf(desc), init->owner.get(), url, kUrlSize, file, kUrlSize);
  const int32_t result = uiXuiSceneCreate(url, file, init, outHandle);
  if (initData == nullptr) {
    gl::glMemFree(init);
  }
  if (result < 0) {
    const uint32_t bad = ((sceneId << 16) & 0xFFFF0000u) | 0xFFFFu;
    if (userHandle != nullptr) {
      *userHandle = bad;
    }
    uiXuiPackageManagerHandleSceneRemoved(uiXuiSceneDescGet(bad >> 16)->package, nullptr, bad);
    return kNoHandle;
  }
  if (b != 0) {
    const uiXuiHandle element = uiXuiDynamicCast(*outHandle, uiXuiSceneClass());
    if (element != 0) {
      void* object = nullptr;
      uiXuiObjectFromHandle(element, &object);
      if (object != nullptr) {
        uiXuiSceneSetUnknown48(element, b);
      }
    }
  }
  if (a != 0) {
    const uiXuiHandle element = uiXuiDynamicCast(*outHandle, uiXuiSceneClass());
    if (element != 0) {
      void* object = nullptr;
      uiXuiObjectFromHandle(element, &object);
      if (object != nullptr) {
        uiXuiSceneSetUnknown4C(element, a);
      }
    }
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(*outHandle);
  const int32_t frozen = support::supportPinataGetHappyMeterEventsFrozen();
  if (userHandle != nullptr) {
    *userHandle = scene->id;
  }
  if (frozen != 0 && initData != nullptr && initData->rendersToTexture != 0) {
    if (scene::sceneControlFindControllerFromObjDefId(&self->scene->control, kShowController) != nullptr) {
      ml::mlVec vector = {};
      vector = {1.0f, 1.0f, 1.0f};
      CXuiElement__SetScale(&scene->handle, &vector);
      uiXuiElementGetPosition(scene->handle, &vector);
      uiXuiElementSetPosition(scene->handle, &vector);
    }
  }
  return scene->id;
}
DETIP_NATIVE(sub_82299D58, XuiSystem_c__CreateScene);

// XuiSystem_c::OpenScene(this, sceneId, data, user, owner, a, parent, c, d, rendersToTexture, f): a scene created with
// its create block (the parent's id, the user, the render to texture flag, the owner and the data for its init; c and d
// for CreateScene) and navigated to as the first scene of the root for the user. a and f are not read (stage 1 reads
// the ninth and tenth arguments from the caller's stack). Returns the scene's id.
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, [[maybe_unused]] uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, [[maybe_unused]] uint32_t f) {
  uiXuiSceneCreateInit_s init = {};
  init.data = const_cast<void*>(data);
  init.owner = static_cast<obj::objInst_s*>(owner);
  init.user = static_cast<uint8_t>(user);
  init.parent = b;
  init.rendersToTexture = e;
  uiXuiHandle handle = 0;
  const uint32_t sceneId = XuiSystem_c__CreateScene(system, id, &handle, &init, c, d);
  uiXuiSceneNavigateFirst(system->root, handle, init.user);
  return sceneId;
}
DETIP_NATIVE(sub_82299FF8, uiXuiSystemOpenScene);

// meStackPromote(node, owner): a live scene of the owner marked active.
void meStackPromote(void* node, void* owner) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(handleNode->object);
  if (static_cast<void*>(scene->owner.get()) == owner) {
    scene->active = 1;
  }
}
DETIP_NATIVE(sub_8229A1A8, meStackPromote);

// meStackDemote(node, owner): a live scene of the owner no longer active.
void meStackDemote(void* node, void* owner) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(handleNode->object);
  if (static_cast<void*>(scene->owner.get()) == owner) {
    scene->active = 0;
  }
}
DETIP_NATIVE(sub_8229A228, meStackDemote);

// meSendMessageToSceneAndChildren(node, msg): the message sent to a live element, then to each of its children (first
// to last) that is not a scene (of XUI's scene class, 0x83A56088, which the game's scenes derive from).
void meSendMessageToSceneAndChildren(void* node, void* msg) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  uiXuiMessage_s* message = static_cast<uiXuiMessage_s*>(msg);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiXuiSendMessage(handleNode->object, message);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiXuiHandle walk = 0;
  uiXuiElementGetFirstChild(handleNode->object, &walk);
  uiXuiHandle child = walk;
  if (uiXuiHandleIsValid(child) == 0) {
    return;
  }
  uiXuiElementGetLastChild(handleNode->object, &walk);
  XuiClass_Scene___MeEnsureXuiClass_Scene();
  const uiXuiClass_s* sceneClass = XuiClass_SceneBaseClass();
  if (uiXuiHandleIsValid(child) == 0) {
    return;
  }
  const uiXuiHandle last = walk;
  for (;;) {
    uiXuiElementGetNext(child, &walk);
    if (!IsSceneClass(uiXuiGetObjectClass(child), sceneClass)) {
      uiXuiSendMessage(child, message);
    }
    if (child == last) {
      return;
    }
    child = walk;
    if (uiXuiHandleIsValid(child) == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_8229A2A8, meSendMessageToSceneAndChildren);

// uiSceneRender(scene): the render message sent to a scene, unless it is kept from drawing (+0x160), closed or drawn into
// a texture of its own.
void uiSceneRender(uiXuiScene_s* scene) {
  constexpr int32_t kStateClosed = 5;
  if (scene->unknown_160 != 0 || scene->state == kStateClosed || scene->rendersToTexture != 0) {
    return;
  }
  uiXuiMessage_s msg;
  uiXuiRenderData_s data;
  uiBuildRenderMessage(&msg, &data, scene->system->dc);
  uiXuiSendMessage(scene->handle, &msg);
}
DETIP_NATIVE(sub_82293620, uiSceneRender);

// uiSceneRenderToTexture(scene): a scene that renders to a texture of its own (+400) and is not closed drawn into it
// (docs/re/ui.md 8.1): its rectangle (its position aligned down to 32 pixels, the texture's size) begun as an offscreen
// drawing, the render message sent to it with the system's device context drawing over that rectangle, and the
// drawing resolved into the scene's texture (+396), its alpha the blended alpha over a transparent clear.
void uiSceneRenderToTexture(uiXuiScene_s* scene) {
  constexpr int32_t kStateClosed = 5;
  constexpr int32_t kAlignMask = 31;
  if (scene->state == kStateClosed || scene->rendersToTexture == 0) {
    return;
  }
  uiXuiRenderDc_s* const dc = scene->system->dc;
  ml::mlVec position;
  uiXuiElementGetPosition(scene->handle, &position);
  support::supportPinataLabelRect_s rect;
  rect.left = ml::fpu::ConvertToInt32TowardZero(position.x) & ~kAlignMask;
  rect.top = ml::fpu::ConvertToInt32TowardZero(position.y) & ~kAlignMask;
  rect.right = rect.left + static_cast<int32_t>(scene->textureWidth);
  rect.bottom = rect.top + static_cast<int32_t>(scene->textureHeight);
  uiOffscreenBegin(&rect);
  if (dc != nullptr) {
    uiXuiRenderBeginDrawOffscreen(dc, static_cast<float>(rect.left), static_cast<float>(rect.top), static_cast<float>(scene->textureWidth), static_cast<float>(scene->textureHeight));
  }
  uiXuiMessage_s msg;
  uiXuiRenderData_s data;
  uiBuildRenderMessage(&msg, &data, dc);
  uiXuiSendMessage(scene->handle, &msg);
  if (dc != nullptr) {
    uiXuiRenderEndDraw(dc);
  }
  render::TextureRef texture;
  texture.texture = scene->d3dTexture;
  uiOffscreenResolve(texture);
}
DETIP_NATIVE(sub_82293698, uiSceneRenderToTexture);

// XuiSystem_c::Draw(this, target): every scene drawn, the layers in slot order and each layer's scenes in order.
//
// The original first scales the view from the 1280 x 720 canvas to the target's size (and squeezes it for a 4:3
// screen, where five scenes are drawn apart). Natively the draws stay on the canvas, which the renderer's UI pass places
// on the frame at any size and aspect (render/ui/ui_placement.h), so the view is the identity. The modal pair (+0x5C,
// +0x60), whose top scene the original draws once more on top, is not drawn twice yet.
void XuiSystem_c__Draw(uiXuiSystem_s* self, [[maybe_unused]] uint32_t target) {
  constexpr uint32_t kBlack = 0xFF000000u;
  if (uiXuiRenderBeginDraw(self->dc, kBlack, 0) < 0) {
    return;
  }
  XuiHandleManager_c__IterateAllAssets(self->handleManager, meDrawNormalPass, self);
  uiXuiRenderEndDraw(self->dc);
}
DETIP_NATIVE(sub_822992E8, XuiSystem_c__Draw);

// meDrawNormalPass(node, data): a live scene whose parent is not a scene drawn; a scene marked for the wide screen only
// when the main camera's aspect (the display's when the camera follows the viewport) is 16:9. "A scene" is XUI's scene
// class (0x83A56088), so a game scene nested in a holder of a scene file (the clock, the credits and the button menu in
// ingame_all's scene_Ingame_* holders) is drawn by its parent's render walk only. Testing for the game's own scene class
// instead drew those twice, once more on their own, which split them apart on a display wider than 16:9 (the HUD's
// whole scene is anchored in the middle while the tool ring's credits show, the nested ones each to their edge).
void meDrawNormalPass(void* node, [[maybe_unused]] void* data) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiXuiHandle parent = 0;
  if (uiXuiElementGetParent(handleNode->object, &parent) >= 0) {
    XuiClass_Scene___MeEnsureXuiClass_Scene();
    if (IsSceneClass(uiXuiGetObjectClass(parent), XuiClass_SceneBaseClass())) {
      return;
    }
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(handleNode->object);
  if (scene->widescreenScaled != 0) {
    const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
    uint32_t aspect = camera->virtCam->aspectType;
    if (aspect == cam::kAspectViewport) {
      aspect = camera->viewportAspect;
    }
    if (aspect != cam::kAspect16x9) {
      return;
    }
  }
  uiSceneRender(scene);
}
DETIP_NATIVE(sub_8229A3C8, meDrawNormalPass);

// meDrawSceneOffscreen(node, data): a live scene drawn into its texture.
void meDrawSceneOffscreen(void* node, [[maybe_unused]] void* data) {
  const uiXuiHandleNode_s* handleNode = static_cast<const uiXuiHandleNode_s*>(node);
  if (!NodeIsLive(handleNode)) {
    return;
  }
  uiSceneRenderToTexture(XuiClass_Scene__GetObjectFromHandle(handleNode->object));
}
DETIP_NATIVE(sub_8229A4D0, meDrawSceneOffscreen);

// XuiSystem_c::meGetSceneWorkspace(this) (name proposed): the app scene of the journal when there is one, else the ui
// master's, else the system's own scene.
app::appScene_s* XuiSystem_c__meGetSceneWorkspace(uiXuiSystem_s* self) {
  app::appScene_s* journal = SceneOfAppId(kAppSceneIdJournal);
  if (journal != nullptr) {
    return journal;
  }
  app::appScene_s* master = SceneOfAppId(app::kAppSceneIdUIMaster);
  if (master != nullptr) {
    return master;
  }
  return self->scene;
}
DETIP_NATIVE(sub_8229A530, XuiSystem_c__meGetSceneWorkspace);

// uiXuiSystemIsMatingAllowed(): 0 while a scene that blocks mating has a live handle, else 1.
uint32_t uiXuiSystemIsMatingAllowed() {
  const uiXuiHandleManager_s* manager = uiSystemInstGetXuiSystem()->handleManager;
  for (uint32_t sceneId = 0; sceneId < kXuiSceneCount; ++sceneId) {
    const uiXuiHandleList_s* list = manager->lists[sceneId];
    if (list == nullptr || static_cast<int32_t>(uiXuiSceneDescGet(sceneId)->noMating) != 1) {
      continue;
    }
    if (FirstHandleOfNodes(list) != kNoHandle) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8229A5A8, uiXuiSystemIsMatingAllowed);

// CXuiModule::CreateMainCanvas(this): the root canvas made at the dc's size and told its size. S_OK, E_UNEXPECTED before
// init or with a root, E_INVALIDARG without a dc, kXuiNoElement when the canvas has no element object.
int32_t CXuiModule__CreateMainCanvas(uiXuiSystem_s* self) {
  if (self->initialised == 0 || self->root != 0) {
    return kXuiUnexpected;
  }
  uiXuiRenderDc_s* dc = self->dc;
  uint32_t width = 0;
  uint32_t height = 0;
  if (dc == nullptr) {
    return kXuiInvalidArg;
  }
  int32_t result = uiXuiRenderGetDcSize(dc, &width, &height);
  if (result < 0) {
    return result;
  }
  result = uiXuiCreateObject(u"XuiCanvas", &self->root);
  if (result < 0) {
    return result;
  }
  const float w = static_cast<float>(width);
  const float h = static_cast<float>(height);
  const uiXuiHandle root = self->root;
  if (root == 0 || uiXuiElementClass() == nullptr) {
    return kXuiNoElement;
  }
  const uiXuiHandle element = uiXuiDynamicCast(root, uiXuiElementClass());
  if (element == 0) {
    return kXuiNoElement;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(element, &object) < 0 || object == nullptr) {
    return kXuiNoElement;
  }
  uiXuiElementNotifySizeChanging(element, w, h, 3);
  return kXuiOk;
}
DETIP_NATIVE(sub_8229A630, CXuiModule__CreateMainCanvas);

// CXuiModule::PreRender(this): the pre render message sent to the root inside the dc. S_OK or the dc's error.
int32_t CXuiModule__PreRender(uiXuiSystem_s* self) {
  return BeginSendEnd(self, 1, CXuiModule__XuiMessagePreRender);
}
DETIP_NATIVE(sub_8229A768, CXuiModule__PreRender);

// XuiMessagePreRender(msg, data, dc): the pre render message with its 20 byte block: the dc, -1, 1, 0.
void CXuiModule__XuiMessagePreRender(uiXuiMessage_s* msg, uiXuiRenderData_s* data, uiXuiRenderDc_s* dc) {
  uiXuiMessageInit(msg, kXmPreRender);
  uiXuiMessageExtra(msg, data, sizeof(uiXuiRenderData_s));
  data->dc = dc;
  data->colourFactor = 0xFFFFFFFFu;
  data->blendMode = 1;
  data->unknown_0C = 0;
}
DETIP_NATIVE(sub_8229A820, CXuiModule__XuiMessagePreRender);

// CXuiModule::Render(this): the render message sent to the root inside the dc, then the dc presented. S_OK or the dc's
// error.
int32_t CXuiModule__Render(uiXuiSystem_s* self) {
  const int32_t result = BeginSendEnd(self, 0, uiBuildRenderMessage);
  if (result != kXuiOk) {
    return result;
  }
  if (self->dc != nullptr) {
    uiXuiRenderPresent(self->dc);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_8229A888, CXuiModule__Render);

// CXuiModule::RunFrame(this): the milliseconds since the last frame (by the module's clock) handed to the module's
// frame step.
void CXuiModule__RunFrame(uiXuiSystem_s* self) {
  const uint64_t now = platform::GameNow();
  const uint64_t last = self->lastCounter;
  const double elapsed = static_cast<double>(now - last);
  self->lastCounter = now;
  const float milliseconds = static_cast<float>((elapsed / static_cast<double>(static_cast<int64_t>(self->frequency))) * kMilliseconds);
  self->vtable->runFrame(self, milliseconds);
}
DETIP_NATIVE(sub_8229A9A8, CXuiModule__RunFrame);

// CXuiModule::RunFrame(this, seconds): the module's input step, then the UI's animations run. XuiAnimRun's result.
int32_t CXuiModule__RunFrameSeconds(uiXuiSystem_s* self, float seconds) {
  self->vtable->processInput(self, seconds);
  return uiXuiAnimRun(seconds);
}
DETIP_NATIVE(sub_8229AA30, CXuiModule__RunFrameSeconds);

// CXuiModule::Uninit(this): the root destroyed, the module's classes unregistered; a module owning the renderer
// destroys the dc, ends the UI and lets the renderer go. No longer initialised.
void CXuiModule__Uninit(uiXuiSystem_s* self) {
  if (self->root != 0) {
    uiXuiDestroyObject(self->root);
    self->root = 0;
  }
  self->vtable->unregisterXuiClasses(self);
  if (self->ownsRender != 0) {
    if (self->dc != nullptr) {
      uiXuiRenderDestroyDc(self->dc);
      self->dc = nullptr;
    }
    if (self->initialised != 0) {
      uiXuiUninit();
    }
    uiXuiRenderRelease();
  }
  self->initialised = 0;
}
DETIP_NATIVE(sub_8229AA70, CXuiModule__Uninit);

// CXuiModule::InitCommon(this): a module owning the renderer makes its dc (kept as the render device when there is
// none) and starts the UI, destroying the dc when that fails; then initialised, its classes registered and its main
// canvas made, its uninit when either fails. S_OK or the error.
int32_t CXuiModule__InitCommon(uiXuiSystem_s* self) {
  if (self->ownsRender != 0) {
    if (self->dc == nullptr) {
      self->dc = nullptr;
      if (uiXuiRenderIsInitialised() == 0) {
        return kXuiUnexpected;
      }
      uiXuiRenderDc_s* dc = nullptr;
      const int32_t result = uiXuiRenderCreateDc(&dc);
      if (result < 0) {
        return result;
      }
      self->dc = dc;
      if (uiXuiRenderGetDevice() == nullptr) {
        uiXuiRenderSetDevice(dc);
      }
    }
    const int32_t result = uiXuiInit();
    if (result < 0) {
      uiXuiRenderDestroyDc(self->dc);
      self->dc = nullptr;
      return result;
    }
  }
  self->initialised = 1;
  int32_t result = self->vtable->registerXuiClasses(self);
  if (result >= 0) {
    result = self->vtable->createMainCanvas(self);
    if (result >= 0) {
      return kXuiOk;
    }
  }
  self->vtable->uninit(self);
  return result;
}
DETIP_NATIVE(sub_8229AB10, CXuiModule__InitCommon);

// XuiControlSetImagePath(handle, path): the set source image message sent to the control's outer object.
// XuiSendMessage's result.
int32_t CXuiModule__XuiControlSetImagePath(uiXuiHandle handle, const char16_t* path) {
  uiXuiMessage_s msg = {};
  uiXuiSourceImage_s data = {};
  CXuiModule__XuiMessageSetSourceImage(&msg, &data, 0, 0, 0, path);
  const uiXuiHandle outer = uiXuiGetOuter(handle);
  return uiXuiSendMessage(outer, &msg);
}
DETIP_NATIVE(sub_8229AC80, CXuiModule__XuiControlSetImagePath);

// XuiMessageSetSourceImage(msg, data, a, b, c, path): the set source image message with its 28 byte block, the path
// set and the rest cleared (a, b and c are not read).
void CXuiModule__XuiMessageSetSourceImage(uiXuiMessage_s* msg, uiXuiSourceImage_s* data, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, const char16_t* path) {
  uiXuiMessageInit(msg, kXmSetSourceImage);
  uiXuiMessageExtra(msg, data, sizeof(uiXuiSourceImage_s));
  data->path = path;
  data->unknown_00 = 0;
  data->index = 0;
  data->unknown_08 = 0;
  data->brush = 0;
  data->unknown_18 = 0;
}
DETIP_NATIVE(sub_8229ACE0, CXuiModule__XuiMessageSetSourceImage);

// CXuiModule::scalar_deleting_dtor(this, flags): back to the module's vtable, freed when bit 0 of flags is set.
// Returns this.
uiXuiSystem_s* CXuiModule__scalar_deleting_dtor(uiXuiSystem_s* self, uint32_t flags) {
  self->vtable = CXuiModuleGetFuncs();
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8229AD48, CXuiModule__scalar_deleting_dtor);

// XuiElementSkinChanged(element): the skin changed message broadcast from the element. XuiBroadcastMessage's result.
int32_t CXuiModule__XuiElementSkinChanged(uiXuiHandle element) {
  uiXuiMessage_s msg = {};
  uiXuiMessageInit(&msg, kXmSkinChanged);
  return uiXuiBroadcastMessage(element, &msg);
}
DETIP_NATIVE(sub_825C7710, CXuiModule__XuiElementSkinChanged);

}  // namespace detip::native::ui
