#pragma once

// ui_xui_frontend, native: the front end's XUI scenes and lists (stage 1 game/ui/ui_xui/ui_xui_frontend): their
// functions, by the file each is defined in, named after their stage 1 symbols and marked with them where they are
// defined. The structs are in ui_xui_frontend_types.h.
//
// Each class's vtable is an arena object built on first use (the <Class>GetFuncs functions, native only and unmarked:
// the guest's tables are constant data).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_frontend_types.h"
#include "ml/ml_types.h"

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::ui {

struct CommonSharedVideo_s;
struct JournalPlayerPhotos_s;
struct JournalPlayerPhotosList_s;
struct uiFrontendSearchListItems_s;  // ui_xui_ingame_partymap_types.h

// ui_xui_frontend.cpp: the front end's classes registered.
void uiXuiFrontendRegisterClasses();

// ui_xui_frontend_attractsequence.cpp: AttractSequence.
const uiXuiSceneFuncs_s* AttractSequenceGetFuncs();
// The parameters InitStaticData read (0x83DC35A8). Native only.
const uiAttractSequenceParams_s* AttractSequenceGetParams();
int32_t AttractSequence__CreateInstance(uiXuiHandle object, void** out);
CommonSharedVideo_s* CommonSharedVideo__GetObjectFromHandle(uiXuiHandle handle);
void AttractSequence__OnDestroy(uiAttractSequence_s* self);
void AttractSequence__OnClosing(uiAttractSequence_s* self);
void AttractSequence__OnTick(uiAttractSequence_s* self, float seconds);
void AttractSequence__GameMessageHandler(uiAttractSequence_s* self, obj::objMsg_s* msg);
uint32_t AttractSequence__OnInit(uiAttractSequence_s* self, const uiAttractSequenceInit_s* init);
uint32_t AttractSequence__OnPressing(uiAttractSequence_s* self, uiXuiHandle object, uint32_t key);
void AttractSequence___MeSelectVideo(uiAttractSequence_s* self, char* out);
void AttractSequence__InitStaticData();

// ui_xui_frontend_optionslist.cpp: FrontendOptionsList, FrontendOptionsListItems, the container's top item and the
// search options' choosers and navigation (stage 1 names two of them after the options list; they work on a
// SearchOptions scene).
const uiXuiSceneFuncs_s* FrontendOptionsListGetFuncs();
const uiXuiHyperListFuncs_s* FrontendOptionsListItemsGetFuncs();
int32_t FrontendOptionsListItems__CreateInstance(uiXuiHandle object, void** out);
int32_t FrontendOptionsList__CreateInstance(uiXuiHandle object, void** out);
void FrontendOptionsList__OnDestroy(uiFrontendOptionsList_s* self);
void FrontendOptionsList__OnTick(uiFrontendOptionsList_s* self, float seconds);
uint32_t FrontendOptionsListItems___MeInitHyperListUnit(uiFrontendOptionsListItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
int32_t FrontendOptionsListItems__GetItemCount(void* self);
void FrontendOptionsListItems__SetCheckedItem(uiFrontendOptionsListItems_s* self, uint32_t item);
void uiXuiFrontendOptionsListRegisterClasses();
int32_t XuiContainerSetTopItem(uiXuiHandle container, int32_t index);
void FrontendOptionsList___MeSetTitleCategory(uiSearchOptions_s* self, int32_t category);
void FrontendOptionsListItems___MeInitGardenValueListItem(uiSearchOptions_s* self, int32_t band);
uint32_t FrontendOptionsList__OnInit(uiFrontendOptionsList_s* self, const uiFrontendOptionsListInit_s* init);
void FrontendOptionsList__GameMessageHandler(uiFrontendOptionsList_s* self, obj::objMsg_s* msg);
void FrontendOptionsList_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
uiXuiHandle SearchOptions__OnControlNavigate(uiSearchOptions_s* self, uiXuiHandle target, uiXuiHandle source);

// ui_xui_frontend_playerstatus.cpp: FrontendPlayerStatus.
const uiXuiSceneFuncs_s* FrontendPlayerStatusGetFuncs();
int32_t FrontendPlayerStatus__CreateInstance(uiXuiHandle object, void** out);
void FrontendPlayerStatus__OnClosing(uiXuiScenePinata_s* self);
void FrontendPlayerStatus___MeUpdateTime(uiFrontendPlayerStatus_s* self);
uint32_t FrontendPlayerStatus__OnInit(uiFrontendPlayerStatus_s* self, uiFrontendControl_s* control);
void FrontendPlayerStatus__GameMessageHandler(uiFrontendPlayerStatus_s* self, obj::objMsg_s* msg);

// ui_xui_frontend_pressstart.cpp: PressStart, and the title screen's message map.
const uiTitleScreenFuncs_s* PressStartGetFuncs();
int32_t TitleScreen__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
int32_t PressStart__CreateInstance(uiXuiHandle object, void** out);
void PressStart__OnDestroy(uiPressStart_s* self);
uint32_t PressStart__OnPressing(uiPressStart_s* self, uiXuiHandle object);
uint32_t PressStart__OnPress(uiPressStart_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
uint32_t PressStart__OnComplete(uiPressStart_s* self);
uint32_t PressStart__OnInit(uiPressStart_s* self, const uiPressStartInit_s* init);

// ui_xui_frontend_searchlist.cpp: FrontendSearchList, FrontendSearchListItems, SearchOptions, and the journal's player
// photos page and its list (placed here by the link).
const uiXuiSceneFuncs_s* FrontendSearchListGetFuncs();
const uiXuiHyperListFuncs_s* FrontendSearchListItemsGetFuncs();
const uiXuiSceneFuncs_s* SearchOptionsGetFuncs();
const uiXuiHyperListFuncs_s* JournalPlayerPhotosListGetFuncs();
uiFrontendSearchListItems_s* FrontendSearchListItems__GetObjectFromHandle(uiXuiHandle handle);
int32_t FrontendSearchListItems__CreateInstance(uiXuiHandle object, void** out);
int32_t FrontendSearchList__CreateInstance(uiXuiHandle object, void** out);
void FrontendSearchList__OnDestroy(uiFrontendSearchList_s* self);
void FrontendSearchList__OnOpenShow(uiXuiScenePinata_s* self);
void FrontendSearchList__OnClosing(uiFrontendSearchList_s* self);
void FrontendSearchList__OnTick(uiFrontendSearchList_s* self, float seconds);
void* FrontendSearchListItems__scalar_deleting_dtor(void* self, uint32_t flags);
uint32_t FrontendSearchListItems___MeInitHyperListUnit(uiFrontendSearchListItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
uint32_t FrontendSearchListItems__PopulateSessionList(uiFrontendSearchListItems_s* self);
void uiXuiFrontendSearchListRegisterClasses();
int32_t SearchOptions__CreateInstance(uiXuiHandle object, void** out);
int32_t SearchOptions__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
JournalPlayerPhotosList_s* JournalPlayerPhotosList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalPlayerPhotosList__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalVillageGossipList__DestroyInstance(void* instance);
void JournalPlayerPhotos_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
uint32_t FrontendSearchList__OnInit(uiFrontendSearchList_s* self, const uiFrontendSearchListInit_s* init);
void FrontendSearchList__GameMessageHandler(uiFrontendSearchList_s* self, obj::objMsg_s* msg);
void FrontendSearchList___MeUiXuiFrontendLiveSearchSetMode(uiFrontendSearchList_s* self, int32_t mode);
void FrontendSearchList_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
uint32_t SearchOptions__OnInit(uiSearchOptions_s* self, const uiSearchOptionsInit_s* init);
void SearchOptions__GameMessageHandler(uiSearchOptions_s* self, obj::objMsg_s* msg);
uint32_t JournalPlayerPhotos__OnInit(JournalPlayerPhotos_s* self, void* init);
uint32_t JournalPlayerPhotos__OnPressing(JournalPlayerPhotos_s* self, uiXuiHandle control, uint32_t key);
void JournalPlayerPhotos___MeUpdateNavigation(JournalPlayerPhotos_s* self, uint32_t enable);
void JournalPlayerPhotos__OnDestroy(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos__OnTick(JournalPlayerPhotos_s* self, float seconds);

// ui_xui_frontend_titlescreen.cpp: TitleScreen.
const uiTitleScreenFuncs_s* TitleScreenGetFuncs();
int32_t TitleScreen__CreateInstance(uiXuiHandle object, void** out);
uint32_t TitleScreen__OnInit(uiTitleScreen_s* self);
void TitleScreen__OnOpenShow(uiTitleScreen_s* self);
void TitleScreen__GameMessageHandler(uiTitleScreen_s* self, obj::objMsg_s* msg);
uint32_t TitleScreen__OnPress(uiTitleScreen_s* self, uiXuiHandle button, uint32_t key, uint32_t user);
void TitleScreen__OnTick(uiTitleScreen_s* self, float seconds);
void TitleScreen__SetMode(uiTitleScreen_s* self, int32_t mode);

// ui_xui_frontend_starmenu.cpp (another helper's file, still to come): what these scenes reach of it, declared as that
// file will define it, translated from stage 1.
// StarMenu::_MeFrontendTransToFinished(this) (sub_825C6AB0): the end callback the attract sequence hands its video
// (its argument the attract sequence, whose fields stage 1 reads: the state +28, the front end control +480 told 6, the
// nested scene +380 gone back to, or the scene closed).
void StarMenu___MeFrontendTransToFinished(uiAttractSequence_s* self);

}  // namespace detip::native::ui
