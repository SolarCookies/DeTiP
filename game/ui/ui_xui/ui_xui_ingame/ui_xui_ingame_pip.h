#pragma once

// ui_xui_ingame_pip, native: the functions stage 1 decompiles in ui_xui_ingame_pip.cpp (each marked with its guest
// symbol where it is defined): the pip, the photo upload menu, the photo viewer, the vision card, the speech bubble's
// class lookup and the photo slideshow's functions the link places here. The slideshow's functions the party map group
// declares (ui_xui_ingame_partymap_pending.h) are defined with those declarations' names and types and not repeated;
// the video options' TV texts are declared in ui_xui_ingame_options/ui_xui_ingame_options_video.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::support {
struct supportPinataPhotoCard_s;
}  // namespace detip::native::support

namespace detip::native::ui {

struct uiGamePipInit_s;  // the pip's init block (ui_game_types.h)
struct uiXuiObject_s;    // a scene object as the cursor's bag tool names it (cursor_tool_bag_pending.h)

// XuiClass_SpeechBubble.
uiXuiSpeechBubble_s* XuiClass_SpeechBubble__GetObjectFromHandle(uiXuiHandle handle);

// PhotosSlideshow: the functions no other header declares.
void PhotosSlideshow___MeFreePhotoPage(uiPhotosSlideshow_s* self, uiPhoto_s* photo);
void PhotosSlideshow___MeFreePhotoImage(uiPhotosSlideshow_s* self, uiPhoto_s* photo);
void PhotosSlideshow___MeStep(uiPhotosSlideshow_s* self, uint32_t forward);
void PhotosSlideshow__GoToPhoto(uiXuiScrollyList_s* list, uint32_t index);
void PhotosSlideshow___MeGetWindow(uiPhotosSlideshow_s* self, int32_t wanted, int32_t* count, int32_t* first, uint32_t* last);
void PhotosSlideshow___MeOnDevicesChanged(uiPhotosSlideshow_s* self);
void uiXuiIngamePhotosSlideshowRegisterClasses();
// The open slideshow (the word at 0x83E9A1D8, which the party map writes through uiStorageRequestSet) and the word
// after it (0x83E9A1DC: a texture read finishing then is let go). Native only.
uiPhotosSlideshow_s* uiPhotosSlideshowGetOpen();
uint32_t uiPhotosSlideshowGetDiscardTexture();
// The cursor's bag tool's names for the open slideshow and its MeOnDevicesChanged (native only, over the two above).
uiXuiObject_s* uiGetOpenPhotosSlideshow();
void uiPhotosSlideshowOnDevicesChanged(uiXuiObject_s* slideshow);

// Pip.
int32_t Pip__CreateInstance(uiXuiHandle object, void** out);
uint32_t Pip__OnInit(uiXuiPip_s* self, const uiGamePipInit_s* init);
void Pip__OnDestroy(uiXuiPip_s* self);
void Pip___MeDoPostInputQueueLoadedStuff(uiXuiPip_s* self);
uint32_t Pip__OnSetFocus(uiXuiPip_s* self);
int32_t Pip__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void Pip__OnCloseHide(uiXuiPip_s* self);
void Pip__OnOpenShow(uiXuiPip_s* self);
void Pip__OnClosing(uiXuiPip_s* self, uint32_t goingBack);
uint32_t Pip__OnPressing(uiXuiPip_s* self, uiXuiHandle object, uint32_t key);
uint32_t Pip__OnHoldStart(uiXuiPip_s* self, uiXuiHandle object, uint32_t key);
uint32_t Pip__OnHoldEnd(uiXuiPip_s* self, uiXuiHandle object, uint32_t key);
void Pip__OnTransToFinished(uiXuiPip_s* self);
void Pip__OnTick(uiXuiPip_s* self, float seconds);
void Pip__GameMessageHandler(uiXuiPip_s* self, obj::objMsg_s* msg);
void Pip___MeFinished(uiXuiPip_s* self);
void Pip___MeSetStandardActionList(uiXuiPip_s* self);
void meMovieStoppedCallback(void* context);
void meCutsceneFinishedCallback(uiXuiPip_s* self, uint32_t reason);
void Pip__NotifyCutsceneFinished(uiXuiPip_s* self, uint32_t aborted);
void Pip___MeCallFinishedCallbacks(uiXuiPip_s* self);
void Pip___MeShowItem(uiXuiPip_s* self, const uiPipItem_s* item);
void Pip___MeShowNextItem(uiXuiPip_s* self);
void Pip___MeShowText(uiXuiPip_s* self, const uiPipItemText_s* item);
void Pip___MeShowChoice(uiXuiPip_s* self, const uiPipItemChoice_s* item);
void Pip___MeShowCutscene(uiXuiPip_s* self, const uiPipItemCutscene_s* item);
void Pip___MeShowMoney(uiXuiPip_s* self, const uiPipItemMoney_s* item);
void Pip___MeShowEdit(uiXuiPip_s* self, uiXuiSpeechBubble_s* bubble, const char* loc);
void Pip___MeSetChoiceButtons(uiXuiPip_s* self, const char16_t* visual, const char* loc, uint32_t count, uint32_t focus);
void Pip___MePreProcessChoiceButton(uiXuiPip_s* self, const uiXuiHandle* button, int32_t stat);
void Pip___MeSetChoiceNav(uiXuiPip_s* self, uint32_t index);
void Pip___MeSetupMoneyVisual(uiXuiPip_s* self, const char* loc, uint32_t showFunds, uint32_t showTotal);
void Pip___MeIncDecCurrentMoneyReel(uiXuiPip_s* self, uint32_t up);
void Pip___MeSetComputerMusic(uiXuiPip_s* self, uint32_t on);
void Pip___MePrepareSpeechAudio(uiXuiPip_s* self, const char* cue);
void uiXuiIngamePipRegisterClasses();
// A pip's owner (+1020) and whether it was viewed (+552), as the competition and the ui game read them. Native only.
const void* uiXuiPipGetOwner(const uiXuiPip_s* pip);
uint32_t uiXuiPipGetViewed(const uiXuiPip_s* pip);

// PhotosUploadVisionCardMenu.
int32_t PhotosUploadVisionCardMenu__CreateInstance(uiXuiHandle object, void** out);
uint32_t PhotosUploadVisionCardMenu__OnInit(uiPhotosUploadVisionCardMenu_s* self, const uiPhotosUploadVisionCardMenuInit_s* init);
void PhotosUploadVisionCardMenu__OnDestroy(uiPhotosUploadVisionCardMenu_s* self);
void PhotosUploadVisionCardMenu__OnTick(uiPhotosUploadVisionCardMenu_s* self);
void PhotosUploadVisionCardMenu__GameMessageHandler(uiPhotosUploadVisionCardMenu_s* self, obj::objMsg_s* msg);
void PhotosUploadVisionCardMenu___MeSetState(uiPhotosUploadVisionCardMenu_s* self, int32_t state);
void PhotosUploadVisionCardMenu__ClearSelection(void* context);

// PhotosViewPhoto.
int32_t PhotosViewPhoto__CreateInstance(uiXuiHandle object, void** out);
uint32_t PhotosViewPhoto__OnInit(uiPhotosViewPhoto_s* self, const uiPhotosViewPhotoInit_s* init);
void PhotosViewPhoto__OnDestroy(uiPhotosViewPhoto_s* self);
void PhotosViewPhoto__OnTick(uiPhotosViewPhoto_s* self, float seconds);
void PhotosViewPhoto__GameMessageHandler(uiPhotosViewPhoto_s* self, obj::objMsg_s* msg);
void PhotosViewPhoto___MeSetState(uiPhotosViewPhoto_s* self, int32_t state);
void PhotosViewPhoto___MeUpdateAbilities(uiPhotosViewPhoto_s* self);
void PhotosViewPhoto__SetPhotoTextures(const void* photo, const void* frame);
// The open viewer (0x83E9A1E0) and the fields the journal reads: the row it shows, its state and its closed callback.
// Native only.
uiXuiScene_s* uiJournalPhotosGetViewPhoto();
int32_t* PhotosViewPhotoGetShown(uiXuiScene_s* view);
int32_t PhotosViewPhotoGetSave(const uiXuiScene_s* view);
void PhotosViewPhotoClearCallback(uiXuiScene_s* view);
uiXuiHandle PhotosViewPhotoGetImage(const uiXuiScene_s* view, uint32_t word);

// PhotosVisioncard.
int32_t PhotosVisioncard__CreateInstance(uiXuiHandle object, void** out);
int32_t PhotosVisioncard__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t PhotosVisioncard__OnInit(uiPhotosVisioncard_s* self);
void PhotosVisioncard___MeCreateTexture(uiPhotosVisioncard_s* self);
void PhotosVisioncard__OnDestroy(uiPhotosVisioncard_s* self);
void j_XuiClass_Scene__OnOpenShow(uiPhotosVisioncard_s* self);
void j_XuiClass_Scene_Pinata__GameMessageHandler(uiPhotosVisioncard_s* self, obj::objMsg_s* msg);
void PhotosVisioncard__SetCaption(const char16_t* caption);
void PhotosVisioncard__SetCard(const support::supportPinataPhotoCard_s* card);
// The open card (0x83E9A1E4) and the fields others read: its photo element (+476), its barcode (+480) and its render
// texture (+392). Native only.
uiXuiScene_s* uiGetPhotosVisionCard();
uiXuiHandle PhotosVisioncardGetImage(const uiXuiScene_s* card);
uint32_t PhotosVisioncardGetRenderElement(const uiXuiScene_s* card);
db::dbTexture_s* PhotosVisioncardGetTexture(const uiXuiScene_s* card);

}  // namespace detip::native::ui
