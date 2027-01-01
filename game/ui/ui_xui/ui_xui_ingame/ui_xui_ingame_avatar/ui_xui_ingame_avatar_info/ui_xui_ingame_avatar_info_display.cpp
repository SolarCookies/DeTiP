// ui_xui_ingame_avatar_info_display, native: AvatarInfoDisplay, the tabbed info card of an avatar (a tab scene with one
// page per tab), its animal, helper and plant kinds, and the registration of the info classes.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kTabSceneFlagCustom = 4;  // the tab scene element's flag the card sets on init

uiXuiClassStatics_s g_displayClass;        // 0x83D1F9AC, 0x83D1F9A8
uiXuiClassStatics_s g_displayAnimalClass;  // 0x83D1F9A4, 0x83D1F9A0
uiXuiClassStatics_s g_displayHelperClass;  // 0x83D1F99C, 0x83D1F998
uiXuiClassStatics_s g_displayPlantClass;   // 0x83D1F994, 0x83D1F990
uiXuiClassStatics_s g_tabClass;            // 0x83D1F9FC, 0x83D1F9F8

// The card's table with the init of its kind (vtbl_AvatarInfoDisplay and its three kinds): the card's destroy and
// message handler.
template <uint32_t (*OnInit)(uiAvatarInfoDisplay_s*, const uiAvatarInfoInit_s*)>
const uiXuiSceneFuncs_s* DisplayFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return OnInit(SceneAs<uiAvatarInfoDisplay_s>(scene), static_cast<const uiAvatarInfoInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { AvatarInfoDisplay__OnDestroy(SceneAs<uiAvatarInfoDisplay_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AvatarInfoDisplay__GameMessageHandler(SceneAs<uiAvatarInfoDisplay_s>(scene), msg); };
  });
}

// The CreateInstance of the three card kinds: a pinata scene for scene `sceneId` with no avatar yet.
int32_t CreateDisplayKind(uiXuiHandle object, void** out, uint32_t sceneId, const uiXuiSceneFuncs_s* funcs) {
  return CreateSceneInstance<uiAvatarInfoDisplay_s>(object, out, sceneId, funcs, [](uiAvatarInfoDisplay_s* display) { display->avatar = nullptr; });
}

// The OnInit of the card kinds: the card's, then the first tab number set. Returns 1.
uint32_t InitDisplayKind(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData, uint32_t firstTab) {
  AvatarInfoDisplay__OnInit(self, initData);
  self->firstTab = firstTab;
  return 1;
}

}  // namespace

// AvatarInfoTab::GetObjectFromHandle(handle): the AvatarInfoTab of a handle.
uiAvatarInfoTab_s* AvatarInfoTab__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiAvatarInfoTab_s*>(ObjectOfClass(handle, g_tabClass, u"AvatarInfoTab", u"XuiScene"));
}
DETIP_NATIVE(sub_825DA200, AvatarInfoTab__GetObjectFromHandle);

// AvatarInfoDisplay::CreateInstance(hObj, out): a bare card (no scene constructor runs): only its table and handle.
// kXuiOk, or kXuiOutOfMemory.
int32_t AvatarInfoDisplay__CreateInstance(uiXuiHandle object, void** out) {
  uiAvatarInfoDisplay_s* display = AllocInstance<uiAvatarInfoDisplay_s>(out);
  if (display == nullptr) {
    return kXuiOutOfMemory;
  }
  display->scene.scene.handle = 0;
  display->scene.scene.vtable = DisplayFuncs<AvatarInfoDisplay__OnInit>();
  display->scene.scene.handle = object;
  *out = display;
  return kXuiOk;
}
DETIP_NATIVE(sub_825DA278, AvatarInfoDisplay__CreateInstance);

// AvatarInfoDisplayAnimal::CreateInstance(hObj, out): scene 13.
int32_t AvatarInfoDisplayAnimal__CreateInstance(uiXuiHandle object, void** out) {
  return CreateDisplayKind(object, out, 13, DisplayFuncs<AvatarInfoDisplayAnimal__OnInit>());
}
DETIP_NATIVE(sub_825DA2E8, AvatarInfoDisplayAnimal__CreateInstance);

// AvatarInfoDisplayHelper::CreateInstance(hObj, out): scene 14.
int32_t AvatarInfoDisplayHelper__CreateInstance(uiXuiHandle object, void** out) {
  return CreateDisplayKind(object, out, 14, DisplayFuncs<AvatarInfoDisplayHelper__OnInit>());
}
DETIP_NATIVE(sub_825DA360, AvatarInfoDisplayHelper__CreateInstance);

// AvatarInfoDisplayPlant::CreateInstance(hObj, out): scene 15.
int32_t AvatarInfoDisplayPlant__CreateInstance(uiXuiHandle object, void** out) {
  return CreateDisplayKind(object, out, 15, DisplayFuncs<AvatarInfoDisplayPlant__OnInit>());
}
DETIP_NATIVE(sub_825DA3D8, AvatarInfoDisplayPlant__CreateInstance);

// AvatarInfoDisplay::OnInit(this, initData): the avatar taken from the init data, the first tab 1, the loc text opened,
// and the tab scene element flagged. Returns 1.
uint32_t AvatarInfoDisplay__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData) {
  avatar::avatarInst_s* avatar = initData->avatar;
  self->scene.scene.takesFocus = 0;
  self->firstTab = 1;
  self->avatar = avatar;
  char aid[game::kAidTextChars];
  game::gameAssetRefGetAidString("avatarinfo_loctext", aid);
  self->locText = asset::assetManOpen(aid);
  void* tabScene = ElementObjectOfClass(self->scene.scene.handle, uiXuiTabSceneClass());
  if (tabScene != nullptr) {
    uiXuiTabSceneElementSetFlags(tabScene, uiXuiTabSceneElementGetFlags(tabScene) | kTabSceneFlagCustom);
  }
  return 1;
}
DETIP_NATIVE(sub_825DA450, AvatarInfoDisplay__OnInit);

// AvatarInfoDisplay::OnDestroy(this): the loc text closed.
void AvatarInfoDisplay__OnDestroy(uiAvatarInfoDisplay_s* self) {
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->locText));
}
DETIP_NATIVE(sub_825DA518, AvatarInfoDisplay__OnDestroy);

// AvatarInfoDisplay::GotoTab(this, tab): with an avatar, the tab's page gets it (ShowInfo) and the tab scene turns to
// the page. Returns the page, null without an avatar.
uiAvatarInfoTab_s* AvatarInfoDisplay__GotoTab(uiAvatarInfoDisplay_s* self, uint32_t tab) {
  if (self->avatar == nullptr) {
    return nullptr;
  }
  const uint32_t index = tab - self->firstTab;
  const uint32_t id = self->scene.scene.children[index];
  const uiXuiHandle pageObject = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, id);
  uiAvatarInfoTab_s* page = AvatarInfoTab__GetObjectFromHandle(pageObject);
  reinterpret_cast<const uiAvatarInfoTabVtable_s*>(page->scene.scene.vtable.get())->showInfo(page, self->avatar);
  const uiXuiHandle handle = self->scene.scene.handle;
  const uint32_t pageIndex = tab - self->firstTab;
  void* tabScene = ElementObjectOfClass(handle, uiXuiTabSceneClass());
  if (tabScene != nullptr) {
    uiXuiTabSceneElementGotoTab(tabScene, pageIndex, 0);
  }
  return page;
}
DETIP_NATIVE(sub_825DA540, AvatarInfoDisplay__GotoTab);

// AvatarInfoDisplay::GameMessageHandler(this, msg): the card lets go of its avatar when the avatar is destroyed, then
// the pinata scene's handler runs.
void AvatarInfoDisplay__GameMessageHandler(uiAvatarInfoDisplay_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarGone && reinterpret_cast<const uiObjMsgAvatar_s*>(msg)->avatar.get() == self->avatar.get()) {
    self->avatar = nullptr;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825DA618, AvatarInfoDisplay__GameMessageHandler);

// uiXuiIngameAvatarInfoDisplayRegisterClasses(): the card, its three kinds over the tab scene and AvatarInfoTab over
// XuiScene registered, then the pages' classes.
void uiXuiIngameAvatarInfoDisplayRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"AvatarInfoDisplay", u"XuiTabScene", AvatarInfoDisplay__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_displayClass},
      {u"AvatarInfoDisplayAnimal", u"XuiTabScene", AvatarInfoDisplayAnimal__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_displayAnimalClass},
      {u"AvatarInfoDisplayHelper", u"XuiTabScene", AvatarInfoDisplayHelper__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_displayHelperClass},
      {u"AvatarInfoDisplayPlant", u"XuiTabScene", AvatarInfoDisplayPlant__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_displayPlantClass},
      {u"AvatarInfoTab", u"XuiScene", AvatarInfoTab__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_tabClass},
  };
  RegisterClasses(classes);
  uiXuiIngameAvatarInfoTabContentsRegisterClasses();
}
DETIP_NATIVE(sub_825DA640, uiXuiIngameAvatarInfoDisplayRegisterClasses);

// uiXuiIngameAvatarInfoDisplayUnRegisterClasses(): the card classes, AvatarInfoTab and the pages' classes
// unregistered.
void uiXuiIngameAvatarInfoDisplayUnRegisterClasses() {
  static constexpr const char16_t* kNames[] = {
      u"AvatarInfoDisplay", u"AvatarInfoDisplayAnimal", u"AvatarInfoDisplayHelper", u"AvatarInfoDisplayPlant", u"AvatarInfoTab",
      u"AvatarInfoTabAnimalConditionStatus", u"AvatarInfoTabAnimalBasicInfo", u"AvatarInfoTabAnimalTag", u"AvatarInfoTabAnimalAccessories",
      u"AvatarInfoTabAnimalValue", u"AvatarInfoTabAnimalBonusInfo", u"AvatarInfoTabHelperBasicInfo", u"AvatarInfoTabHelperBonusInfo",
      u"AvatarInfoTabPlantBasicInfo",
  };
  for (const char16_t* name : kNames) {
    uiXuiUnregisterClass(name);
  }
}
DETIP_NATIVE(sub_825DA900, uiXuiIngameAvatarInfoDisplayUnRegisterClasses);

// AvatarInfoDisplayAnimal::OnInit(this, initData): the animal tabs start at 1.
uint32_t AvatarInfoDisplayAnimal__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData) {
  return InitDisplayKind(self, initData, 1);
}
DETIP_NATIVE(sub_825DA9C8, AvatarInfoDisplayAnimal__OnInit);

// AvatarInfoDisplayHelper::OnInit(this, initData): the helper tabs start at 7.
uint32_t AvatarInfoDisplayHelper__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData) {
  return InitDisplayKind(self, initData, 7);
}
DETIP_NATIVE(sub_825DAA00, AvatarInfoDisplayHelper__OnInit);

// AvatarInfoDisplayPlant::OnInit(this, initData): the plant tabs start at 9.
uint32_t AvatarInfoDisplayPlant__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData) {
  return InitDisplayKind(self, initData, 9);
}
DETIP_NATIVE(sub_825DAA38, AvatarInfoDisplayPlant__OnInit);

}  // namespace detip::native::ui
