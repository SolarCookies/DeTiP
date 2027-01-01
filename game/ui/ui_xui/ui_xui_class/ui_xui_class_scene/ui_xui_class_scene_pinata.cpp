// ui_xui_class_scene_pinata, native: XuiClass_Scene_Pinata, the Viva Pinata scene class every game scene derives
// from: its action list and abilities (shown through the button menu), its localised texts, and the quick search
// scene.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_tables.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr const char* kAidActionList = "aid_action_pinata_list_ui";
constexpr const char* kAidAbilities = "aid_action_pinata_abilities_ui";
constexpr const char* kAidSceneTexts = "aid_loctext_pinata_text_xuiscene";
constexpr const char* kAidCommandTexts = "aid_loctext_pinata_text_commands_ui";
constexpr const char* kTagText = "text";
constexpr const char* kTagMissing = "MISSING";
constexpr const char16_t* kNameStatusHeading = u"status_heading";

constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;
constexpr uint32_t kHandleLimit = 0x00960000u;
constexpr uint32_t kAbilityStateClosed = 194;
constexpr int32_t kStateClosed = 5;
constexpr uint32_t kButtonMenuScene = 125;  // the button menu's scene id, the handle list its proxy is found in
constexpr uint32_t kMangledSize = 256;

constexpr int32_t kMsgPad = 245;
constexpr int32_t kMsgUserPad = 246;
constexpr int32_t kMsgButton = 295;
constexpr int32_t kActionBack = 81;
constexpr int32_t kActionExit = 82;
constexpr uint32_t kButtonRetry = 79;
constexpr uint32_t kButtonNone = 220;  // the code taken when the message has no action

// The quick search's callback: kinds of answer.
constexpr uint32_t kQuickBack = 0;
constexpr uint32_t kQuickResult = 1;
constexpr uint32_t kQuickCancel = 3;
constexpr uint32_t kQuickClosed = 4;

// The names of the action sets (0x82BA1568), read by index; set 0 is the scene's own.
const char* ActionSetName(uint32_t set) {
  return uiXuiActionSetName(set);
}

// A scene's own name: the scene table's entry after its "XuiScene_Common_" or "XuiScene_Pinata_" prefix.
const char* SceneName(const uiXuiScenePinata_s* self) {
  return kXuiSceneNames[self->scene.sceneId] + kXuiSceneNamePrefix;
}

// Whether a class is `wanted` or derives from it, as the original walks it: a null base matches a null `wanted`.
bool ClassIs(const uiXuiClass_s* objectClass, const uiXuiClass_s* wanted) {
  if (objectClass == wanted) {
    return true;
  }
  for (const uiXuiClass_s* at = objectClass; at != nullptr;) {
    at = uiXuiClassGetBase(at);
    if (at == wanted) {
      return true;
    }
  }
  return false;
}

// The state of the app's scene slot holding `scene` (29 when none does).
int32_t SlotStateOfScene(const app::appScene_s* scene) {
  if (scene != nullptr) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (unit.scene == scene) {
        return unit.id;
      }
    }
  }
  return 29;
}

// A copy of a default resource of `size` bytes, null without the resource, as the constructor inlines it.
template <typename T>
T* CopyResource(const void* resource, uint32_t size) {
  if (resource == nullptr) {
    return nullptr;
  }
  void* copy = gl::glMemAlloc(size);
  gl::glMemGetAllocSize(copy);
  if (copy != resource) {
    std::memcpy(copy, resource, size);
  }
  return static_cast<T*>(copy);
}

// The button menu proxy told the scene's state changed.
void NotifyButtonMenu(uiXuiScenePinata_s* self) {
  XuiButtonMenuProxy_s* proxy = XuiClass_Scene_Pinata___MeGetButtonMenuProxy(self);
  if (proxy != nullptr) {
    XuiButtonMenuProxy__NotifyStateChange(proxy, self->scene.id, 0, 1);
  }
}

// Whether a nested scene id names a real scene.
bool IsSceneId(uint32_t id) {
  return static_cast<int32_t>(id) != -1 && id != kFreedHandle && (id & 0xFFFF0000u) < kHandleLimit;
}

// The 64 bit key of an 8 byte asset id, as the guest compares it (its bytes big endian).
uint64_t AidKey(const uint8_t* aid) {
  uint64_t key = 0;
  for (uint32_t index = 0; index < 8; ++index) {
    key = (key << 8) | aid[index];
  }
  return key;
}

}  // namespace

// A comparison of two file entries by their asset ids (name proposed: meCompareKeys)(a, b): -1 when a's is smaller,
// else 1.
int32_t meCompareKeys(const void* a, const void* b) {
  return AidKey(static_cast<const uiXuiPackageFile_s*>(a)->aid) < AidKey(static_cast<const uiXuiPackageFile_s*>(b)->aid) ? -1 : 1;
}
DETIP_NATIVE(sub_82296970, meCompareKeys);

// A comparison of a file entry's asset id with a key (name proposed: meCompareKeyWith)(file, aid): 0 when equal, 1
// when the entry's is greater, 2 when smaller.
int32_t meCompareKeyWith(void* file, void* aid) {
  const uint64_t keyA = AidKey(static_cast<const uiXuiPackageFile_s*>(file)->aid);
  const uint64_t keyB = AidKey(static_cast<const uint8_t*>(aid));
  if (keyA == keyB) {
    return 0;
  }
  return keyA > keyB ? 1 : 2;
}
DETIP_NATIVE(sub_82296990, meCompareKeyWith);

// XuiClass_Scene_Pinata::GetStaticTextLoctext(package, tag): the open data of the tag's stats asset in the package,
// null when the package does not have it.
const void* XuiClass_Scene_Pinata__GetStaticTextLoctext(uint32_t package, const uint8_t* aid) {
  uint8_t statsAid[8];
  asset::statsCommonGetStatsAidFromTag(reinterpret_cast<const char*>(aid), statsAid);
  const uiXuiPackageFile_s* resource = uiXuiPackageManagerGetResource(package, statsAid);
  return resource != nullptr ? resource->data.get() : nullptr;
}
DETIP_NATIVE(sub_822969B8, XuiClass_Scene_Pinata__GetStaticTextLoctext);

namespace {

uiXuiScenePinata_s* Pinata(uiXuiScene_s* scene) {
  return reinterpret_cast<uiXuiScenePinata_s*>(scene);
}

uiXuiScene_s* PinataDeletingDestructorSlot(uiXuiScene_s* self, uint32_t flags) {
  return &XuiClass_Scene_Pinata__scalar_deleting_dtor(Pinata(self), flags)->scene;
}

void NullScene(uiXuiScene_s*) {}

}  // namespace

const uiXuiSceneFuncs_s* XuiClass_Scene_PinataGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_SceneGetFuncs());
    funcs->onStateChange = +[](uiXuiScene_s* self, uint32_t state, uint32_t) { XuiClass_Scene_Pinata___MeOnStateChange(Pinata(self), state); };
    funcs->deletingDestructor = PinataDeletingDestructorSlot;
    funcs->setOwner = +[](uiXuiScene_s* self, obj::objInst_s* owner) { XuiClass_Scene_Pinata___MeSetLocalPlayer(Pinata(self), owner); };
    funcs->onObjectRemoved = +[](uiXuiScene_s* self) { XuiClass_Scene_Pinata__OnObjectRemoved(Pinata(self)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* self, obj::objMsg_s* msg) { XuiClass_Scene_Pinata__GameMessageHandler(Pinata(self), msg); };
    funcs->slot84 = NullScene;
    funcs->closeImmediately = XuiClass_Scene__CloseImmediately;
    funcs->getEmptyText = XuiClassPinataScrollyList__GetEmptyText;
    funcs->slot90 = NullScene;
    funcs->slot94 = NullScene;
    funcs->getField468 = XuiClassPinataScrollyList__GetField468;
    return funcs;
  }();
  return table;
}

// XuiClass_Scene_Pinata::XuiClass_Scene_Pinata(this, scene): a scene with copies of its default action list and
// abilities, no local player and its actions on. Returns this.
uiXuiScenePinata_s* XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(uiXuiScenePinata_s* self, int32_t scene) {
  XuiClass_Scene__XuiClass_Scene(&self->scene, scene);
  self->scene.vtable = XuiClass_Scene_PinataGetFuncs();
  self->actions = CopyResource<uint8_t>(XuiClass_Scene_Pinata__MeGetDefaultResource(self, scene, kAidActionList), kXuiActionsSize);
  self->abilities = CopyResource<uint32_t>(XuiClass_Scene_Pinata__MeGetDefaultResource(self, scene, kAidAbilities), kXuiAbilitiesSize);
  self->actionSet = 0;
  self->localPlayer = 0;
  self->scene.hasActions = 1;
  return self;
}
DETIP_NATIVE(sub_825C52A0, XuiClass_Scene_Pinata__XuiClass_Scene_Pinata);

// XuiClass_Scene_Pinata::dtor(this): its action list and abilities freed, then the XuiClass_Scene part.
void XuiClass_Scene_Pinata__dtor(uiXuiScenePinata_s* self) {
  uint8_t* actions = self->actions;
  self->scene.vtable = XuiClass_Scene_PinataGetFuncs();
  if (actions != nullptr) {
    gl::glMemFree(actions);
  }
  uint32_t* abilities = self->abilities;
  if (abilities != nullptr) {
    gl::glMemFree(abilities);
  }
  XuiClass_Scene__dtor(&self->scene);
}
DETIP_NATIVE(sub_825C53C0, XuiClass_Scene_Pinata__dtor);

// XuiClass_Scene_Pinata::_MeSetLocalPlayer (name proposed)(this, player): whether the scene belongs to the scene main's
// local player (its pinata workspace's second cursor, +18944 then +2304); never for scene 141 or no player. A scene
// without a pinata workspace has none (the guest read address 2304).
void XuiClass_Scene_Pinata___MeSetLocalPlayer(uiXuiScenePinata_s* self, obj::objInst_s* player) {
  uint32_t local = 0;
  if (self->scene.sceneId != 141 && player != nullptr) {
    app::appScene_s* sceneMain = self->scene.system->scene;
    const void* localPlayer = nullptr;
    if (sceneMain != nullptr) {
      const scene::scenePinata_s* pinata = app::appSceneGetPinata(sceneMain);
      if (pinata != nullptr) {
        localPlayer = pinata->cursorTargets.cursorOther.get();
      }
    }
    local = static_cast<const void*>(player) == localPlayer ? 1u : 0u;
  }
  self->localPlayer = local;
}
DETIP_NATIVE(sub_825C5428, XuiClass_Scene_Pinata___MeSetLocalPlayer);

// XuiClass_Scene_Pinata::_MeOnStateChange(this, state): the closed ability (194) follows the state (on in state 0); a
// closing scene (5) tells its button menu.
void XuiClass_Scene_Pinata___MeOnStateChange(uiXuiScenePinata_s* self, uint32_t state) {
  XuiClass_Scene_Pinata__ModifyAbility(self, kAbilityStateClosed, state == 0 ? 1u : 0u);
  if (static_cast<int32_t>(state) == kStateClosed) {
    NotifyButtonMenu(self);
  }
}
DETIP_NATIVE(sub_825C5480, XuiClass_Scene_Pinata___MeOnStateChange);

// XuiClass_Scene_Pinata::GameMessageHandler(this, msg): a button action (message 295, not handled yet): 82 closes the
// scene, 81 goes back to its nested scene (or closes without one). The message is then handled.
void XuiClass_Scene_Pinata__GameMessageHandler(uiXuiScenePinata_s* self, obj::objMsg_s* message) {
  uiXuiButtonActionMsg_s* msg = reinterpret_cast<uiXuiButtonActionMsg_s*>(message);
  if (static_cast<int32_t>(msg->id) != kMsgButton || msg->handled != 0) {
    return;
  }
  const int32_t* action = msg->action;
  if (action == nullptr) {
    return;
  }
  const int32_t kind = action[0];
  if (kind == kActionBack) {
    const uint32_t id = self->scene.childScene;
    if (!IsSceneId(id)) {
      XuiClass_Scene__Close(&self->scene);
    } else {
      XuiClass_Scene__NavigateBackToScene(&self->scene, id);
    }
  } else if (kind == kActionExit) {
    XuiClass_Scene__Close(&self->scene);
  } else {
    return;
  }
  msg->handled = 1;
}
DETIP_NATIVE(sub_825C54F0, XuiClass_Scene_Pinata__GameMessageHandler);

// XuiClass_Scene_Pinata::OnObjectRemoved(this): a scene with actions tells its button menu.
void XuiClass_Scene_Pinata__OnObjectRemoved(uiXuiScenePinata_s* self) {
  if (self->actions != nullptr) {
    NotifyButtonMenu(self);
  }
}
DETIP_NATIVE(sub_825C5598, XuiClass_Scene_Pinata__OnObjectRemoved);

// XuiClass_Scene_Pinata::MeGetDefaultResource(this, scene, suffix): the scene's default resource: the scene's name
// (stripped) after the suffix, looked up in the scene's package.
const void* XuiClass_Scene_Pinata__MeGetDefaultResource(uiXuiScenePinata_s* self, [[maybe_unused]] int32_t scene, const char* suffix) {
  Ptr<char> copy;
  gl::glStringDupe(&copy, SceneName(self));
  gl::glStringStripChars(copy);
  char aid[128];
  asset::assetIdPrintf(aid, "%s%s", suffix, copy.get());
  gl::glMemFree(copy);
  return XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.desc.package, reinterpret_cast<const uint8_t*>(aid));
}
DETIP_NATIVE(sub_825C55E8, XuiClass_Scene_Pinata__MeGetDefaultResource);

// XuiClass_Scene_Pinata::_MeGetButtonMenuProxy(this): the proxy of the button menu the system's first button menu id
// holds (the handle list of scene 125), null without one.
XuiButtonMenuProxy_s* XuiClass_Scene_Pinata___MeGetButtonMenuProxy(uiXuiScenePinata_s* self) {
  uiXuiSystem_s* system = self->scene.system;
  const uiXuiHandleList_s* holder = system->handleManager->lists[kButtonMenuScene];
  if (holder == nullptr) {
    return nullptr;
  }
  const ds::dsList_s* list = holder->list;
  uint32_t id = 0xFFFFFFFFu;
  if (list != nullptr && list->listSize > 0) {
    id = reinterpret_cast<const uiXuiHandleNode_s*>(list->base.get())->handle;
  }
  if (static_cast<int32_t>(id) == -1) {
    return nullptr;
  }
  const uiXuiHandle menu = uiXuiHandleManagerGetObj(system->handleManager, id);
  if (uiXuiHandleIsValid(menu) == 0) {
    return nullptr;
  }
  return uiButtonMenuGetProxy(uiButtonMenuGetObjectFromHandle(menu));
}
DETIP_NATIVE(sub_825C57A0, XuiClass_Scene_Pinata___MeGetButtonMenuProxy);

// XuiClass_Scene_Pinata::ModifyAbility(this, ability, value): the ability set; when the button menu shows this scene's
// actions (its panel by whether the scene has actions, the panel's state 1 and scene this one) its five buttons
// refresh.
void XuiClass_Scene_Pinata__ModifyAbility(uiXuiScenePinata_s* self, uint32_t ability, uint32_t value) {
  uint32_t* abilities = self->abilities;
  if (abilities == nullptr) {
    return;
  }
  abilities[ability] = value;
  XuiButtonMenuProxy_s* proxy = XuiClass_Scene_Pinata___MeGetButtonMenuProxy(self);
  if (proxy == nullptr) {
    return;
  }
  const uint32_t id = self->scene.id;
  const uiXuiHandle handle = uiXuiHandleManagerGetObj(uiButtonMenuProxyGetXuiSystem(proxy)->handleManager, uiButtonMenuProxyGetHandle(proxy));
  uiButtonMenu_s* menu = uiButtonMenuGetObjectFromHandle(handle);
  const uint32_t hasActions = XuiButtonMenuProxy___MeSceneHasActions(proxy, id) != 0 ? 1u : 0u;
  uiButtonMenuPanel_s* panel = uiButtonMenuGetPanel(menu, hasActions);
  if (uiButtonMenuPanelGetState(panel) != 1 || id != uiButtonMenuPanelGetScene(panel)) {
    return;
  }
  for (uint32_t button = 0; button < 5; ++button) {
    ButtonMenu___MeRefreshState(menu, panel, button);
  }
}
DETIP_NATIVE(sub_825C5838, XuiClass_Scene_Pinata__ModifyAbility);

// XuiClass_Scene_Pinata::GetCurrentPlayer (name proposed)(): the tutorial's player while the tutorial or just for fun
// mode runs and it has one, else the local player.
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer() {
  return player::playerInstGetCurrentPlayer();
}
DETIP_NATIVE(sub_825C59E0, XuiClass_Scene_Pinata__GetCurrentPlayer);

// XuiClass_Scene_Pinata::GetStaticTextLoctextId(this, id): the scene's text asset id: "aid_loctext_pinata_text_xuiscene"
// joined to its stripped name.
void XuiClass_Scene_Pinata__GetStaticTextLoctextId(uiXuiScenePinata_s* self, char* id) {
  char* name = uiNameBuffer();
  name[0] = 0;
  libcmt::strncpy_s(name, kUiTextBufferSize, SceneName(self), kUiTextBufferSize - 1);
  gl::glStringStripChars(name);
  asset::assetIdPrintf(id, "%s_%s", kAidSceneTexts, name);
}
DETIP_NATIVE(sub_825C5B00, XuiClass_Scene_Pinata__GetStaticTextLoctextId);

// XuiClass_Scene_Pinata::GetTextForElement(this, out, size, element, name): the scene's text called `name`, or named
// after the element's id, or "MISSING", into out.
uint32_t XuiClass_Scene_Pinata__GetTextForElement(uiXuiScenePinata_s* self, char16_t* out, uint32_t size, const uiXuiHandle* element, const char* name) {
  char id[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(self, id);
  const auto* asset = static_cast<const loc::locText_s*>(XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.desc.package, reinterpret_cast<const uint8_t*>(id)));
  const char* tag;
  char elementName[256];
  if (name != nullptr) {
    tag = name;
  } else if (element != nullptr) {
    const char16_t* elementId = nullptr;
    XuiClass_Button_c___MeGetParentScene(element, &elementId);
    gl::glStringUnicodeConvertUnicode2Ansi(elementName, elementId, 255);
    tag = elementName;
  } else {
    tag = kTagMissing;
  }
  char mangled[kMangledSize];
  loc::meMangleTagName(kTagText, tag, mangled, kMangledSize);
  return static_cast<uint32_t>(loc::meGetStringFromTagInOpenAsset(asset, mangled, out, size, 0));
}
DETIP_NATIVE(sub_825C5B98, XuiClass_Scene_Pinata__GetTextForElement);

// XuiClass_Scene_Pinata::SetElementLocText(this, element, name): the text element shows the scene's text.
int32_t XuiClass_Scene_Pinata__SetElementLocText(uiXuiScenePinata_s* self, const uiXuiHandle* element, const char* name) {
  XuiClass_Scene_Pinata__GetTextForElement(self, uiTextBuffer(), kUiTextBufferSize, element, name);
  XuiTextElementSetText(const_cast<uiXuiHandle*>(element), uiTextBuffer());
  return kXuiOk;
}
DETIP_NATIVE(sub_825C5C48, XuiClass_Scene_Pinata__SetElementLocText);

// XuiClass_Scene_Pinata::SetElementLocText(this, element, name): the control at `element` shows the scene's text.
int32_t XuiClass_Scene_Pinata__SetElementLocTextControl(uiXuiScenePinata_s* self, const uiXuiHandle* element, const char* name) {
  XuiClass_Scene_Pinata__GetTextForElement(self, uiTextBuffer(), kUiTextBufferSize, element, name);
  return uiSetText(*element, uiTextBuffer());
}
DETIP_NATIVE(sub_825C5CA0, XuiClass_Scene_Pinata__SetElementLocTextControl);

// XuiClass_Scene_Pinata::SetElementLocText(this, html, name, size): the scene's text called `name` (or "MISSING") with
// its icon tokens expanded into the html text.
uint32_t XuiClass_Scene_Pinata__SetElementLocTextHtml(uiXuiScenePinata_s* self, uiXuiHtmlText_s* html, const char* name, uint32_t iconSize) {
  char id[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(self, id);
  const auto* asset = static_cast<const loc::locText_s*>(XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.desc.package, reinterpret_cast<const uint8_t*>(id)));
  const char* tag = name != nullptr ? name : kTagMissing;
  char mangled[kMangledSize];
  loc::meMangleTagName(kTagText, tag, mangled, kMangledSize);
  loc::meGetStringFromTagInOpenAsset(asset, mangled, uiTextBuffer(), kUiTextBufferSize, 0);
  return uiTextExpandIconTokens(html, uiTextBuffer(), 0, 1, iconSize, 1);
}
DETIP_NATIVE(sub_825C5CF8, XuiClass_Scene_Pinata__SetElementLocTextHtml);

// SearchQuick::CreateInstance(hObj, out): a new quick search scene (scene 112). S_OK, or E_OUTOFMEMORY.
int32_t SearchQuick__CreateInstance(uiXuiHandle object, void** out) {
  *out = nullptr;
  // Cleared, as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h).
  uiSearchQuick_s* scene = static_cast<uiSearchQuick_s*>(gl::glMemAllocCleared(sizeof(uiSearchQuick_s)));
  gl::glMemGetAllocSize(scene);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&scene->pinata, 112);
  scene->pinata.scene.vtable = SearchQuickGetFuncs();
  scene->statusHeading = 0;
  scene->pinata.scene.handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_825CA3A0, SearchQuick__CreateInstance);

// XuiClass_Scene_Pinata::scalar_deleting_dtor(this, flags): the scene destroyed, and freed when bit 0 of flags is set.
// Returns this.
uiXuiScenePinata_s* XuiClass_Scene_Pinata__scalar_deleting_dtor(uiXuiScenePinata_s* self, uint32_t flags) {
  XuiClass_Scene_Pinata__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825CA418, XuiClass_Scene_Pinata__scalar_deleting_dtor);

namespace {

// A new custom live search started and the four search abilities (80, 81, 79 and 82) switched off.
void StartSearch(uiSearchQuick_s* self) {
  uint32_t params[2] = {0, 0};
  live::liveSearchInstEnd();
  game::gameLiveMainBeginCustomSearch(params);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, 80, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, 81, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, 79, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, 82, 0);
}

}  // namespace

// SearchQuick::OnInit(this, params): the callback and its argument kept, the status heading found and set, any live
// search ended and four search abilities switched off. Returns 1.
uint32_t SearchQuick__OnInit(uiSearchQuick_s* self, const uiSearchQuickInit_s* params) {
  self->callback = params->callback;
  self->argument = params->argument;
  uiXuiElementGetChildById(self->pinata.scene.handle, kNameStatusHeading, &self->statusHeading);
  self->searching = 1;
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->pinata, kNameStatusHeading, nullptr);
  StartSearch(self);
  return 1;
}
DETIP_NATIVE(sub_825CA470, SearchQuick__OnInit);

// SearchQuick::OnTick(this): while searching, once the live search is done (state 2) its result goes to the callback
// and the scene closes; without a result the status says so (2).
void SearchQuick__OnTick(uiSearchQuick_s* self) {
  if (static_cast<int32_t>(self->searching) != 1 || live::liveSearchInstGetState() != 2) {
    return;
  }
  const int32_t result = SearchQuick___MePickResult(self);
  if (result == -1) {
    SearchQuick___MeSetStatus(self, 2);
    return;
  }
  self->callback(self->argument, 1, static_cast<uint32_t>(result));
  XuiClass_Scene__Close(&self->pinata.scene);
}
DETIP_NATIVE(sub_825CA540, SearchQuick__OnTick);

// XuiClass_Scene_Pinata::_MeSetActions(this, set): the scene's actions taken from the action set's list (the set's
// name stripped, "aid_action_pinata_list_ui<name>") or for set 0 from the scene's own default list; when they changed
// the button menu is told.
void XuiClass_Scene_Pinata___MeSetActions(uiXuiScenePinata_s* self, uint32_t set) {
  Ptr<char> name = nullptr;
  const void* actions = nullptr;
  if (set != 0) {
    gl::glStringDupe(&name, ActionSetName(set));
    gl::glStringStripChars(name);
  }
  if (name != nullptr) {
    char aid[128];
    asset::assetIdPrintf(aid, "aid_action_pinata_list_ui%s", name.get());
    actions = XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.desc.package, reinterpret_cast<const uint8_t*>(aid));
  } else {
    actions = XuiClass_Scene_Pinata__MeGetDefaultResource(self, self->scene.sceneId, kAidActionList);
  }
  bool changed = false;
  if (actions != nullptr) {
    if (self->actions == nullptr) {
      uint8_t* copy = static_cast<uint8_t*>(gl::glMemAlloc(kXuiActionsSize));
      gl::glMemGetAllocSize(copy);
      self->actions = copy;
    }
    uint8_t* target = self->actions;
    if (target != actions) {
      std::memcpy(target, actions, kXuiActionsSize);
    }
    self->actionSet = set;
    changed = true;
  }
  if (name != nullptr) {
    gl::glMemFree(name);
  }
  if (changed) {
    XuiButtonMenuProxy_s* proxy = XuiClass_Scene_Pinata___MeGetButtonMenuProxy(self);
    if (proxy != nullptr) {
      XuiButtonMenuProxy__NotifyActionChange(proxy, self->scene.id, 1);
    }
  }
}
DETIP_NATIVE(sub_825C5668, XuiClass_Scene_Pinata___MeSetActions);

// XuiClass_Scene_Pinata::GetActionCommandLoctext(this): the command texts of the scene's action set (or of the scene
// itself), "aid_loctext_pinata_text_commands_ui_<name>" in the scene's package; null for a package without command
// texts.
const void* XuiClass_Scene_Pinata__GetActionCommandLoctext(uiXuiScenePinata_s* self) {
  if (uiXuiPackageGet(self->scene.desc.package)->data == nullptr) {
    return nullptr;
  }
  char* buffer = uiNameBuffer();
  buffer[0] = 0;
  const uint32_t set = self->actionSet;
  const char* name = set == 0 ? SceneName(self) : ActionSetName(set);
  libcmt::strncpy_s(buffer, kUiTextBufferSize, name, kUiTextBufferSize - 1);
  gl::glStringStripChars(buffer);
  char aid[128];
  asset::assetIdPrintf(aid, "%s_%s", kAidCommandTexts, buffer);
  return XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.desc.package, reinterpret_cast<const uint8_t*>(aid));
}
DETIP_NATIVE(sub_825C5A18, XuiClass_Scene_Pinata__GetActionCommandLoctext);

// XuiClass_Scene_Pinata::SetElementLocText (IDA: rex_XuiClass_Scene_Pinata_SetElementLocText)(this, id, name): the
// child `id` shows the scene's text `name`, as an XuiText or as an XuiControl; 0 for a child of neither class.
int32_t XuiClass_Scene_Pinata__SetElementLocTextById(uiXuiScenePinata_s* self, const char16_t* id, const char* name) {
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(self->scene.handle, id, &child);
  const uiXuiClass_s* textClass = uiXuiFindClass(u"XuiText");
  const uiXuiHandle element = child;
  if (ClassIs(uiXuiGetObjectClass(element), textClass)) {
    return XuiClass_Scene_Pinata__SetElementLocText(self, &child, name);
  }
  const uiXuiClass_s* controlClass = uiXuiFindClass(u"XuiControl");
  if (ClassIs(uiXuiGetObjectClass(element), controlClass)) {
    return XuiClass_Scene_Pinata__SetElementLocTextControl(self, &child, name);
  }
  return 0;
}
DETIP_NATIVE(sub_825C5DA0, XuiClass_Scene_Pinata__SetElementLocTextById);

// XuiClass_Scene_Pinata::_MeHandleAppScenePromotedFromJournal(this, msg): when the scene promoted sits in a slot of
// state 3, 18 or 22 this scene hides; in state 1 or a trap area's it shows only while the button menu's handle list (scene 33's
// list) is empty; otherwise it shows. Shown, it takes the focus the first time.
void XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal(uiXuiScenePinata_s* self, const obj::objMsg_s* message) {
  const uiXuiScenePromotedMsg_s* msg = reinterpret_cast<const uiXuiScenePromotedMsg_s*>(message);
  const int32_t state = SlotStateOfScene(msg->scene);
  uint32_t show = 1;
  if (state == 3 || state == 18 || state == 22) {
    show = 0;
  } else if (state == 1 || app::IsTrapArea(state)) {
    const uiXuiHandleList_s* manager = self->scene.system->handleManager->lists[33];
    uint32_t top = 0xFFFFFFFFu;
    if (manager != nullptr) {
      const ds::dsList_s* stack = manager->list;
      if (stack != nullptr && stack->listSize != 0) {
        top = reinterpret_cast<const uiXuiHandleNode_s*>(stack->base.get())->handle;
      }
    }
    show = top == 0xFFFFFFFFu ? 1u : 0u;
  }
  if (show != 0 && self->scene.focusGiven == 0) {
    self->scene.takesFocus = 1;
    XuiFocusManager__GiveFocusTo(self->scene.system->focusManager, self->scene.id);
    self->scene.focusGiven = 1;
  }
  if (uiXuiElementIsShown(self->scene.handle) != static_cast<int32_t>(show)) {
    XuiElementSetShow(self->scene.handle, show);
  }
}
DETIP_NATIVE(sub_825C5E88, XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal);

namespace {

// The quick search's callback told.
void QuickAnswer(uiSearchQuick_s* self, uint32_t kind, uint32_t result) {
  self->callback(self->argument, kind, result);
}

}  // namespace

// SearchQuick::GameMessageHandler(this, msg): a pad message or the active user's pad message closes the search (the
// callback told it closed). Of the buttons, retry (79) searches again, select (80) answers a random result, back (81)
// goes back (or closes) and exit (82) closes, each handled. Then the pinata scene's handler. (Stage 1 returns that
// handler's leftover register; the slot is void natively.)
void SearchQuick__GameMessageHandler(uiSearchQuick_s* self, obj::objMsg_s* message) {
  const int32_t id = static_cast<int32_t>(message->id);
  if (id == kMsgPad || id == kMsgUserPad) {
    const uiXuiPadMsg_s* pad = reinterpret_cast<const uiXuiPadMsg_s*>(message);
    bool close = false;
    if (id == kMsgPad) {
      close = pad->value != 0;
    } else {
      const uint32_t shift = uiSystemInstGetUserIndex() & 63;
      const uint32_t bit = shift < 32 ? 1u << shift : 0u;
      close = (bit & pad->value) != 0;
    }
    if (close) {
      QuickAnswer(self, kQuickClosed, 0xFFFFFFFFu);
      XuiClass_Scene__Close(&self->pinata.scene);
    }
    XuiClass_Scene_Pinata__GameMessageHandler(&self->pinata, message);
    return;
  }
  if (id != kMsgButton) {
    XuiClass_Scene_Pinata__GameMessageHandler(&self->pinata, message);
    return;
  }
  uiXuiButtonActionMsg_s* msg = reinterpret_cast<uiXuiButtonActionMsg_s*>(message);
  const int32_t* data = msg->action;
  const uint32_t button = (data != nullptr ? static_cast<uint32_t>(data[0]) : kButtonNone) - kButtonRetry;
  switch (button) {
    case 0:
      // Retry: the status heading reset and a new custom search started, the search abilities off.
      self->searching = 1;
      XuiClass_Scene_Pinata__SetElementLocTextById(&self->pinata, kNameStatusHeading, nullptr);
      StartSearch(self);
      break;
    case 1: {
      // Select: one of the results at random (the inlined random float times the count, toward zero).
      const int32_t count = *live::liveSearchResultsGetCount();
      uint32_t* seed = ml::mlRndGetGlobalPtr();
      const float range = static_cast<float>(count);
      const float unit = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
      const int32_t pick = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * range));
      QuickAnswer(self, kQuickResult, static_cast<uint32_t>(pick));
      XuiClass_Scene__Close(&self->pinata.scene);
      break;
    }
    case 2: {
      QuickAnswer(self, kQuickBack, 0xFFFFFFFFu);
      const uint32_t nested = self->pinata.scene.childScene;
      if (IsSceneId(nested)) {
        XuiClass_Scene__NavigateBackToScene(&self->pinata.scene, nested);
      } else {
        XuiClass_Scene__Close(&self->pinata.scene);
      }
      break;
    }
    case 3:
      QuickAnswer(self, kQuickCancel, 0xFFFFFFFFu);
      XuiClass_Scene__Close(&self->pinata.scene);
      break;
    default:
      XuiClass_Scene_Pinata__GameMessageHandler(&self->pinata, message);
      return;
  }
  msg->handled = 1;
  XuiClass_Scene_Pinata__GameMessageHandler(&self->pinata, message);
}
DETIP_NATIVE(sub_825CA5D8, SearchQuick__GameMessageHandler);

const uiXuiSceneFuncs_s* SearchQuickGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_Scene_PinataGetFuncs());
    funcs->onInit = +[](uiXuiScene_s* self, void* init) { return SearchQuick__OnInit(reinterpret_cast<uiSearchQuick_s*>(self), static_cast<const uiSearchQuickInit_s*>(init)); };
    funcs->onTick = +[](uiXuiScene_s* self, float) { SearchQuick__OnTick(reinterpret_cast<uiSearchQuick_s*>(self)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* self, obj::objMsg_s* msg) { SearchQuick__GameMessageHandler(reinterpret_cast<uiSearchQuick_s*>(self), msg); };
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
