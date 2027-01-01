#pragma once

// ui_xui_ingame journal core, native: what the journal's core pages (stage 1 ui_xui_ingame_journal.cpp and, in
// ui_xui_ingame_journal/, the entry, entry2, how to, story, story menu, border, navigation, space and village gossip
// files) call that has no native version yet, beside what the group's shared pending header already declares. Declared
// only, with the guest symbol each stands for.
//
// The pinata hyper list, the requirements list and the avatar viewer the journal derives from are the UI classes group's
// (ui_xui_class_pinata_lists_types.h, included here, and ui_xui_class_pinata_views_types.h). The border scene (Border) is not native
// yet and has a stand in here, laid out as far as the journal reads it.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_world_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::diggablesurface {
struct diggablesurfaceInst_s;
}  // namespace detip::native::diggablesurface

namespace detip::native::garden {
struct gardenMain_s;
}  // namespace detip::native::garden

namespace detip::native::model {
struct modelInst_s;
}  // namespace detip::native::model

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::scene {
struct sceneSfxUnit_s;
}  // namespace detip::native::scene

namespace detip::native::support {
struct supportPinataSaveGameImageList_s;
}  // namespace detip::native::support

namespace detip::native::stats {
struct statsCommon_s;
struct statsManagerUnit_s;
}  // namespace detip::native::stats

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The XUI service: calls the UI has to offer beside ui_xui_pending.h's.

// XuiElementGetPivot(element, pivot) and XuiElementHasFocus(element).
void uiXuiElementGetPivot(uiXuiHandle element, ml::mlVec* pivot);
int32_t uiXuiElementHasFocus(uiXuiHandle element);

// XuiContainerSetTopItem(container, index) (sub_825C7770): the XDK helper that sends the set top item message.
int32_t XuiContainerSetTopItem(uiXuiHandle container, int32_t index);
// XuiHtmlControlSetSmoothScroll2(html) (sub_8260C8A0), the folded copy of XuiHtmlControlSetSmoothScroll: smooth
// vertical scrolling switched on at speed 2, from 0 to 2. (As in ui_xui_class_controls.h.)
int32_t XuiHtmlControlSetSmoothScroll2(uiXuiHandle object);

// XuiSystem_c::uiXuiSystemControlSetTexture_Obj(control, texture) (sub_82298680) and
// XuiSystem_c::uiXuiSystemImageElementSetTexture(element, texture) (sub_82298600): an asset texture's data shown.
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);

// XuiClass_Scene_Pinata::GetCurrentPlayer() (sub_825C59E0).
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();
// XuiClass_Button_c::Press(button, user) (sub_82290628): a button object pressed for a user. (As in
// ui_xui_class_controls.h.)
struct uiXuiButton_s;
void XuiClass_Button_c__Press(uiXuiButton_s* self, uint32_t user);
// XuiClassPinataAvatarViewer_c::~XuiClassPinataAvatarViewer_c(viewer) (sub_825B7548), on the avatar viewer of
// ui_xui_class_pinata_views_types.h.
struct uiXuiAvatarViewer_s;
void XuiClassPinataAvatarViewer_c__dtor(uiXuiAvatarViewer_s* self);

// ---------------------------------------------------------------------------------------------------------------------
// The ui game and the ui system.

// uiGameSetDefaultInMenuCanDos() (sub_825AF158), uiGameCanDoRelease90() (sub_825AF220) and uiGameGetIngameAllsObj()
// (sub_825B4C30; as in entity_avatar_pinata_slotmachine_pending.h).
void uiGameSetDefaultInMenuCanDos();
void uiGameCanDoRelease90();
void* uiGameGetIngameAllsObj();
// uiGameGetFirstSightingCutscene(tag, cutscene) (sub_825B4A60): nonzero when the tag has one. (The store's pending
// header declares it void; stage 1 tests the answer.)
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);
// uiGameGetImageFromTag(tag, image) (sub_825B4698). (As in entity_avatar_pinata_bag_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);
// uiSetText(handle, text) (sub_82294B28). (As in entity_scenecontrol_pinata_competition_pending.h, the handle typed.)
int32_t uiSetText(uiXuiHandle handle, const char16_t* text);
// uiSystemPinataCloseJournal(scene, a, b) (sub_825B63A8; as in entity_scenecontrol_pinata_store_pending.h) and
// _uiSystemPinataKillJournal(scene) (sub_825B61A0).
void uiSystemPinataCloseJournal(app::appScene_s* scene, uint32_t a, uint32_t b);
void _uiSystemPinataKillJournal(app::appScene_s* scene);

// The ui system's pinata state block (0x82BA1618). Read and written inline:
// its pending guide sound (+196, null for none: an object with the scene at +248 and the sound unit at +1564),
struct uiSystemPinataGuideSfx_s;
uiSystemPinataGuideSfx_s** uiSystemPinataGetGuideSfx();
app::appScene_s* uiSystemPinataGuideSfxGetScene(const uiSystemPinataGuideSfx_s* guide);
scene::sceneSfxUnit_s* uiSystemPinataGuideSfxGetUnit(uiSystemPinataGuideSfx_s* guide);
// the guide tune's scene id (+68, -1 for none), sound unit (+72), on and off cue names (+200, +328), volume (+456),
// fade (+464) and the fade's start (+468),
uint32_t* uiSystemPinataGetTuneScene();
scene::sceneSfxUnit_s* uiSystemPinataGetTuneUnit();
const char* uiSystemPinataGetTuneCue(uint32_t on);
float uiSystemPinataGetTuneVolume();
float* uiSystemPinataGetTuneFade();
float uiSystemPinataGetTuneFadeStart();
// and the guide text scene's id and its two words (+556, +560, +564).
struct uiSystemPinataGuideText_s {
  uint32_t scene;  // -1 for none
  Ptr<void> a;     // the speaker it shows
  uint32_t b;
};
uiSystemPinataGuideText_s* uiSystemPinataGetGuideText();

// The current ui state's word at `offset` (the ui states at 0x83DC23E8, 248 bytes each, the current one's index at
// +496), null when the index is neither 0 nor 1; +244 is the count every journal page shares. Written inline.
int32_t* uiStateGetCounter(uint32_t offset);

// The unlocked images every images page shares (0x83D214F0, a dsList2_s of {seen, index} pairs), how many images
// pages are open (0x83E9A1A4), the default image's aid (0x83E9A1A8), the first image of the page last looked at
// (0x83E9A1B0), the image book (0x83E9A1B4, with the words at -4 and +4 beside it) and the open images page
// (0x83E9A1B8). Read and written inline.
struct JournalUnlockedImages_s;
ds::dsList2_s* uiJournalGetImages();
uint32_t* uiJournalGetImagesPagesOpen();
uint8_t* uiJournalGetDefaultImage();
int32_t* uiJournalGetLastSeenFirstImage();
support::supportPinataSaveGameImageList_s** uiJournalGetImageBook();
void uiJournalClearImageBookWords();
JournalUnlockedImages_s** uiJournalGetImagesPage();
// The large photo scene (0x83E9A1E0): the slot it shows (+544) and its elements by slot (+476 on, the large image of a
// slot at +492 and the small one at +476). Read inline.
uiXuiHandle uiJournalLargePhotoGetElement(uint32_t large);

// The how to pages (uiJournalGetHowToPages, ui_xui_ingame_journal.h; 39 pages of 160 bytes copied from the howToPages
// asset): a page's loc text aid and its picture's name (+128).
inline constexpr uint32_t kHowToPageCount = 39;
inline constexpr uint32_t kHowToPageSize = 160;
inline constexpr uint32_t kHowToPagePicture = 128;

// uiJournalHowToPages_s: the howToPages asset (aid_misc_pinata_ui_params_howtopages), the data assetManOpen gives for
// it (docs/native_install.md 10.4, Misc as native records): each page's loc text aid and picture name, the json's
// pages[i].locText and pages[i].picture. The journal copies them into its pages above.
struct uiJournalHowToPage_s {
  std::string locText;  // at most 127 characters
  std::string picture;  // at most 31
};
struct uiJournalHowToPages_s {
  uiJournalHowToPage_s pages[kHowToPageCount];
};

}  // namespace detip::native::ui

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// Native in the group's other files, whose headers can not be included beside these (exact signatures copied from
// ui_xui_ingame_journal_awards.h, _computerrecords.h, _contents.h, _leaderboarddisplay.h, _leaderboardmenu.h, _mvp.h,
// _playerlog.h, _playerstatus.h, _residents.h, ui_xui_ingame_history_animal.h, ui_xui_ingame_alert_mail.h and
// ui_xui_ingame_partymap.h).

void uiXuiIngameJournalAwardsRegisterClasses();
void uiXuiIngameJournalComputerRecordsRegisterClasses();
void uiXuiIngameJournalContentsRegisterClasses();
void uiXuiIngameJournalLeaderboardDisplayRegisterClasses();
void uiXuiIngameJournalLeaderboardMenuRegisterClasses();
void uiXuiIngameJournalMVPRegisterClasses();
void uiXuiIngameJournalPlayerLogRegisterClasses();
void uiXuiIngameJournalPlayerPhotosRegisterClasses();
void uiXuiIngameJournalResidentsRegisterClasses();
int32_t JournalPlayerStatus__CreateInstance(uiXuiHandle object, void** out);
int32_t JournalResidents__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uiXuiHandle JournalResidents__OnControlNavigate(uiXuiScene_s* self, uiXuiHandle target, uiXuiHandle control);
uint32_t JournalPlayerPhotos__OnNotifySelChanged(uiXuiScene_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
void* JournalContents__ListScalarDeletingDestructor(void* self, uint32_t flags);
void* HistoryAnimal_List_Events__ScalarDeletingDestructor(void* self, uint32_t flags);
const char16_t* uiXuiIngameAlertTrapTriggeredFormArgList(const char* aid, const char* group, const char* tag, uiLocTextArgList_s* args);
struct uiFrontendSearchListItems_s;
uint32_t FrontendSearchListItems__GetItemCount(uiFrontendSearchListItems_s* self);

// ---------------------------------------------------------------------------------------------------------------------
// Of other groups, not native yet: the DestroyInstance every journal list registers with (stage 1
// ui_xui_frontend_searchlist.cpp, sub_82612C08).
int32_t JournalVillageGossipList__DestroyInstance(void* instance);
// XuiClassPinataGamerTag::DestroyInstance(instance) (sub_82603B38): the DestroyInstance the journal's html control
// registers with.
int32_t XuiClassPinataGamerTag__DestroyInstance(void* instance);

}  // namespace detip::native::ui

namespace detip::native::avatar {

// The own pinata's class tag (+2420) and its stats unit (+2468) of a pinata actor. Read inline.
int32_t pinataActorGetClassTag(const avatarInst_s* pinata);
stats::statsManagerUnit_s* pinataActorGetStatsUnit(const avatarInst_s* pinata);
// The shade of a model (+648 of its glModel: 0 drawn normally, 1 as a silhouette). Written inline.
void glModelSetShade(model::modelInst_s* model, float shade);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

}  // namespace detip::native::gl

namespace detip::native::garden {

// The animal of a garden option (the 16 byte options at +19428 of the garden, option 13 the first, -200 from them).
// Read inline.
int32_t gardenMainGetOptionAnimal(const gardenMain_s* garden, uint32_t option);

}  // namespace detip::native::garden

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8) and gameEventSendCharacterFromTablePipCallback(character, line, a, data, b,
// callback, user, c) (sub_824CB4A0). (As in entity_strategy_pending_animal.h and entity_avatar_pinata_prop_pending.h,
// with the native gameIdComplete_s.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);
using gameEventPipCallback = void (*)(void* data, uint32_t a, uint32_t cancelled);
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t a, void* data, uint32_t b, gameEventPipCallback callback, void* user, uint32_t c);
// gameAssetRefGetAidString(label, aid) (sub_822214B0; as in audio_pending.h).
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8). (As in bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::pinataobj {

// pinataobjGetLocNameOfStats(stats) (sub_82523B88). (As in ui_xui_ingame_avatar_pending.h.)
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::entity::scenecontrol {

// XuiClass_Scene_Pinata::GetObjectFromHandle(handle) (sub_823D0940): native in entity_scenecontrol_pinata_frontend.h,
// which can not be included beside the group's headers (its types define kGuestLoadUnitSize again); the exact
// signature.
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::libcmt {

// _wtol(text) (sub_82AE1400).
int32_t wtol(const char16_t* text);

}  // namespace detip::native::libcmt
