#pragma once

// ui_xui_frontend, native: what the front end's scenes (stage 1 game/ui/ui_xui/ui_xui_frontend) call that has no
// native version yet, beside what the UI service (ui_xui_pending.h) and the UI classes' headers declare. Declared only,
// with the guest symbol each stands for; a declaration another pending header already has is copied word for word
// (named in its comment). The ui game's functions (uiGameShowButtonMenu, uiGameSetDefaultInMenuCanDos and the can do
// sets' accessors) are native in game/ui/ui_game.h.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads.

#include <cstdint>

#include "core/native_ptr.h"
#include "platform/platform_win32.h"
#include "render/render_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The UI service: what the front end asks of ui beside ui_xui_pending.h's.
// ---------------------------------------------------------------------------------------------------------------------

// Xui::_XuiPlayTransitionOnScene(scene, transition, a, b) (sub_826B18B0) of the transition a scene element keeps (the
// XuiScene element object's +48, which stage 1 reads inline after XuiDynamicCast to the scene class and
// XuiObjectFromHandle): `element` is the scene cast to the XuiScene class, its transition the UI's own.
int32_t uiXuiPlayTransitionOnScene(uiXuiHandle scene, uiXuiHandle element, uint32_t a, uint32_t b);

// ---------------------------------------------------------------------------------------------------------------------
// The photo scenes (stage 1 game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip.cpp keeps them): the globals the photos page
// shares with them that ui_xui_ingame_journal_pages_pending.h has no accessor for. Read and written inline.
// ---------------------------------------------------------------------------------------------------------------------

// The id of the options scene (95) the first photos page opens (0x82BA124C, -1 for none), the photos' buffer
// (0x82BA4C58, glMemAlloc'd, null for none) and the word after it (0x82BA4C60), and the image of an empty slot
// (0x83DC3650, an 8 byte asset id; ui_xui_ingame_journal_pages_pending.h's uiJournalPhotosGetEmptyImage reads it).
uint32_t* uiJournalPhotosGetOptionsScene();
Ptr<void>* uiJournalPhotosGetBuffer();
uint32_t* uiJournalPhotosGetBufferWord();
uint8_t* uiJournalPhotosGetEmptyImageForWrite();

// PhotosViewPhoto::SetPhotoTextures(photo, frame) (sub_8262AC78): the open photo view's current row shows the two
// textures (both shown only when both are there).
void PhotosViewPhoto__SetPhotoTextures(const void* photo, const void* frame);

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;

// entitySceneControlPinataFrontendNotifyEx(inst, event) (sub_823D2490) and entitySceneControlPinataFrontendNotify(inst,
// handle, event) (sub_823D2980): native in entity_scenecontrol_pinata_frontend.cpp with these signatures; its header
// can not be included beside the party map's types (kGuestLoadUnitSize is defined twice), which the search list needs.
int32_t entitySceneControlPinataFrontendNotifyEx(entitySceneControlPinataFrontendInst_s* inst, uint32_t event);
int32_t entitySceneControlPinataFrontendNotify(entitySceneControlPinataFrontendInst_s* inst, uint32_t handle, uint32_t event);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::platform::online {

struct XnAddr_s;  // a box's title address (XNADDR)
struct XnKid_s;   // a session's key id (XNKID)
struct XnKey_s;   // a session's key (XNKEY)

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveSearchInst_s;         // the live search (g_liveSearchInst, 0x82C49630)
struct liveSearchResultsUnit_s;  // a node of the live search's results
struct liveSearchResult_s;       // a search result
struct liveQosInst_s;            // a QoS probe of sessions

// The live search (0x82C49630): its state (+4, 2 finished); its results (0x83D3CA3C: +4 the first node, +8 the count; a
// node's next at +4 and result at +8; a result's xuid at +32 and session at +52). liveSearchInstEnd() (sub_82233B90)
// and liveSearchResultsUnitRelease(node) (sub_82233CC8). The state, the first result, the count and the next are
// live.h's.
int32_t liveSearchInstGetState();
liveSearchResultsUnit_s* liveSearchResultsGetFirst();
int32_t* liveSearchResultsGetCount();
liveSearchResultsUnit_s* liveSearchResultsUnitGetNext(const liveSearchResultsUnit_s* node);
void liveSearchInstEnd();
void liveSearchResultsUnitRelease(liveSearchResultsUnit_s* node);

// The System Link search started, its game mode context set first (as live.h).
void liveSearchInstSystemLinkStart();

// liveQosInstInit(qos, type, a, xnaddr, xnkid, xnkey) (sub_822327E8; native in live_qos_inst.cpp, as live.h declares
// it) and liveQosInstRelease(qos) (sub_82232958): the QoS probe of the sessions found, kept in the search list scene.
void liveQosInstInit(liveQosInst_s* qos, uint32_t type, uint32_t a, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey);
void liveQosInstRelease(liveQosInst_s* qos);

// The live users (g_meLiveUserGroup at 0x82C4AC70): the first one (+4, -1 for none) and whether anyone is signed in
// (+8); of a user's 72 byte entry from +16, whether it is signed in (its first word) and its +4 word. Read and written
// inline. (liveUserGroupGetFirstUser and liveUserGroupGetUserWord4 as in entity_scenecontrol_pinata_frontend_pending.h,
// liveUserGroupIsSignedIn as in entity_scenecontrol_pending.h.)
uint32_t liveUserGroupGetFirstUser();
void liveUserGroupSetFirstUser(uint32_t user);
int32_t liveUserGroupGetAnySignedIn();
int32_t liveUserGroupIsSignedIn(uint32_t user);
uint32_t liveUserGroupGetUserWord4(uint32_t user);
// meLiveUserGroupAddUser(user, name) (sub_8223E898), meLiveUserGroupRemoveUser(user) (sub_8223E998) and
// liveUserGroupGetSignedInMask(group) (sub_8223EBA8).
void meLiveUserGroupAddUser(uint32_t user, const char16_t* name);
void meLiveUserGroupRemoveUser(uint32_t user);
uint32_t liveUserGroupGetSignedInMask(uint32_t group);

// The live module's workspace (g_liveMainWorkspace, 0x83D3C8A0): its +8 word, the pad whose sign in the title screen
// runs. Read inline.
uint32_t liveMainWorkspaceGetPad();

}  // namespace detip::native::live

namespace detip::native::platform::online {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its gamertag (+28, a wide string).
// Read inline. (As in ui_xui_ingame_journal_pages_pending.h.)
const char16_t* liveUserGroupGetGamertag(uint32_t user);

// XShowGamerCardUI(user, xuid) (sub_82AFD150). (As in ui_xui_ingame_competition_pending.h.)
uint32_t ShowGamerCardUI(uint32_t user, uint64_t xuid);

}  // namespace detip::native::platform::online

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8) and gameAssetRefGetAidString(label, aidText) (sub_822214B0). (As in
// asset_pending.h and entity_scenecontrol_pinata_frontend_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameProfileActivate(a, loadSave) (sub_824D9E58; meGameProfileSetMode is native in ui_game.h); the profile's mode
// (g_gameProfileWorkspace, the word at 0x83A5A820: 0 idle, 14 loaded; the same word other pending headers read as
// gameProfileGetActive and gameProfileGetSignedIn).
void gameProfileActivate(uint32_t a, uint32_t loadSave);
int32_t gameProfileGetMode();

// gameLiveMainBeginCustomSearch(params) (sub_824CDB40): a custom live search started with the two words of params.
// (ui_xui_module_pending.h declares it in namespace ui.)
void gameLiveMainBeginCustomSearch(const uint32_t* params);
// gameLiveSearchSetContext(index, contextId, value): a context the session search goes out with (as game_live.h).
void gameLiveSearchSetContext(uint32_t index, uint32_t contextId, uint32_t value);

// The search values (0x83A59020): the limits of the garden value bands, from the "searchValues" asset gameLiveSearchInit
// keeps open. (As in game_live.h, native in game_live_workspace.cpp.)
const uint32_t* gameLiveSearchGetValues();

}  // namespace detip::native::game

namespace detip::native::db {

struct dbTexture_s;

// dbTextureCreateDbTextureFromExistingD3DTexture(d3dTexture, texture) (sub_821FC070): a db texture made around a
// renderer texture (into texture when given, else allocated). (As in ui_xui_module_pending.h.)
dbTexture_s* dbTextureCreateDbTextureFromExistingD3DTexture(render::TextureId d3dTexture, dbTexture_s* texture);

}  // namespace detip::native::db

namespace detip::native::app {

// The demo build's flag (the word at 0x82C33D48 main sets). Read inline. (As in app_pending.h and player_pending.h.)
int32_t appMainGetDemoMode();
// mainQuitToLauncher() (sub_821C3D08, stage 1 game/main): the game left for the launcher that started it. (As in
// scene_main_pending.h.)
void mainQuitToLauncher();

}  // namespace detip::native::app

namespace detip::native::libcmt {

// The guest CRT's strncpy_s(dst, size, src, count) (sub_82ADE340), wcsncpy_s(dst, size, src, count) (sub_82ADE758) and
// wcsncat_s(dst, size, src, count) (sub_82AE05D8), operator new(size) (sub_82ADE0B0) and operator delete(block)
// (sub_82ADF290). (As in ui_xui_module_pending.h and ui_xui_ingame_journal_pages_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
void* operator_new(uint32_t size);
void operator_delete(void* block);

}  // namespace detip::native::libcmt
