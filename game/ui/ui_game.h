#pragma once

// ui_game, native: the game's ui state (stage 1 game/ui/ui_game.cpp and, in its ui_game folder, ui_game_alert.cpp,
// ui_game_avatar.cpp and ui_game_helper.cpp): the can do counters menus and scenes hold to keep the player from doing
// things and the queries built on them, the lookups of the scenes the xui system keeps open, the openers of the in game
// scenes, the button menu's flashing commands, the game profile's modes, the saved alerts, the avatar displays, renames
// and new resident messages, and the helper intros. The structs are in ui_game_types.h. Functions are named after their
// stage 1 symbols; the accessors marked native only stand for fields the original reads in place.

#include <cstdint>
#include <functional>

#include "game/ui/ui_game_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorInst_s;
}  // namespace detip::native::cursor

namespace detip::native::obj {
struct objInst_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

struct IngameAlert_s;
struct IngameAlertsBar_s;
struct XuiButtonMenuProxy_s;
struct uiLocTextArgList_s;
struct uiXuiClassSpeechBubbleParams_s;

// What a speech bubble's closing calls (support_pinata_actor_pending.h's type) and what a cutscene camera calls when it
// is done (ui_xui_pinata_pending.h's).
using uiSpeechBubbleClosedFunc = uint32_t (*)(uint32_t playerTwo);
using uiCutsceneDoneFunc = void (*)(void* context);

// The can do sets (0x83DC23E8) and the ui hold count (g_uiGameHoldCount, 0x83DC25E0). Native only.
uiGameCanDoSets_s* uiGameCanDoGetSets();
int32_t* uiGameGetHoldCount();

// The words after the hold count, read and written in place by their users (native only; the accessors under other
// namespaces are at the end of this header):
//   0x83DC25E4 the bad profile state, cleared before the loading border opens and set by the front end;
//   0x83DC25EC g_happy_meter_events_frozen_flag, a count: each front end controller adds one while it lives (and the
//              credits and the intro video theirs), so it is nonzero on the title screen. The tutorial and the ambient
//              tune read it as "frozen": the happy meter's events wait, and the tune takes the front end's cue lists;
//   0x83DC25F0 g_happy_meter_events_held_flag, nonzero once the tutorial has released the game it froze.
uint32_t* uiGameGetBadProfile();
int32_t* uiGameGetFrontendCount();
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// The accessors other modules declared for the can do sets (native only): the set in use, a counter of a set by its
// byte offset (several forms), the counters some callers name, and the holds a caller inlines.
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCurrent();
int32_t& uiGameCanDoSetCurrent();
uint32_t uiGameCanDoSetsGetPlayer();
int32_t uiStateGetCurrentIndex();
uint32_t uiStateGetIndex();
uiGameCanDoSet_s* uiGameCanDoGetSet(uint32_t index);
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);
uint32_t* uiGetMiniGameLevel();  // native only
uint32_t* uiGetMiniGameOpen();   // native only
int32_t& uiGameCanDoCount(uint32_t set, uint32_t offset);
int32_t* uiStateGetCounterOf(uint32_t state, uint32_t offset);
uint32_t* uiStateGetWordAt(uint32_t index, uint32_t offset);
int32_t uiStateGetWord(uint32_t offset);
int32_t* uiStateGetCounter(uint32_t offset);
int32_t uiGameCanDoGetMenuCount(int32_t set);
int32_t* uiGameCanDoSetGetMinigameNeeded(uint32_t set);
int32_t* uiGameCanDoSetGetMinigameWanted(uint32_t set);
int32_t* uiGameCanDoSetGetMatings(uint32_t set);
int32_t* uiGameCanDoSetGetHoldCount(uint32_t set);
int32_t* uiGameCanDoSetsGetCount(uint32_t player, uint32_t which);
int32_t& uiGameCanDoSetShopCount(uint32_t set);
int32_t& uiGameCanDoSetShopCountToo(uint32_t set);
void uiGameCanDoHoldCC();

// ui_game: the can do releases.
void uiGameCanDoReleaseForScene28(app::appScene_s* scene);
void uiGameCanDoRelease34();
void uiGameCanDoRelease64();
void uiGameCanDoRelease68();
void uiGameSetDefaultInMenuCanDos();
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);
void uiGameCanDoRelease90();
void uiGameCanDoRelease9C();
void uiGameCanDoReleaseCC();

// ui_game: the queries.
int32_t uiGameIsOnlyHeldForCursor(uint32_t player);
int32_t uiGameIsSceneBusy(cursor::cursorInst_s* cursor);
int32_t uiGameIsAlertBlocked();
uint32_t uiGameGetCanDoMateMiniGame(uint32_t secondPlayer);
void uiGameHold(uint32_t take);
uint32_t uiGameIsHeld();
obj::objInst_s* uiGameGetScene456Instance();
int32_t uiGameIsScene456ForOtherUser();
obj::objInst_s* uiGameGetScene312Instance();
uint32_t uiGameIsScene464Shown(uint32_t flag);
IngameAlertsBar_s* IngameAlertsBar__GetObjectFromHandle(uiXuiHandle handle);
Credits_s* Credits__GetObjectFromHandle(uiXuiHandle handle);
uint32_t uiGameIsCursorHeld(uint32_t player);
uint32_t uiGameCanDoCursorAction(uint32_t player);
int32_t uiGameCanDoButtonMenuAction(uint32_t player);
int32_t uiGameCanDoButtonMenuPress();
uint32_t uiGameCanDoCreateSecondCursor();
uint32_t uiGameCanShowAvatarDisplay();
int32_t uiGameIsFreeForFirstCursor();
int32_t uiGameCanShowBagButton(uint32_t withCounter0);
int32_t uiGameCanShowButtonMenu();
int32_t uiGameCanShowGuideText();
uint32_t uiGameCanShowAlerts();
uint32_t uiGameIsHeldForTopGarden();
void uiGameClearCanDoSet(uint32_t second);
int32_t uiGameShouldShowButtonMenu();

// ui_game: the button menu's flashing commands.
XuiButtonMenuProxy_s* uiGameGetButtonMenuProxy();
void uiGameClearAllButtonFlashes();
void uiGameFlashButton(uint32_t command, uint32_t manuallyClearFlash);
void uiGameFlashButtonStop(uint32_t command);

// ui_game: the in game scenes.
uint32_t uiGameShowSpeechBubble(cursor::cursorInst_s* cursor, const char* text, uint32_t kind, avatar::avatarInst_s* avatar, uiSpeechBubbleClosedFunc closed, void* ui, const uiXuiClassSpeechBubbleParams_s* extra, uint32_t a, uint32_t remember);
void uiGameGotoFrontendEx(uint32_t push);
void uiGameShowButtonMenu(uint32_t list, uint32_t show);
uint32_t uiGameShowCutsceneRemoteCamera(app::appScene_s* scene, void* owner, const uint8_t* cutscene, const char* cue, float volume, uint32_t canLeave, uiCutsceneDoneFunc done, void* context, uint32_t binoculars, uint32_t unused, const char16_t* text, uint32_t closes, int32_t castTag, uint32_t tagKind);
uint32_t uiGameShowMateRemoteCamera(void* owner, avatar::avatarInst_s* mateA, avatar::avatarInst_s* mateB, int32_t tag, uint32_t canLeave, uint32_t unused8, uint32_t unused9, uint32_t closes, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone);
uint32_t uiGameShowFightRemoteCamera(void* owner, avatar::avatarInst_s* fighterA, avatar::avatarInst_s* fighterB);
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);
void uiGamePlayBackScene(uint32_t unused, uint32_t handle);
uint32_t uiGameShowPipEx(void* owner, uint32_t speaker, uint32_t keepOpen, uint32_t cancelOpen, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closed, void* context, uint32_t switchToJournal, uint32_t keepActions, uint32_t extraActions, uint32_t user, uint32_t cutscene);
void uiGameShowCredits(uint32_t user);
void uiGameCloseCredits();
void uiGameSetCreditsSaving(uint32_t on);
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);
void uiGameOpenLoadingBorder();
void* uiGameGetIngameAllsObj();
uint32_t uiGameShowHouseBorder(avatar::avatarInst_s* house, int32_t houseTag, cursor::cursorInst_s* cursor);
uint32_t uiGameViewHouseInterior(uint32_t house, uint32_t user);
void uiGameAddSubjectLineWarning();

// ui_game_alert.
IngameAlert_s* IngameAlert__GetObjectFromHandle(uiXuiHandle handle);
uiGameAlertSaved_s* uiGameAlertSavedInit(uint32_t kind);
uiGameAlertSaved_s* uiGameAlertSavedDupe(const uiGameAlertSaved_s* saved);
int32_t uiGameAlertCheckOpened(uint32_t alert);
int32_t uiGameAlertCheckViewed(uint32_t alert);
void uiGameAlertSavedView(const uiGameAlertSaved_s* saved, void* owner);
// A saved alert's kind and size (native only).
int32_t uiGameAlertSavedGetKind(const uiGameAlertSaved_s* saved);
uint32_t uiGameAlertSavedGetSize(const uiGameAlertSaved_s* saved);
// The tags of the saved alert at `at` of the bytes visited, as visit(offset in the bytes): a fight's two, a first
// sighting's species (native only, for the saves' record of mod tags, docs/native_tags.md 3.9).
void uiGameAlertSavedVisitTags(const uint8_t* bytes, uint32_t at, const std::function<void(uint32_t)>& visit);

// ui_game_avatar.
void uiGameAvatarInit();
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meShowAvatarMeter(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meShowAvatarHitCounter(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meShowAvatarName(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t flags);
void uiGameAvatarRefreshDisplay(avatar::avatarInst_s* avatar);
void uiGameAvatarShowInfo(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t mode);
uint32_t uiGameAvatarNewResidentRemote(live::liveMsg_s* msg, uint32_t offset);
void uiGameAvatarNewVisit(avatar::avatarInst_s* avatar);
uint32_t uiGameAvatarNewVisitRemote(live::liveMsg_s* msg, uint32_t offset);
void uiGameAvatarNewVisitTest(avatar::avatarInst_s* avatar);
uint32_t uiGameAvatarRenameNewResident(avatar::avatarInst_s* avatar);
int32_t uiGameAvatarRenameStart(avatar::avatarInst_s* avatar);
int32_t uiGameAvatarRenameTick(avatar::avatarInst_s* avatar);
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t plain);
uint32_t meUiGameAvatarNewResidentLocal(avatar::avatarInst_s* avatar, uint32_t mode, uint32_t force);
void meUiGameAvatarNewVisitLocal(avatar::avatarInst_s* avatar);
void meCloseAvatarName(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t flags);
void uiGameCanDoTakeForScene0(app::appScene_s* scene);
void uiGameCanDoReleaseForScene0(app::appScene_s* scene);
void uiGameCanDoRelease14();
// The avatar ui workspace (0x83D1E058) and the cheer a rename gives (its parameters' first float). Native only.
uiGameAvatarUi_s* uiGameAvatarGetUi();
float uiGetRenameCheer();

// ui_game_helper.
int32_t uiGameIsHeldOnlyByHelper();
void uiGameCanDoTake(uint32_t set, int32_t* counter);
void uiGameHelperTriggerIntro(int32_t tag);

}  // namespace detip::native::ui

namespace detip::native::game {

// ui_game: the game profile's mode (stage 1 keeps it in ui_game.cpp; other modules declare it in namespace game).
void meGameProfileSetMode(uint32_t mode);

// The ui hold count as the cutscene blends count it (0x83DC25E0), and the frozen count beside it (0x83DC25EC), which the
// intro video takes one off again. Native only.
int32_t* gameCutsceneBlendCount();
int32_t* gameCutsceneBlendCountMirror();

}  // namespace detip::native::game

namespace detip::native::cutscene {

// The ui hold count as the cutscene module reads it (0x83DC25E0): the cutscenes blending in, and the bedroom and mating
// rooms open. Native only.
int32_t cutsceneMainGetBlendCount();
int32_t* cutsceneMainGetRoomCount();

}  // namespace detip::native::cutscene

namespace detip::native::support {

// The frozen count (0x83DC25EC) as the happy meter reads it, and that word and the held flag after it by index (0 or
// 1). Native only.
int32_t supportPinataGetHappyMeterEventsFrozen();
uint32_t* supportPinataHappyMeterGetFrozenCount(uint32_t which);

}  // namespace detip::native::support

namespace detip::native::entity {

// The held flag (0x83DC25F0) as the happy meter's bodies read it. Native only.
int32_t entityBodyPinataGetHappyMeterEventsHeld();

}  // namespace detip::native::entity
