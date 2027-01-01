#pragma once

// ui_xui_ingame avatar, competition and party map scenes, native: what the game's own XUI classes (the UI classes
// conversion, stage 1 game/ui/ui_xui/ui_xui_class and ui_xui_system) give these scenes that no native header has yet.
// The UI service (ui::uiXui*) is game/ui/ui_xui/ui_xui_pending.h; the scene and list base classes, their tables and
// the functions the UI classes conversion has made native are game/ui/ui_xui/ui_xui.h and ui_xui_types.h, included
// here. What is declared below is still to come from that conversion (the scrolly list, the slider, the html text's
// own calls) or is read inline from its structures.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

struct uiXuiScrollyList_s;      // a scrolly list object (XuiClassPinataScrollyList)
struct uiXuiScrollyListItem_s;  // one of its items

// XuiShared::XuiClassDestroyInstance(instance) (sub_825E8C68): the DestroyInstance of most classes here, which deletes
// the instance through its deleting destructor.
int32_t XuiShared_XuiClassDestroyInstance(void* instance);

// JournalVillageGossipList::DestroyInstance(instance) (sub_82612C08): the DestroyInstance the link shares between the
// village gossip list and the avatar list's list control.
int32_t JournalVillageGossipList__DestroyInstance(void* instance);

// XuiClassPinataHyperList_c::DispatchMessageMap(list, msg) (sub_825B6F28): the hyper list's message map, which the
// avatar list's list control uses as its own.
int32_t XuiClassPinataHyperList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// CXuiControl::AttachVisual(control) (sub_825BC408): the control's visual attached; given the handle field.
int32_t CXuiControl__AttachVisual(const uiXuiHandle* control);

// XuiSystem_c::uiXuiSystemImageElementSetTexture(element, texture) (sub_82298600): an image element shows the texture
// asset's data.
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);

// The game's XUI system (g_xuiSystem, MeUiSystemInst +40 at 0x83DBD4E8; null before the ui starts). Read inline. (As
// in the other pending headers.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// XuiHandleManager_c::GetObj(manager, id) (sub_82297CC8): the handle of a scene's id. (As in ui_xui_module_pending.h.)
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiHTMLText::_MeClearTextureCache(html) (sub_825BDB60), and the element an html text draws into (its +4116, written
// inline). The html text object itself is the UI's (uiXuiHtmlTextCreate, uiXuiHtmlTextDestroy).
void XuiHTMLText___MeClearTextureCache(uiXuiHtmlText_s* html);
void XuiHTMLTextSetElement(uiXuiHtmlText_s* html, uiXuiHandle element);

// XuiElementSetShow::SetShow(element, show) (sub_825C4018): the copy of the XDK's show helper the game's ui code calls.
// Native in this group (ui_xui_ingame_competition_lobby_slot.cpp). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
void XuiElementSetShow(uiXuiHandle element, uint32_t show);

// The XUI slider class (its static at 0x83D2675C) and its element object's fields: Xui::XuiSliderElement::SetValue
// (sub_826CD530), its range (+16 the minimum, +20 the maximum), value (+24), step (+28), acceleration delay (+32) and
// acceleration (+36), written and read inline (CXuiSlider::SetRange, SetStep and SetAccel). Native in the UI runtime
// (ui/ui_slider.cpp).
uiXuiClass_s* uiXuiSliderClass();
void uiXuiSliderElementSetValue(void* slider, int32_t value);
void uiXuiSliderElementSetRangeFields(void* slider, int32_t min, int32_t max);
int32_t uiXuiSliderElementGetValue(const void* slider);
void uiXuiSliderElementSetStepField(void* slider, int32_t step);
void uiXuiSliderElementSetAccelFields(void* slider, int32_t accelDelay, int32_t accel);

// CXuiSlider::GetValue as the competition show inlines it (sub_823B9698): the value of the slider a handle is, or
// kXuiSliderNoValue when it is no slider (the show then keeps its running value).
inline constexpr uint32_t kXuiSliderNoValue = 0xFFFFFFFFu;
uint32_t uiXuiSliderValueOf(uiXuiHandle handle);

// An element object's opacity (its +20). Read inline.
float uiXuiElementObjectGetOpacity(const void* element);

// XuiClassPinataScrollyList (the UI classes conversion): AddItem(list, images, imageCount, text, data, index)
// (sub_825C3640) and _MeRefreshListAppearance(list, a) (sub_825C3DC8); its items (+524, of the size at +536, as many as
// the half word at +540) and an item's two images (+128, +132) and gone flag (+144), read and written inline.
int32_t XuiClassPinataScrollyList__AddItem(uiXuiScrollyList_s* list, const void* const* images, uint32_t imageCount, const char16_t* text, void* data, int32_t index);
void XuiClassPinataScrollyList___MeRefreshListAppearance(uiXuiScrollyList_s* list, uint32_t a);
int32_t XuiClassPinataScrollyListGetItemCount(const uiXuiScrollyList_s* list);
uiXuiScrollyListItem_s* XuiClassPinataScrollyListGetItemAt(uiXuiScrollyList_s* list, int32_t index);
void XuiClassPinataScrollyListItemSetImages(uiXuiScrollyListItem_s* item, const void* first, const void* second);
void XuiClassPinataScrollyListItemSetGone(uiXuiScrollyListItem_s* item);

// JudgeSelection::ScrollyListGetObjectFromHandle(handle) (sub_825D8D80): the scrolly list object of a handle. Native in
// this group (ui_xui_ingame_competition_judgeselection.cpp).
uiXuiScrollyList_s* ScrollyListGetObjectFromHandle(uiXuiHandle handle);

}  // namespace detip::native::ui
