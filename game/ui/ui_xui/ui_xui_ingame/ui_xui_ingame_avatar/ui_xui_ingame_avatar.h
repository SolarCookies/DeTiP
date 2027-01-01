#pragma once

// ui_xui_ingame_avatar, native: the avatar scenes' functions (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_types.h"

namespace detip::native::ui {

// ui_xui_ingame_avatar_display.cpp
int32_t AvatarDisplay__CreateInstance(uiXuiHandle object, void** out);
uint32_t AvatarDisplay__OnInit(uiAvatarDisplay_s* self, const uiAvatarDisplayInit_s* params);
void AvatarDisplay__OnTick(uiAvatarDisplay_s* self, float step);
void AvatarDisplay__OnClosing(uiAvatarDisplay_s* self);
void AvatarDisplay__GameMessageHandler(uiAvatarDisplay_s* self, obj::objMsg_s* msg);
void AvatarDisplay___MeUpdatePosition(uiAvatarDisplay_s* self, float step);
float AvatarDisplay___MeGetSideOnX(uiAvatarDisplay_s* self, uint32_t* onScreen, const ml::mlVec* position, uint32_t flip, float distance, float width, float scale);
void AvatarDisplay___MeUpdateWantedHeight(uiAvatarDisplay_s* self, float step);
void uiXuiIngameAvatarDisplayRegisterClasses();
// The avatar display's class table, built on first use (native only: the guest's vtbl_AvatarDisplay is constant data);
// the displays derived from it start their own tables as a copy of it.
const uiAvatarDisplayVtable_s* AvatarDisplay_GetVtable();

// ui_xui_ingame_avatar_icon.cpp
int32_t AvatarIcon__CreateInstance(uiXuiHandle object, void** out);
uint32_t AvatarIcon__OnInit(uiAvatarIcon_s* self, const uiAvatarIconInit_s* params);
void AvatarIcon__OnDestroy(uiAvatarIcon_s* self);

// ui_xui_ingame_avatar_name.cpp
int32_t CXuiSlider__SetValue(const uiXuiHandle* slider, int32_t value);
int32_t CXuiSlider__SetRange(const uiXuiHandle* slider, int32_t min, int32_t max);
int32_t AvatarName__CreateInstance(uiXuiHandle object, void** out);
float AvatarName___MeGetYOffset(uiAvatarName_s* self);
void AvatarName__OnDestroy(uiAvatarName_s* self);
uint32_t AvatarName__OnInit(uiAvatarName_s* self, uiAvatarNameInit_s* params);

// ui_xui_ingame_avatar_meter.cpp
int32_t AvatarMeter__CreateInstance(uiXuiHandle object, void** out);
float AvatarMeter___MeGetYOffset(uiAvatarMeter_s* self);
uint32_t AvatarMeter__OnInit(uiAvatarMeter_s* self, const uiAvatarMeterInit_s* params);
void AvatarMeter__UpdateDisplay(uiAvatarMeter_s* self);
void AvatarMeter___MeSetMeterValue(uiAvatarMeter_s* self);

// ui_xui_ingame_avatar_hitcounter.cpp
int32_t AvatarHitCounter_meCompareNames(const void* a, const void* b);
const char16_t* AvatarHitCounter_meGetAvatarName(avatar::avatarInst_s* avatar);
int32_t AvatarHitCounter__CreateInstance(uiXuiHandle object, void** out);
float AvatarHitCounter___MeGetYOffset(uiAvatarHitCounter_s* self);
void AvatarFinder__GameMessageHandler(uiAvatarFinder_s* self, obj::objMsg_s* msg);
float AvatarFinder_meGetCameraFocus(uiAvatarFinder_s* self, ml::mlVec* out);
uint32_t AvatarHitCounter__OnInit(uiAvatarHitCounter_s* self, const uiAvatarCountInit_s* params);
void AvatarHitCounter__UpdateDisplay(uiAvatarHitCounter_s* self);
int32_t AvatarFinder_meMatchAvatar(void* context, avatar::avatarInst_s* avatar);
void AvatarFinder_meFindAvatars(uiAvatarFinder_s* self, int32_t kind, uint32_t residentsOnly, uint32_t namedOnly, uint32_t more);

// ui_xui_ingame_avatar_list.cpp
int32_t AvatarList_List__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarList__CreateInstance(uiXuiHandle object, void** out);
float AvatarList___MeGetYOffset(uiAvatarList_s* self);
uiAvatarListList_s* AvatarList_List__vector_deleting_dtor(uiAvatarListList_s* self, uint32_t flags);
void AvatarList_List__OnInitEx(uiAvatarListList_s* self, void* entry);
uint32_t AvatarList_List__GetItemCount(uiAvatarListList_s* self);
void AvatarList_List__RemoveEntry(uiAvatarListList_s* self, void* entry);
uint32_t AvatarList_List__InitListItem(uiAvatarListList_s* self, uint32_t index, uiXuiListItem_s* item);
void meListChanged(avatar::avatarInst_s* avatar, void* entry, uint32_t added);
uint32_t AvatarList__OnInit(uiAvatarList_s* self, const uiAvatarCountInit_s* params);
void AvatarList__UpdateDisplay(uiAvatarList_s* self);
void uiXuiIngameAvatarListRegisterClasses();

}  // namespace detip::native::ui
