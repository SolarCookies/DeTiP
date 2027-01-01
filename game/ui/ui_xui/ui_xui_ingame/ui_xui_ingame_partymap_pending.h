#pragma once

// ui_xui_ingame_partymap, native: what the party map, the country list, the photo slideshow and the search list call
// that has no native version yet, beyond the UI classes conversion's headers (ui_xui.h, ui_xui_types.h,
// ui_xui_module_pending.h, ui_xui_pinata.h), the group's shared XUI declarations (ui_xui_ingame_avatar_xui_pending.h)
// and the avatar group's pending declarations (ui_xui_ingame_avatar_pending.h). Declared only, with the guest symbol
// each stands for. Fields the original reads inline from structures with no native layout yet (the scrolly list, the
// file units, the ui's globals) are accessors with the offset or address the original uses. Signatures copied from a
// native header that exists but is still being written by another agent (the journal, the garden, the player, the
// app) say so.

#include <cstdint>

#include "game/fs/fs_pending.h"
#include "game/obj/obj_types.h"
#include "game/photos/photo_crates.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"
#include "render/render_types.h"

namespace detip::native::app {

struct appMainFileUnit_s;     // a save content package being worked on (stage 1 game/app/app_main)
struct appMainFileSubUnit_s;  // a file of such a package

// A file unit's creation flags (+0x3B4: nonzero while it has a queue of operations), its mode (+0x3B8, 29 when it
// failed), its sub units' sentinel (+0x3BC), its close flag (+0x3C4) and its users (+0x3D4); a sub unit's mode (+0x0C,
// 38 done, 41 failed) and close flag (+0x430). Read and written inline. (As in scene_pinata_saving_pending.h.)
uint32_t appMainFileUnitGetCreationFlags(const appMainFileUnit_s* unit);
int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit);
ds::dsLinkedListNode_s* appMainFileUnitGetFileSentinel(appMainFileUnit_s* unit);
int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit);
uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit);
int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit);
int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit);

// A file unit's operation pending without a queue (+0x374), and the callback it calls once the content is written
// (+0x40C, with its argument at +0x410). Read and written inline.
using appMainFileUnitDoneFunc = void (*)(uint32_t a, void* argument);
int32_t appMainFileUnitGetPending(const appMainFileUnit_s* unit);
void appMainFileUnitSetDoneCallback(appMainFileUnit_s* unit, appMainFileUnitDoneFunc callback, void* argument);

// appMainFileUnitInitDelete(userIndex, driveName, content) (sub_821C69D8): a file unit made to delete the content.
appMainFileUnit_s* appMainFileUnitInitDelete(int32_t userIndex, const char* driveName, const platform::ContentData_s* content);

// The file workspace's device table (appMainFileWorkspace +28, eight entries of a device and an in use word).
uint32_t* appMainFileWorkspaceGetDeviceEntry(uint32_t index);

// The app scene stack's units (g_appSceneWorkspace +0x90, five of 504 bytes): each unit's scene (+4) and its id (+16).
// Read inline.
inline constexpr uint32_t kAppSceneStackUnits = 5;
appScene_s* appSceneStackGetUnitScene(uint32_t unit);
int32_t appSceneStackGetUnitId(uint32_t unit);

// The scene's sounds (+0xDB0). (As in scene_access.h, native in game/scene.)
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in audio.h, being written by the audio
// conversion.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::cursor {

struct cursorInst_s;

// cursorInstOpenToolEx(cursor, toolClass, level, a, params, paramsSize) (sub_822C9CE0). (As in
// entity_avatar_pinata_bag_pending.h.)
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t toolClass, uint32_t level, uint32_t a, const void* params, uint32_t paramsSize);

// cursorToolBagCloseScene() (sub_822E92A0): the bag tool's scene closed.
void cursorToolBagCloseScene();

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// bif_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenTabScene_s;  // an avatar info scene with tab entries (stage 1 game/ui)

// gardenMainGetTopMostGardenScene() (sub_824E1158) and meSetTabEntryValue(scene, entry, value). (As in
// garden.h, being written by the garden conversion.)
app::appScene_s* gardenMainGetTopMostGardenScene();
int32_t meSetTabEntryValue(gardenTabScene_s* scene, uint32_t entry, int32_t value);

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;  // a live session (stage 1 game/live)

// g_liveSessions' running session (+20), its state (+12) and its word at +484. Read inline.
liveSessionInst_s* liveSessionsGetRunning();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
uint32_t liveSessionInstGetWord484(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::libcmt {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator. (As in
// entity_scenecontrol_pinata_competition_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::player {

struct playerInst_s;

// The local player (the player workspace +4), its just for fun flag (+52), and playerInstSendMessage(player, msg)
// (sub_8252C6B8). (As in player.h, being written by the player conversion.)
playerInst_s* playerInstGetLocalPlayer();
int32_t playerInstGetJustForFunFlag();
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::render {

struct renderBuffer_s;  // a photo's JPEG or the texture read from one (game/render/render_photo.h)

}  // namespace detip::native::render

namespace detip::native::ui {

struct uiLocTextArgList_s;     // a localised text's arguments
struct JournalCursor_s;


// The XDK's focus of a user (the focused element of each of the four users at 0x83EB07C0, of user 255 at 0x83E9E1C8).
// The UI service's.
uiXuiHandle uiXuiGetFocus(uint32_t user);

// The country list's message map, JournalEntryOptionList's (sub_825BF250).
int32_t JournalEntryOptionList__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// The speech bubble (XuiClass_SpeechBubble): OnInit(bubble, settings, params) (sub_82294548) and OnTick(bubble, seconds)
// (sub_82294738).
void XuiClass_SpeechBubble__OnInit(void* bubble, const void* settings, const void* params);
void XuiClass_SpeechBubble__OnTick(void* bubble, float seconds);

// The scrolly list (XuiClassPinataScrollyList): its constructor (sub_825C1F98), SetSelection(list, index) (sub_825C28E8),
// _MeNavigateForward(list, held, force) (sub_825C3978) and MeNavigateBack(list, held, force) (sub_825C3B90).
uiXuiScrollyList_s* XuiClassPinataScrollyList__XuiClassPinataScrollyList(uiXuiScrollyList_s* self, int32_t scene);
void XuiClassPinataScrollyList__SetSelection(uiXuiScrollyList_s* list, uint32_t index);
void XuiClassPinataScrollyList___MeNavigateForward(uiXuiScrollyList_s* list, uint32_t held, uint32_t force);
void XuiClassPinataScrollyList__MeNavigateBack(uiXuiScrollyList_s* list, uint32_t held, uint32_t force);

// BagDisplay::SetButtonsEnabled(list, enable) (sub_825C3910): a scrolly list's arrows switched on or off. (As in
// ui_xui_ingame_bag_display.h.)
void BagDisplay__SetButtonsEnabled(uiXuiScrollyList_s* list, uint32_t enable);

// The journal's cursor (ui_xui_ingame_journal.h, being written by the journal conversion): JournalCursor::JournalCursor
// (sub_8260B998), Tick (sub_8260BB18) and SetWanted (sub_8260BD18).
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
// The cursor's size (72 bytes on the guest) and the fields the party map sets: lit (+16) and its wanted opacity (+64).
// Written inline.
uint32_t JournalCursorSize();
void JournalCursorSetLit(JournalCursor_s* cursor, uint32_t lit);
void JournalCursorSetWantedOpacity(JournalCursor_s* cursor, float opacity);

// The ui game: uiGameShowSaving(owner) (sub_825B4118), uiGameCloseSaving(handle) (sub_825B4170) and uiGameShowPipEx
// (sub_825B4268). (As in entity_avatar_pinata_bag_pending.h and support_pinata_shop_pending.h.)
using uiGamePipClosedFunc = void (*)(void* context);
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);
uint32_t uiGameShowPipEx(void* allsObj, uint32_t scene, uint32_t a, uint32_t b, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closeCallback, void* context, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);

// The localised texts: uiLocTextArgListInit (sub_825B4F30), AddTextArg (sub_825B5128), AddTagNameArg (sub_825B51A8),
// Release (sub_825B4F78) and uiLocTextGetTextById (sub_8228DA40). (As in entity_avatar_pinata_egg_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

// uiSystemPinataOpenJournalPageForHyperListUnit(unit, fromId, a) (sub_825B64A8).
void uiSystemPinataOpenJournalPageForHyperListUnit(uiXuiHyperListUnit_s* unit, uint32_t fromId, uint32_t a);

// uiSystemInstGetUserIndex(): the user the ui is for (the low byte of the word at 0x83DBD4EC). (As in
// asset_db_package_support.h's pending.)
uint32_t uiSystemInstGetUserIndex();

// The ui game's can do counts (g_uiGameCanDoSets at 0x83DC23E8, two sets of 248 bytes, then the current set at +496):
// the current set, and a count of a set by its offset (+148 the party maps, +200 the slideshows, +244 all of them).
int32_t uiGameCanDoGetCurrentSet();
int32_t& uiGameCanDoCount(uint32_t set, uint32_t offset);

// The PhotosVisioncard scene (0x83E9A1E4), its image element (+476) and its render texture (+392), and
// uiSceneRenderToTexture(scene) (sub_82293698). (As in support_pinata_shop_pending.h.)
uiXuiScene_s* uiGetPhotosVisionCard();
uiXuiHandle PhotosVisioncardGetImage(const uiXuiScene_s* card);
db::dbTexture_s* PhotosVisioncardGetTexture(const uiXuiScene_s* card);
void uiSceneRenderToTexture(uiXuiScene_s* scene);

// The ui's storage request (0x83E9A1D8: the slideshow asking, and a word). Written inline.
void uiStorageRequestSet(void* owner, uint32_t word);
void uiStorageRequestClear();


// A photo viewer's user (+76), cleared when the slideshow lets the viewer go. Written inline.
void uiPhotoViewerClearUser(uiPhotoViewer_s* viewer);

// The PhotosSlideshow functions of the pip file (ui_ingame_rest's ui_xui_ingame_pip.cpp), by their stage 1 symbols:
// ReleaseImage(photo) (sub_826296B8), ReleaseThumb(photo) (sub_82629740), MeSetScreenBlurred(this, on) (sub_82628C50),
// _MeSetupWindows (sub_82627C48), _MeShowPhoto (sub_82628360), _MeUpdateAbilities (sub_826283F0), _MeCreatePhotoPinata
// (sub_82628D08), _MeSendPinataToCrate (sub_82628F88), _MeDeleteCurrentPhoto (sub_826293B0), _MeRemovePhoto
// (sub_826294C0), _MeLoadPhotoPage(this, photo) (sub_82627EA0), _MeLoadPhotoImage(this, photo) (sub_82628078),
// _MeSetDetails (sub_82628660), _MeClearDetails (sub_82628970), _MeCanSendToCrate (sub_826290D8), and the callbacks
// SetRenderedTexture (sub_82628B20, the photo read's), ClearSelection (sub_82628B68, the pips'), SetVisible
// (sub_82628C10, the upload's), SetPhotosPending (sub_82628C38, the file unit's), _MeComparePhotos (sub_826295B8, the
// photos' sort) and GoToPhoto (sub_82628AB0, the scrolly list's nest callback).
void PhotosSlideshow__ReleaseImage(uiPhoto_s* photo);
void PhotosSlideshow__ReleaseThumb(uiPhoto_s* photo);
void PhotosSlideshow__MeSetScreenBlurred(uiPhotosSlideshow_s* self, uint32_t on);
void PhotosSlideshow___MeSetupWindows(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeShowPhoto(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeUpdateAbilities(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeCreatePhotoPinata(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeSendPinataToCrate(uiPhotosSlideshow_s* self);
photos::PhotoCrate PhotosSlideshowPackPinata();  // native only: packed for a picture instead of being sent
void PhotosSlideshow___MeDeleteCurrentPhoto(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeRemovePhoto(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeLoadPhotoPage(uiPhotosSlideshow_s* self, uiPhoto_s* photo);
void PhotosSlideshow___MeLoadPhotoImage(uiPhotosSlideshow_s* self, uiPhoto_s* photo);
void PhotosSlideshow___MeSetDetails(uiPhotosSlideshow_s* self);
void PhotosSlideshow___MeClearDetails(uiPhotosSlideshow_s* self);
uint32_t PhotosSlideshow___MeCanSendToCrate(uiPhotosSlideshow_s* self);
void PhotosSlideshow__SetRenderedTexture(render::renderBuffer_s* pending, render::renderBuffer_s* target);
void PhotosSlideshow__ClearSelection(void* context);
void PhotosSlideshow__SetVisible(void* object, uint32_t visible);
void PhotosSlideshow__SetPhotosPending(uint32_t a, void* slideshow);
int32_t PhotosSlideshow___MeComparePhotos(const void* a, const void* b);
void PhotosSlideshow__GoToPhoto(uiXuiScrollyList_s* list, uint32_t index);

}  // namespace detip::native::ui

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::pinataactor {

// The accessories an avatar wears (its accessory workspace's list, +4392), which the accessories list shows. Read
// inline; natively in pinataactor_accessory.cpp. (As in pinataactor_accessory.h.)
ds::dsList_s* pinataactorGetAccessoryList(const avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor
