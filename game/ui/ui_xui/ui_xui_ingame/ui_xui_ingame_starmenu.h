#pragma once

// ui_xui_ingame_starmenu, native: the star menu (stage 1 ui_xui_ingame_starmenu.cpp), its dummy control and the XDK
// message helpers the link placed beside it. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"

namespace detip::native::obj {
struct objInst_s;
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

struct uiXuiSourceTextData_s;  // XM_GET_SOURCE_TEXT's data (ui_xui_class_pinata_views_types.h)
struct uiXuiButton_s;          // a button object (ui_xui_class_controls_types.h)

// StarMenuDummyControl.
int32_t StarMenuDummyControl__CreateInstance(uiXuiHandle object, void** out);
int32_t StarMenuDummyControl__DestroyInstance(void* object);
int32_t StarMenuDummyControl__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// StarMenu: its class and scene.
int32_t StarMenu__CreateInstance(uiXuiHandle object, void** out);
uiStarMenu_s* StarMenu__StarMenu(uiStarMenu_s* self);
uint32_t StarMenu__OnInit(uiStarMenu_s* self, const uiStarMenuInit_s* init);
void StarMenu__OnDestroy(uiStarMenu_s* self);
void StarMenu__OnTick(uiStarMenu_s* self, float seconds);
void StarMenu__OnTransToFinished(uiStarMenu_s* self);
void StarMenu__OnOpenShow(uiStarMenu_s* self);
void StarMenu__OnClosing(uiStarMenu_s* self, uint32_t closing);
uint32_t StarMenu__OnSetFocus(uiStarMenu_s* self, uint32_t from);
uint32_t StarMenu__OnPressing(uiStarMenu_s* self, uiXuiHandle handle, uint32_t key);
void StarMenu__GameMessageHandler(uiStarMenu_s* self, obj::objMsg_s* msg);
uint32_t StarMenu___MeCanHandleButton(uiStarMenu_s* self, uiXuiHandle source, uint32_t key, uint32_t player);
void StarMenu___MeOnStateChange(uiStarMenu_s* self, uint32_t newState, uint32_t oldState);
void uiXuiIngameStarMenuRegisterClasses();
uint32_t _uiXuiIngameStarMenuOpen(obj::objInst_s* objInst, avatar::avatarInst_s* target);

// StarMenu: building the rings and their leaves.
void StarMenu___MeRefreshOrBuildMenu(uiStarMenu_s* self, avatar::avatarInst_s* target, uint32_t wantedLeaf, uint32_t changeFocus);
uint32_t StarMenu___MeUpdateInterfaceForAvatar(uiStarMenu_s* self, avatar::avatarInst_s* target, uint32_t wantedLeaf, uint32_t param, uint32_t changeFocus);
uint32_t StarMenu___MeUpdateInterfaceWithItems(uiStarMenu_s* self, const uint8_t* itemsAid, uint32_t wantedLeaf, uint32_t changeFocus);
void StarMenu___MeSetLeafColour(uiStarMenu_s* self, uint32_t leaf, uint32_t colour);
void StarMenu___MeSetShowNewBackground(uiStarMenu_s* self, uiXuiButton_s* button, uint32_t show, uint32_t hint);
void StarMenu___MeTotalRefresh(uiStarMenu_s* self, uint32_t fromCursor);
void StarMenu___MeUpdateHintFlag(uiStarMenu_s* self);
float StarMenu__LeafFactor(uiStarMenu_s* self, uint32_t leaf, float value);
void StarMenu___MeGiveLeafFocus(uiStarMenu_s* self, uint32_t leaf, uint32_t playSfx, uint32_t force);
void StarMenu___MePointSelectionLeafAtSelectedLeaf(uiStarMenu_s* self);
uint32_t StarMenu___MeMapPadStickToLeaf(uiStarMenu_s* self, const ml::mlVec2* stick);

// StarMenu: what its leaves do.
void StarMenu___MeSetScreenBlurred(uiStarMenu_s* self, uint32_t blurred, uint32_t fade);
void StarMenu___MePlayCloseSfx(uiStarMenu_s* self);
void StarMenu___MeOpenService(uiStarMenu_s* self, uint32_t service);
void StarMenu__NotifyCrateMessageFinished(uiStarMenu_s* self, uint32_t result);
void StarMenu__NotifyCrateCashFinished(uiStarMenu_s* self, uint32_t result, int32_t amount);
void j_StarMenu__NotifyCrateCashFinished(void* self, uint32_t result, uint32_t amount);
uint32_t StarMenu__LiveCheckTarget(avatar::avatarInst_s* target);

// The crate's message sent (the menu as the crate's declaration has it, entity_avatar_pinata_crate_pending.h).
void uiXuiIngameStarmenuHandleCrateMessageCompleted(void* menu);

// The XDK helpers the link placed here, under the names of their addresses (other copies are native elsewhere).
const char16_t* XuiControlGetText_8263C408(uiXuiHandle handle);
void XuiMessageGetSourceText_8263C460(uiXuiMessage_s* msg, uiXuiSourceTextData_s* data, uint32_t item, uint32_t dataIndex, uint32_t itemData);
int32_t XuiControlSetImageObject_8263C4C0(uiXuiHandle handle);
void XuiMessageSetSourceImage_8263C520(uiXuiMessage_s* msg, uiXuiSourceImage_s* data);

}  // namespace detip::native::ui
