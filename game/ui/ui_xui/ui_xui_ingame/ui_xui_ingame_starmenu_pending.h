#pragma once

// ui_xui_ingame_starmenu, native: what the star menu calls that has no native version yet, or that is native in a header
// that can not be included beside the ui headers. Declared only, with the guest symbol each stands for; fields the
// original reads inline from structures with no native layout yet are accessors with the offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/game_event/game_event_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with (gameEventSendCharacter)

}  // namespace detip::native::ui

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ds {
struct dsList2_s;
}  // namespace detip::native::ds

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;  // a cursor's marker (cursorInst_s.marker, its +224)

// A marker's fields read inline: its kind (+0, 13 while it carries a juice), the cursor it belongs to (+8) and its fx
// cursor avatars (+36 and +40).
int32_t cursorMarkerGetKind(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetFxCursor(const cursorMarker_s* marker, uint32_t which);

// cursorMarkerSetMarkerMode(marker, mode, a) (sub_822DBA30) and cursor_meSetCursorMode(cursor, mode, a) (sub_822CA210).
// (As in cursor_inst_pending.h and the entity pending headers.)
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a);
void cursor_meSetCursorMode(cursorInst_s* cursor, uint32_t mode, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an avatar's body (game/entity)

// The pinata body's flag byte at +1120 (the rename allowed on a helper's body). Read inline. (As in
// ui_xui_ingame_competition_pending.h.)
uint8_t entityBodyGetHidden(const entityBodyPinataInst_s* body);

// The totem pole's heads (its avatar's +3800, a dsList2 of avatar pointers). (Native in entity_avatar_pinata_prop.h.)
ds::dsList2_s* entityAvatarPinataTotemPoleGetHeads(avatar::avatarInst_s* pole);

// XuiControlSetEnable (sub_82368730): native in entity_avatar_pinata_slotmachine_display.cpp, declared in
// entity_avatar_pinata_slotmachine.h. (As in ui_xui_ingame_competition_pending.h.)
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::scene {
struct sceneControlObjInst_s;
}  // namespace detip::native::scene

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;

// The front end's events from its menus: entitySceneControlPinataFrontendNotifyEx(inst, event) (sub_823D2490) and
// entitySceneControlPinataFrontendNotify(inst, handle, event) (sub_823D2980): native in
// entity_scenecontrol_pinata_frontend.cpp, declared in entity_scenecontrol_pinata_frontend.h (whose types header can not
// be included beside garden_types.h: both define kGuestLoadUnitSize through their scene controllers' types).
int32_t entitySceneControlPinataFrontendNotifyEx(entitySceneControlPinataFrontendInst_s* inst, uint32_t event);
int32_t entitySceneControlPinataFrontendNotify(entitySceneControlPinataFrontendInst_s* inst, uint32_t handle, uint32_t event);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {


// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in the other pending headers.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameDigitalObjectsHasUnhandled() (sub_824C8C70). (As in ui_game_pending.h.)
uint32_t gameDigitalObjectsHasUnhandled();

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableArgListAButton(a, line, b, value, c, callback, context, d) (sub_824CB6F8). (As in
// entity_scenecontrol_pinata_store_pending.h.)
uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t a, uint32_t line, uint32_t b, void* value, uint32_t c, void* callback, void* context, uint32_t d);

// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g) (sub_824CB2B8). (As in
// entity_strategy_pending_id01.h.)
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);

// gameEventSendCharacterFromTablePipCallback(character, line, a, data, b, callback, user, c) (sub_824CB4A0): a line in a
// pip that calls back (user, result, value) when it closes; the pip's id. (As in
// entity_scenecontrol_pinata_show_pending.h, which declares it void.)
using gameEventPipResultFunc = void (*)(void* user, uint32_t result, uint32_t value);
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t a, void* data, uint32_t b, gameEventPipResultFunc callback, void* user, uint32_t c);

// gameEventSendCharacterFromTableEx(character, line, a, b, avatar, c, callback, context, args, d .. j) (sub_824CB760):
// the other pending headers type the callback and its context as words (cut short in 64 bit); declared here with the
// pointers the star menu passes (its seventh and eighth words), told (context, result) when the line closes.
using gameEventResultFunc = void (*)(void* context, uint32_t result);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, avatar::avatarInst_s* avatar, uint32_t c, gameEventResultFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// gardenMateLaunchMateMiniGame(garden, mating) (sub_824E2FF8) and gardenShopOpenShop(garden, cursor, kind, withTool,
// sceneId, item) (sub_824E8370). (As in the entity pending headers.)
void gardenMateLaunchMateMiniGame(gardenMain_s* garden, void* mating);
uint32_t gardenShopOpenShop(gardenMain_s* garden, cursor::cursorInst_s* cursor, int32_t kind, int32_t withTool, uint32_t sceneId, avatar::avatarInst_s* item);

// The garden's 12 bytes of settings (0x83DC1F70): per shop the session key of the player in it, -2 for none. Read
// inline. (As in avatar_pending.h.)
const uint8_t* gardenMainGetSettings();

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// wcscoll(a, b) (sub_82AE0770) and lstrlenW(text) (sub_82B0A598): the guest CRT's. (As in
// ui_xui_class_pinata_lists_pending.h and ui_xui_ingame_competition_pending.h.)
int32_t wcscoll(const char16_t* a, const char16_t* b);
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8), liveSessionInstIsHosting(session) (sub_821C2158),
// liveSessionInstIsActive(session) (sub_82239F10) and liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in
// ui_xui_ingame_competition_pending.h and the entity pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);
int32_t liveSessionInstIsActive(uint32_t session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in ui_xui_ingame_competition_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// liveUserGroupGetDefaultUsersState() (sub_8223EB20): the default user group's state, 1 while it is being set up.
int32_t liveUserGroupGetDefaultUsersState();

// Whether a local user is signed in (the word at 0x82C4AC70 + user * 72 + 16). Read inline.
uint32_t liveUserIsSignedIn(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;

// padInfoInit(slot, kind, flags) (sub_82254150), padInfoRelease(pad) (sub_82254400), padManagerPush(pad, name)
// (sub_82254690) and padManagerPop(pad) (sub_82254720). (As in the other pending headers.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// A pad info's own player setter (the function its +0x108 holds), called with the user.
void padInfoSetPlayer(padInfo_s* pad, uint32_t user);

// The pad hardware's rumble pause (0x82C4E5A0 +152), set as a save starts. Written inline.
uint32_t* padHardwareGetRumblePaused();

}  // namespace detip::native::pad

namespace detip::native::pinataactor {

// pinataactorNetSyncSendFlagToHost(avatar, flag) (sub_8250FDF8): a client tells the host one of an actor's flags.
void pinataactorNetSyncSendFlagToHost(avatar::avatarInst_s* avatar, uint32_t flag);

}  // namespace detip::native::pinataactor

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the tag's localised name. (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatascript {

struct pinatascriptPlayerStatInst_s;

// pinatascriptPlayerStatInstGetStat(stats, stat) (sub_8252A020). (As in the other pending headers.)
uint32_t pinatascriptPlayerStatInstGetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat);

}  // namespace detip::native::pinatascript

namespace detip::native::serialise {

// The serialise manager's word at `offset` (0x82C54BF8: +0 running, +4, +8 and +12 the save asked for, +148), read and
// written inline as a save starts.
int32_t* serialiseManagerWord(uint32_t offset);

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;

// statsActorMovementGetAnimAid0(stats, aid) (sub_8254AB50). (As in the other pending headers, which declare it void.)
int32_t statsActorMovementGetAnimAid0(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiStarMenu_s;
struct uiXuiGamerTag_s;
struct uiXuiSpeechBubble_s;
struct uiXuiButton_s;
struct uiLocTextArgList_s;

// What ui_game.h declares (native in ui_game.cpp; it can not be included here: ui_game_pending.h, which it brings,
// declares statsActorMovementGetAnimAid0 void where stage 1 returns whether an animation was found).
using uiCutsceneDoneFunc = void (*)(void* context);
using uiGamePipClosedFunc = void (*)(void* context);
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);
int32_t uiGameAlertCheckViewed(uint32_t alert);
void uiGameAvatarRefreshDisplay(avatar::avatarInst_s* avatar);
int32_t uiGameAvatarRenameStart(avatar::avatarInst_s* avatar);
int32_t uiGameAvatarRenameTick(avatar::avatarInst_s* avatar);
void* uiGameGetIngameAllsObj();
uint32_t uiGameViewHouseInterior(uint32_t house, uint32_t user);
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);
uint32_t uiGameShowCutsceneRemoteCamera(app::appScene_s* scene, void* owner, const uint8_t* cutscene, const char* cue, float volume, uint32_t canLeave, uiCutsceneDoneFunc done, void* context, uint32_t binoculars, uint32_t unused, const char16_t* text, uint32_t closes, int32_t castTag, uint32_t tagKind);
uint32_t uiGameShowMateRemoteCamera(void* owner, avatar::avatarInst_s* mateA, avatar::avatarInst_s* mateB, int32_t tag, uint32_t canLeave, uint32_t unused8, uint32_t unused9, uint32_t closes, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone);
uint32_t uiGameShowPipEx(void* owner, uint32_t speaker, uint32_t keepOpen, uint32_t cancelOpen, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closed, void* context, uint32_t switchToJournal, uint32_t keepActions, uint32_t extraActions, uint32_t user, uint32_t cutscene);
void uiGameShowCredits(uint32_t user);
void uiGameCloseCredits();

// The ui game's words the menu reads and writes inline: the front end's rebuild asked for by the garden (0x83DC25DC) and
// the ability the crate menu holds back (0x83DC35C4).
int32_t* uiGameGetFrontendRebuild();
int32_t* uiGameGetCrateHeldAbility();

// XuiClass_Scene_Pinata__GetCurrentPlayer() (sub_825C59E0): the player the ui is for. (As in
// entity_scenecontrol_pinata_show_pending.h.)
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();

// XuiClass_SpeechBubble::GetObjectFromHandle(handle) (sub_826222E0, stage 1 ui_xui_ingame_pip.cpp). (As in
// ui_xui_ingame_experiencebar_pending.h, which names the bubble's struct XuiClass_SpeechBubble_s.)
uiXuiSpeechBubble_s* XuiClass_SpeechBubble__GetObjectFromHandle(uiXuiHandle handle);

// XuiClassPinataGamerTag::_MeEnsureXuiClassPinataGamerTag(handle) (sub_8261B858): native in
// ui_xui_ingame_competition_hud.cpp, declared in ui_xui_ingame_competition.h.
uiXuiGamerTag_s* XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(uiXuiHandle handle);

// XuiPlayTransitionOnScene(scene, transition, a, b) (sub_826B18B0) and XuiElementEnableInput(element, enable)
// (sub_826B3C60): the UI service's.
int32_t uiXuiPlayTransitionOnScene(uiXuiHandle scene, uint32_t transition, uint32_t a, uint32_t b);
int32_t uiXuiElementEnableInput(uiXuiHandle element, uint32_t enable);

// The XUI class whose objects hold a scene's hand over (its static at 0x83E9D2A0, null before it is known), and such an
// object's words: its transition (+40), the menu handing over to a nested scene or a pip (+72) and held by the pause
// scene (+76). Read and written inline.
uiXuiClass_s* uiXuiPauseSceneClass();
uint32_t uiXuiPauseSceneGetTransition(const void* object);
void uiXuiPauseSceneSetWord(void* object, uint32_t offset, uint32_t value);

// A button's parameter word (uiXuiButton_s.unknown_250, its +592) as the pause menu uses it: a heap copy of the leaf's
// description. The native button keeps a word there, too small for a pointer in 64 bit, so the text lives beside it.
Ptr<char16_t>* uiXuiButtonGetDescription(uiXuiButton_s* button);

// StarMenu's front end part (stage 1 ui_xui_frontend_starmenu.cpp, the front end ui's conversion): PanicButton
// (sub_825CB1B8), _MeFrontendRefresh (sub_825CB208), _MeFrontendButtonPressed (sub_825CB710), _MeSetupFrontend
// (sub_825CAC88), _MeFrontendTick (sub_825CAF18), _MeFrontendCleanUpSaveGame (sub_825CB078),
// _MeFrontendMapLeafToSaveGameSlot (sub_825CB648), _MeFrontendProcessBack (sub_825CC5E0), _MeSetupPause
// (sub_825CC6B8), _MeGetFrontendItemEnabled (sub_825CB288), _MeGetFrontendCustomItemText (sub_825CB7A0),
// _MePauseCleanUp (sub_825CC970) and _MeHandleFrontendAction (sub_825CBAF0).
void StarMenu__PanicButton(uiStarMenu_s* self);
void StarMenu___MeFrontendRefresh(uiStarMenu_s* self, uint32_t focus);
void StarMenu___MeFrontendButtonPressed(uiStarMenu_s* self);
void StarMenu___MeSetupFrontend(uiStarMenu_s* self, void* control, uint32_t mode, uint32_t title, uint32_t slot, void* list, uint32_t selected);
void StarMenu___MeFrontendTick(uiStarMenu_s* self, float dt);
void StarMenu___MeFrontendCleanUpSaveGame(uiStarMenu_s* self);
uint32_t StarMenu___MeFrontendMapLeafToSaveGameSlot(uiStarMenu_s* self, uint32_t leaf);
uint32_t StarMenu___MeFrontendProcessBack(uiStarMenu_s* self, uint32_t force);
void StarMenu___MeSetupPause(uiStarMenu_s* self, uint32_t mode);
uint32_t StarMenu___MeGetFrontendItemEnabled(uiStarMenu_s* self, uint32_t item, uint32_t leaf);
const char16_t* StarMenu___MeGetFrontendCustomItemText(uiStarMenu_s* self, uint32_t item, const char* locText, const void* record, uint32_t leaf, uint32_t* outShown, int32_t* outPlain);
void StarMenu___MePauseCleanUp(uiStarMenu_s* self);
uint32_t StarMenu___MeHandleFrontendAction(uiStarMenu_s* self, uint32_t item);

// StarMenu::_MeCheckPadSelection(this) (sub_8263B500): not decompiled in stage 1 (the stick and dpad mapped to a leaf,
// by _MeMapPadStickToLeaf); its call is named here.
void StarMenu___MeCheckPadSelection(uiStarMenu_s* self);

}  // namespace detip::native::ui
