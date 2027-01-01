#pragma once

// ui_xui_ingame_avatar_info, native: the functions of the avatar info screen (AvatarInfo, scene 30) and its tab list
// (AvatarInfoTabList), each marked with its guest symbol where it is defined (ui_xui_ingame_avatar_info.cpp).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_types.h"

namespace detip::native::ui {

struct uiXuiAvatarViewer_s;

// The open avatar info screen (the guest word at 0x83DC35E0), null for none: set by AvatarInfo::OnInit, cleared by its
// OnDestroy, read by a rename (pinatajuiceRenameAvatar) to show the new name at once.
void uiGameSetOpenAvatarInfo(uiAvatarInfo_s* info);
uiAvatarInfo_s* uiGameGetOpenAvatarInfo();

int32_t AvatarInfo__OnPressing(uiAvatarInfo_s* self, uiXuiHandle object, uint32_t button);
void AvatarInfo__GameMessageHandler(uiAvatarInfo_s* self, obj::objMsg_s* msg);
uiXuiAvatarViewer_s* XuiClassPinataAvatarViewer_c__GetObjectFromHandle(uiXuiHandle handle);
uiAvatarInfoDisplay_s* AvatarInfoDisplay___MeEnsureAvatarInfoDisplay(uiXuiHandle handle);
int32_t AvatarInfoTabList__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfo__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfo__DispatchMessageMap(uiAvatarInfo_s* self, uiXuiMessage_s* msg);
void AvatarInfo__OnDestroy(uiAvatarInfo_s* self);
uint32_t AvatarInfo__OnSetFocus(uiAvatarInfo_s* self);
void AvatarInfo__OnOpenShow(uiAvatarInfo_s* self);
void AvatarInfo__OnClosing(uiAvatarInfo_s* self, uint32_t hide);
void AvatarInfo__OnTick(uiAvatarInfo_s* self, float seconds);
void AvatarInfo___MeShowName(uiAvatarInfo_s* self);
uint32_t AvatarInfo__OnNotifySelChanged(uiAvatarInfo_s* self);
void AvatarInfo__SetCursorStuff(uiAvatarInfo_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void AvatarInfo___MeRefreshRenameButton(uiAvatarInfo_s* self);
uiAvatarInfoTabList_s* AvatarInfoTabList__scalar_deleting_dtor(uiAvatarInfoTabList_s* self, uint32_t flags);
uint32_t AvatarInfoTabList___MeInitHyperListUnit(uiAvatarInfoTabList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
uint32_t AvatarInfoTabList__GetItemCount(uiAvatarInfoTabList_s* self);
int32_t AvatarInfoTabList__AddTab(uiAvatarInfoTabList_s* self, uint32_t id, const char16_t* text, const uint8_t* icon, const uint8_t* selectedIcon);
void AvatarInfoTabList_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void j_AvatarInfo__SetCursorStuff(uiAvatarInfo_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void uiXuiIngameAvatarInfoRegisterClasses();
void AvatarInfo__EnableCommands(uiAvatarInfo_s* self, uint32_t enable);
void meRenameHintFinishedCallback(void* context, uint32_t result, uint32_t value);
void AvatarInfo_meAvatarViewerCreatedAvatarCallback(uiXuiHandle viewer, void* user);
uint32_t AvatarInfo__OnInit(uiAvatarInfo_s* self, const uiAvatarInfoInit_s* init);
uint32_t AvatarInfo___MeUpdateInterfaceWithItems(uiAvatarInfo_s* self, const char* aid);

}  // namespace detip::native::ui
