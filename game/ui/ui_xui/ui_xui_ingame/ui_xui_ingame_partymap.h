#pragma once

// ui_xui_ingame_partymap, native: the party map's, the country list's, the photo slideshow's and the search list's
// functions (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"

namespace detip::native::ui {

// ui_xui_ingame_partymap.cpp: the search list's helpers, the country list and the party map.
uint32_t FrontendSearchListItems__GetItemCount(uiFrontendSearchListItems_s* self);
void FrontendSearchListItems__UpdateItems(uiFrontendSearchListItems_s* self, const void* search);
int32_t CountryList__CreateInstance(uiXuiHandle object, void** out);
uiCountryList_s* CountryList__vector_deleting_dtor(uiCountryList_s* self, uint32_t flags);
uint32_t CountryList___MeInitHyperListUnit(uiCountryList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
uint32_t CountryList__OnSetCurrentSelection(uiCountryList_s* self, int32_t item);
void CountryList__InitItems(uiCountryList_s* self, const uiPartyMapDestination_s* destination);
int32_t PartyMap__CreateInstance(uiXuiHandle object, void** out);
uint32_t PartyMap__OnInit(uiPartyMap_s* self, const uiPartyMapInit_s* params);
void PartyMap__OnDestroy(uiPartyMap_s* self);
void PartyMap__OnTick(uiPartyMap_s* self, float seconds);
uiXuiHandle PartyMap__OnControlNavigate(uiPartyMap_s* self, uiXuiHandle to, uiXuiHandle from);
void PartyMap___MeCountriesReady(uiPartyMap_s* self, uint32_t a, uint32_t failed);
void PartyMap__RefreshClassHandle(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float x, float y, float z);
void PartyMap__SelectionChanged(uiPartyMap_s* self, uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float x, float y, float z);
void PartyMap___MeSetCurrentDestination(uiPartyMap_s* self, int32_t kind, uint32_t index, uint32_t live);
void PartyMap___MeUpdateAbilities(uiPartyMap_s* self);
void PartyMap__GameMessageHandler(uiPartyMap_s* self, obj::objMsg_s* msg);
void uiXuiIngamePartyMapRegisterClasses();
// The party map's pip params (pipParams, the 16 bytes at 0x83D2157C the registration copies from their asset).
const uint8_t* PartyMapGetPipParams();
// The copies of the XDK's show state helpers the party map's file has (stage 1 namespace XuiMessages).
void XuiMessages_XuiMessageShowstateHeader(uiXuiMessage_s* msg);
void XuiMessages_XuiMessageGetShowstate(uiXuiMessage_s* msg, uint32_t* data);
uint32_t XuiMessages_XuiElementIsShown(uiXuiHandle handle);

// ui_xui_ingame_partymap_photos.cpp: the photo slideshow and its scrolly list.
int32_t PhotoScrollyList__CreateInstance(uiXuiHandle object, void** out);
int32_t PhotosSlideshow__CreateInstance(uiXuiHandle object, void** out);
uiPhotosSlideshow_s* PhotosSlideshow__PhotosSlideshow(uiPhotosSlideshow_s* self);
uint32_t PhotosSlideshow__OnInit(uiPhotosSlideshow_s* self, const uiPhotosSlideshowParams_s* params);
void PhotosSlideshow__OnDestroy(uiPhotosSlideshow_s* self);
void PhotosSlideshow__OnOpenShow(uiPhotosSlideshow_s* self);
void PhotosSlideshow__OnClosing(uiPhotosSlideshow_s* self, uint32_t closing);
void PhotosSlideshow__OnTick(uiPhotosSlideshow_s* self, float seconds);
void PhotosSlideshow__GameMessageHandler(uiPhotosSlideshow_s* self, obj::objMsg_s* msg);
void PhotosSlideshow___MeCreateScrollyList(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeFillScrollyList(uiPhotosSlideshow_s* self, uint32_t show);
void PhotosSlideshow___MeSetState(uiPhotosSlideshow_s* self, uint32_t state);
uint32_t PhotosSlideshow___MeLoadNextPhoto(uiPhotosSlideshow_s* self);
uint32_t PhotosSlideshow___MeLoadCurrentPhoto(uiPhotosSlideshow_s* self);
uint32_t PhotosSlideshow___MeLoadNextThumb(uiPhotosSlideshow_s* self);
// The slideshow's class table, built on first use (native only: the guest's vtbl_PhotosSlideshow is constant data).
const uiXuiSceneFuncs_s* PhotosSlideshow_GetVtable();

}  // namespace detip::native::ui
