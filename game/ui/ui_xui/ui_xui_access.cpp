// ui_xui_access, native: the ui system's, the xui system's, its handle manager's and the scenes' fields and calls as the
// game's modules name them, each module under the names its pending header declares. They are not stage 1 functions, so
// none is marked: each is defined over the xui module's own layout (ui_xui_types.h, ui_system_types.h) or hands on to
// the module's own function, with exactly the signature the callers use.
//
// Some modules name a structure by another name, opaque views here: the xui system as a uiScene_s, the handle manager as
// a uiHandleManager_s and a scene as a uiXuiObject_s or a uiXuiInstance_s. Where modules declare one name with different
// return types, which C++ can not hold in one file, the second spelling is in ui_xui_access_words.cpp and the third in
// ui_xui_access_views.cpp.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list_rest.h"
#include "game/obj/obj_types.h"
#include "game/player/player.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/video/video.h"

namespace detip::native::entity::scenecontrol {

// The scene object of a handle (entity_scenecontrol_pinata_frontend.cpp).
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::support {

struct supportPinataActionExec_s;

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiHandleManager_s;  // the handle manager (uiXuiHandleManager_s)
struct uiScene_s;          // the xui system (uiXuiSystem_s)
struct uiXuiObject_s;      // a scene (uiXuiScene_s)

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The scene ids of the handle lists the modules look into by name.
constexpr uint32_t kListFirstScene = 26;        // +104
constexpr uint32_t kListGardenScene = 35;       // +140
constexpr uint32_t kListScenes = 106;           // +424
constexpr uint32_t kListCompetitionBorder = 108;  // +432
constexpr uint32_t kListPip = 114;              // +456
constexpr uint32_t kListInstances = 122;        // +488
constexpr uint32_t kListButtonMenu = 125;       // +500
constexpr uint32_t kListMenus = 140;             // +560 the open menus
constexpr uint32_t kListCreditsBorder = 142;    // +568

uiXuiHandleManager_s* Manager() {
  return uiSystemInstGetXuiSystem()->handleManager;
}

uiXuiHandleManager_s* Manager(uiHandleManager_s* manager) {
  return reinterpret_cast<uiXuiHandleManager_s*>(manager);
}

uiXuiScene_s* Scene(void* scene) {
  return static_cast<uiXuiScene_s*>(scene);
}

const uiXuiScene_s* Scene(const void* scene) {
  return static_cast<const uiXuiScene_s*>(scene);
}

uiXuiScene_s* Scene(uiXuiObject_s* scene) {
  return reinterpret_cast<uiXuiScene_s*>(scene);
}

const uiXuiScene_s* Scene(const uiXuiObject_s* scene) {
  return reinterpret_cast<const uiXuiScene_s*>(scene);
}

// The handle at `index` of a scene id's handle list, -1 without a list or past its end.
uint32_t ListedHandle(const uiXuiHandleManager_s* manager, uint32_t sceneId, uint32_t index = 0) {
  const uiXuiHandleList_s* const handles = manager->lists[sceneId];
  if (handles == nullptr) {
    return kNoHandle;
  }
  const ds::dsList_s* const nodes = handles->list;
  if (nodes == nullptr || index >= nodes->listSize) {
    return kNoHandle;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())[index].handle;
}

// Every scene of the manager handed to `callback` with a context.
void ForEachScene(uiXuiHandleManager_s* manager, void (*callback)(void* node, void* context), void* context) {
  XuiHandleManager_c__IterateAllAssets(manager, callback, context);
}

// A handle the mating mini game keeps as a pointer.
uiXuiHandle HandleOf(const void* handle) {
  return static_cast<uiXuiHandle>(reinterpret_cast<uintptr_t>(handle));
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The ui system instance (MeUiSystemInst, 0x83DBD4C0)
// ---------------------------------------------------------------------------------------------------------------------

uiXuiSystem_s* uiGetXuiSystem() {
  return uiSystemInstGetXuiSystem();
}

// The player the ui talks to (the player workspace at 0x83DBED4C, read inline): the tutorial or guest player while
// either mode runs and there is one, else the local player, which is the player module's current player.
player::playerInst_s* uiGetUiPlayer() {
  return player::playerInstGetCurrentPlayer();
}

uiScene_s* uiSystemGetScene() {
  return reinterpret_cast<uiScene_s*>(uiSystemInstGetXuiSystem());
}

bool uiSystemIsReady() {
  return uiSystemInstGetXuiSystem() != nullptr;
}

// The signed in user (+44), under every name the modules gave the word.
uint32_t uiSystemGetSignedInUser() {
  return uiSystemInstGetUserIndex();
}

uint32_t uiSystemInstGetPlayerIndex() {
  return uiSystemInstGetUserIndex();
}

uint32_t uiSystemInstGetLocalUser() {
  return uiSystemInstGetUserIndex();
}

uint32_t uiSystemInstGetSceneParent() {
  return uiSystemInstGetUserIndex();
}

// The scene the ui belongs to (+56), which the scene control also keeps its focused controller in.
app::appScene_s* uiSystemInstGetScene() {
  return uiSystemGetInst()->scene;
}

void uiSystemInstSetScene(app::appScene_s* scene) {
  uiSystemGetInst()->scene = scene;
}

// The shutter's word (+60).
int32_t* uiSystemInstGetDropPhotoWrites() {
  return &uiSystemGetInst()->capturePending;
}

// ---------------------------------------------------------------------------------------------------------------------
// The xui system's fields
// ---------------------------------------------------------------------------------------------------------------------

uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system) {
  return system->handleManager;
}

uiXuiHandleManager_s* uiXuiSystemGetHandleManager(uiXuiSystem_s* system) {
  return system->handleManager;
}

uiHandleManager_s* uiSceneGetHandleManager(uiScene_s* scene) {
  return reinterpret_cast<uiHandleManager_s*>(reinterpret_cast<uiXuiSystem_s*>(scene)->handleManager.get());
}

// The root canvas (+8), the parent the first scenes navigate from.
uint32_t uiXuiSystemGetRoot(const uiXuiSystem_s* system) {
  return system->root;
}

uint32_t uiXuiSystemGetRoot(uiXuiSystem_s* system) {
  return system->root;
}

uint32_t uiXuiSystemGetRootHandle(const uiXuiSystem_s* system) {
  return system->root;
}

uint32_t uiXuiSystemGetNavigateParent(const uiXuiSystem_s* system) {
  return system->root;
}

// The scene it shows alone (+96, -1 for none).
int32_t uiXuiSystemGetActiveScene(const uiXuiSystem_s* system) {
  return static_cast<int32_t>(system->unknown_60);
}

int32_t uiXuiSystemGetModalScene(const uiXuiSystem_s* system) {
  return static_cast<int32_t>(system->unknown_60);
}

// The scene workspace it shows (+100).
app::appScene_s* uiXuiSystemGetIngameScene(const uiXuiSystem_s* system) {
  return system->scene;
}

app::appScene_s* uiXuiSystemGetScene(const uiXuiSystem_s* system) {
  return system->scene;
}

void uiSceneSetFocusController(uiScene_s* scene, obj::objInst_s* controller) {
  reinterpret_cast<uiXuiSystem_s*>(scene)->scene = reinterpret_cast<app::appScene_s*>(controller);
}

// The focus manager (+88), and its stack of scene handles: whether it holds any, and the top one.
uiXuiFocusManager_s* uiXuiSystemGetFocusManager(const uiXuiSystem_s* system) {
  return system->focusManager;
}

int32_t uiXuiSystemIsShowingScene(const uiXuiSystem_s* system) {
  return static_cast<int32_t>(system->focusManager->modalMode);
}

uint32_t uiXuiSystemGetTopSceneHandle(const uiXuiSystem_s* system) {
  const ds::dsList_s* const stack = system->focusManager->focusStack;
  return stack->listSize != 0 ? reinterpret_cast<const uint32_t*>(stack->top.get())[-1] : kNoHandle;
}

// ---------------------------------------------------------------------------------------------------------------------
// Scenes made, and found by their handle
// ---------------------------------------------------------------------------------------------------------------------

uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b) {
  return XuiSystem_c__CreateScene(system, id, created, init, a, b);
}

uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b) {
  return XuiSystem_c__CreateScene(system, id, created, const_cast<uiXuiSceneCreateInit_s*>(init), a, b);
}

uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const void* init, uint32_t a, uint32_t b) {
  return XuiSystem_c__CreateScene(system, id, created, static_cast<uiXuiSceneCreateInit_s*>(const_cast<void*>(init)), a, b);
}

// The scene a handle stands for, null for none.
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle) {
  return XuiSystem_c__GetInstance(manager, handle);
}

void* uiXuiSystemGetInstance(uiXuiSystem_s* system, uint32_t handle) {
  return XuiSystem_c__GetInstance(system->handleManager, handle);
}

void* uiXuiHandleManagerGetInstance(uiXuiHandleManager_s* manager, uint32_t handle) {
  return XuiSystem_c__GetInstance(manager, handle);
}

uiXuiScenePinata_s* uiXuiSystemGetSceneInstance(uiXuiHandleManager_s* manager, uint32_t handle) {
  return reinterpret_cast<uiXuiScenePinata_s*>(XuiSystem_c__GetInstance(manager, handle));
}

void* XuiSystem_c_GetInstance(void* manager, uint32_t handle) {
  return XuiSystem_c__GetInstance(static_cast<uiXuiHandleManager_s*>(manager), handle);
}

// The element of a handle, 0 for none.
uint32_t uiXuiSystemHandleToObject(uiXuiSystem_s* system, uint32_t handle) {
  return uiXuiHandleManagerGetObj(system->handleManager, handle);
}

uint32_t uiXuiHandleManagerGetObject(uiXuiHandleManager_s* manager, uint32_t handle) {
  return uiXuiHandleManagerGetObj(manager, handle);
}

uint32_t uiHandleManagerGetObject(uiHandleManager_s* manager, uint32_t handle) {
  return uiXuiHandleManagerGetObj(Manager(manager), handle);
}

app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, [[maybe_unused]] uint32_t a) {
  return XuiSystem_c__meGetSceneWorkspace(system);
}

// The vision camera's scene calls (support_pinata_label_pending.h): the scene opened for the signed in user under an
// owner (no parent, no navigation), its handle manager id given back; the XUI handle behind such an id, carried as a
// pointer; the object behind a handle; a class by name; an element shown or hidden.
int32_t uiSceneOpen(uint32_t sceneId, void* owner) {
  return static_cast<int32_t>(uiXuiSystemOpenScene(uiSystemInstGetXuiSystem(), sceneId, nullptr, uiSystemInstGetUserIndex(), owner, 0u, kNoHandle, 0u, 0u, 0u, 0u));
}

void* uiHandleGetObject(int32_t id) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(uiXuiHandleManagerGetObj(Manager(), static_cast<uint32_t>(id))));
}

void* uiObjectFromHandle(void* handle) {
  void* object = nullptr;
  uiXuiObjectFromHandle(HandleOf(handle), &object);
  return object;
}

void* uiFindClass(const char16_t* name) {
  return uiXuiFindClass(name);
}

void uiElementSetShow(uint32_t element, uint32_t show) {
  uiXuiElementSetShow(element, show);
}

// ---------------------------------------------------------------------------------------------------------------------
// The handle manager's lists, one a scene id
// ---------------------------------------------------------------------------------------------------------------------

uint32_t uiXuiHandleManagerGetFirstButtonMenuId(const uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListButtonMenu);
}

uint32_t uiXuiHandleManagerGetFirstCompetitionSceneId(const uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListInstances);
}

uint32_t uiXuiHandleManagerGetFirstInstanceId(const void* manager) {
  return ListedHandle(static_cast<const uiXuiHandleManager_s*>(manager), kListInstances);
}

uint32_t uiXuiHandleManagerGetFirstSceneId(const uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListScenes);
}

uint32_t uiXuiHandleManagerGetFirstSceneId(uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListScenes);
}

uint32_t uiXuiHandleManagerGetPipId(uiXuiHandleManager_s* manager, uint32_t index) {
  return ListedHandle(manager, kListPip, index);
}

uint32_t uiXuiHandleManagerGetCompetitionBorderId(uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListCompetitionBorder);
}

uint32_t uiXuiHandleManagerGetCreditsBorderId(uiXuiHandleManager_s* manager) {
  return ListedHandle(manager, kListCreditsBorder);
}

int32_t uiXuiHandleManagerHasCreditsBorderList(const uiXuiHandleManager_s* manager) {
  return manager->lists[kListCreditsBorder] != nullptr ? 1 : 0;
}

// Whether the system has a menu open: the menus' list (+560) holds nodes and its first is a handle.
uint32_t uiXuiSystemIsMenuOpen(const uiXuiSystem_s* system) {
  const uiXuiHandleList_s* const menus = system->handleManager->lists[kListMenus];
  if (menus == nullptr) {
    return 0;
  }
  const ds::dsList_s* const nodes = menus->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return 0;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle != kNoHandle ? 1 : 0;
}

// The time since the last couch join was started (+392).
float uiXuiSystemGetJoinTimer(const uiXuiSystem_s* system) {
  return system->joinTimer;
}

// Whether the list of the scene the system waits for (+104) has none yet.
int32_t uiXuiSystemHasNoScene(const uiXuiSystem_s* system) {
  const uiXuiHandleManager_s* const manager = system->handleManager;
  return manager == nullptr || ListedHandle(manager, kListFirstScene) == kNoHandle ? 1 : 0;
}

uint32_t uiHandleManagerGetFirstListedHandle() {
  return ListedHandle(Manager(), kListGardenScene);
}

// `listOffset` is the list's offset in the guest's manager, a word a list.
uint32_t uiHandleManagerGetFirstHandleOfList(uiHandleManager_s* manager, uint32_t listOffset) {
  return ListedHandle(Manager(manager), listOffset / sizeof(uint32_t));
}

uint32_t uiXuiHandleManagerGetListHead(const uiXuiHandleManager_s* manager, uint32_t list) {
  return ListedHandle(manager, list / sizeof(uint32_t));
}

// Every scene of an owner destroyed, or marked active or not.
void uiHandleManagerDestroyScenesOf(uiHandleManager_s* manager, obj::objInst_s* owner) {
  ForEachScene(Manager(manager), meDestroyScenesOfIdCallback, owner);
}

void uiHandleManagerStackPromote(uiHandleManager_s* manager, obj::objInst_s* controller) {
  ForEachScene(Manager(manager), meStackPromote, controller);
}

void uiHandleManagerStackDemote(uiHandleManager_s* manager, obj::objInst_s* controller) {
  ForEachScene(Manager(manager), meStackDemote, controller);
}

void uiHandleManagerDestroyScenesInList(uiHandleManager_s* manager, uint32_t list) {
  meDestroyScenesInList(Manager(manager), list);
}

void uiDestroyScenesOfAvatar(avatar::avatarInst_s* avatar) {
  ForEachScene(Manager(), meDestroyScenesOfIdCallback, avatar);
}

// ---------------------------------------------------------------------------------------------------------------------
// A scene's fields
// ---------------------------------------------------------------------------------------------------------------------

// Its system (+32), its handle in the handle manager (+376) and the scene it nests in or goes back to (+380).
uiXuiSystem_s* uiXuiSceneGetSystem(const uiXuiScene_s* scene) {
  return scene->system;
}

uiXuiSystem_s* uiXuiInstanceGetSystem(const void* instance) {
  return Scene(instance)->system;
}

uiHandleManager_s* uiXuiSceneGetHandleManager(uiXuiObject_s* scene) {
  return reinterpret_cast<uiHandleManager_s*>(Scene(scene)->system->handleManager.get());
}

uint32_t uiXuiSceneGetHandle(const uiXuiScene_s* scene) {
  return scene->id;
}

uint32_t uiXuiSceneGetHandle(const void* scene) {
  return Scene(scene)->id;
}

uint32_t uiXuiInstanceGetSceneId(const void* instance) {
  return Scene(instance)->id;
}

uint32_t uiXuiSceneGetChildHandle(const uiXuiObject_s* scene) {
  return Scene(scene)->id;
}

uint32_t uiXuiSceneGetBackScene(const uiXuiScene_s* scene) {
  return scene->childScene;
}

void uiXuiSceneSetBackScene(uiXuiScene_s* scene, uint32_t back) {
  scene->childScene = back;
}

// The object that owns it (+12) and its state (+28).
void* uiXuiSceneGetOwner(const uiXuiScene_s* scene) {
  return scene->owner;
}

void* uiXuiInstanceGetHandle(const void* instance) {
  return Scene(instance)->owner;
}

int32_t uiXuiSceneGetState(const uiXuiScene_s* scene) {
  return scene->state;
}

// The element it implements (+4).
uint32_t uiXuiObjectGetHandle(const void* object) {
  return Scene(object)->handle;
}

// The element of the scene itself.
uint32_t uiXuiObjectGetSceneObject(uiXuiObject_s* scene) {
  return uiXuiHandleManagerGetObj(Scene(scene)->system->handleManager, Scene(scene)->id);
}

// Its render texture (+392) and whether it has one (+400).
void* uiXuiSceneGetRenderTexture(void* scene) {
  return Scene(scene)->dbTexture;
}

int32_t uiXuiSceneHasRenderTexture(const void* scene) {
  return static_cast<int32_t>(Scene(scene)->rendersToTexture);
}

uint32_t XuiClass_Scene_PinataGetAbility(const uiXuiScenePinata_s* self, uint32_t ability) {
  const uint32_t* const abilities = self->abilities;
  return abilities != nullptr ? abilities[ability] : 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// A scene's calls: XuiClass_Scene's and XuiClass_Scene_Pinata's own
// ---------------------------------------------------------------------------------------------------------------------

void uiXuiSceneClose(uiXuiScene_s* scene) {
  XuiClass_Scene__Close(scene);
}

void uiXuiSceneClose(void* scene) {
  XuiClass_Scene__Close(Scene(scene));
}

void uiSceneClose(uiXuiObject_s* scene) {
  XuiClass_Scene__Close(Scene(scene));
}

void uiXuiSceneMeCloseFromHandle(uiXuiScene_s* scene) {
  XuiClass_Scene___MeCloseFromHandle(scene);
}

void uiXuiSceneMeCloseFromHandle(void* scene) {
  XuiClass_Scene___MeCloseFromHandle(Scene(scene));
}

void uiSceneCloseFromHandle(uiXuiObject_s* scene) {
  XuiClass_Scene___MeCloseFromHandle(Scene(scene));
}

void XuiClass_Scene___MeCloseFromHandle(void* scene) {
  XuiClass_Scene___MeCloseFromHandle(Scene(scene));
}

void uiXuiSceneNavigateToScene(uiXuiScene_s* scene, uint32_t next) {
  XuiClass_Scene__NavigateToScene(scene, next);
}

void uiXuiSceneNavigateToScene(void* scene, uint32_t next) {
  XuiClass_Scene__NavigateToScene(Scene(scene), next);
}

void uiXuiSceneNavigateBackToScene(uiXuiScene_s* scene, uint32_t back, [[maybe_unused]] uint32_t a) {
  XuiClass_Scene__NavigateBackToScene(scene, back);
}

void uiXuiSceneMeEnsureXuiClassScene() {
  XuiClass_Scene___MeEnsureXuiClass_Scene();
}

// The table's show and hide (+116, +120).
void uiXuiSceneCloseVirtual(uiXuiScene_s* scene) {
  const uiXuiSceneAnswerFunc show = scene->vtable->show;
  show(scene);
}

void uiXuiSceneHideVirtual(uiXuiScene_s* scene) {
  const uiXuiSceneAnswerFunc hide = scene->vtable->hide;
  hide(scene);
}

void uiXuiObjectShow(uiXuiObject_s* object) {
  uiXuiSceneCloseVirtual(Scene(object));
}

void uiXuiObjectHide(uiXuiObject_s* object) {
  uiXuiSceneHideVirtual(Scene(object));
}

// The table's game message handler (+104) and its immediate close (+136).
void uiXuiObjectSendMessage(uiXuiObject_s* object, obj::objMsg_s* msg) {
  const uiXuiSceneGameMessageFunc handler = Scene(object)->vtable->gameMessageHandler;
  handler(Scene(object), msg);
}

void uiXuiSceneClose(uiXuiObject_s* scene, uint32_t fromHandle) {
  const uiXuiSceneCloseImmediatelyFunc close = Scene(scene)->vtable->closeImmediately;
  close(Scene(scene), fromHandle);
}

void uiXuiSceneOnGardenTimer(uiXuiObject_s* scene, uint32_t a) {
  uiXuiSceneClose(scene, a);
}

void uiXuiScenePinataModifyAbility(void* scene, uint32_t ability, uint32_t enable) {
  XuiClass_Scene_Pinata__ModifyAbility(static_cast<uiXuiScenePinata_s*>(scene), ability, enable);
}

void uiScenePinataModifyAbility(void* scene, uint32_t ability, uint32_t enable) {
  uiXuiScenePinataModifyAbility(scene, ability, enable);
}

player::playerInst_s* uiXuiScenePinataGetCurrentPlayer() {
  return XuiClass_Scene_Pinata__GetCurrentPlayer();
}

void* uiScenePinataGetObjectFromHandle(void* handle) {
  return entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(HandleOf(handle));
}

// ---------------------------------------------------------------------------------------------------------------------
// The UI service's calls by handles kept as pointers
// ---------------------------------------------------------------------------------------------------------------------

void uiXuiDestroyObject(void* object) {
  uiXuiDestroyObject(HandleOf(object));
}

void uiXuiSceneInterruptTransitions(void* scene) {
  uiXuiSceneInterruptTransitions(HandleOf(scene));
}

void uiSceneInterruptTransitions(void* scene) {
  uiXuiSceneInterruptTransitions(HandleOf(scene));
}

void uiSceneInterruptTransitions(uint32_t scene) {
  uiXuiSceneInterruptTransitions(scene);
}

void uiScenePlayBackFromTransition(void* scene) {
  uiXuiScenePlayBackFromTransition(HandleOf(scene));
}

void uiXuiSceneNavigateFirst(void* parent, void* scene, uint32_t user) {
  uiXuiSceneNavigateFirst(HandleOf(parent), HandleOf(scene), static_cast<uint8_t>(user));
}

int32_t uiXuiSendMessage(uint32_t handle, void* msg) {
  return uiXuiSendMessage(handle, static_cast<uiXuiMessage_s*>(msg));
}

void uiXuiMessageExtra(void* msg, void* data, uint32_t size) {
  uiXuiMessageExtra(static_cast<uiXuiMessage_s*>(msg), data, size);
}

void uiXuiMessageExtra4(void* msg, void* data, uint32_t size) {
  uiXuiMessageExtra(static_cast<uiXuiMessage_s*>(msg), data, size);
}

void uiXuiMessageExtra8(void* msg, void* data) {
  uiXuiMessageExtra(static_cast<uiXuiMessage_s*>(msg), data, 2 * sizeof(uint32_t));
}

// ---------------------------------------------------------------------------------------------------------------------
// A button's fields
// ---------------------------------------------------------------------------------------------------------------------

uiXuiHandle uiXuiButtonGetHandle(const uiXuiButton_s* button) {
  return button->impl.handle;
}

uint32_t uiXuiButtonGetPressKey(const uiXuiButton_s* button) {
  return button->pressKey;
}

uint32_t uiButtonGetPressKey(const uiXuiButton_s* button) {
  return button->pressKey;
}

uint32_t uiXuiButtonGetUser(const uiXuiButton_s* button) {
  return button->user;
}

uint32_t uiXuiButtonGetPlayerButton(const uiXuiButton_s* button) {
  return button->user;
}

// The object it was given (+592): the button menu's action, or the pause menu's copy of a leaf's description.
support::supportPinataActionExec_s* uiXuiButtonGetAction(const uiXuiButton_s* button) {
  return static_cast<support::supportPinataActionExec_s*>(button->data.get());
}

void uiXuiButtonSetAction(uiXuiButton_s* button, support::supportPinataActionExec_s* action) {
  button->data = action;
}

Ptr<char16_t>* uiXuiButtonGetDescription(uiXuiButton_s* button) {
  return reinterpret_cast<Ptr<char16_t>*>(&button->data);
}

// The scenes are not scaled for the screen when it is wide (0x83A561F0, the video workspace's).
int32_t uiXuiScenesNotScaled() {
  return static_cast<int32_t>(video::videoMainGetWorkspace()->wideScreen);
}

// XuiElementSetOpacity(element, opacity), given the element's handle field.
void XuiElementSetOpacity(const uiXuiHandle* element, float opacity) {
  uiXuiElementSetOpacity(*element, opacity);
}

// Whether the focus manager holds the pads for a modal scene (+4).
int32_t uiXuiFocusManagerGetBusy(const uiXuiFocusManager_s* manager) {
  return static_cast<int32_t>(manager->modalMode);
}

// The element of a handle as the bag and the shop hand it on: a handle kept as a pointer, never followed.
uiXuiObject_s* uiXuiSystemGetObj(uiXuiSystem_s* system, uint32_t handle) {
  return reinterpret_cast<uiXuiObject_s*>(static_cast<uintptr_t>(uiXuiHandleManagerGetObj(system->handleManager, handle)));
}

void XuiSceneInterruptTransitions(uiXuiObject_s* scene) {
  uiXuiSceneInterruptTransitions(HandleOf(scene));
}

void XuiScenePlayBackFromTransition(uiXuiObject_s* scene) {
  uiXuiScenePlayBackFromTransition(HandleOf(scene));
}

void XuiDestroyObject(uiXuiObject_s* object) {
  uiXuiDestroyObject(HandleOf(object));
}

}  // namespace detip::native::ui
