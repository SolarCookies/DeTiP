// ui_xui_ingame_slotmachine, native: the slot machine shop's text panels (title, sale, section, item description, item
// price, balance) and their class registration. Each panel is a pinata scene drawn by hand that never takes the focus.

#include <cstdint>

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneTitle = 38;
constexpr uint32_t kSceneSale = 39;
constexpr uint32_t kSceneSection = 40;
constexpr uint32_t kSceneItemDesc = 41;
constexpr uint32_t kSceneItemPrice = 42;
constexpr uint32_t kSceneBalance = 43;

uiXuiClassStatics_s g_titleClass;      // 0x83D21678, 0x83D21674
uiXuiClassStatics_s g_saleClass;       // 0x83D21670, 0x83D2166C
uiXuiClassStatics_s g_sectionClass;    // 0x83D21668, 0x83D21664
uiXuiClassStatics_s g_itemDescClass;   // 0x83D21660, 0x83D2165C
uiXuiClassStatics_s g_itemPriceClass;  // 0x83D21658, 0x83D21654
uiXuiClassStatics_s g_balanceClass;    // 0x83D21650, 0x83D2164C

// A panel's table: the pinata scene's with the panel's OnInit.
template <typename T, uint32_t (*OnInit)(T*)>
const uiXuiSceneFuncs_s* PanelTable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return OnInit(SceneAs<T>(scene)); };
  });
}

// vtbl_SlotMachineTitle (0x821589D8, the section and item description panels share it), vtbl_SlotMachineSale
// (0x82158938), vtbl_SlotMachineItemPrice (0x82158A78) and vtbl_SlotMachineBalance (0x82158B18).
const uiXuiSceneFuncs_s* TitleTable() {
  return PanelTable<uiSlotMachineTitle_s, SlotMachineTitle__OnInit>();
}

const uiXuiSceneFuncs_s* SaleTable() {
  return PanelTable<uiSlotMachinePanel_s, SlotMachineSale__OnInit>();
}

const uiXuiSceneFuncs_s* ItemPriceTable() {
  return PanelTable<uiSlotMachinePanel_s, SlotMachineItemPrice__OnInit>();
}

const uiXuiSceneFuncs_s* BalanceTable() {
  return PanelTable<uiSlotMachinePanel_s, SlotMachineBalance__OnInit>();
}

// The CreateInstance of a one child panel: drawn by hand, its child not found yet.
int32_t CreateTitlePanel(uiXuiHandle object, void** out, uint32_t sceneId) {
  return CreateSceneInstance<uiSlotMachineTitle_s>(object, out, sceneId, TitleTable(), [](uiSlotMachineTitle_s* panel) {
    panel->text = 0;
    panel->scene.scene.unknown_160 = 1;
  });
}

// The CreateInstance of a two child panel.
int32_t CreateTwoChildPanel(uiXuiHandle object, void** out, uint32_t sceneId, const uiXuiSceneFuncs_s* table) {
  return CreateSceneInstance<uiSlotMachinePanel_s>(object, out, sceneId, table, [](uiSlotMachinePanel_s* panel) {
    panel->second = 0;
    panel->text = 0;
    panel->scene.scene.unknown_160 = 1;
  });
}

// A child given its localised text, through the shared text buffer.
void SetLocalisedText(uiSlotMachinePanel_s* self, uiXuiHandle* element) {
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, element, nullptr);
  XuiTextElementSetText(element, uiTextBuffer());
}

}  // namespace

// SlotMachineTitle::CreateInstance(handle, out): a title panel (scene 38). kXuiOk, or kXuiOutOfMemory.
int32_t SlotMachineTitle__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTitlePanel(object, out, kSceneTitle);
}
DETIP_NATIVE(sub_826339D8, SlotMachineTitle__CreateInstance);

// SlotMachineSale::CreateInstance(handle, out): a sale panel (scene 39).
int32_t SlotMachineSale__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTwoChildPanel(object, out, kSceneSale, SaleTable());
}
DETIP_NATIVE(sub_82633A58, SlotMachineSale__CreateInstance);

// SlotMachineSection::CreateInstance(handle, out): a section panel (scene 40), a title panel of its own scene id.
int32_t SlotMachineSection__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTitlePanel(object, out, kSceneSection);
}
DETIP_NATIVE(sub_82633AE0, SlotMachineSection__CreateInstance);

// SlotMachineItemDesc::CreateInstance(handle, out): an item description panel (scene 41), a title panel of its own
// scene id.
int32_t SlotMachineItemDesc__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTitlePanel(object, out, kSceneItemDesc);
}
DETIP_NATIVE(sub_82633B60, SlotMachineItemDesc__CreateInstance);

// SlotMachineItemPrice::CreateInstance(handle, out): an item price panel (scene 42).
int32_t SlotMachineItemPrice__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTwoChildPanel(object, out, kSceneItemPrice, ItemPriceTable());
}
DETIP_NATIVE(sub_82633BE0, SlotMachineItemPrice__CreateInstance);

// SlotMachineBalance::CreateInstance(handle, out): a balance panel (scene 43).
int32_t SlotMachineBalance__CreateInstance(uiXuiHandle object, void** out) {
  return CreateTwoChildPanel(object, out, kSceneBalance, BalanceTable());
}
DETIP_NATIVE(sub_82633C68, SlotMachineBalance__CreateInstance);

// SlotMachineTitle::OnInit(this): never focused; the "text" child found. Returns 1.
uint32_t SlotMachineTitle__OnInit(uiSlotMachineTitle_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);  // 0x8214A220
  return 1;
}
DETIP_NATIVE(sub_82633CF0, SlotMachineTitle__OnInit);

// SlotMachineSale::OnInit(this): never focused; "text" and "variation" found, the text localised. Returns 1.
uint32_t SlotMachineSale__OnInit(uiSlotMachinePanel_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);         // 0x8214A220
  uiXuiElementGetChildById(self->scene.scene.handle, u"variation", &self->second);  // 0x821588FC
  SetLocalisedText(self, &self->text);
  return 1;
}
DETIP_NATIVE(sub_82633D30, SlotMachineSale__OnInit);

// SlotMachineItemPrice::OnInit(this): never focused; "text" and "staticText" found, the static text localised.
// Returns 1.
uint32_t SlotMachineItemPrice__OnInit(uiSlotMachinePanel_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);          // 0x8214A220
  uiXuiElementGetChildById(self->scene.scene.handle, u"staticText", &self->second);  // 0x82158920
  SetLocalisedText(self, &self->second);
  return 1;
}
DETIP_NATIVE(sub_82633DB0, SlotMachineItemPrice__OnInit);

// SlotMachineBalance::OnInit(this): never focused; "text" and "staticText" found. Returns 1.
uint32_t SlotMachineBalance__OnInit(uiSlotMachinePanel_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);          // 0x8214A220
  uiXuiElementGetChildById(self->scene.scene.handle, u"staticText", &self->second);  // 0x82158920
  return 1;
}
DETIP_NATIVE(sub_82633E30, SlotMachineBalance__OnInit);

// uiXuiIngameSlotMachineRegisterClasses(): the six panels registered over XuiScene, all destroyed by XuiShared's
// DestroyInstance.
void uiXuiIngameSlotMachineRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"SlotMachineTitle", u"XuiScene", SlotMachineTitle__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_titleClass},              // 0x8212E530
      {u"SlotMachineSale", u"XuiScene", SlotMachineSale__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_saleClass},                 // 0x8212E554
      {u"SlotMachineSection", u"XuiScene", SlotMachineSection__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_sectionClass},        // 0x8212E574
      {u"SlotMachineItemDesc", u"XuiScene", SlotMachineItemDesc__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_itemDescClass},     // 0x8212E59C
      {u"SlotMachineItemPrice", u"XuiScene", SlotMachineItemPrice__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_itemPriceClass},  // 0x8212E5C4
      {u"SlotMachineBalance", u"XuiScene", SlotMachineBalance__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_balanceClass},        // 0x821588D4
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_82633E90, uiXuiIngameSlotMachineRegisterClasses);

// The panels' fields the slot machine avatar reads inline (it holds each panel untyped): any scene's render texture
// (+392), which its model's overrides show; the text of a title, section or item description panel (+472), the sale
// panel's variation (+472, the percentage off) and the item price panel's text (+476).
void* uiSlotMachineSceneGetTexture(const void* scene) {
  return static_cast<const uiXuiScene_s*>(scene)->dbTexture.get();
}

uiXuiHandle* uiSlotMachineTitleGetText(void* panel) {
  return &static_cast<uiSlotMachineTitle_s*>(panel)->text;
}

uiXuiHandle* uiSlotMachineSaleGetVariation(void* panel) {
  return &static_cast<uiSlotMachinePanel_s*>(panel)->second;
}

uiXuiHandle* uiSlotMachineItemPriceGetText(void* panel) {
  return &static_cast<uiSlotMachinePanel_s*>(panel)->text;
}

}  // namespace detip::native::ui
