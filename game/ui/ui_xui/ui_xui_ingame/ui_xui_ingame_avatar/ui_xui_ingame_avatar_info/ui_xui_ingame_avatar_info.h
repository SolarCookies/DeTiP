#pragma once

// ui_xui_ingame_avatar_info, native: the functions of the avatar info card and its pages (each marked with its guest
// symbol where it is defined). The info screen itself (AvatarInfo and its tab list) is ui_xui_ingame_avatar_info_screen.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_types.h"

namespace detip::native::ui {

// ui_xui_ingame_avatar_info_display.cpp
uiAvatarInfoTab_s* AvatarInfoTab__GetObjectFromHandle(uiXuiHandle handle);
int32_t AvatarInfoDisplay__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoDisplayAnimal__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoDisplayHelper__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoDisplayPlant__CreateInstance(uiXuiHandle object, void** out);
uint32_t AvatarInfoDisplay__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData);
void AvatarInfoDisplay__OnDestroy(uiAvatarInfoDisplay_s* self);
uiAvatarInfoTab_s* AvatarInfoDisplay__GotoTab(uiAvatarInfoDisplay_s* self, uint32_t tab);
void AvatarInfoDisplay__GameMessageHandler(uiAvatarInfoDisplay_s* self, obj::objMsg_s* msg);
void uiXuiIngameAvatarInfoDisplayRegisterClasses();
void uiXuiIngameAvatarInfoDisplayUnRegisterClasses();
uint32_t AvatarInfoDisplayAnimal__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData);
uint32_t AvatarInfoDisplayHelper__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData);
uint32_t AvatarInfoDisplayPlant__OnInit(uiAvatarInfoDisplay_s* self, const uiAvatarInfoInit_s* initData);

// ui_xui_ingame_avatar_info_tab.cpp
// The page's class table, built on first use (native only: the guest's vtbl_AvatarInfoTab is constant data).
const uiAvatarInfoTabVtable_s* AvatarInfoTab_GetVtable();
int32_t AvatarInfoTab__CreateInstance(uiXuiHandle object, void** out);
const char16_t* AvatarInfoTab__GetAvatarAgeFormattedYearsMonthsDays(uiAvatarInfoTab_s* self, const avatar::avatarInst_s* avatar);
const char16_t* AvatarInfoTab__FormatYearsMonthsDays(uiAvatarInfoTab_s* self, uint32_t years, uint32_t months, uint32_t days);
const char16_t* AvatarInfoTab__GetFormattedLocString_Text(uiAvatarInfoTab_s* self, const char* name, const char16_t* text);
const char16_t* AvatarInfoTab__GetFormattedLocString_TextNumberText(uiAvatarInfoTab_s* self, const char* name, const char16_t* text, int32_t value, const char16_t* extra);
const char16_t* AvatarInfoTab__GetFormattedLocString_Int(uiAvatarInfoTab_s* self, const char* name, int32_t value);
const char16_t* AvatarInfoTab__GetFormattedLocString_Unsigned(uiAvatarInfoTab_s* self, const char* name, uint32_t value);
const char16_t* AvatarInfoTab__GetFormattedLocString_TwoUnsigned(uiAvatarInfoTab_s* self, const char* name, uint32_t first, uint32_t second);
const char16_t* AvatarInfoTab__GetFormattedLocString_Tenths(uiAvatarInfoTab_s* self, const char* name, double value);

// ui_xui_ingame_avatar_info_tab/ui_xui_ingame_avatar_info_tab_contents.cpp
uiXuiHyperList_s* XuiClassPinataHyperList_c___MeEnsureXuiClassPinataHyperList_c(uiXuiHandle handle);
uiXuiReqsList_s* XuiClassPinataReqsList_c__GetObjectFromHandle(uiXuiHandle handle);
int32_t AvatarInfoTabAnimalConditionStatus__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabAnimalBasicInfo__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabAnimalTag__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabAnimalAccessories__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabAnimalValue__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabAnimalBonusInfo__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabHelperBasicInfo__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabHelperBonusInfo__CreateInstance(uiXuiHandle object, void** out);
int32_t AvatarInfoTabPlantBasicInfo__CreateInstance(uiXuiHandle object, void** out);
uint32_t AvatarInfoTabAnimalConditionStatus__OnInit(uiAvatarInfoTabAnimalConditionStatus_s* self);
void AvatarInfoTabAnimalConditionStatus__ShowInfo(uiAvatarInfoTabAnimalConditionStatus_s* self, avatar::avatarInst_s* avatar);
uint32_t AvatarInfoTabAnimalBasicInfo__OnInit(uiAvatarInfoTabAnimalBasicInfo_s* self);
void AvatarInfoTabAnimalBasicInfo__ShowInfo(uiAvatarInfoTabAnimalBasicInfo_s* self, avatar::avatarInst_s* avatar);
uint32_t AvatarInfoTabAnimalTag__OnInit(uiAvatarInfoTabAnimalTag_s* self);
void AvatarInfoTabAnimalTag__OnDestroy(uiAvatarInfoTabAnimalTag_s* self);
void AvatarInfoTabAnimalTag__ShowInfo(uiAvatarInfoTabAnimalTag_s* self, avatar::avatarInst_s* avatar);
uint32_t AvatarInfoTabAnimalAccessories__OnInit(uiAvatarInfoTabAnimalAccessories_s* self);
void AvatarInfoTabAnimalAccessories__ShowInfo(uiAvatarInfoTabAnimalAccessories_s* self, avatar::avatarInst_s* avatar);
uint32_t AvatarInfoTabAnimalValue__OnInit(uiAvatarInfoTabAnimalValue_s* self);
void AvatarInfoTabAnimalValue__ShowInfo(uiAvatarInfoTabAnimalValue_s* self, avatar::avatarInst_s* avatar);
uint32_t AvatarInfoTabAnimalBonusInfo__OnInit(uiAvatarInfoTabAnimalBonusInfo_s* self);
void AvatarInfoTabAnimalBonusInfo__ShowInfo(uiAvatarInfoTabAnimalBonusInfo_s* self, avatar::avatarInst_s* animal);
uint32_t AvatarInfoTabHelperBasicInfo__OnInit(uiAvatarInfoTabHelperBasicInfo_s* self);
void AvatarInfoTabHelperBasicInfo__ShowInfo(uiAvatarInfoTabHelperBasicInfo_s* self, avatar::avatarInst_s* helper);
uint32_t AvatarInfoTabHelperBonusInfo__OnInit(uiAvatarInfoTabHelperBonusInfo_s* self);
void AvatarInfoTabHelperBonusInfo__ShowInfo(uiAvatarInfoTabHelperBonusInfo_s* self, avatar::avatarInst_s* helper);
uint32_t AvatarInfoTabPlantBasicInfo__OnInit(uiAvatarInfoTabPlantBasicInfo_s* self);
void AvatarInfoTabPlantBasicInfo__ShowInfo(uiAvatarInfoTabPlantBasicInfo_s* self, avatar::avatarInst_s* plant);
void AvatarInfoTab_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void uiXuiIngameAvatarInfoTabContentsRegisterClasses();

}  // namespace detip::native::ui
