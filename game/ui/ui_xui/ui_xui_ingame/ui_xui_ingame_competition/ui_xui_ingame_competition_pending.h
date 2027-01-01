#pragma once

// ui_xui_ingame_competition (border, hud, judge selection, leaderboard, options), native: what these scenes call that
// has no native version yet, besides the shared stand ins of ui_xui_ingame_avatar_xui_pending.h. Declared only, with
// the guest symbol each stands for. Fields the original reads inline from structures with no native layout yet (the
// live sessions and their members, the competition workspace, the lobby's slots, the XUI button and gamer tag
// objects, the scrolly lists) are accessors with the offset the original uses.
//
// Two base classes of other ui folders are stand ins here: Border (ui_xui_ingame_border, 572 bytes) and CoOpHud
// (ui_xui_ingame_live_coop_hud, 580 bytes), both over XuiClass_Scene_Pinata (ui_xui_types.h). Their fields keep the
// guest's offsets; the ones these scenes never touch are bytes.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ml/ml_rest.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::scene {
struct sceneControlObjInst_s;  // a scene controller (game/scene)
}  // namespace detip::native::scene

namespace detip::native::ui {
struct uiCompetitionHud_s;    // the competition hud (this group, ui_xui_ingame_competition_types.h)
struct uiCompetitionLobby_s;  // the competition lobby scene (native in this group: ui_xui_ingame_competition_lobby.cpp)
}  // namespace detip::native::ui

namespace detip::native::app {

struct appScene_s;  // a scene's main workspace (sceneMainWorkspace_s)

// The scene a scene slot in the state holds, null when none is. Inlined by the original. (As in
// entity_scenecontrol_pinata_competition_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

// appScenePop(scene, a) (sub_821C9C38) and appSceneSwitchToThread(sceneState) (sub_821CABE0). (As in
// entity_scenecontrol_pinata_garden_pending.h.)
uint32_t appScenePop(appScene_s* scene, uint32_t a);
int32_t appSceneSwitchToThread(int32_t id);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8); audioPrepare2d(token, flags) (sub_82A498F0), audioCueSetVolume(cue, volume)
// (sub_82A49C20) and audioCuePlayPrepared(cue) (sub_82A4A248), native in lib/fwaudio (audiosystemwrapper.h): a cue is a
// sound handle, 0 for none.
uint32_t audioCueIdGetToken(const char* name);
uint32_t audioPrepare2d(uint32_t token, uint32_t flags);
void audioCueSetVolume(uint32_t cue, float volume);
uint32_t audioCuePlayPrepared(uint32_t cue);

}  // namespace detip::native::audio

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (game/cursor)
struct cursorTarget_s;  // a cursor's bag tool targets

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98), cursorToolBagTickTargets(target) (sub_822E7680) and
// meIsDefaultCursorOpen(cursor) (sub_822C7948). (As in the entity pending headers.)
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);
void cursorToolBagTickTargets(cursorTarget_s* target);
uint32_t meIsDefaultCursorOpen(cursorInst_s* cursor);

// A cursor's fields the avatar finder reads and writes inline: its pad's current buttons (its pad at +212, the pad's
// state at +8: the current entry's index at +20, 40 byte entries from +20 with their buttons at +12), its bag tool's
// targets (+220), its finder scene (+3656, -1 for none) and its position (+3924).
uint32_t cursorInstGetPadButtons(const cursorInst_s* cursor);
cursorTarget_s* cursorInstGetBagTargets(const cursorInst_s* cursor);
uint32_t* cursorInstGetFinderScene(cursorInst_s* cursor);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an avatar's body (game/entity)

// The pinata body's flag byte at +1120 (set while the body is hidden). Read inline. (As in pinatajuice_pending.h.)
uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body);

// XuiControlSetEnable (sub_82368730) and its second copy XuiControlSetEnable2 (sub_825C3F98): native in
// entity_avatar_pinata_slotmachine_display.cpp, declared in entity_avatar_pinata_slotmachine.h.
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);
int32_t XuiControlSetEnable2(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// CompetitionHud__MeEnsureCompetitionHud(handle) (sub_823AF970): native in
// entity_scenecontrol_pinata_competitionrace2.cpp, declared in entity_scenecontrol_pinata_competitionrace2.h.
ui::uiCompetitionHud_s* CompetitionHud__MeEnsureCompetitionHud(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::platform::online {

struct UserProperty_s;  // XUSER_PROPERTY (live_online_pending.h)
struct UserContext_s;   // XUSER_CONTEXT

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveConnection_s;    // a session member's connection (+4 of its 68 bytes)
struct liveMsg_s;           // a received live message
struct liveMsgAddress_s;    // where a live message goes
struct liveSessionGroup_s;  // a session's members (+176)
struct liveNetworkAddress_s;  // a network address
struct liveSessionInst_s;   // a live session
struct netPackInst_s;       // a net pack

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), the
// running competition's (+24) and the current group's (101, +28). Read inline. (As in avatar_pending.h and
// entity_scenecontrol_pinata_competition_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrent();
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A live session's fields read inline: its kind (+0), its state (+12; 2 to 4 the competition kinds), its host's address
// (+116), its members (+176, 68 bytes each), their count (+460) and keys in order (+468, bytes), its word at +456 (live
// allowed again), its word at +452 (the judge selection's member count less one), whether this box hosts it (+484), the show asked for (+488, written) and its own member (+508).
uint32_t liveSessionInstGetKind(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, uint32_t index);
int32_t liveSessionInstGetWord1C8(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
void liveSessionInstSetStartRequested(liveSessionInst_s* session, int32_t requested);  // its start requested word (+0x1E8)
uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session);
int32_t liveSessionInstGetWord1C4(const liveSessionInst_s* session);

// A member's connection (+4 of its 68 bytes, null for none) and its flags (+12; bit 0 connected, bit 1 racing). (As in
// entity_scenecontrol_pinata_competition_pending.h.) liveSessionGroupGetAddress(members, member) (sub_82235540), the
// member's address under a void pointer. (As in asset_pending.h's garden spelling.)
const liveConnection_s* liveSessionGroupGetConnection(liveSessionGroup_s* members, int8_t member);
uint32_t liveConnectionGetFlags(const liveConnection_s* connection);
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// A connection's competition state the hud reads inline: its user (+60, compared with the ui's), the race's racing
// (+240) and finished (+244) words and speed (+248), the show's flags (+376), its may judge (+384), in show (+388) and
// done (+392) words, and per user its judged (+396, 8 bytes a user) and reviewed (+400) words.
uint32_t liveConnectionGetUser(const liveConnection_s* connection);
uint32_t liveConnectionGetRacing(const liveConnection_s* connection);
int32_t liveConnectionGetRaceFinished(const liveConnection_s* connection);
float liveConnectionGetRaceSpeed(const liveConnection_s* connection);
uint32_t liveConnectionGetShowFlags(const liveConnection_s* connection);
uint32_t liveConnectionGetShowMayJudge(const liveConnection_s* connection);
uint32_t liveConnectionGetShowActive(const liveConnection_s* connection);
int32_t liveConnectionGetShowDone(const liveConnection_s* connection);
uint32_t liveConnectionGetShowJudged(const liveConnection_s* connection, uint32_t user);
uint32_t liveConnectionGetShowReviewed(const liveConnection_s* connection, uint32_t user);

// liveSessionInstIsClient(session) (sub_821C21A8), liveSessionInstIsHosting(session) (sub_821C2158),
// liveSessionInstIsActive(session) (sub_82239F10), liveSessionGroupUserIsSet(session, key) (sub_8223A208) and
// liveSessionGroupUserIsLocal(session, key, a) (sub_8223A278). (As in the entity pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionInstIsActive(uint32_t session);
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey);

// liveSessionGetNatType() (sub_8223A430), liveSearchInstEnd() (sub_82233B90) and liveSearchInstLiveBegin(search, a, b,
// properties, c, contexts) (sub_82233068); the live search (g_liveSearchInst, 0x82C49630) and its state, network and
// context setters, and its results' count (0x83D3CA3C +8). (As in live.h.)
struct liveSearchInst_s;
int32_t liveSessionGetNatType();
void liveSearchInstEnd();
int32_t liveSearchInstLiveBegin(liveSearchInst_s* search, uint32_t procedure, uint32_t numProperties, const platform::online::UserProperty_s* properties, uint32_t numContexts, const platform::online::UserContext_s* contexts);  // as live.h
liveSearchInst_s* liveSearchGetInst();
int32_t liveSearchInstGetState();
void liveSearchInstSetNetwork(liveSearchInst_s* search, uint32_t network);
void liveSearchInstSetContext(liveSearchInst_s* search, uint32_t context);
int32_t* liveSearchResultsGetCount();  // the live search results count (0x83D3CA3C +8)

// The box's live user group (the word at 0x82C4AC74, -1 for none), its users' xuids (+80, 72 bytes a user, the user's
// +16; null without a user record) and liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in avatar_pending.h
// and entity_scenecontrol_pinata_competition_pending.h.)
int32_t liveUserGroupGetDefault();
const uint64_t* liveUserGroupGetMemberXuid(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// The messages: liveMsgsOutboxSendEx (sub_82230E28), liveSessionSendMessage (sub_822340F8),
// meLiveSessionGroupSendToSingleBox (sub_822342A0), liveMsgsInstUnpackUsingStaticBufferForEx (sub_822308F0),
// netPackInstCompressFrom (sub_8224EAE0) on the messages' pack (0x83D3C9B8), liveMsgsInboxRegisterHandler
// (sub_8222EF98) and liveMsgsInboxUnregisterHandler (sub_8222F038, which the judge selection does inline: the handler
// list at 0x83D3C940, 28 byte entries, the handler id at +12); a message's peer's key (its byte at +56105).
struct liveSessionUser_s;
using liveMsgsInboxHandlerFunc = uint32_t (*)(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t liveSessionSendMessage(uint32_t sessionKey, uint32_t sendToType, uint32_t memberKey, uint32_t a, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits);  // native, live.h
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);
void netPackInstCompressFrom(netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
netPackInst_s* liveMsgsGetNetPack();
uint32_t liveMsgsInboxRegisterHandler(liveMsgsInboxHandlerFunc handler, uint32_t min, uint32_t max, int32_t iAmWhiteNoise, void* context);
void liveMsgsInboxUnregisterHandler(uint32_t id);
uint8_t liveMsgsPeerGetKey(const void* peer);

}  // namespace detip::native::live

namespace detip::native::loc {

// The loc settings' language (0x82BF18D8 +256). Read inline.
int32_t locGetLanguage();

}  // namespace detip::native::loc

namespace detip::native::libcmt {

// lstrlenW(text) (sub_82B0A598): the guest CRT's (wcsncpy_s and sprintf_s come from ui_xui_module_pending.h).
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::platform::online {

// XShowGamerCardUI(user, xuid) (sub_82AFD150), XamShowPlayerReviewUI(user, xuid) (sub_82AFD158) and
// XUserGetSigninState(user) (sub_82AFC5E8), and the network link's state (g_netLinkState, 0x82C4AC44; 2 up).
uint32_t ShowGamerCardUI(uint32_t user, uint64_t xuid);
uint32_t ShowPlayerReviewUI(uint32_t user, uint64_t xuid);
uint32_t GetSigninState(uint32_t user);
uint32_t GetNetLinkState();

}  // namespace detip::native::platform::online

namespace detip::native::ui {
struct uiXuiObject_s;  // an XUI element wrapper (support_pinata_shop.h)
}  // namespace detip::native::ui

namespace detip::native::support {

struct supportPinataLabel_s;  // a player's label (support_pinata_label_types.h)

// IsUserOnlineReady(user) (sub_82579290): native in game/support, declared in support_pinata_animal.h.
uint32_t IsUserOnlineReady(uint32_t user);

// CXuiElement_SetBounds(element, width, height) (sub_825A6FC0): native in support_pinata_xui.cpp, declared in
// support_pinata_shop.h (which reads the element's handle through ui::uiXuiObjectGetHandle; stage 1 reads it at +0 of
// what it is given, a handle field).
uint32_t CXuiElement_SetBounds(ui::uiXuiObject_s* element, float width, float height);

// The competition's stage (the workspace's mode, +16). (Native in support_pinata_competition.cpp.)
uint32_t supportPinataCompetitionGetStage();

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiButton_s;                // an XUI button object (XuiClass_Button_c)
struct uiCompetitionLobbySlot_s;  // one of the lobby's player slots (native in this group: ..._lobby_slot.cpp)
struct uiXuiGamerTag_s;           // a gamer tag control (XuiClassPinataGamerTag)
struct uiXuiPip_s;                // a pip scene (Pip)
struct uiButtonMenu_s;            // the button menu (ButtonMenu)
struct JournalCursor_s;           // a journal cursor (ui_xui_ingame_journal_types.h, which can not be included beside
                                  // the shared stand ins)

// ---------------------------------------------------------------------------------------------------------------------
// Border (stand in): the border scenes swooping in and out over a loading screen.
// ---------------------------------------------------------------------------------------------------------------------

struct uiBorder_s;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiBorderVtable_s) == 184 && sizeof(uiBorder_s) == 572);
#endif

// vtbl_Border (native only), Border::Construct(this, scene) (sub_825E1A40), OnInit (sub_825E1AA8), OnDestroy
// (sub_825E1BB0), OnTick (sub_825E1DF0) and the swoops: _MePlayAppearSwoopIn (sub_825E1EF8), _MePlayAppearSwoopOut
// (sub_825E2208), _MePlayDisappearSwoopIn (sub_825E1F60), _MePlayDisappearSwoopOut (sub_825E1FC8) and
// _MePlayLoadingLoop (sub_825E2128).
const uiBorderVtable_s* Border_GetVtable();
uiBorder_s* Border__Construct(uiBorder_s* self, uint32_t scene);
uint32_t Border__OnInit(uiBorder_s* self, void* initData);
void Border__OnDestroy(uiBorder_s* self);
void Border__OnTick(uiBorder_s* self);
void Border___MePlayAppearSwoopIn(uiBorder_s* self);
void Border___MePlayAppearSwoopOut(uiBorder_s* self);
void Border___MePlayDisappearSwoopIn(uiBorder_s* self);
void Border___MePlayDisappearSwoopOut(uiBorder_s* self);
void Border___MePlayLoadingLoop(uiBorder_s* self);

// LoadingBorder::MeGetRandomTipText(text, size) (sub_8261E2B0) and MeGetRandomBackground(aid) (sub_8261E4B0); the
// loading border's params (0x83E9A1C8: +0 the seconds a tip shows) and its count of loading screens (0x83E9A1D4).
void LoadingBorder_MeGetRandomTipText(char16_t* text, uint32_t size);
void LoadingBorder_MeGetRandomBackground(char* aid);
float LoadingBorderGetTipSeconds();
uint32_t* LoadingBorderGetScreenCount();


// CoOpHud::OnInit (sub_8261B950, called with the init data), _MePopInputLock (sub_8261BB78), OnPress (sub_8261CB00) and
// GameMessageHandler (sub_8261C7C8).
uint32_t CoOpHud__OnInit(uiCoOpHud_s* self, void* init);
void CoOpHud__MePopInputLock(uiCoOpHud_s* self);
uint32_t CoOpHud__OnPress(uiCoOpHud_s* self, uiXuiHandle control);
void CoOpHud__GameMessageHandler(uiCoOpHud_s* self, obj::objMsg_s* msg);

// ---------------------------------------------------------------------------------------------------------------------
// The UI classes conversion's objects and calls.
// ---------------------------------------------------------------------------------------------------------------------

// A button object (XuiClass_Button_c): its handle (+4), its press key (+520), its user (+600, 255 when it never
// enables) and its user changed word (+604); XuiClass_Button_c__SetPressKey(button, key) (sub_8228EF90).
uiXuiHandle uiXuiButtonGetHandle(const uiXuiButton_s* button);
uint32_t uiXuiButtonGetPressKey(const uiXuiButton_s* button);
uint32_t uiXuiButtonGetUser(const uiXuiButton_s* button);
void uiXuiButtonSetUser(uiXuiButton_s* button, uint32_t user);
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* button, uint32_t key);

// A gamer tag control (XuiClassPinataGamerTag, its fields in ui_xui_class_pinata_views_types.h):
// XuiClassPinataGamerTag::DisplayGamerTag(tag, user, keepName, session, label) (sub_825BC8A0, as in
// ui_xui_class_pinata_views.h) and _MeShowListButton(tag) (sub_825BC9F8).
void XuiClassPinataGamerTag__DisplayGamerTag(uiXuiGamerTag_s* self, uint32_t user, uint32_t keepName, uint32_t session, support::supportPinataLabel_s* label);
void XuiClassPinataGamerTag___MeShowListButton(uiXuiGamerTag_s* tag);

// CXuiControl::SetText(control, out) (sub_825BA230), which the hud calls for its meter's transform (a matrix out).
int32_t CXuiControl__SetText(const uiXuiHandle* element, ml::mlMtx44* xform);

// uiSetText(handle, text) (sub_82294B28). (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t uiSetText(uint32_t handle, const char16_t* text);

// XuiElementHasFocus (sub_826B2B88; Xui::_XuiElementSetFocus is the UI service's uiXuiElementSetFocus).
// XuiControlPlayVisualRangeEx (sub_826B3030) is the UI service's uiXuiControlPlayVisualRangeEx (ui_xui_pending.h).
int32_t uiXuiElementHasFocus(uiXuiHandle element);

// CompetitionBorder::DispatchMessageMap(this, msg) (sub_825E8CA8; the ingame scenes' conversion, in its loading file).
int32_t CompetitionBorder__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// XuiButtonMenuProxy::NotifyStateChange(proxy, id, a, b) (sub_825E4AF0).
void XuiButtonMenuProxy__NotifyStateChange(XuiButtonMenuProxy_s* proxy, uint32_t id, uint32_t a, uint32_t b);

// XuiSystem_c (the UI classes conversion): OpenScene(system, scene, data, user, owner, a, parent, b, c, d, e)
// (sub_82299FF8, as in ui_xui_pinata_pending.h), GetInstance(manager, id) (sub_82297D28), meGetSceneWorkspace(system, a)
// (sub_8229A530) and uiXuiSystemControlSetTexture_Obj(handle, texture) (sub_82298680); the id of the first scene of the
// handle manager's scene list (its +424's list, -1 for none) and of its pip list (+456).
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t id);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);
uint32_t uiXuiHandleManagerGetFirstSceneId(uiXuiHandleManager_s* manager);
uint32_t uiXuiHandleManagerGetPipId(uiXuiHandleManager_s* manager, uint32_t index);

// XuiClassPinataScrollyList (the UI classes conversion): SelectPressed (sub_825C27B0), SetSelection (sub_825C28E8),
// MeNavigateBack (sub_825C3B90) and _MeNavigateForward (sub_825C3978); the fields the judge selection and the finder read
// and write inline (native in ui_xui_class_pinata_scrollylist.cpp, declared in ui_xui_class_pinata_views.h): its
// handle (+4), system (+32), user (the byte at +372), scene id (+376), its state (+472: 0 idle, 5 done), the arrows
// (+476, +480), its text label (+484), whether the idle state showed its entry (+544), whether it has items (+548), its
// held step word (+552), whether it plays sounds (+556), its selection (+560) and whether it takes input (+576); an
// item's first texture (+128) and found target (+140).
uint32_t XuiClassPinataScrollyList__SelectPressed(uiXuiScrollyList_s* self);
uiXuiScenePinata_s* uiXuiScrollyListGetScene(uiXuiScrollyList_s* list);
void XuiClassPinataScrollyListItemSetFirstImage(uiXuiScrollyListItem_s* item, const void* image);
void XuiClassPinataScrollyList__SetSelection(uiXuiScrollyList_s* list, uint32_t index);
void XuiClassPinataScrollyList__MeNavigateBack(uiXuiScrollyList_s* list, uint32_t a, uint32_t b);
void XuiClassPinataScrollyList___MeNavigateForward(uiXuiScrollyList_s* list, uint32_t a, uint32_t b);
uiXuiHandle uiXuiScrollyListGetHandle(const uiXuiScrollyList_s* list);
uint8_t uiXuiScrollyListGetUser(const uiXuiScrollyList_s* list);
uiXuiSystem_s* uiXuiScrollyListGetSystem(const uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListGetSceneId(const uiXuiScrollyList_s* list);
int32_t uiXuiScrollyListGetState(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetArrowUp(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetArrowDown(const uiXuiScrollyList_s* list);
uiXuiHandle uiXuiScrollyListGetTextLabel(const uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListHasItems(uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListPaging(uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListPlaysSound(uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListGetSelection(const uiXuiScrollyList_s* list);
uint32_t* uiXuiScrollyListEnabled(uiXuiScrollyList_s* list);
uint32_t uiXuiScrollyListIsFilled(const uiXuiScrollyList_s* list);
const uiAvatarFinderTarget_s* XuiClassPinataScrollyListItemGetTarget(const uiXuiScrollyListItem_s* item);

// Pip::GetObjectFromHandle (sub_822980E8) and a pip's owner (+1020).
uiXuiPip_s* Pip__GetObjectFromHandle(uiXuiHandle handle);
const void* uiXuiPipGetOwner(const uiXuiPip_s* pip);

// The game's ui (the UI frontend and game conversions): uiGameShowButtonMenu(menu, show, a) (sub_825B3DE8),
// uiSystemMessageHandler(msg) (sub_8228E258, as in award_pending.h), uiGameCanDoRelease34() (sub_825AF050),
// UiSystemPinata::PlayShortDownSfx(scene) (sub_825B6DF8), ShowJudgeQueue::MeReleaseQueue(queue) (sub_825FDC80),
// uiLocTextGetText(texts, group, name) (sub_8228D9B8); the ui system's local user (MeUiSystemInst +44).
void uiGameShowButtonMenu(uint32_t list, uint32_t show);
uint32_t uiSystemMessageHandler(void* msg);

void uiGameCanDoRelease34();
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);
void ShowJudgeQueue__MeReleaseQueue(void* queue);
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);
uint32_t uiSystemInstGetLocalUser();

// ButtonMenu (the ingame scenes' conversion): _MeUpdateButtonText(menu, field, button, text, size) (sub_825E68A8) and
// its fields the options' neighbour reads: its current button (+624, its set word at its +592's +0), whether it shows
// (+628), the pad buttons' entries (+712, 16 bytes apart) and colours (+484, 16 bytes apart), its text field (+640).
void ButtonMenu___MeUpdateButtonText(uiButtonMenu_s* menu, void* field, void* button, char16_t* text, uint32_t size);
void* uiButtonMenuGetCurrentButton(const uiButtonMenu_s* menu);
int32_t uiButtonMenuGetShown(const uiButtonMenu_s* menu);
int32_t uiButtonMenuButtonIsSet(const void* button);
void* uiButtonMenuGetPadButton(const uiButtonMenu_s* menu, uint32_t pad);
uint32_t uiButtonMenuGetPadColour(const uiButtonMenu_s* menu, uint32_t pad);
void* uiButtonMenuGetTextField(uiButtonMenu_s* menu);

// The ui game's can do counts (g_uiGameCanDoSets, 0x83DC23E8: two sets of 248 bytes) and the one in use (+496): a
// set's count at `offset`. Read and written inline. (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// JournalCursor (ui_xui_ingame_journal.h): a new one (operator new of its size, 72 bytes on the guest) and its delete,
// its constructor (sub_8260B998), Tick (sub_8260BB18) and SetWanted (sub_8260BD18), as that header declares them, and
// its lit word (+16) and wanted opacity (+64), written inline.
JournalCursor_s* JournalCursor_New();
void JournalCursor_Delete(JournalCursor_s* self);
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
void JournalCursorSetLitAndOpacity(JournalCursor_s* self, uint32_t lit, float opacity);

// The competition lobby (native in this group: ui_xui_ingame_competition_lobby.cpp): CompetitionLobby_meSlotLabelTexture
// (lobby, slot) (sub_825FB6E8), _MeIsCharacterUnavailable(lobby, tag) (sub_825FB990), GetJudgeNameText (sub_825FB830),
// GetJudgeDescriptionText (sub_825FB8A0) and GetJudgeCommentText(lobby, tag, kind, variant) (sub_825FB910); the fields
// these scenes read inline: a slot (+508, four) and the local user (the byte at +488); a slot's player (the byte at
// +160, below 0 for none), user (+161) and gamer tag data (+492). (The slot accessors are native in
// ui_xui_ingame_competition_lobby_slot.cpp, declared in ui_xui_ingame_competition_lobby.h; a judge's texts are the
// lobby's params', ui_xui_ingame_competition_lobby_data.h.)
const void* CompetitionLobby_meSlotLabelTexture(uiCompetitionLobby_s* lobby, int32_t slot);
int32_t CompetitionLobby___MeIsCharacterUnavailable(uiCompetitionLobby_s* lobby, uint32_t tag);
const char16_t* CompetitionLobby__GetJudgeNameText(uiCompetitionLobby_s* lobby, uint32_t tag);
const char16_t* CompetitionLobby__GetJudgeDescriptionText(uiCompetitionLobby_s* lobby, uint32_t tag);
const char16_t* CompetitionLobby__GetJudgeCommentText(uiCompetitionLobby_s* lobby, uint32_t tag, uint32_t kind, uint32_t variant);
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t slot);
uint8_t CompetitionLobbyGetLocalUser(const uiCompetitionLobby_s* lobby);
int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot);
uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot);
support::supportPinataLabel_s* CompetitionLobbySlotGetGamerTagData(const uiCompetitionLobbySlot_s* slot);

// The cookie cutter's size bar table (vtbl_CookieCutterSizebar, ui_xui_ingame_cookiecutter), which the camera reticule
// shares. Native only.
const uiXuiSceneFuncs_s* CookieCutterSizebar_GetVtable();

// JournalEntryOptionList::DispatchMessageMap (sub_825BF250) and FrontendSearchListItems::GetItemCount (sub_825B7138),
// which the leaderboard's list takes as its own over XuiClassPinataHyperList_c's table (ui_xui_class_pinata_lists.h).
int32_t JournalEntryOptionList__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
struct uiFrontendSearchListItems_s;
uint32_t FrontendSearchListItems__GetItemCount(uiFrontendSearchListItems_s* self);

}  // namespace detip::native::ui
