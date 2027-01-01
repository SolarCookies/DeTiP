// ui_xui_ingame_journal_navigation, native: the journal's previous and next page buttons, which send their page message
// to the scene that owns them.

#include "core/native.h"
#include "game/obj/obj.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneNavigation = 66;
constexpr uint32_t kNoOwner = 0xFFFFFFFFu;
constexpr uint32_t kMsgPrevPage = 687;
constexpr uint32_t kMsgNextPage = 688;
constexpr uint32_t kHiddenFocusTag = 0x004D0000u;  // the top half of the focus entry that hides the buttons
constexpr uint32_t kEmptyFocus = 0xFFFFFFFFu;

// Both buttons disabled and hidden.
void HideButtons(JournalNavigation_s* self) {
  uiXuiControlSetEnable(self->prevButton, 0);
  uiXuiElementSetShow(self->prevButton, 0);
  uiXuiControlSetEnable(self->nextButton, 0);
  uiXuiElementSetShow(self->nextButton, 0);
}

// A button pressed for the scene's player when it is enabled and shown.
void PressButton(JournalNavigation_s* self, uiXuiHandle button) {
  if (uiXuiControlIsEnabled(button) == 0) {
    return;
  }
  if (uiXuiElementIsShown(button) == 0) {
    return;
  }
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* object = nullptr;
  uiXuiObjectFromHandle(button, &object);
  XuiClass_Button_c__Press(static_cast<uiXuiButton_s*>(object), self->base.scene.user);
}

// The navigation's vtable (vtbl_JournalNavigation, 0x82154B68).
const uiXuiSceneFuncs_s* JournalNavigationGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return JournalNavigation__OnInit(reinterpret_cast<JournalNavigation_s*>(scene)); };
    funcs->onDestroy = +[]([[maybe_unused]] uiXuiScene_s* scene) {};
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalNavigation__OnTick(reinterpret_cast<JournalNavigation_s*>(scene), seconds); };
    funcs->onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return JournalNavigation__OnPress(reinterpret_cast<JournalNavigation_s*>(scene), object); };
    funcs->gameMessageHandler = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] obj::objMsg_s* msg) {};
    return funcs;
  }();
  return table;
}

}  // namespace

// JournalNavigation::CreateInstance(handle, out): a new navigation (scene 66), no buttons and no owner yet. S_OK, or
// E_OUTOFMEMORY.
int32_t JournalNavigation__CreateInstance(uiXuiHandle object, void** out) {
  JournalNavigation_s* navigation = NewSceneInstance<JournalNavigation_s>(out);
  if (navigation == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&navigation->base, kSceneNavigation);
  navigation->base.scene.vtable = JournalNavigationGetFuncs();
  navigation->prevButton = 0;
  navigation->nextButton = 0;
  navigation->owner = kNoOwner;
  return BindSceneInstance(&navigation->base, object, out);
}
DETIP_NATIVE(sub_826109C8, JournalNavigation__CreateInstance);

// JournalNavigation::OnInit(this): the two buttons found and hidden until the owner wants them. Returns 1.
uint32_t JournalNavigation__OnInit(JournalNavigation_s* self) {
  uiXuiElementGetChildById(self->base.scene.handle, u"button_Prev", &self->prevButton);  // 0x82154B38
  uiXuiElementGetChildById(self->base.scene.handle, u"button_Next", &self->nextButton);  // 0x82154B50
  HideButtons(self);
  return 1;
}
DETIP_NATIVE(sub_82610A50, JournalNavigation__OnInit);

// JournalNavigation::OnTick(this, seconds): the buttons hidden while the top of the focus stack is a 0x4D entry (an
// empty stack counts as -1).
void JournalNavigation__OnTick(JournalNavigation_s* self, [[maybe_unused]] float seconds) {
  const ds::dsList_s* stack = self->base.scene.system->focusManager->focusStack;
  const uint8_t* top = stack->top;
  uint32_t entry = kEmptyFocus;
  if (top != stack->base.get()) {
    entry = *reinterpret_cast<const uint32_t*>(top - stack->blockSize);
  }
  if ((entry & 0xFFFF0000u) == kHiddenFocusTag) {
    HideButtons(self);
  }
}
DETIP_NATIVE(sub_82610AD8, JournalNavigation__OnTick);

// JournalNavigation::PressPrevButton(this): the previous button pressed when it can be.
void JournalNavigation__PressPrevButton(JournalNavigation_s* self) {
  PressButton(self, self->prevButton);
}
DETIP_NATIVE(sub_82610B78, JournalNavigation__PressPrevButton);

// JournalNavigation::PressNextButton(this): the next button pressed when it can be.
void JournalNavigation__PressNextButton(JournalNavigation_s* self) {
  PressButton(self, self->nextButton);
}
DETIP_NATIVE(sub_82610BE8, JournalNavigation__PressNextButton);

// JournalNavigation::OnPress(this, control): a press of the next (688) or previous (687) button sent as a message to
// the owner scene's GameMessageHandler, when the ui system is up. Returns 1.
uint32_t JournalNavigation__OnPress(JournalNavigation_s* self, uiXuiHandle control) {
  obj::objMsg_s msg;
  uint32_t owner = 0;
  if (control == self->nextButton) {
    owner = self->owner;
    obj::objMsgInit(&msg, kMsgNextPage);
  } else if (control == self->prevButton) {
    owner = self->owner;
    obj::objMsgInit(&msg, kMsgPrevPage);
  } else {
    return 1;
  }
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return 1;
  }
  uiXuiScenePinata_s* scene = static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(uiXuiHandleManagerGetObj(system->handleManager, owner)));
  scene->scene.vtable->gameMessageHandler(&scene->scene, &msg);
  return 1;
}
DETIP_NATIVE(sub_82610C58, JournalNavigation__OnPress);

}  // namespace detip::native::ui
