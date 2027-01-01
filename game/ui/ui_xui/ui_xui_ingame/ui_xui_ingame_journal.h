#pragma once

// ui_xui_ingame journal, native: the functions of the journal's scenes (stage 1 ui_xui_ingame_journal.cpp and
// ui_xui_ingame_journal/) that have native versions, by the source file they mirror. Each is marked with its guest
// symbol where it is defined.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::entity::scenecontrol {
struct entitySceneControlPinataMateMiniGameInst_s;
}  // namespace detip::native::entity::scenecontrol

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::player {
struct playerConversations_s;
struct playerConversationsItem_s;
}  // namespace detip::native::player

namespace detip::native::ui {

struct JournalAvatarViewer_s;     // ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h
struct uiXuiAvatarViewerFuncs_s;  // ui_xui_class_pinata_views_types.h

// ui_xui_ingame_journal.cpp: the registration of every journal class and the journal's sections.
void uiXuiIngameJournalRegisterClasses();
void uiXuiIngameJournalUnRegisterClasses();
int32_t uiXuiIngameJournalGetSectionForTag(int32_t tag, int32_t classification);
int32_t uiXuiIngameJournalGetSectionParent(int32_t section);
JournalPage_s* JournalPageInitGetPage(const JournalPageInit_s* init);  // native only, for the leaderboard display
uint32_t JournalPageGetLeaderboard(const JournalPage_s* page);       // native only, likewise

// ui_xui_ingame_journal/ui_xui_ingame_journal_entry.cpp: JournalCursor.
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Reset(JournalCursor_s* self);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWantedOnControl(JournalCursor_s* self, uint32_t state, uiXuiHandle control, uint32_t a, uint32_t c, double scale);
void JournalCursor__MeApplyCurrentToControl(JournalCursor_s* self);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
// Native only: the cursor's size and the two fields other scenes write in place (the party map, the competition lobby).
uint32_t JournalCursorSize();
void JournalCursorSetLit(JournalCursor_s* cursor, uint32_t lit);
void JournalCursorSetWantedOpacity(JournalCursor_s* cursor, float opacity);
void JournalCursorSetLitAndOpacity(JournalCursor_s* cursor, uint32_t lit, float opacity);

// A cursor's memory as the scenes outside the journal make and free it inline (operator new and delete of its 72
// bytes); JournalCursor__JournalCursor builds it. Native only.
JournalCursor_s* JournalCursor_New();
JournalCursor_s* JournalCursor_Allocate();
void JournalCursor_Delete(JournalCursor_s* cursor);

// ui_xui_ingame_journal/ui_xui_ingame_journal_entry.cpp: the XDK helpers the file holds, the avatar viewer's
// CreateInstance and DestroyInstance folded into it, and the state change helper the linker folded there.
int32_t XuiElementGetBoundsSized(uiXuiHandle element, float* width, float* height);
int32_t XuiElementGetBounds(uiXuiHandle element, float* width, float* height);
int32_t XuiContainerGetTopItem(uiXuiHandle container);
void Folded_ChangeToState8(entity::scenecontrol::entitySceneControlPinataMateMiniGameInst_s* inst);
int32_t XuiClassPinataAvatarViewer_c__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataAvatarViewer_c__DestroyInstance(void* object);

// ui_xui_ingame_journal/ui_xui_ingame_journal_entry.cpp: JournalEntry (scene 49), its option list, avatar viewer and
// html control.
const uiXuiSceneFuncs_s* JournalEntryGetFuncs();  // native only
int32_t JournalEntry__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalEntry__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t JournalEntry__OnInit(JournalEntry_s* self, const JournalEntryInit_s* init);
void JournalEntry__OnOpenShow(JournalEntry_s* self);
void JournalEntry__OnDestroy(JournalEntry_s* self);
void JournalEntry__OnTick(JournalEntry_s* self, float seconds);
void JournalEntry__GameMessageHandler(JournalEntry_s* self, obj::objMsg_s* msg);
void JournalEntry__SetCursorStuff(JournalEntry_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalEntry___MeItemSelected(JournalEntry_s* self);
void JournalEntry__UpdateListsForSelectedOption(JournalEntry_s* self, int32_t index);
void JournalEntry_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalEntry_meAvatarViewerCreatedAvatarCallback(uiXuiHandle viewer, void* entry);
void meReturnToMainGardenAndSelectAvatarCallback(void* avatar, uint32_t a, uint32_t cancelled);
void uiXuiIngameJournalEntryRegisterClasses();

const uiXuiHyperListFuncs_s* JournalEntryOptionListGetFuncs();  // native only
JournalEntryOptionList_s* JournalEntryOptionList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalEntryOptionList__CreateInstance(uiXuiHandle object, void** out);
JournalEntryOptionList_s* JournalEntryOptionList__scalar_deleting_dtor(JournalEntryOptionList_s* self, uint32_t flags);
void JournalEntryOptionList__OnInit(JournalEntryOptionList_s* self);
void JournalEntryOptionList__OnTick(JournalEntryOptionList_s* self);
int32_t JournalEntryOptionList__GetItemCount(JournalEntryOptionList_s* self);
uint32_t JournalEntryOptionList___MeInitHyperListUnit(JournalEntryOptionList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void JournalEntryOptionList___MePopulateWithAnimalOptions(JournalEntryOptionList_s* self);
void JournalEntryOptionList___MePopulateWithPlantOptions(JournalEntryOptionList_s* self);

const uiXuiAvatarViewerFuncs_s* JournalAvatarViewerGetFuncs();  // native only
JournalAvatarViewer_s* JournalAvatarViewer__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalAvatarViewer__CreateInstance(uiXuiHandle object, void** out);
JournalAvatarViewer_s* JournalAvatarViewer__scalar_deleting_dtor(JournalAvatarViewer_s* self, uint32_t flags);
void JournalAvatarViewer__OnSetFocus(JournalAvatarViewer_s* self);
uint32_t JournalAvatarViewer___MeApplyUnlockedAppearance(JournalAvatarViewer_s* self);

int32_t JournalHtmlControl__CreateInstance(uiXuiHandle object, void** out);
JournalHtmlControl_s* JournalHtmlControl__vector_deleting_dtor(JournalHtmlControl_s* self, uint32_t flags);
int32_t JournalHtmlControl__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t JournalHtmlControl___MeOnSetSourceText(JournalHtmlControl_s* self);

// ui_xui_ingame_journal/ui_xui_ingame_journal_entry2.cpp: JournalEntry2 (scene 50).
int32_t JournalEntry2__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalEntry2__OnInit(JournalEntry2_s* self, const JournalEntryInit_s* init);
void JournalEntry2__GameMessageHandler(JournalEntry2_s* self, obj::objMsg_s* msg);

// ui_xui_ingame_journal/ui_xui_ingame_journal_howto.cpp: JournalHowTo (scene 51), and the audio options' OnDestroy the
// PDB puts in the file.
int32_t JournalHowTo__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalHowTo__OnInit(JournalHowTo_s* self, const JournalPageInit_s* init);
void uiXuiIngameJournalHowToRegisterClasses();
uint8_t* uiJournalGetHowToPages();  // native only: g_uiXuiIngameJournalHowToPages (0x83D1FBF0), kHowToPageCount pages

// ui_xui_ingame_journal/ui_xui_ingame_journal_story.cpp: Ingame_Journal_Story.
void Ingame_Journal_Story__GameMessageHandler(uiXuiScenePinata_s* self, obj::objMsg_s* msg);

// ui_xui_ingame_journal/ui_xui_ingame_journal_storymenu.cpp: the XUI message helpers, the ui system's guide tune and
// guide text scene, and the hyper list's message map.
void XuiMessageSetCurSel(uiXuiMessage_s* msg, int32_t* data, int32_t selection);
void XuiMessageSetTopItem(uiXuiMessage_s* msg, int32_t* data, int32_t item);
void XuiMessageGetTopItem(uiXuiMessage_s* msg, int32_t* data);
void uiSystemPinataReleaseGuideSfx();
void uiSystemPinataStartGuideTune(int32_t on);
void uiSystemPinataStopGuideTune();
void uiSystemPinataOpenGuideTextScene();
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);
void* uiSystemPinataGetGuideTextScene();
int32_t XuiClassPinataHyperList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// ui_xui_ingame_journal/ui_xui_ingame_journal_border.cpp: JournalBorder (scene 124).
int32_t JournalBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalBorder__OnInit(JournalBorder_s* self, void* initData);
void JournalBorder__OnDestroy(JournalBorder_s* self);
void JournalBorder___MeAppearSweptIn(JournalBorder_s* self);
void JournalBorder___MeFinished(JournalBorder_s* self);
void JournalBorder__CloseOpenJournal();
JournalBorder_s** uiGetOpenJournalBorder();

// ui_xui_ingame_journal/ui_xui_ingame_journal_navigation.cpp: JournalNavigation (scene 66).
int32_t JournalNavigation__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalNavigation__OnInit(JournalNavigation_s* self);
void JournalNavigation__OnTick(JournalNavigation_s* self, float seconds);
void JournalNavigation__PressPrevButton(JournalNavigation_s* self);
void JournalNavigation__PressNextButton(JournalNavigation_s* self);
uint32_t JournalNavigation__OnPress(JournalNavigation_s* self, uiXuiHandle control);

// ui_xui_ingame_journal/ui_xui_ingame_journal_space.cpp: JournalSpace (scene 61) and its list, and the unlocked images
// page (scene 69) and its list.
JournalSpace_s* JournalSpace__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalSpace__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalSpace__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t JournalSpace__OnInit(JournalSpace_s* self, const JournalPageInit_s* init);
void JournalSpace__OnOpenShow(JournalSpace_s* self);
void JournalSpace__OnDestroy(JournalSpace_s* self);
void JournalSpace__OnTick(JournalSpace_s* self, float seconds);
uiXuiHandle JournalSpace__OnControlNavigate(JournalSpace_s* self, uiXuiHandle target);
void JournalSpace__GameMessageHandler(JournalSpace_s* self, obj::objMsg_s* msg);
void JournalSpace___MeShowSurfaceData(JournalSpace_s* self);
void JournalSpace___MeShowSpaceData(JournalSpace_s* self, int32_t* used);
void JournalSpace___MeShowOptionStuff(JournalSpace_s* self, uint32_t option);
void JournalSpace__SetCursorStuff(JournalSpace_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalSpace_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void uiXuiIngameJournalSpaceRegisterClasses();
JournalSpaceList_s* JournalSpaceList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalSpaceList__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalSpaceList___MeInitHyperListUnit(JournalSpaceList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
int32_t JournalSpaceList__GetItemCount(JournalSpaceList_s* self);

int32_t JournalUnlockedImages__CreateInstance(uiXuiHandle object, void** out);
uint32_t JournalUnlockedImages__OnInit(JournalUnlockedImages_s* self, const JournalPageInit_s* init);
void JournalUnlockedImages__OnOpenShow(JournalUnlockedImages_s* self);
void JournalUnlockedImages__OnDestroy(JournalUnlockedImages_s* self);
void JournalUnlockedImages__OnTick(JournalUnlockedImages_s* self, float seconds);
JournalUnlockedImagesList_s* JournalUnlockedImagesList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalUnlockedImagesList__CreateInstance(uiXuiHandle object, void** out);

// ui_xui_ingame_journal/ui_xui_ingame_journal_villagegossip.cpp: the unlocked images page's handlers, JournalVillageGossip
// (scene 53) and its list, and the conversations' serialiser.
uint32_t JournalUnlockedImages__OnPressing(JournalUnlockedImages_s* self, uiXuiHandle control, uint32_t key);
void JournalUnlockedImages___MeSelectionChanged(JournalUnlockedImages_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalUnlockedImages__MeListSelectionChanged(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void JournalUnlockedImages__MeUpdateBackForwardButtons(JournalUnlockedImages_s* self, uint32_t enable);
void JournalUnlockedImages__MeFillLists(JournalUnlockedImages_s* self);
void JournalUnlockedImages__MeSetState(JournalUnlockedImages_s* self, int32_t state);
void JournalUnlockedImages__SetPendingImage(JournalUnlockedImages_s* self, int32_t image);
void JournalUnlockedImages__GameMessageHandler(JournalUnlockedImages_s* self, obj::objMsg_s* msg);
uint32_t JournalUnlockedImagesList___MeInitHyperListUnit(JournalUnlockedImagesList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameJournalUnlockedImagesRegisterClasses();

int32_t JournalVillageGossip__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalVillageGossip__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t JournalVillageGossip__OnInit(JournalVillageGossip_s* self, const JournalPageInit_s* init);
void JournalVillageGossip__OnOpenShow(JournalVillageGossip_s* self);
void JournalVillageGossip__OnDestroy(JournalVillageGossip_s* self);
void JournalVillageGossip__OnTick(JournalVillageGossip_s* self, float seconds);
uint32_t JournalVillageGossip__OnNotifySelChanged(JournalVillageGossip_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
void JournalVillageGossip__GameMessageHandler(JournalVillageGossip_s* self, obj::objMsg_s* msg);
void JournalVillageGossip_meSelectionChangeCallback(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);
void uiXuiIngameJournalVillageGossipRegisterClasses();
JournalVillageGossipList_s* JournalVillageGossipList__GetObjectFromHandle(uiXuiHandle handle);
int32_t JournalVillageGossipList__CreateInstance(uiXuiHandle object, void** out);
JournalVillageGossipList_s* JournalVillageGossipList__scalar_deleting_dtor(JournalVillageGossipList_s* self, uint32_t flags);
void JournalVillageGossipList__UpdateConversations(JournalVillageGossipList_s* self, const player::playerConversations_s* conversations, int32_t log);
uint32_t JournalVillageGossipList___MeInitHyperListUnit(JournalVillageGossipList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
int32_t PlayerConversationsItem_Serialise(serialise::serialiseStream_s* stream, player::playerConversationsItem_s* item);

}  // namespace detip::native::ui
