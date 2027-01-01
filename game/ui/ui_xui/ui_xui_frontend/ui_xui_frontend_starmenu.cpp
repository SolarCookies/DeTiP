// ui_xui_frontend_starmenu, native: the front end part of StarMenu, the game's star menu (stage 1
// ui_xui_frontend_starmenu.cpp): the front end menu with its save game slots, the pause menu's set up and clean up,
// what the items of both menus show and do, and the quick search helpers the link placed in the same file (SearchQuick's
// status and the result it picks near the player's level).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/app/app.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/fs/fs.h"
#include "game/game_live/game_live_search_result.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/table/table.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "platform/platform_online.h"

namespace detip::native::ui {

namespace {

using entity::scenecontrol::entitySceneControlPinataFrontendInst_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;

// The player stats the menus read and set.
constexpr uint32_t kStatFrontendSeen = 9118;      // the front end's first press (or its wait) happened
constexpr uint32_t kStatPlayed = 9135;            // the player has played a garden
constexpr uint32_t kStatPlayedJustForFun = 9177;  // the same in the just for fun garden

constexpr float kFrontendSeenTime = 10.0f;  // 0x8210A9EC + 8: the seconds the title waits before it counts as seen

// The front end menu's modes (StarMenu.frontendMenu) the part tests: the title, the save games and the save warning.
constexpr uint32_t kMenuTitle = 0;
constexpr int32_t kMenuSaveGames = 6;
constexpr int32_t kMenuSaveWarning = 7;

// The pause menu's modes (StarMenu.frontendMenu of a pause menu): the two main pause menus and the two in game ones.
constexpr int32_t kPauseMain = 9;
constexpr int32_t kPauseInGameA = 10;
constexpr int32_t kPauseInGameB = 11;
constexpr int32_t kPauseMainAlt = 13;

// The save game part's modes (StarMenu.saveMode).
constexpr uint32_t kSaveEnumerateAll = 1;
constexpr uint32_t kSaveAsk = 2;
constexpr uint32_t kSaveChooseDevice = 3;
constexpr uint32_t kSaveEnumerateDevice = 4;
constexpr uint32_t kSaveList = 5;
constexpr uint32_t kSaveShown = 6;
constexpr uint32_t kSaveBack = 7;

// The frontend controller's events the menus send (entitySceneControlPinataFrontendNotify and NotifyEx).
constexpr uint32_t kEventPanic = 3;
constexpr uint32_t kEventBack = 4;
constexpr uint32_t kEventFinished = 6;
constexpr uint32_t kEventNewGame = 7;
constexpr uint32_t kEventLoadSave = 8;
constexpr uint32_t kEventSearchList = 9;
constexpr uint32_t kEventOptionsList = 13;
constexpr uint32_t kEventNameKeyboard = 14;
constexpr uint32_t kEventOptions = 15;
constexpr uint32_t kEventStartGame = 16;
constexpr uint32_t kEventCancelSaveWarning = 20;
constexpr uint32_t kEventClearSaveWarnings = 21;
constexpr uint32_t kEventProfileNotice = 27;
constexpr uint32_t kEventStarMenuShown = 28;
constexpr int32_t kControlModeOptions = 26;  // the controller's mode in which the options are already up

// The scenes the menus open.
constexpr uint32_t kSceneStarMenu = 77;
constexpr uint32_t kSceneSubjectLine = 128;
constexpr uint32_t kSceneHelp = 89;
constexpr uint32_t kSceneControls = 88;

// The xui handle lists the pause menu reads its top scene from (uiXuiHandleManager_s.lists by scene id).
constexpr uint32_t kListMateMiniGame = 74;
constexpr uint32_t kListButtonMenu = 125;
constexpr uint32_t kButtonMenu = 125;  // the button menu uiGameShowButtonMenu shows

constexpr uint32_t kMsgPauseMenu = 242;     // objMsg_e: the pause menu opened
constexpr uint32_t kActionSetMenu = 24;     // the front end menu's action set
constexpr uint32_t kCanDoPauseMenu = 152;   // the can do counter (byte offset) the main pause menus hold
constexpr int32_t kTagOptions = 29;         // the pinata tag whose use keeps the bad profile state when quitting
constexpr uint32_t kObjDefCredits = 155;    // the credits controller's object definition
constexpr uint32_t kLeaveReason = 0x8014060Cu;  // the reason the members leave a session saved and quit
constexpr uint32_t kSessionMembers = 4;
constexpr uint32_t kMemberJoined = 1;
constexpr uint32_t kMemberLeaving = 2;
constexpr uint32_t kQuitCountdown = 3;      // ticks until the menu closes once a save asked to quit is under way
constexpr uint32_t kCharacterLine = 1;      // the character and line that ask about the save games (mode 2)
constexpr uint32_t kLineSaveGames = 138;

// The save game warnings by the reason supportPinataSaveGameCanSaveDataSafely gives (32 byte strings from
// 0x82BA4910); 24, the helpers' hit flag's, is the last. Stage 1 indexes the table without a bound.
constexpr const char* kSaveReasons[] = {
    "",                              // 0
    "InTutorial",                    // 1
    "UserGroupInTransition",         // 2
    "IniDisabled",                   // 3
    "ScenetestsRunning",             // 4
    "LocalCursorBusy",               // 5
    "AnyCursorBusy",                 // 6
    "NoGarden",                      // 7
    "LocalMMGActive",                // 8
    "AnyMMGameActive",               // 9
    "CompetitionActive",             // 10
    "GardenSavingDisabled",          // 11
    "DefaultGardenPositionNotSet",   // 12
    "GardenUnavailableForSave",      // 13
    "LocalPlayerNotInGarden",        // 14
    "CutsceneActive",                // 15
    "MovieActive",                   // 16
    "IAmClient",                     // 17
    "SceneTimerIsZero ",             // 18
    "LocalPlayerInShop",             // 19
    "AnyPlayerInShop",               // 20
    "AnyPlayerPackingStore",         // 21
    "ProfileSavingDisabled",         // 22
    "DefaultProfilePositionNotSet",  // 23
    "SavingDisabled",                // 24
};
constexpr uint32_t kReasonBlocked = 24;

constexpr const char* kLocSection = "starmenu";   // 0x8214CADC
constexpr const char* kLocFirstText = "FirstText";  // 0x8214CAD0

// The menu's items (dbUIMenuItemParam_e) by what they do.
constexpr uint32_t kItemNewGame = 134;
constexpr uint32_t kItemSaveGames = 135;
constexpr uint32_t kItemLive = 136;
constexpr uint32_t kItemNameKeyboard = 137;
constexpr uint32_t kItemSearchList = 138;
constexpr uint32_t kItemNewGameB = 139;
constexpr uint32_t kItemOptionsList = 140;
constexpr uint32_t kItemSaveGamesB = 141;
constexpr uint32_t kItemMenu5 = 142;
constexpr uint32_t kItemOptions = 143;
constexpr uint32_t kItemNewGameC = 144;
constexpr uint32_t kItemSaveGamesC = 145;
constexpr uint32_t kItemSaveSlot = 146;
constexpr uint32_t kItemNextPage = 147;
constexpr uint32_t kItemStartGame = 148;
constexpr uint32_t kItemMenu8 = 149;
constexpr uint32_t kItemInvertYaw = 150;
constexpr uint32_t kItemInvertPitch = 151;
constexpr uint32_t kItemCameraControls = 152;
constexpr uint32_t kItemSave = 153;
constexpr uint32_t kItemSaveFromPause = 154;
constexpr uint32_t kItemSaveAndClose = 155;
constexpr uint32_t kItemSaveAndQuit = 156;
constexpr uint32_t kItemBack = 157;
constexpr uint32_t kItemHelp = 158;
constexpr uint32_t kItemControls = 159;
constexpr uint32_t kItemQuitMenu = 160;
constexpr uint32_t kItemQuit = 161;
constexpr uint32_t kItemEnabled162 = 162;
constexpr uint32_t kItemProfileNotice = 166;
constexpr uint32_t kItemCursorControls = 167;

// The menus the items open (StarMenu__TransToFrontendMenu's menu, the new menu's frontendMenu).
constexpr uint32_t kOpenMenu3 = 3;
constexpr uint32_t kOpenMenu5 = 5;
constexpr uint32_t kOpenSaveGames = 6;
constexpr uint32_t kOpenMenu8 = 8;
constexpr uint32_t kOpenSaveScreenFront = 10;
constexpr uint32_t kOpenSaveScreenPause = 11;
constexpr uint32_t kOpenQuitMenu = 12;

// The save game slots a front end page shows: the first slot shown plus this, by leaf.
constexpr uint32_t kLeafSlots[kStarMenuLeaves] = {7, 0, 1, 6, 2, 5, 4, 3};
constexpr uint32_t kSlotsPerPage = 7;

// The player's options the menus toggle (the player profile's words +8 to +20): the camera's control type, the
// cursor's control type, and whether the camera's pitch and yaw are inverted.
constexpr uint32_t player::profileInst_s::* kOptionCamera = &player::profileInst_s::unknown_08;
constexpr uint32_t player::profileInst_s::* kOptionCursor = &player::profileInst_s::unknown_0C;
constexpr uint32_t player::profileInst_s::* kOptionPitch = &player::profileInst_s::unknown_10;
constexpr uint32_t player::profileInst_s::* kOptionYaw = &player::profileInst_s::unknown_14;

uiXuiScene_s* SceneOf(uiStarMenu_s* self) {
  return &self->scene.scene;
}

// The quick search's random results: a level within range of the guest playing in another's garden.
constexpr uint32_t kGuestLevel = 9999;
constexpr uint32_t kPickBlocks = 10;      // the result list grows ten indices at a time
constexpr uint32_t kPickEnough = 10;      // more gathered than this stops the widening
constexpr uint32_t kPickRangeStep = 5;
constexpr int32_t kPickRangeMax = 200;

// The scene goes back to the scene it nests in, or closes without one; the call's answer. (NavigateBackToScene's third
// argument, 0, has no counterpart in the native call.)
uint32_t BackOrClose(uiXuiScene_s* scene) {
  const uint32_t nested = scene->childScene;
  if (FrontendIsSceneId(nested)) {
    return XuiClass_Scene__NavigateBackToScene(scene, nested);
  }
  return XuiClass_Scene__Close(scene);
}

// The first cursor of the garden the menu's system shows, null without one. Stage 1 adds 2280 to the pinata workspace's
// address and tests the sum, which only fails for a workspace at -2280; natively a scene without a pinata workspace has
// no cursor.
cursor::cursorInst_s* GardenCursorOf(app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 0) : nullptr;
}

cursor::cursorInst_s* GardenCursor(uiStarMenu_s* self) {
  return GardenCursorOf(self->scene.scene.system->scene);
}

// The top id of an xui handle list (its first node's handle), -1 for an empty list.
uint32_t HandleListTop(const uiXuiHandleList_s* list) {
  const ds::dsList_s* stack = list->list;
  if (stack == nullptr || stack->listSize == 0) {
    return kNone;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(stack->base.get())->handle;
}

// The hand over words (+72, +76) of the menu's object of the pause scene class set before a scene opens from the menu.
// Stage 1 casts and looks the object up once for each word.
void SetPanelFlags(uiStarMenu_s* self) {
  constexpr uint32_t kHandOver[] = {72, 76};
  for (const uint32_t word : kHandOver) {
    const uiXuiHandle cast = uiXuiDynamicCast(SceneOf(self)->handle, uiXuiPauseSceneClass());
    if (cast != 0) {
      void* panel = nullptr;
      uiXuiObjectFromHandle(cast, &panel);
      if (panel != nullptr) {
        uiXuiPauseSceneSetWord(panel, word, 1);
      }
    }
  }
}

// The block a scene is made with from the menu: nested in the menu, owned by its owner, for the ui's user.
uiXuiSceneCreateInit_s SceneInitFromMenu(uiStarMenu_s* self, uint32_t rendersToTexture, void* data) {
  uiXuiSceneCreateInit_s init{};
  init.parent = SceneOf(self)->id;
  init.owner = SceneOf(self)->owner;
  init.rendersToTexture = rendersToTexture;
  init.data = data;
  init.user = static_cast<uint8_t>(uiSystemInstGetUserIndex());
  return init;
}

// The pause menu's mode as the opening block's data word (+4): stage 1 stores the mode itself where the other types keep
// a pointer. The native block types the word as a Ptr, so the mode is kept as the pointer's value (64 bit) or its arena
// offset (32 bit); the menu's init reads it back the same way.
Ptr<void> PauseModeAsData(uint32_t mode) {
#if DETIP_NATIVE_POINTER_BITS == 32
  return Ptr<void>::FromOffset(mode);
#else
  return reinterpret_cast<void*>(static_cast<uintptr_t>(mode));
#endif
}

entitySceneControlPinataFrontendInst_s* ControlOf(uiStarMenu_s* self) {
  return self->frontendController;
}

// The save games' enumeration the menu runs (StarMenu.saveJob).
fs::fsGameEnumInst_s* SaveJob(uiStarMenu_s* self) {
  return static_cast<fs::fsGameEnumInst_s*>(self->saveJob.get());
}

// A new enumeration of the save games of a device (0 for any) started for the signed in user. (Stage 1 passes
// fsGameEnumInstInit three more arguments, 1, 4096 and 500, which the native function does not take.)
void StartSaveJob(uiStarMenu_s* self, uint32_t device) {
  Ptr<fs::fsGameEnumInst_s> job = nullptr;
  fs::fsGameEnumInstInit(&job, -1, device);
  self->saveJob = job.get();
}

// The reserved device the save games' enumeration holds (StarMenu.saveFlags). Stage 1 keeps the device's address there;
// the native field is a word, so it keeps the device's index plus one (0 for none) until the field is retyped.
app::appMainFileReservedDevice_s* HeldDevice(const uiStarMenu_s* self) {
  return self->saveFlags != 0 ? &app::appMainFileGetReservedDevices()[self->saveFlags - 1] : nullptr;
}

// A save game slot of the menu's list by its number.
uiStarMenuSaveEntry_s* SaveEntry(uiStarMenu_s* self, uint32_t slot) {
  ds::dsList2_s* list = self->saveList;
  return reinterpret_cast<uiStarMenuSaveEntry_s*>(list->base.get() + slot * list->blockSize);
}

// The player whose played stat enables the garden items: in the just for fun garden the guest (or the local player)
// asked for its own stat, else the tutorial player while the tutorial runs (or the local player).
uint32_t HasPlayed() {
  if (player::playerInstGetJustForFunFlag() != 0) {
    player::playerInst_s* guest = player::playerInstGetTutorialPlayer();
    return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPlayedJustForFun, guest != nullptr ? guest : player::playerInstGetLocalPlayer()) != 0 ? 1u : 0u;
  }
  player::playerInst_s* tutorial = player::playerInstGetTutorialFlag() != 0 ? player::playerInstGetTutorialPlayer() : nullptr;
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPlayed, tutorial != nullptr ? tutorial : player::playerInstGetLocalPlayer()) != 0 ? 1u : 0u;
}

// Whether a save may be made now (supportPinataSaveGameCanSaveDataSafely's four answers and its reason), all 0 with the
// blocked reason while a helper hit holds saving back.
struct SaveCheck_s {
  uint32_t gardenOk = 0;
  uint32_t profileOk = 0;
  uint32_t gardenWait = 0;
  uint32_t profileWait = 0;
  uint32_t reason = kReasonBlocked;
};

SaveCheck_s CheckSave() {
  SaveCheck_s check;
  if (*player::playerGetHelpersTalkingFlags() == 0) {
    check.reason = support::supportPinataSaveGameCanSaveDataSafely(&check.gardenOk, &check.profileOk, &check.gardenWait, &check.profileWait);
  }
  return check;
}

// Whether this box saves as the host: not a client of a session and the happy meter's events not held.
bool SavesAsHost() {
  return live::liveSessionInstIsClient(0) == 0 && entity::entityBodyPinataGetHappyMeterEventsHeld() == 0;
}

// The text of an option item: the record's disabled label while the player's option reads `value`, else none.
const char16_t* OptionText(uint32_t player::profileInst_s::* option, uint32_t value, const char* locText, const uiStarMenuItemRecord_s* record) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr || static_cast<int32_t>(player::playerInstGetProfile(player)->*option) != static_cast<int32_t>(value)) {
    return nullptr;
  }
  return uiLocTextGetText(locText, kLocSection, record->disabledLabel.c_str());
}

// The cursor camera's two defaults made current (its distance and height) and handed to its avatar's pincam body as
// what it wants (the pitch at +1700, the distance at +1696). Stage 1 tests the defaults' addresses against null, which
// never fails.
void ResetCameraToDefaults(cursor::cursorCamera_s* camera) {
  entity::entityBodyPincamInst_s* body = entity::EntityPincamBodyOf(actor::ActorOf(camera->avatar.get())->body);
  const float distance = camera->limits.distanceDefault;
  camera->distance = distance;
  body->wantedPitch = distance;
  const float height = camera->limits.heightDefault;
  camera->height = height;
  body->wantedDistance = height;
}

// The save game list's adapter for the character's answer (gameEventResultFunc): the list reset.
void ResetSaveGamesAnswer(void* context, [[maybe_unused]] uint32_t result) {
  StarMenu___MeFrontendResetSaveGames(static_cast<uiStarMenu_s*>(context));
}

}  // namespace

// StarMenu::_MeFrontendTransToFinished(this): the attract sequence's video ended (its `this` is the sequence, the video
// scene's end callback argument). Once the sequence is idle the front end hears it is done (6) and the sequence goes back
// to its nested scene, or closes without one.
void StarMenu___MeFrontendTransToFinished(uiAttractSequence_s* self) {
  if (self->base.scene.state != 0) {
    return;
  }
  entitySceneControlPinataFrontendInst_s* control = self->control;
  if (control != nullptr) {
    entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(control, kEventFinished);
  }
  FrontendBackOrClose(&self->base.scene);
}
DETIP_NATIVE(sub_825C6AB0, StarMenu___MeFrontendTransToFinished);

// The quick search's stop test (name proposed: StarMenu::_MeSaveSlotMatches)(this, list, count): 1 once the list of
// result indices holds more than ten or exactly count, else 0.
uint32_t StarMenu___MeSaveSlotMatches([[maybe_unused]] uiSearchQuick_s* self, const ds::dsList2_s* list, uint32_t count) {
  const uint32_t gathered = list->listSize;
  if (gathered > kPickEnough) {
    return 1;
  }
  return gathered == count ? 1u : 0u;
}
DETIP_NATIVE(sub_825CAC68, StarMenu___MeSaveSlotMatches);

// StarMenu::PanicButton(this): the front end told (3), and the menu closes unless it is the journal's ring (type 1).
void StarMenu__PanicButton(uiStarMenu_s* self) {
  entitySceneControlPinataFrontendInst_s* control = ControlOf(self);
  if (control != nullptr) {
    entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(control, kEventPanic);
  }
  if (self->type != kStarMenuJournal) {
    XuiClass_Scene__Close(SceneOf(self));
  }
}
DETIP_NATIVE(sub_825CB1B8, StarMenu__PanicButton);

// StarMenu::_MeFrontendRefresh(this, focus): an idle menu rebuilds (and with focus gives its selected leaf the focus);
// a busy one refreshes later.
void StarMenu___MeFrontendRefresh(uiStarMenu_s* self, uint32_t focus) {
  if (SceneOf(self)->state != 0) {
    self->refreshLater = 1;
    return;
  }
  StarMenu___MeRefreshOrBuildMenu(self, nullptr, 0, 0);
  if (focus != 0) {
    StarMenu___MeGiveLeafFocus(self, self->selected, 0, 0);
  }
}
DETIP_NATIVE(sub_825CB208, StarMenu___MeFrontendRefresh);

// StarMenu::_MeFrontendButtonPressed(this): on the title, the current player's first press sets stat 9118 and refreshes
// the menu.
void StarMenu___MeFrontendButtonPressed(uiStarMenu_s* self) {
  if (self->frontendMenu != kMenuTitle) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFrontendSeen, player::playerInstGetCurrentPlayer()) != 0) {
    return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatFrontendSeen, 1);
  StarMenu___MeFrontendRefresh(self, 1);
}
DETIP_NATIVE(sub_825CB710, StarMenu___MeFrontendButtonPressed);

// The save game list reset (name proposed: StarMenu::_MeFrontendResetSaveGames)(this): the character's question gone
// and the device chosen again (save game mode 3). The answer of the question mode 2 asks.
void StarMenu___MeFrontendResetSaveGames(uiStarMenu_s* self) {
  self->unknown_360 = kNone;
  StarMenu___MeFrontendSetSaveGameMode2(self, kSaveChooseDevice);
}
DETIP_NATIVE(sub_825CD110, StarMenu___MeFrontendResetSaveGames);

// SearchQuick::_MeSetStatus(this, status): the search status shown. Searching (1) heads with the status, ends any live
// search, starts a custom one with no parameters and turns the commands 80, 81, 79 and 82 off; done (2) heads with
// success or failure by whether there are results and turns them on (79, search again, only without results; 80,
// select, only with).
void SearchQuick___MeSetStatus(uiSearchQuick_s* self, uint32_t status) {
  self->searching = status;
  if (static_cast<int32_t>(status) == 1) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->pinata, u"status_heading", nullptr);  // 0x8214C8CC
    const uint32_t params[2] = {0, 0};
    live::liveSearchInstEnd();
    game::gameLiveMainBeginCustomSearch(params);
    XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionSelect, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionBack, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionSearchAgain, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionExit, 0);
    return;
  }
  if (static_cast<int32_t>(status) != 2) {
    return;
  }
  const bool found = *live::liveSearchResultsGetCount() != 0;
  XuiClass_Scene_Pinata__SetElementLocTextControl(&self->pinata, &self->statusHeading, found ? "status_heading_success" : "status_heading_failure");  // 0x8214C8EC, 0x8214C904
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionSelect, found ? 1u : 0u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionSearchAgain, found ? 0u : 1u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionBack, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->pinata, kFrontendActionExit, 1);
}
DETIP_NATIVE(sub_825CA8C8, SearchQuick___MeSetStatus);

// The quick search's results near a value (name proposed: SearchQuick::_MeCollectNear)(this, list, unused, value,
// range): the list emptied, then the index of every open result (its +52 clear) whose level (+56) is within range of
// the value pushed onto it (the original inlines the push). Each result is found by walking the list from its first
// node. Stage 1 reads the result of a null node (+8 of 0) for an index past the list's end; natively such an index is
// passed over.
void SearchQuick___MeCollectNear([[maybe_unused]] uiSearchQuick_s* self, ds::dsList2_s* list, [[maybe_unused]] uint32_t unused, uint32_t value, uint32_t range) {
  list->listSize = 0;
  list->top = list->base;
  const uint32_t count = static_cast<uint32_t>(*live::liveSearchResultsGetCount());
  for (uint32_t index = 0; index < count; ++index) {
    live::liveSearchResultsUnit_s* node = live::liveSearchResultsGetFirst();
    for (uint32_t i = 0; node != nullptr && static_cast<int32_t>(i) != static_cast<int32_t>(index); ++i) {
      node = live::liveSearchResultsUnitGetNext(node);
    }
    if (node == nullptr) {
      continue;
    }
    const live::liveSearchResult_s* result = live::liveSearchResultsUnitGetResult(node);
    if (live::liveSearchResultGetJoinKind(result) != 0) {
      continue;
    }
    int32_t distance = static_cast<int32_t>(value - live::liveSearchResultGetLevel(result));
    if (distance < 0) {
      distance = -distance;
    }
    if (distance > static_cast<int32_t>(range)) {
      continue;
    }
    if (list->top == list->max) {
      ds::meRealloc(list, list->allocSize);
    }
    uint8_t* top = list->top;
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = top + list->blockSize;
    *reinterpret_cast<uint32_t*>(top) = index;
  }
}
DETIP_NATIVE(sub_825CAB80, SearchQuick___MeCollectNear);

// StarMenu::_MeSetupFrontend(this, control, mode, title, slot, list, selected): the front end menu set up: its frontend
// controller and mode, whether it has a scene to go back to, its action set, its top and bottom texts shown and the
// bottom left text hidden, its state cleared, the tree built, the saved leaf (6) focused for the modes that remember it
// once the player has played (stat 9177 in the just for fun garden, else 9135), the save games set up and the screen
// blurred when there is nothing to go back to.
void StarMenu___MeSetupFrontend(uiStarMenu_s* self, void* control, uint32_t mode, uint32_t title, uint32_t slot, void* list, uint32_t selected) {
  constexpr uint32_t kLeafSaved = 6;
  self->frontendController = static_cast<entitySceneControlPinataFrontendInst_s*>(control);
  self->frontendMenu = mode;
  self->noNested = SceneOf(self)->childScene == kNone ? 1 : 0;
  // Stage 1 passes _MeSetActions two more arguments, 1 and 0, which the native function does not take.
  XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionSetMenu);
  self->hasTopText = 1;
  uiXuiElementSetShow(self->topControl, 1);
  uiXuiElementSetShow(self->bottomControl, 1);
  uiXuiElementSetShow(self->topText, 1);
  uiXuiElementSetShow(self->bottomBubble->impl.handle, 1);
  self->showsHtmlText = 0;
  uiXuiElementSetShow(self->bottomLeftControl, 0);
  uiXuiElementSetShow(self->bottomLeftText, static_cast<uint32_t>(self->showsHtmlText));
  self->signedIn = 0;
  self->signedUser = 0;
  self->goBack = 0;
  self->refreshLater = 0;
  self->unknown_360 = kNone;
  self->autoSaveCountdown = 0;
  self->guideOnClose = 1;
  StarMenu___MeRefreshOrBuildMenu(self, nullptr, 0, 1);
  const int32_t current = static_cast<int32_t>(self->frontendMenu);
  if (current > 0 && (current <= 2 || current == 4)) {
    const uint32_t stat = player::playerInstGetJustForFunFlag() != 0 ? kStatPlayedJustForFun : kStatPlayed;
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
      StarMenu___MeGiveLeafFocus(self, kLeafSaved, 0, 0);
    }
  }
  StarMenu___MeFrontendInitSaveGame2(self, title, slot, static_cast<ds::dsList2_s*>(list), selected);
  if (self->noNested != 0) {
    StarMenu___MeSetScreenBlurred(self, 1, 0);
  }
}
DETIP_NATIVE(sub_825CAC88, StarMenu___MeSetupFrontend);

// StarMenu::_MeFrontendInitSaveGame2(this, title, firstSlot, list, selected): the save game part reset: without a
// profile that can save, an empty list shown (mode 6); with a list handed over (its count its block count; the menu
// does not free it) that list shown; else no list, and on the save games page the device chosen first (mode 1).
void StarMenu___MeFrontendInitSaveGame2(uiStarMenu_s* self, uint32_t title, uint32_t firstSlot, ds::dsList2_s* list, uint32_t selected) {
  const int32_t available = game::gameProfileIsAvailableForSave();
  self->backTarget = title;
  self->saveJob = nullptr;
  if (available == 0) {
    self->saveSelected = 0;
    self->saveList = nullptr;
    self->saveMode = kSaveShown;
    self->saveListOwned = 0;
    self->saveCount = 0;
    self->saveFirstSlot = kNone;
    self->saveFlags = 0;
    StarMenu___MeFrontendRefresh(self, 1);
    return;
  }
  self->saveSelected = selected;
  if (list != nullptr) {
    self->saveList = list;
    self->saveMode = kSaveShown;
    self->saveListOwned = 1;
    self->saveCount = list->listSize;
    self->saveFirstSlot = firstSlot;
    self->saveFlags = 0;
    StarMenu___MeFrontendRefresh(self, 1);
    return;
  }
  self->saveMode = 0;
  self->saveList = nullptr;
  self->saveListOwned = 0;
  self->saveCount = 0;
  self->saveFirstSlot = kNone;
  self->saveFlags = 0;
  if (static_cast<int32_t>(self->frontendMenu) == kMenuSaveGames) {
    StarMenu___MeFrontendSetSaveGameMode2(self, kSaveEnumerateAll);
  }
}
DETIP_NATIVE(sub_825CAE28, StarMenu___MeFrontendInitSaveGame2);

// StarMenu::_MeFrontendTick(this, dt): the save games ticked on their page (6); on the title (0) the first press timer
// runs until it sets stat 9118 (after 10 seconds), and the menu rebuilds (or refreshes later while busy) when the sign
// in state or the user's online state changed since it was built.
void StarMenu___MeFrontendTick(uiStarMenu_s* self, float dt) {
  if (static_cast<int32_t>(self->frontendMenu) == kMenuSaveGames) {
    StarMenu___MeFrontendTickSaveGames2(self);
  }
  if (self->frontendMenu != kMenuTitle) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFrontendSeen, player::playerInstGetCurrentPlayer()) == 0) {
    const float seen = self->seenTime + dt;
    self->seenTime = seen;
    if (!(seen < kFrontendSeenTime)) {
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatFrontendSeen, 1);
      StarMenu___MeFrontendRefresh(self, 1);
      return;
    }
  }
  const uint32_t user = uiSystemInstGetUserIndex();
  int32_t signedIn = 0;
  if (platform::online::GetSignInState(user) != platform::online::SignInState::kNotSignedIn) {
    signedIn = live::liveSystemLinkGetMode() == 2 ? 1 : 0;
  }
  if (signedIn == static_cast<int32_t>(self->signedIn) && static_cast<int32_t>(support::IsUserOnlineReady(user)) == static_cast<int32_t>(self->signedUser)) {
    return;
  }
  if (SceneOf(self)->state != 0) {
    self->refreshLater = 1;
    return;
  }
  StarMenu___MeRefreshOrBuildMenu(self, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825CAF18, StarMenu___MeFrontendTick);

// StarMenu::_MeFrontendCleanUpSaveGame(this): the save game part let go: a list the menu made itself is freed (each
// slot's thumbnail let go, its use count lowered and its free flag set when none is left, and its texture marked to
// free), the enumeration released, the character's question (+864) closed and destroyed and the reserved device let
// go. Stage 1 also passes over a list or enumeration at -1, which no native pointer is.
void StarMenu___MeFrontendCleanUpSaveGame(uiStarMenu_s* self) {
  ds::dsList2_s* list = self->saveList;
  if (self->saveListOwned == 0 && list != nullptr) {
    uint8_t* top = list->top;
    for (uint8_t* block = list->base; block < top; block += sizeof(uiStarMenuSaveEntry_s)) {
      uiStarMenuSaveEntry_s* entry = reinterpret_cast<uiStarMenuSaveEntry_s*>(block);
      uiStarMenuSaveThumbnail_s* thumbnail = entry->thumbnail;
      if (thumbnail != nullptr) {
        uint32_t* uses = uiStarMenuSaveThumbnailGetUseCount(thumbnail);
        --*uses;
        if (*uses == 0) {
          *uiStarMenuSaveThumbnailGetFreeFlag(thumbnail) = 1;
        }
        entry->thumbnail = nullptr;
      }
      uiStarMenuSaveTexture_s* texture = entry->texture;
      if (texture != nullptr) {
        *uiStarMenuSaveTextureGetFreeFlag(texture) = 1;
        entry->texture = nullptr;
      }
    }
    ds::dsList2_s* owned = self->saveList;
    ds::dsList2Destruct(owned);
    gl::glMemFree(owned);
    self->saveList = nullptr;
    self->saveCount = 0;
  }
  fs::fsGameEnumInst_s* job = SaveJob(self);
  if (job != nullptr) {
    fs::fsGameEnumInstRelease(job);
    self->saveJob = nullptr;
  }
  if (self->unknown_360 != kNone) {
    uiXuiScene_s* question = XuiSystem_c__GetInstance(uiSystemInstGetXuiSystem()->handleManager, self->unknown_360);
    XuiClass_Scene___MeCloseFromHandle(question);
    const uiXuiHandle object = uiXuiHandleManagerGetObj(question->system->handleManager, question->id);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiDestroyObject(object);
    }
    self->unknown_360 = kNone;
  }
  app::appMainFileReservedDevice_s* device = HeldDevice(self);
  if (device != nullptr) {
    app::appMainFileReservedDeviceClear(device);
    self->saveFlags = 0;
  }
}
DETIP_NATIVE(sub_825CB078, StarMenu___MeFrontendCleanUpSaveGame);

// StarMenu::_MeFrontendMapLeafToSaveGameSlot(this, leaf): the save game slot a leaf shows, from the first slot shown
// (the leaves round the ring in the order of kLeafSlots; a leaf past 7 shows the first slot).
uint32_t StarMenu___MeFrontendMapLeafToSaveGameSlot(uiStarMenu_s* self, uint32_t leaf) {
  return self->saveFirstSlot + (leaf < kStarMenuLeaves ? kLeafSlots[leaf] : 0u);
}
DETIP_NATIVE(sub_825CB648, StarMenu___MeFrontendMapLeafToSaveGameSlot);

// StarMenu::_MeFrontendProcessBack(this, force): the front end's back press: the first press counted, then (forced, or
// with nothing to go back to) the controller told (4); on the save warning (7) the controller shows its cancel save
// popup (20, which ends here) when no saved game is being loaded and a profile can save, else clears its save warnings
// (21); otherwise the controller keeps the nested scene (28), or none (-1) when told. Returns whether the popup took the
// press.
uint32_t StarMenu___MeFrontendProcessBack(uiStarMenu_s* self, uint32_t force) {
  StarMenu___MeFrontendButtonPressed(self);
  uint32_t handled = 0;
  bool notify = force != 0;
  if (!notify) {
    notify = self->noNested != 0;
    if (static_cast<int32_t>(self->frontendMenu) == kMenuSaveWarning) {
      entitySceneControlPinataFrontendInst_s* control = ControlOf(self);
      if (control->loadSaved == 0 && game::gameProfileIsAvailableForSave() != 0) {
        entity::scenecontrol::entitySceneControlPinataFrontendNotify(control, SceneOf(self)->id, kEventCancelSaveWarning);
        handled = 1;
      } else {
        entity::scenecontrol::entitySceneControlPinataFrontendNotify(control, SceneOf(self)->id, kEventClearSaveWarnings);
      }
    }
  }
  if (notify) {
    entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(ControlOf(self), kEventBack);
  }
  if (handled == 0) {
    entity::scenecontrol::entitySceneControlPinataFrontendNotify(ControlOf(self), notify ? kNone : SceneOf(self)->childScene, kEventStarMenuShown);
  }
  return handled;
}
DETIP_NATIVE(sub_825CC5E0, StarMenu___MeFrontendProcessBack);

// StarMenu::_MeFrontendTickSaveGames2(this): the save game steps followed: the device's enumeration done (4) lists its
// save games (5); the device chooser (3), once closed, enumerates the device chosen (4) or goes back (7); the
// enumeration of every device done (1) shows an empty list without save games (6), enumerates the one device when they
// are all on it (kept as the chosen device; 4), else asks about them (2).
void StarMenu___MeFrontendTickSaveGames2(uiStarMenu_s* self) {
  switch (self->saveMode) {
    case kSaveEnumerateDevice:
      fs::fsGameEnumInstTick(SaveJob(self));
      if (SaveJob(self)->pending == 0) {
        StarMenu___MeFrontendSetSaveGameMode2(self, kSaveList);
      }
      return;
    case kSaveChooseDevice: {
      fs::fsGameDeviceWorkspace_s* chosen = fs::fsGameDeviceGetWorkspace();
      if (chosen->deviceChanged != 0) {
        return;
      }
      StarMenu___MeFrontendSetSaveGameMode2(self, fs::fsGameDeviceIsValidDeviceId(&chosen->deviceId) != 0 ? kSaveEnumerateDevice : kSaveBack);
      return;
    }
    case kSaveEnumerateAll: {
      fs::fsGameEnumInstTick(SaveJob(self));
      fs::fsGameEnumInst_s* job = SaveJob(self);
      if (job->pending != 0) {
        return;
      }
      const uint32_t count = job->itemCount;
      if (count == 0) {
        StarMenu___MeFrontendSetSaveGameMode2(self, kSaveShown);
        return;
      }
      const platform::ContentData_s* contents = static_cast<const platform::ContentData_s*>(job->buffer.get());
      const uint32_t first = contents[0].deviceId;
      for (uint32_t i = 1; i < count; ++i) {
        if (contents[i].deviceId != first) {
          StarMenu___MeFrontendSetSaveGameMode2(self, kSaveAsk);
          return;
        }
      }
      fs::fsGameDeviceGetWorkspace()->deviceId = first;
      StarMenu___MeFrontendSetSaveGameMode2(self, kSaveEnumerateDevice);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_825CD120, StarMenu___MeFrontendTickSaveGames2);

// StarMenu::_MeAddSubjectLineWarning(this, text): a warning put first on the menu's subject line (its nested scene,
// +860), the queue emptied first: the menu's static text as its key, label "text" and the text as its tag, shown for
// the subject line's delay; a subject line waiting (state 5, sub state 1) ticks at once.
void StarMenu___MeAddSubjectLineWarning(uiStarMenu_s* self, const char* text) {
  char key[160] = {};
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->scene, key);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(SceneOf(self)->system->handleManager, self->unknown_35C);
  IngameAlertSubjectLine_s* line = reinterpret_cast<IngameAlertSubjectLine_s*>(entity::scenecontrol::CreditsBorder__MeEnsureCreditsBorder(object));
  IngameAlertSubjectLine__ClearQueue(line);
  IngameAlertSubject_s* subject = static_cast<IngameAlertSubject_s*>(ds::dsList2InsertAt(&line->queue, 0));
  line->timer = uiGetSubjectLineDelays()[1];
  libcmt::strncpy_s(subject->key, kSubjectKeySize, key, kSubjectKeySize - 1);
  subject->args = nullptr;
  subject->award = nullptr;
  libcmt::strncpy_s(subject->label, kSubjectNameSize, "text", kSubjectNameSize - 1);  // 0x8210B468
  libcmt::strncpy_s(subject->tag, kSubjectNameSize, text, kSubjectNameSize - 1);
  if (line->base.scene.state == 5 && line->subState == 1) {
    line->base.scene.vtable->onTick(&line->base.scene, app::appGetDeltaTick());
  }
}
DETIP_NATIVE(sub_825CD650, StarMenu___MeAddSubjectLineWarning);

// SearchQuick::_MePickResult (name proposed)(this): a random open quick search result near the player's level (the
// guest playing in another's garden counts as 9999): the results within 5, then 10 and so on to 200 are gathered until
// there are more than ten or all of them, and one is picked with the thread's random seed. Returns its index, or -1
// without results.
int32_t SearchQuick___MePickResult(uiSearchQuick_s* self) {
  int32_t picked = -1;
  const uint32_t count = static_cast<uint32_t>(*live::liveSearchResultsGetCount());
  if (count == 0) {
    return picked;
  }
  const int32_t tutorial = player::playerInstGetTutorialFlag();
  player::playerInst_s* guest = player::playerInstGetTutorialPlayer();
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  player::playerInst_s* player = ((tutorial != 0 || justForFun != 0) && guest != nullptr) ? guest : player::playerInstGetLocalPlayer();
  const uint32_t level = (justForFun != 0 && guest == player) ? kGuestLevel : player->level;
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(uint32_t)), static_cast<int32_t>(kPickBlocks), 0);
  for (uint32_t range = kPickRangeStep; static_cast<int32_t>(range) <= kPickRangeMax; range += kPickRangeStep) {
    if (StarMenu___MeSaveSlotMatches(self, list, count) != 0) {
      break;
    }
    SearchQuick___MeCollectNear(self, list, 0, level, range);
  }
  const int32_t gathered = static_cast<int32_t>(list->listSize);
  if (gathered > 0) {
    const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
    const int32_t index = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * static_cast<float>(gathered)));
    picked = *reinterpret_cast<const int32_t*>(list->base.get() + index * static_cast<int32_t>(list->blockSize));
  }
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
  return picked;
}
DETIP_NATIVE(sub_825CA9F0, SearchQuick___MePickResult);

// StarMenu::TransToFrontendMenu(this, menu): the star menu scene (77) opened from this one with a block of this menu's
// type: in the front end (4) the controller, the menu and the scene to come back to (the save title, or this menu when
// it opens the save games from another page), and for the save games (6) this menu's list of slots (its first slot
// shown, from 7) and the device chosen; in the pause menu (5) the menu as the mode. The hand over words set, a signpost
// shown the scene's texture when the menu draws into one, the new scene navigated to and the controller told (28).
// Returns the controller's answer, 0 without a controller.
uint32_t StarMenu__TransToFrontendMenu(uiStarMenu_s* self, uint32_t menu) {
  uiStarMenuInit_s params{};
  params.talking = 0;
  const int32_t type = self->type;
  params.type = type;
  if (type == kStarMenuFrontend) {
    ds::dsList2_s* list = self->saveList;
    params.mode = menu;
    params.data = ControlOf(self);
    bool saveGames = false;
    if (list != nullptr && static_cast<int32_t>(menu) == kOpenSaveGames) {
      const int32_t firstSlot = static_cast<int32_t>(self->saveFirstSlot);
      params.slot = firstSlot < 0 ? 0u : static_cast<uint32_t>(firstSlot + static_cast<int32_t>(kSlotsPerPage));
      params.list = list;
      params.selection = self->saveSelected;
      saveGames = true;
    } else {
      params.list = nullptr;
      params.selection = 0;
      params.slot = kNone;
      saveGames = static_cast<int32_t>(menu) == kOpenSaveGames;
    }
    uint32_t back = self->backTarget;
    if (saveGames && static_cast<int32_t>(self->frontendMenu) != kMenuSaveGames) {
      back = SceneOf(self)->id;
    }
    params.title = back;
  } else if (type == kStarMenuPause) {
    params.data = PauseModeAsData(menu);
  }
  uiXuiSceneCreateInit_s init = SceneInitFromMenu(self, SceneOf(self)->rendersToTexture, &params);
  uiXuiHandle created = 0;
  const uint32_t scene = XuiSystem_c__CreateScene(SceneOf(self)->system, kSceneStarMenu, &created, &init, 1, 1);
  SetPanelFlags(self);
  if (SceneOf(self)->rendersToTexture != 0) {
    uiXuiScene_s* instance = XuiSystem_c__GetInstance(SceneOf(self)->system->handleManager, scene);
    // The menu's owner is the signpost it stands on.
    entity::entityAvatarPinataSignpostShowTexture(reinterpret_cast<avatar::avatarInst_s*>(SceneOf(self)->owner.get()), instance->dbTexture.get());
  }
  XuiClass_Scene__NavigateToScene(SceneOf(self), scene);
  entitySceneControlPinataFrontendInst_s* control = ControlOf(self);
  if (control == nullptr) {
    return 0;
  }
  return static_cast<uint32_t>(entity::scenecontrol::entitySceneControlPinataFrontendNotify(control, scene, kEventStarMenuShown));
}
DETIP_NATIVE(sub_825CC408, StarMenu__TransToFrontendMenu);

// StarMenu::_MeSetupPause(this, mode): the pause menu set up for its mode: "paused" shown while the game is pausing; the
// main pause menus (9, 13) clear the pause menu's flags, take their can do hold, tell the ui system (242), blur the
// screen, put the xui system's +116 word aside and show the button menu (125) unless the button menu's top scene is
// shown; those and the in game menus (10, 11) nest their subject line (scene 128, not busy). Then the menu's texts
// shown, the tree built and the garden's cursor hijacked (or held once more).
void StarMenu___MeSetupPause(uiStarMenu_s* self, uint32_t mode) {
  self->frontendMenu = mode;
  if (scene::sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(SceneOf(self)->system->scene) != 0) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"pausedText", nullptr);  // 0x8214CB34
  }
  const int32_t menu = static_cast<int32_t>(self->frontendMenu);
  if (menu == kPauseMain || menu == kPauseMainAlt) {
    uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
    uiPauseMenuFlags_s* flags = uiGameGetPauseMenuFlags();
    flags->optionsChanged = 0;
    flags->openLoadingBorder = 0;
    flags->quitAfterSave = 0;
    const int32_t set = sets->currentSet;
    if (set == 0 || set == 1) {
      uiGameCanDoSet_s& counts = sets->sets[set];
      counts.counts[kCanDoPauseMenu / sizeof(int32_t)] += 1;
      counts.holdCount += 1;
    }
    obj::objMsg_s msg{};
    obj::objMsgInit(&msg, kMsgPauseMenu);
    uiSystemMessageHandler(&msg);
    StarMenu___MeSetScreenBlurred(self, 1, 1);
    uiXuiSystem_s* system = SceneOf(self)->system;
    self->unknown_34C = system->unknown_74;
    system->unknown_74 = 0;
    bool topShown = false;
    uiXuiSystem_s* xui = uiSystemInstGetXuiSystem();
    if (xui != nullptr) {
      uiXuiHandleManager_s* manager = xui->handleManager;
      const uiXuiHandleList_s* scenes = manager->lists[kListButtonMenu];
      if (scenes != nullptr) {
        const uint32_t top = HandleListTop(scenes);
        if (static_cast<int32_t>(top) != -1) {
          uiXuiScene_s* instance = XuiSystem_c__GetInstance(manager, top);
          topShown = uiXuiElementIsShown(instance->handle) != 0;
        }
      }
    }
    if (topShown) {
      self->unknown_368 = 0;
    } else {
      self->unknown_368 = 1;
      // Stage 1 passes uiGameShowButtonMenu a third argument, 1, which the native function does not take.
      uiGameShowButtonMenu(kButtonMenu, 1);
    }
  }
  const int32_t now = static_cast<int32_t>(self->frontendMenu);
  if (now == kPauseMain || now == kPauseMainAlt || now == kPauseInGameB || now == kPauseInGameA) {
    XuiClass_Scene___MeNestScene(SceneOf(self), u"scene_subjectline", kSceneSubjectLine, 1, &self->unknown_35C, uiSystemInstGetUserIndex(), SceneOf(self)->owner, nullptr);  // 0x8214CB4C
    const uiXuiHandle object = uiXuiHandleManagerGetObj(SceneOf(self)->system->handleManager, self->unknown_35C);
    IngameAlertSubjectLine_s* line = reinterpret_cast<IngameAlertSubjectLine_s*>(entity::scenecontrol::CreditsBorder__MeEnsureCreditsBorder(object));
    line->base.scene.desc.busy = 0;
  }
  self->hasTopText = 1;
  uiXuiElementSetShow(self->topControl, 1);
  uiXuiElementSetShow(self->bottomControl, 1);
  uiXuiElementSetShow(self->topText, 1);
  uiXuiElementSetShow(self->bottomBubble->impl.handle, 1);
  uiXuiElementSetShow(self->bottomText, 1);
  self->showsHtmlText = 0;
  uiXuiElementSetShow(self->bottomLeftControl, 0);
  uiXuiElementSetShow(self->bottomLeftText, 0);
  SceneOf(self)->desc.busy = 0;
  StarMenu___MeRefreshOrBuildMenu(self, nullptr, 0, 1);
  cursor::cursorInst_s* cursor = GardenCursor(self);
  if (cursor == nullptr) {
    return;
  }
  const uint32_t holds = cursor->busyCount;
  if (holds == 0) {
    cursor::cursorInstHijack(cursor, 1, 1, 1, 1);
    return;
  }
  cursor->busyCount = holds + 1;
}
DETIP_NATIVE(sub_825CC6B8, StarMenu___MeSetupPause);

// StarMenu::_MeTryToSaveGame(this, a, autoSave, fromPause, outQuit): a save asked for. While a helper hit holds saving
// back the reason is 24, else supportPinataSaveGameCanSaveDataSafely gives it with whether the garden and the profile
// can be saved now or later. A save that cannot be made shows its reason's warning and returns 0.
//
// From the pause menu: as a client or with the happy meter's events held, the profile saved to its default spot (or the
// save screen, 11, opened); as the host the garden and profile must be savable, then the save screen opens, or for a
// quick save the session's other members (joined, not leaving) are taken out, the session closed to joining and its
// timer reset, and the caller asked to quit. From the front end: as a client the profile saved (or the save screen, 10,
// opened); as the host the garden and profile must be savable now, then the save screen opens or both are saved. Returns
// 1 once something was done.
uint32_t StarMenu___MeTryToSaveGame(uiStarMenu_s* self, [[maybe_unused]] uint32_t a, uint32_t autoSave, uint32_t fromPause, uint32_t* outQuit) {
  const SaveCheck_s check = CheckSave();
  const auto warn = [&]() {
    StarMenu___MeAddSubjectLineWarning(self, kSaveReasons[check.reason]);
    return 0u;
  };
  const auto open = [&](uint32_t menu) {
    StarMenu__TransToFrontendMenu(self, menu);
    return 1u;
  };
  const auto saveToDefault = [](uint32_t garden) {
    support::supportPinataSaveGameAutoSaveToDefaultSpot(garden, 1, 0, 0);
    return 1u;
  };
  const bool profileSavable = check.profileOk != 0 || check.profileWait != 0;
  if (fromPause != 0) {
    if (!SavesAsHost()) {
      if (!profileSavable) {
        return warn();
      }
      return autoSave == 0 ? open(kOpenSaveScreenPause) : saveToDefault(0);
    }
    if ((check.gardenOk == 0 && check.gardenWait == 0) || !profileSavable) {
      return warn();
    }
    if (autoSave == 0) {
      return open(kOpenSaveScreenPause);
    }
    live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
    if (session != nullptr) {
      live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
      for (uint32_t key = 0; key < kSessionMembers; ++key) {
        live::liveSessionUser_s* user = live::liveSessionGroupGetUser(members, static_cast<int32_t>(key));
        if (user != nullptr && (*live::liveSessionUserGetFlags(user) & kMemberJoined) != 0 && (*live::liveSessionUserGetFlags(user) & kMemberLeaving) == 0) {
          live::liveSessionGroupRemove(members, key & 0xFF, kLeaveReason);
        }
      }
      *live::liveSessionInstGetOpenForJoining(session) = 0;
      *live::liveSessionInstGetUpdateTimer(session) = 0.0f;
    }
    *outQuit = 1;
    return 1;
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    if (!profileSavable) {
      return warn();
    }
    return autoSave != 0 ? saveToDefault(0) : open(kOpenSaveScreenFront);
  }
  if (check.gardenOk == 0 || check.profileOk == 0) {
    return warn();
  }
  return autoSave == 0 ? open(kOpenSaveScreenFront) : saveToDefault(1);
}
DETIP_NATIVE(sub_825CCE98, StarMenu___MeTryToSaveGame);

// StarMenu::_MeFrontendSetSaveGameMode2(this, mode): the save game part moved to `mode` (nothing when it is there
// already; an enumeration under way, mode 1, is released first):
//
// 1. the save games of every device enumerated;
// 2. the character asks about them (line 138), the list reset (ResetSaveGames) when the question is answered;
// 3. the list let go and, unless the chosen device is still there, the guide's device chooser shown;
// 4. the chosen device reserved (the first free of the file system's eight, else the last) and its save games
//    enumerated;
// 5. the save games found that have a slot listed (their slot, their content and "req%d" of how many came before),
//    sorted by slot, and their count kept; then mode 6;
// 6. each slot's text made from its content's display name, the first slot shown and the menu refreshed;
// 7. the menu goes back to its nested scene, or closes.
void StarMenu___MeFrontendSetSaveGameMode2(uiStarMenu_s* self, uint32_t mode) {
  if (self->saveMode == static_cast<int32_t>(mode)) {
    return;
  }
  for (;;) {
    if (self->saveMode == static_cast<int32_t>(kSaveEnumerateAll)) {
      fs::fsGameEnumInstRelease(SaveJob(self));
      self->saveJob = nullptr;
    }
    self->saveMode = static_cast<int32_t>(mode);
    switch (mode) {
      case kSaveEnumerateAll:
        StartSaveJob(self, 0);
        return;
      case kSaveAsk:
        self->unknown_360 = game::gameEventSendCharacterFromTableEx(kCharacterLine, kLineSaveGames, kNone, 0, nullptr, 0, ResetSaveGamesAnswer, self, nullptr, 0, 0, 1, 1, kNone, 0, kNone);
        return;
      case kSaveChooseDevice:
        StarMenu___MeFrontendCleanUpSaveGame(self);
        if (fs::fsGameDeviceIsValidDeviceId(&self->saveSelected) != 0) {
          return;
        }
        // Stage 1 inlines the device chooser for the ui's user, its interface forced, no bytes asked for.
        fs::fsGameDeviceSelect(-1, 1, 0);
        return;
      case kSaveEnumerateDevice: {
        self->saveSelected = fs::fsGameDeviceGetWorkspace()->deviceId;
        app::appMainFileReservedDevice_s* devices = app::appMainFileGetReservedDevices();
        uint32_t index = 0;
        while (devices[index].set != 0 && index + 1 < static_cast<uint32_t>(app::kReservedDeviceCount)) {
          ++index;
        }
        const uint32_t chosen = fs::fsGameDeviceGetWorkspace()->deviceId;
        devices[index].set = 1;
        devices[index].deviceId = chosen;
        self->saveFlags = index + 1;
        StartSaveJob(self, self->saveSelected);
        self->saveCount = 0;
        return;
      }
      case kSaveList: {
        const uint32_t found = SaveJob(self)->itemCount;
        if (found != 0) {
          auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
          ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(uiStarMenuSaveEntry_s)), static_cast<int32_t>(found), 0);
          self->saveList = list;
          for (uint32_t i = 0; i < found; ++i) {
            const platform::ContentData_s* content = static_cast<const platform::ContentData_s*>(SaveJob(self)->buffer.get()) + i;
            // Stage 1 passes a third argument, 1, which the native function does not take.
            const int32_t slot = support::supportPinataSaveGameGetSaveGameSlot(0, content->fileName);
            if (slot == -1) {
              continue;
            }
            uiStarMenuSaveEntry_s* entry = static_cast<uiStarMenuSaveEntry_s*>(ds::dsList2Insert(self->saveList));
            entry->slot = slot;
            entry->thumbnail = nullptr;
            entry->texture = nullptr;
            libcmt::sprintf_s(entry->name, kStarMenuSaveNameChars, "req%d", self->saveCount);  // 0x8214CB70
            entry->content = *content;
            ++self->saveCount;
          }
          ds::dsList2_s* entries = self->saveList;
          if (entries->top > entries->base) {
            crt::qsort(entries->base, entries->listSize, entries->blockSize, table::meSortList);
          }
          *uiStarMenuGetSaveGameCount() = self->saveCount;
        }
        mode = kSaveShown;
        if (self->saveMode == static_cast<int32_t>(kSaveShown)) {
          return;
        }
        continue;
      }
      case kSaveShown: {
        ds::dsList2_s* entries = self->saveList;
        if (entries != nullptr && entries->top != entries->base) {
          uint8_t* top = entries->top;
          for (uint8_t* block = entries->base; block < top; block += sizeof(uiStarMenuSaveEntry_s)) {
            uiStarMenuSaveEntry_s* entry = reinterpret_cast<uiStarMenuSaveEntry_s*>(block);
            gl::glStringUnicodePrintf(entry->description, kStarMenuSaveDescriptionChars, u"%s", entry->content.displayName);  // 0x8212D438
          }
        }
        self->saveFirstSlot = 0;
        StarMenu___MeFrontendRefresh(self, 1);
        return;
      }
      case kSaveBack:
        BackOrClose(SceneOf(self));
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_825CD248, StarMenu___MeFrontendSetSaveGameMode2);

// StarMenu::_MeGetFrontendItemEnabled (name proposed)(this, item, leaf): whether an item of the front end or pause menu
// is enabled: the plain items always; the garden items once the player has played; Live (136) while the user is online
// ready, its two games (137, 138) while they are and see more than friends' content; a save game slot that exists
// (146) and the next page while there are more (147), both only while the slots are shown; the inverted camera items
// (150, 151) while the option for the menu's kind is off; saving (153) while the profile (and as the host the garden)
// can be saved now, saving from the pause menu (154) while the profile can be saved now or later (and as the host the
// garden too); quitting (160) unless a profile can save outside the tutorial, and then only while the drawn scene is
// not the garden's (thread 4).
uint32_t StarMenu___MeGetFrontendItemEnabled(uiStarMenu_s* self, uint32_t item, uint32_t leaf) {
  constexpr int32_t kThreadGarden = 4;
  switch (item) {
    case kItemNewGame:
    case kItemNewGameB:
    case kItemOptionsList:
    case kItemMenu5:
    case kItemOptions:
    case kItemNewGameC:
    case kItemStartGame:
    case kItemMenu8:
    case kItemCameraControls:
    case kItemSaveAndClose:
    case kItemSaveAndQuit:
    case kItemBack:
    case kItemHelp:
    case kItemControls:
    case kItemQuit:
    case kItemEnabled162:
    case kItemCursorControls:
      return 1;
    case kItemSaveGames:
    case kItemSaveGamesB:
    case kItemSaveGamesC:
      return HasPlayed();
    case kItemLive:
      return support::IsUserOnlineReady(uiSystemInstGetUserIndex());
    case kItemNameKeyboard:
    case kItemSearchList:
      // Stage 1 passes a second argument, 0, which the native function does not take.
      return support::IsUserOnlineAndNotFriendsOnly(uiSystemInstGetUserIndex());
    case kItemSaveSlot:
      if (self->saveMode != kSaveShown) {
        return 0;
      }
      return StarMenu___MeFrontendMapLeafToSaveGameSlot(self, leaf) < self->saveCount ? 1u : 0u;
    case kItemNextPage:
      if (self->saveMode != kSaveShown) {
        return 0;
      }
      return self->saveFirstSlot + kSlotsPerPage < self->saveCount ? 1u : 0u;
    case kItemInvertYaw:
    case kItemInvertPitch: {
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (player == nullptr) {
        return 0;
      }
      const player::profileInst_s* profile = player::playerInstGetProfile(player);
      return (static_cast<int32_t>(self->frontendMenu) == kPauseMainAlt ? profile->*kOptionCursor : profile->*kOptionCamera) == 0 ? 1u : 0u;
    }
    case kItemSave: {
      uint32_t gardenOk = 0;
      uint32_t profileOk = 0;
      if (*player::playerGetHelpersTalkingFlags() == 0) {
        support::supportPinataSaveGameCanSaveDataSafely(&gardenOk, &profileOk, nullptr, nullptr);
      }
      if (live::liveSessionInstIsClient(0) != 0) {
        return profileOk;
      }
      return gardenOk != 0 && profileOk != 0 ? 1u : 0u;
    }
    case kItemSaveFromPause: {
      const SaveCheck_s check = CheckSave();
      if (SavesAsHost() && check.gardenOk == 0 && check.gardenWait == 0) {
        return 0;
      }
      return check.profileOk != 0 || check.profileWait != 0 ? 1u : 0u;
    }
    case kItemQuitMenu:
      if (game::gameProfileIsAvailableForSave() != 0 && player::playerInstGetTutorialFlag() == 0) {
        return 0;
      }
      return app::appSceneIsThreadId(app::appSceneGetReallyActiveScene(), kThreadGarden) ? 0u : 1u;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825CB288, StarMenu___MeGetFrontendItemEnabled);

// StarMenu::_MeGetFrontendCustomItemText (name proposed)(this, item, locText, record, leaf, outShown, outPlain): the text
// an item shows instead of its own. In the front end before the title's first press, "FirstText" (the press timer
// restarted). The Live, name, search list, options list, menu 5 and options items (136 to 138, 140, 142, 143) keep
// their own text untranslated (outPlain); a save game slot shows its number while the slots are shown (outShown); the
// option items show their record's disabled label while the player's option reads so (150 and 151 while the yaw and
// pitch are not inverted; 152 and 167, plain, while the camera's and the cursor's control type is 1). Returns the text,
// or null for the item's own.
const char16_t* StarMenu___MeGetFrontendCustomItemText(uiStarMenu_s* self, uint32_t item, const char* locText, const void* record, uint32_t leaf, uint32_t* outShown, int32_t* outPlain) {
  const auto* items = static_cast<const uiStarMenuItemRecord_s*>(record);
  if (self->type == kStarMenuFrontend && self->frontendMenu == kMenuTitle && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFrontendSeen, player::playerInstGetCurrentPlayer()) == 0) {
    self->seenTime = 0.0f;
    *outPlain = 1;
    return uiLocTextGetText(locText, kLocSection, kLocFirstText);
  }
  switch (item) {
    case kItemLive:
    case kItemNameKeyboard:
    case kItemSearchList:
    case kItemOptionsList:
    case kItemMenu5:
    case kItemOptions:
      *outPlain = 1;
      return nullptr;
    case kItemSaveSlot: {
      if (self->saveMode != kSaveShown) {
        *outShown = 0;
        return nullptr;
      }
      char16_t* text = uiTextBuffer();
      gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", StarMenu___MeFrontendMapLeafToSaveGameSlot(self, leaf) + 1);  // 0x82134290
      *outShown = 1;
      return text;
    }
    case kItemInvertYaw:
      return OptionText(kOptionYaw, 0, locText, items);
    case kItemInvertPitch:
      return OptionText(kOptionPitch, 0, locText, items);
    case kItemCameraControls:
      *outPlain = 1;
      return OptionText(kOptionCamera, 1, locText, items);
    case kItemCursorControls:
      *outPlain = 1;
      return OptionText(kOptionCursor, 1, locText, items);
    default:
      return nullptr;
  }
}
DETIP_NATIVE(sub_825CB7A0, StarMenu___MeGetFrontendCustomItemText);

// StarMenu::_MePauseCleanUp(this): the pause menu taken down. The main pause menus (9, 13) drop their can do hold, a
// menu outside the front end lets go of its screen blur (its hold forever cleared; stage 1 does not test for a blur),
// the xui system's +116 word comes back, the mate mini game on top of its list gets its clock back when the menu stopped
// it, the pause ends, the loading border opens when the game is being quit (the bad profile state cleared first unless
// tag 29 is usable) and the button menu (125) is hidden when the menu showed it. Those and the in game menus (10, 11)
// play their subject line back out. Then the garden's cursor is let go and the eight leaf buttons free their
// descriptions.
void StarMenu___MePauseCleanUp(uiStarMenu_s* self) {
  const int32_t menu = static_cast<int32_t>(self->frontendMenu);
  if (menu == kPauseMain || menu == kPauseMainAlt) {
    uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
    const int32_t set = sets->currentSet;
    if (set == 0 || set == 1) {
      uiGameCanDoSet_s& counts = sets->sets[set];
      int32_t& pause = counts.counts[kCanDoPauseMenu / sizeof(int32_t)];
      if (pause > 0) {
        pause -= 1;
      }
      if (counts.holdCount > 0) {
        counts.holdCount -= 1;
      }
    }
    if (self->type != kStarMenuFrontend) {
      self->blurEffect->holdForever = 0;
      self->blurEffect = nullptr;
    }
    SceneOf(self)->system->unknown_74 = self->unknown_34C;
    uiXuiSystem_s* system = SceneOf(self)->system;
    const uiXuiHandleList_s* scenes = system->handleManager->lists[kListMateMiniGame];
    if (scenes != nullptr) {
      const uint32_t top = HandleListTop(scenes);
      if (static_cast<int32_t>(top) != -1) {
        uiMateMiniGame_s* game = entity::scenecontrol::mateminigame::MateMiniGame__GetObjectFromHandle(uiXuiHandleManagerGetObj(system->handleManager, top));
        if (self->unknown_358 != 0) {
          MateMiniGame__SetClockEnabled(game, 1);
        }
      }
    }
    app::appMainPauseInit();
    if (uiGameGetPauseMenuFlags()->openLoadingBorder != 0) {
      if (support::supportPinataTagIsUsable(kTagOptions) == 0) {
        *uiGameGetBadProfile() = 0;
      }
      uiGameOpenLoadingBorder();
    }
    if (self->unknown_368 != 0) {
      // Stage 1 passes uiGameShowButtonMenu a third argument, 1, which the native function does not take.
      uiGameShowButtonMenu(kButtonMenu, 0);
    }
  }
  const int32_t now = static_cast<int32_t>(self->frontendMenu);
  if (now == kPauseMain || now == kPauseMainAlt || now == kPauseInGameB || now == kPauseInGameA) {
    const uiXuiHandle line = uiXuiHandleManagerGetObj(SceneOf(self)->system->handleManager, self->unknown_35C);
    if (line != 0) {
      uiXuiSceneInterruptTransitions(line);
      uiXuiScenePlayBackFromTransition(line);
    }
    self->unknown_35C = kNone;
  }
  cursor::cursorInst_s* cursor = GardenCursor(self);
  if (cursor != nullptr) {
    cursor::cursorInstEndBusy(cursor, 0);
  }
  // Stage 1 reads each button's object from its frame slot without testing the lookup (a button with no object reuses
  // the last one found); natively a button with no object is passed over.
  for (uint32_t i = 0; i < kStarMenuLeaves; ++i) {
    uiXuiButton_s* button = FrontendButtonObject(self->leafButtons[i]);
    if (button == nullptr) {
      continue;
    }
    Ptr<char16_t>* text = uiXuiButtonGetDescription(button);
    if (*text != nullptr) {
      gl::glMemFree(text->get());
      *text = nullptr;
    }
  }
}
DETIP_NATIVE(sub_825CC970, StarMenu___MePauseCleanUp);

// Native only: the control options of _MeHandleFrontendAction (below), which the PC settings' Controls page runs too
// (game/settings/settings_game_options.cpp). The camera look across or up and down (150, 151) turned over in the current
// player's profile and given to the garden cursor's yaw or pitch input (the pitch's the other way round); the camera or
// cursor controls (152, 167) stepped between 0 and 1 and given to the cursor's controls, a free camera (1) put back to
// its default distance and height. The options are marked changed, so the pause menu's close saves them.
void StarMenuToggleControlOption(app::appScene_s* scene, uint32_t item) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  player::profileInst_s* profile = player::playerInstGetProfile(player);
  cursor::cursorInst_s* cursor = GardenCursorOf(scene);
  if (item == kItemInvertYaw || item == kItemInvertPitch) {
    uint32_t& option = profile->*(item == kItemInvertYaw ? kOptionYaw : kOptionPitch);
    const uint32_t on = option == 0 ? 1u : 0u;
    option = on;
    if (cursor != nullptr) {
      if (item == kItemInvertYaw) {
        cursor->controls->inputs[cursor::kCursorInputYaw].inverted = on;
      } else {
        cursor->controls->inputs[cursor::kCursorInputPitch].inverted = on == 0 ? 1u : 0u;
      }
    }
  } else if (item == kItemCameraControls || item == kItemCursorControls) {
    uint32_t& option = profile->*(item == kItemCameraControls ? kOptionCamera : kOptionCursor);
    if (option < 1) {
      option = 1;
    } else if (option == 1) {
      option = 0;
    }
    const uint32_t type = option;
    if (cursor != nullptr) {
      if (item == kItemCursorControls) {
        cursor::cursorControlsSetType(cursor->controls, (type == 1 ? 1u : 0u) + 2);
      } else {
        cursor::cursorCamera_s* camera = cursor->couch != 0 ? cursor::cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
        if (camera != nullptr) {
          cursor::cursorControlsSetType(cursor->controls, type);
          const int32_t free = type == 1 ? 1 : 0;
          camera->free = free;
          if (free == 1) {
            ResetCameraToDefaults(camera);
          }
        }
      }
    }
  } else {
    return;
  }
  uiGameGetPauseMenuFlags()->optionsChanged = 1;
}

// Native only: a control option's value in the current player's profile (0 or 1), 0 without a player.
uint32_t StarMenuControlOption(uint32_t item) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  const player::profileInst_s* profile = player::playerInstGetProfile(player);
  switch (item) {
    case kItemInvertYaw: return profile->*kOptionYaw;
    case kItemInvertPitch: return profile->*kOptionPitch;
    case kItemCameraControls: return profile->*kOptionCamera;
    case kItemCursorControls: return profile->*kOptionCursor;
    default: return 0;
  }
}

// StarMenu::_MeHandleFrontendAction (name proposed)(this, item): an item of the front end or pause menu chosen (in the
// front end the first press counted first): the frontend controller told what to do (7 a new game, 14 the name's
// keyboard, 9 the search list, 13 the options list, 15 the options unless they are up, 16 the game started, 27 the
// profile notice, 8 with the chosen save game copied to it), a menu opened (6 the save games, 3 Live, 5, 8, 12
// quitting), an option toggled (150 to 152 and 167, the garden
// cursor's controls following), a save tried (153 to 156; 155 closes after saving, 156 quits after saving, or ends the
// credits while the happy meter's events are held), a scene opened (89 help, 88 controls), the menu closed (161 quits)
// or gone back from (157). Returns the answer of the action's last call, 0 where that call answers nothing (stage 1
// passes on its leftover register; the star menu does not read it).
uint32_t StarMenu___MeHandleFrontendAction(uiStarMenu_s* self, uint32_t item) {
  if (self->type == kStarMenuFrontend) {
    StarMenu___MeFrontendButtonPressed(self);
  }
  uint32_t quit = 0;
  const auto notify = [self](uint32_t event) {
    return static_cast<uint32_t>(entity::scenecontrol::entitySceneControlPinataFrontendNotify(ControlOf(self), SceneOf(self)->id, event));
  };
  const auto openMenu = [self](uint32_t menu) {
    return StarMenu__TransToFrontendMenu(self, menu);
  };
  const auto refresh = [self]() {
    StarMenu___MeFrontendRefresh(self, 1);
    return 0u;
  };
  const auto trySave = [self, &quit](uint32_t autoSave, uint32_t fromPause) {
    return StarMenu___MeTryToSaveGame(self, 1, autoSave, fromPause, &quit);
  };
  const auto openScene = [self](uint32_t sceneId) {
    SetPanelFlags(self);
    uiXuiSceneCreateInit_s init = SceneInitFromMenu(self, 0, nullptr);
    uiXuiHandle created = 0;
    const uint32_t scene = XuiSystem_c__CreateScene(SceneOf(self)->system, sceneId, &created, &init, 0, 0);
    return XuiClass_Scene__NavigateToScene(SceneOf(self), scene);
  };
  switch (item) {
    case kItemNewGame:
    case kItemNewGameB:
    case kItemNewGameC:
      return notify(kEventNewGame);
    case kItemSaveGames:
    case kItemSaveGamesB:
    case kItemSaveGamesC:
    case kItemNextPage:
      return openMenu(kOpenSaveGames);
    case kItemLive:
      return openMenu(kOpenMenu3);
    case kItemNameKeyboard:
      return notify(kEventNameKeyboard);
    case kItemSearchList:
      return notify(kEventSearchList);
    case kItemOptionsList:
      return notify(kEventOptionsList);
    case kItemMenu5:
      return openMenu(kOpenMenu5);
    case kItemOptions: {
      entitySceneControlPinataFrontendInst_s* control = ControlOf(self);
      if (control->mode == kControlModeOptions) {
        return 0;
      }
      return static_cast<uint32_t>(entity::scenecontrol::entitySceneControlPinataFrontendNotify(control, SceneOf(self)->id, kEventOptions));
    }
    case kItemSaveSlot: {
      if (self->saveMode != kSaveShown) {
        return 0;
      }
      const uiStarMenuSaveEntry_s* entry = SaveEntry(self, StarMenu___MeFrontendMapLeafToSaveGameSlot(self, self->selected));
      entitySceneControlPinataFrontendInst_s* control = ControlOf(self);
      static_assert(sizeof(control->saveContent) == sizeof(entry->content));
      if (static_cast<const void*>(&control->saveContent) != static_cast<const void*>(&entry->content)) {
        std::memcpy(&control->saveContent, &entry->content, sizeof(control->saveContent));
      }
      control->saveChosen = 1;
      return notify(kEventLoadSave);
    }
    case kItemStartGame:
      return notify(kEventStartGame);
    case kItemMenu8:
      return openMenu(kOpenMenu8);
    case kItemInvertYaw:
    case kItemInvertPitch:
    case kItemCameraControls:
    case kItemCursorControls:
      StarMenuToggleControlOption(self->scene.scene.system->scene, item);
      return refresh();
    case kItemSave:
      return trySave(0, 0);
    case kItemSaveFromPause:
      return trySave(0, 1);
    case kItemSaveAndClose: {
      const uint32_t result = trySave(1, 0);
      if (result == 0) {
        return result;
      }
      return XuiClass_Scene__Close(SceneOf(self));
    }
    case kItemSaveAndQuit: {
      quit = 0;
      if (entity::entityBodyPinataGetHappyMeterEventsHeld() != 0) {
        app::appScene_s* scene = app::appSceneWorkspaceGetCurrentScene();
        // Stage 1 looks the credits up at +236 of a null scene when there is no active one; natively there are none.
        scene::sceneControl_s* found = scene != nullptr ? scene::sceneControlFindControllerFromObjDefId(&scene->control, kObjDefCredits) : nullptr;
        entity::scenecontrol::meEntitySceneControlPinataCreditsFinished(reinterpret_cast<entity::scenecontrol::entitySceneControlPinataCreditsInst_s*>(found), 1, 1);
        return XuiClass_Scene__Close(SceneOf(self));
      }
      if (trySave(1, 1) == 0) {
        return 0;
      }
      const uint32_t hosting = live::liveSessionInstIsHosting(0);
      if (hosting == 0) {
        uiGameGetPauseMenuFlags()->openLoadingBorder = 1;
        return XuiClass_Scene__Close(SceneOf(self));
      }
      uiGameGetPauseMenuFlags()->quitAfterSave = 1;
      if (quit == 0) {
        return XuiClass_Scene__Close(SceneOf(self));
      }
      self->autoSaveCountdown = kQuitCountdown;
      return hosting;
    }
    case kItemBack:
      return BackOrClose(SceneOf(self));
    case kItemHelp:
      return openScene(kSceneHelp);
    case kItemControls:
      return openScene(kSceneControls);
    case kItemQuitMenu:
      return openMenu(kOpenQuitMenu);
    case kItemQuit:
      uiGameGetPauseMenuFlags()->openLoadingBorder = 1;
      return XuiClass_Scene__Close(SceneOf(self));
    case kItemProfileNotice:
      return notify(kEventProfileNotice);
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825CBAF0, StarMenu___MeHandleFrontendAction);

}  // namespace detip::native::ui
