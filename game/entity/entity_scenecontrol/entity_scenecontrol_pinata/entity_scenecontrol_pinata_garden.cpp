// entity_scenecontrol_pinata_garden, native: the pinata garden scene controller. It gives the garden's player stats
// to the player, answers the live session's errors and sign in changes (panicking or warning through the factory and
// the sign in characters), takes removed totem heads and fence posts out of the garden, saves the profile when it is
// safe, leaves the garden once its alerts were seen, and starts the competitions the live messages ask for.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionmanager_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/garden/garden_access.h"
#include "game/generator2/generator2.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_competition.h"
#include "game/traps_manager/traps_manager.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live.h"
#include "game/obj/obj.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_houseborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigameborder_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor_types.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataGardenInst_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kCharacterSignIn = 383;
constexpr uint32_t kCharacterFactory = 173;
constexpr float kSaveTimerStart = 10.0f;        // 0x8210A9F4
constexpr float kGardenTimer = 15.0f;           // 0x82109684
constexpr float kTimerOff = -1.0f;              // 0x820F5ABC
constexpr float kDayHour = 0.99f;               // 0x82161708
constexpr uint32_t kNoSlot = 12;
constexpr int32_t kSceneStateLoading = 20;
constexpr uint32_t kAppSceneUnits = 5;

// The handle manager lists of the ui's scenes the garden looks in (offsets of the handle manager).
constexpr uint32_t kListLobby = 368;
constexpr uint32_t kListGardenTimer = 432;
constexpr uint32_t kListGardenName = 460;
constexpr uint32_t kListHouse = 464;

// The house border's leave ability (its abilities word 82, +328), on while the player may leave the house.
constexpr uint32_t kAbilityLeave = 82;

// The ui scene lists the garden destroys as the player returns to it.
constexpr uint32_t kSceneListA = 89;
constexpr uint32_t kSceneListB = 88;

// The garden's live messages.
constexpr uint32_t kLiveMsgFirst = 423;
constexpr uint32_t kLiveMsgLast = 456;
constexpr int32_t kLiveMsgStartCompetition = 428;
constexpr int32_t kLiveMsgLeaveCompetition = 431;

// The message the ui gets once the garden runs.
constexpr uint32_t kMsgGardenRunning = 340;

int32_t meInstConstruct(Inst* inst, const entitySceneControlPinataGardenParams_s* params, int32_t isSerialising);
uint32_t meLiveMessageHandler(live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset, const live::liveNetworkAddress_s* address, void* context);
void meHandleConnectionLost(Inst* inst);
void meEntitySceneControlPinataGardenPanicButton(Inst* inst, uint32_t reason);
void meStartPendingCompetition(Inst* inst, const entityScenePinataGardenCompetitionData_s* header);
void meReturnPlayerToGarden();

// meGetSize(sizeInfo): an instance and its parameters (232 and 464 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataGardenParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823D5620, meGetSize);

// meInstDestruct(inst): the garden's player stats freed, the pending award cleared and the handler of its live
// messages unregistered.
void meInstDestruct(Inst* inst) {
  ds::dsBitArray_s* const stats = inst->gardenPlayerStats;
  if (stats != nullptr) {
    pinatascript::ModStatsForget(stats);
    gl::glMemFree(stats);
  }
  inst->gardenPlayerStats = nullptr;
  gl::glMemClear1(player::playerAwardsGetPendingAwardRecord(), 0, sizeof(player::playerAwardScript_s));
  if (inst->liveHandler != 0) {
    live::liveMsgsInboxUnregisterHandler(inst->liveHandler);
    inst->liveHandler = 0;
  }
}
DETIP_NATIVE(sub_823D5778, meInstDestruct);

// meGiveGardenToPlayer(inst): the player of the garden (the tutorial player in the tutorial or just for fun, when
// there is one, else the local player) gets the garden's player stats, its garden time reset and two flags set.
void meGiveGardenToPlayer(Inst* inst) {
  player::playerInst_s* const player = TutorialOrLocalPlayer();
  if (player == nullptr) {
    return;
  }
  ds::dsBitArray_s* const stats = inst->gardenPlayerStats;
  *player::playerInstGetGardenPlayerStats(player) = stats;
  *player::playerInstGetGardenTime(player) = 0.0f;
  *player::playerInstGetInGarden(player) = 1;
  *player::playerInstGetHasGarden(player) = 1;
}
DETIP_NATIVE(sub_823D57F0, meGiveGardenToPlayer);

// meHandleSignInChange(context, -, signedIn): the callback of the sign out lines (the garden as its context). Signing
// out marks the change and panics by the online state (offline 12; online on a client 17); signing in sets the
// session's properties' mode 0 when a mode is set.
void meHandleSignInChange(void* context, [[maybe_unused]] uint32_t unused, uint32_t signedIn) {
  Inst* const inst = static_cast<Inst*>(context);
  if (signedIn == 0) {
    *game::gameLiveSessionPropertiesSignInChanged() = 1;
    const uint8_t online = *game::gameLiveSessionPropertiesOnline();
    if (online == 0) {
      meEntitySceneControlPinataGardenPanicButton(inst, 12);
    } else if (online == 1 && IsClient()) {
      meEntitySceneControlPinataGardenPanicButton(inst, 17);
    }
    return;
  }
  if (*game::gameLiveSessionPropertiesMode() != 0) {
    game::gameLiveSessionPropertiesSetMode(0);
  }
}
DETIP_NATIVE(sub_823D6F50, meHandleSignInChange);

// meHandleConnectionLost(inst): a client of a multiplayer game panics (10); otherwise character 383 says line 234.
void meHandleConnectionLost(Inst* inst) {
  constexpr uint32_t kLineConnectionLost = 234;
  if (live::liveSessionInstIsMultiplayerGame(0) != 0 && IsClient()) {
    meEntitySceneControlPinataGardenPanicButton(inst, 10);
    return;
  }
  game::gameEventSendCharacterFromTableEx(kCharacterSignIn, kLineConnectionLost, kNone, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
}
DETIP_NATIVE(sub_823D7008, meHandleConnectionLost);

// The traps tick again (the traps manager's mode, 0x83D1DFB4, set to 1 when the garden is given to its player; written
// only when it is not 1).
void SetGardenUpdateFlag() {
  traps::trapsManagerWorkspace_s* const traps = traps::trapsManagerGetWorkspace();
  if (traps->mode != 1) {
    traps->mode = 1;
  }
}

// The kind of the current live session (the low byte of its +4 word), 100 without one.
uint32_t CurrentSessionKind() {
  const live::liveSessionInst_s* const session = live::liveSessionsGetCurrentGroup();
  return session == nullptr ? 100u : live::liveSessionInstGetLocalUser(session) & 0xFF;
}

// The factory's line about a user (`line`, the user's name as its text argument). False when the user slot is empty.
bool SayUserLine(uint32_t user, uint32_t line) {
  constexpr uint32_t kNameLength = 16;
  if (live::liveUserGroupIsSignedIn(user) == 0) {
    return false;
  }
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(args, live::liveUserGroupGetUserName(user), kNameLength);
  game::gameEventSendCharacterFromTableEx(kCharacterFactory, line, kNone, 0, 0, 0, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
  return true;
}

// Message 131, a live session error: unless it was already handled (kind 1, or another kind while the garden keeps
// its error kind), the session's players list is cleared and the garden panics: 1 for a sign out, 9 for 0x8015060B, 3
// for 0x80150615, else 8.
void SessionError(Inst* inst, entityScenePinataGardenMsgLiveError_s* msg) {
  constexpr uint32_t kErrorSessionGone = 0x8015060Bu;
  const uint32_t kind = msg->kind;
  if (kind == 1 || (kind != 0 && inst->sessionErrorKind != 0)) {
    return;
  }
  support::supportPinataShop_meClearPlayersList(inst->base.scene, msg->player);
  uint32_t reason = 1;
  if (msg->signedOut == 0) {
    const uint32_t code = msg->error - kErrorSessionGone;
    reason = code == 0 ? 9u : code == 10 ? 3u : 8u;
  }
  meEntitySceneControlPinataGardenPanicButton(inst, reason);
  msg->handled = 1;
  inst->sessionErrorKind = 0;
}

// Message 163 (after a load): the garden given to its player again and, when the scene's first background is a
// pinatabg with diggable ground, the grass on the garden's edge cleared.
void GardenLoaded(Inst* inst) {
  constexpr int32_t kDefIdPinatabg = 23;
  avatar::avatarInst_s* const ground = app::appSceneGetFirstBackground(garden::gardenMainGetScene(ControllerGarden(&inst->base)));
  diggablesurface::diggablesurfaceInst_s* surface = nullptr;
  if (ground != nullptr && static_cast<int32_t>(reinterpret_cast<const obj::objInst_s*>(ground)->defId) == kDefIdPinatabg) {
    surface = avatar::avatarInstGetDiggableSurface(ground);
  }
  SetGardenUpdateFlag();
  meGiveGardenToPlayer(inst);
  if (surface != nullptr) {
    diggablesurface::diggablesurfaceClearGrassOnGardenEdge(surface);
  }
}

// Message 167, the scene ending: an active garden stops (modes 4 and 5 also forget their alert) and is no longer
// saved; the traps manager ends; the player's garden stats, time and flags are cleared.
void GardenEnded(Inst* inst) {
  const int32_t mode = inst->mode;
  if (mode != 0) {
    if (mode > 3 && mode <= 5) {
      inst->alert = kNone;
    }
    inst->mode = 0;
    garden::gardenMainActiveForSave(garden::gardenMainGetGarden()) = 0;
  }
  traps::trapsManagerSceneEnded(inst->base.scene);
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  *player::playerInstGetGardenPlayerStats(player) = nullptr;
  *player::playerInstGetGardenTime(player) = 0.0f;
  *player::playerInstGetInGarden(player) = 0;
  *player::playerInstGetHasGarden(player) = 0;
}

// Message 160, an avatar removed: a totem head (tags 860 to 867, 799 to 802) leaves the totem pole; a fence post (733)
// is unlinked from the garden's four perimeter lists.
void AvatarRemoved(avatar::avatarInst_s* avatar) {
  constexpr int32_t kTagFencePost = 733;
  constexpr uint32_t kSideOrder[] = {1, 0, 2, 3};  // the lists at +8, +0, +16 and +24 of the perimeter
  const int32_t tag = avatar->_pinata.tag;
  if ((tag >= 860 && tag <= 867) || (tag >= 799 && tag <= 802)) {
    garden::gardenTotemPoleRemoveHead(garden::gardenMainGetGarden(), avatar);
    return;
  }
  if (avatar->_pinata.tag != kTagFencePost) {
    return;
  }
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  for (const uint32_t side : kSideOrder) {
    garden::gardenPerimeterRemoveLinkWithKey(garden::gardenMainGetPerimeterList(garden, side), avatar);
  }
}

// Message 173 (the scene ready): without a player the garden panics (2) but goes on: the garden's width follows the
// profile, the totem pole gets its heads, passable obstacles are removed and the garden is given to its player.
void GardenReady(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  game::gameProfileIsAvailableForSave();
  if (player::playerInstGetCurrentPlayer() == nullptr) {
    meEntitySceneControlPinataGardenPanicButton(inst, 2);
  }
  garden::gardenMain_s* const garden = SceneGarden(scene);
  garden::gardenMainUpdateGardenWidthFromProfile(garden);
  garden::gardenPerimeterReturnStrayStones(garden);
  garden::gardenTotemPoleTryAddHeads(garden);
  garden::gardenObstacle_meRemovePassable(garden);
  SetGardenUpdateFlag();
  meGiveGardenToPlayer(inst);
}

// Message 246, controllers changed: losing the signed in user's pad panics (3, answered); outside a live session and
// a panic, the factory names the first user now missing (line 250; answered when it could).
void ControllersChanged(Inst* inst, entityScenePinataGardenMsgControllers_s* msg) {
  constexpr uint32_t kLineUserLeft = 250;
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  const uint32_t mask = (user & 0x20) != 0 ? 0u : (1u << (user & 0x3F));
  if ((mask & msg->lostMask) != 0) {
    meEntitySceneControlPinataGardenPanicButton(inst, 3);
    msg->handled = 1;
    return;
  }
  if (live::liveSessionInstIsActive(1) != 0 || inst->panicking != 0 || msg->handled != 0) {
    return;
  }
  const uint32_t left = msg->leftMask;
  for (uint32_t i = 0; i < 4; ++i) {
    if (((1u << i) & left) != 0) {
      if (SayUserLine(i, kLineUserLeft)) {
        msg->handled = 1;
      }
      return;
    }
  }
}

}  // namespace

// entitySceneControlPinataGardenClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataGardenClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataGarden_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataGarden_meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823D5638, entitySceneControlPinataGardenClassFuncGet);

// entitySceneControlPinataGardenInst_Serialise(stream, inst): the garden controller (232 bytes on the guest):
// gardenPlayerStats. Natively the counts of the mods' tags kept beside them follow, when there are any.
int32_t entitySceneControlPinataGardenInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataGardenInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataGardenInst_s));
  ds::dsBitArraySerialise(stream, &inst->gardenPlayerStats, "gardenPlayerStats");
  if (inst->gardenPlayerStats) {
    tags::RWModStats(stream, &pinatascript::ModStatsOf(inst->gardenPlayerStats));
  }
  return 1;
}
DETIP_NATIVE(sub_823D74E8, entitySceneControlPinataGardenInst_Serialise);

namespace {

// meInstConstruct(inst, params, isSerialising): a fresh garden controller (loading or not): mode 6, the garden's player
// stats (a bit array of as many bits as the script stats of the second kind take, the layout's +12 at 0x83DBECA0),
// nothing pending, the save timer at 10 seconds and the handler of the garden's live messages (423 to 456). Always 1.
int32_t meInstConstruct(Inst* inst, [[maybe_unused]] const entitySceneControlPinataGardenParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->mode = kGardenModeStart;
  inst->modeReason = 6;
  inst->gardenPlayerStats = ds::dsBitArrayAlloc(pinatascript::pinatascriptPlayerStatGetLayout()->secondBits);
  pinatascript::ModStatsForget(inst->gardenPlayerStats);
  inst->panicking = 0;
  inst->alert = kNone;
  inst->endGame = 0;
  inst->dayCount = 0;
  inst->runningSent = 0;
  inst->saveTimer = kSaveTimerStart;
  inst->liveHandler = live::liveMsgsInboxRegisterHandler(meLiveMessageHandler, kLiveMsgFirst, kLiveMsgLast, 0, inst);
  inst->competitionPending = 0;
  inst->competitionHost = 0;
  return 1;
}
DETIP_NATIVE(sub_823D56D0, meInstConstruct);

// The first scene handle of a list of the ui's handle manager, -1 for none or without a manager list.
uint32_t FirstHandle(ui::uiHandleManager_s* manager, uint32_t list) {
  return ui::uiHandleManagerGetFirstHandleOfList(manager, list);
}

// The scene a handle of the system's handle manager stands for, null for none.
ui::uiXuiObject_s* SceneOf(ui::uiXuiSystem_s* system, uint32_t handle) {
  return static_cast<ui::uiXuiObject_s*>(ui::uiXuiSystemGetInstance(system, handle));
}

// The loading scene popped (when one runs) and the loading border opened.
void PopLoadingScene() {
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == kSceneStateLoading) {
      app::appScenePop(app::appSceneWorkspaceGetUnitScene(unit), 0);
      break;
    }
  }
  ui::uiGameOpenLoadingBorder();
}

// The bag tool cancelled and the journal's open player photos checked, as a garden leaves its play.
void CancelBagAndPhotos() {
  cursor::cursorToolBagCancel();
  ui::JournalPlayerPhotos_s* const photos = *ui::uiJournalPhotosGetOpenPage();
  if (photos != nullptr) {
    ui::JournalPlayerPhotos___MeOnPhotosChecked(photos);
  }
}

// The garden's character line about saving (character 400, line 67) shown: mode 4, the alert kept.
void ShowSaveAlert(Inst* inst) {
  inst->mode = kGardenModeLeaveAlert;
  inst->alert = game::gameEventSendCharacterFromTable(400, 67, nullptr, nullptr, nullptr, 0);
}

// What a mode change of the save alert first undoes: mode 0 marks the garden saved again, modes 4 and 5 forget their
// alert.
void LeaveMode(Inst* inst) {
  const int32_t mode = inst->mode;
  if (mode == 0) {
    garden::gardenMainActiveForSave(garden::gardenMainGetGarden()) = 1;
  } else if (mode > 3 && mode <= 5) {
    inst->alert = kNone;
  }
}

// Mode 3 of the garden's tick: the profile saved when it may be (nothing carried, every gift slot free and the
// tutorial's release not held), then the save alert. A save that cannot happen asks for an auto save instead (the
// garden's unit on this box, the profile's on a client).
void SaveWhenSafe(Inst* inst, ui::uiXuiSystem_s* system) {
  constexpr int8_t kSlotFree = 4;
  constexpr int8_t kSlotUnused = -2;
  const bool local = !IsClient();
  if (live::liveUserGroupGetTimer() > 0.0f || app::appMainFileGetEnableSaving() == 0) {
    return;
  }
  if (system != nullptr) {
    const ui::uiXuiFocusManager_s* const focus = ui::uiXuiSystemGetFocusManager(system);
    if (focus != nullptr && ui::uiXuiFocusManagerGetBusy(focus) != 0) {
      return;
    }
  }
  if (local) {
    if (app::appSceneGetActiveScene() == nullptr) {
      return;
    }
    for (uint32_t i = 0; i < 2; ++i) {
      cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
      cursor::cursorInst_s* const cursor = cursor::cursorMainGetPlayerCursor(cursors, i);
      if (cursor != nullptr) {
        cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
        if (marker != nullptr && cursor::cursorMarkerIsCarrying(marker) != 0) {
          return;
        }
      }
    }
    const uint8_t* const keys = garden::gardenMainGetPlayerKeys();
    for (uint32_t slot = 0; slot < 9; ++slot) {
      const int8_t key = static_cast<int8_t>(keys[slot]);
      if (key != kSlotFree && key != kSlotUnused) {
        return;
      }
    }
  }
  if (ui::uiTutorialGetReleased() != 0) {
    return;
  }
  scene::scenePinataSavingWorkspace_s* const saving = scene::scenePinataSavingGetWorkspace();
  uint32_t safe = 0;
  uint32_t space = 0;
  if (saving->saveBusy == 0) {
    support::supportPinataSaveGameCanSaveDataSafely(&safe, &space, nullptr, nullptr);
  }
  if (local) {
    if (safe != 0 && space != 0) {
      saving->autoSaveADone = 0;
      saving->nearStarted = 0;
      saving->autoSaveBDone = 0;
      saving->stillStarted = 0;
      saving->forceAutoSaveA = 0;
      saving->forceAutoSaveB = 0;
      saving->profileRequest = 1;
      const scene::scenePinataSavingSettings_s& settings = scene::scenePinataSavingGetSettings();
      for (int i = 0; i < scene::kSavingTimers; ++i) {
        saving->timers[i] = settings.timers[i];
      }
      scene::scenePinataSavingSaveProfileToDefaultSpot();
    } else {
      scene::scenePinataSavingUnit_s& unit = saving->units[scene::kSavingUnitGarden];
      unit.autoSave = 1;
      unit.autoSaveFlags |= 1;
    }
    if (space == 0 || safe == 0) {
      return;
    }
  } else if (space != 0) {
    scene::scenePinataSavingSaveProfileToDefaultSpot();
  } else {
    scene::scenePinataSavingUnit_s& unit = saving->units[scene::kSavingUnitProfile];
    unit.autoSave = 1;
    unit.autoSaveFlags |= 1;
    return;
  }
  if (inst->mode == kGardenModeLeaveAlert) {
    return;
  }
  LeaveMode(inst);
  ShowSaveAlert(inst);
}

// Mode 2 of the garden's tick, once the game is to end: mode 8, every remote user of a live session removed
// (0x80140620) and the session marked ending, a garden save asked for.
void EndLiveGame(Inst* inst) {
  constexpr uint32_t kReasonGameEnded = 0x80140620u;
  if (inst->endGame == 0) {
    return;
  }
  inst->mode = kGardenModeEnding;
  if (static_cast<int32_t>(live::liveSessionInstIsActive(0)) != 0) {
    for (uint32_t user = 0; user < 4; ++user) {
      if (live::liveSessionGroupUserIsSet(0, user & 0xFF) == 0 || live::liveSessionGroupUserIsLocal(0, user & 0xFF) != 0) {
        continue;
      }
      live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
      live::liveSessionGroupRemoveByKeyOrAddress(session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr, user & 0xFF, nullptr, kReasonGameEnded);
    }
    live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
    if (session != nullptr) {
      *live::liveSessionInstGetEnding(session) = 1;
    }
  }
  scene::scenePinataSavingGetWorkspace()->gardenRequest = 1;
  inst->endGame = 0;
}

// Modes 4 and 5 of the garden's tick: once the alert was seen the garden goes to `next` (9 or 7; nothing when already
// there) with the reason `reason`, and the loading scene is popped. Mode 9 also marks the garden unsaved.
void LeaveOnAlertSeen(Inst* inst, int32_t next, int32_t reason) {
  if (ui::uiGameAlertCheckViewed(inst->alert) == 0 || inst->mode == next) {
    return;
  }
  LeaveMode(inst);
  inst->mode = next;
  if (next == kGardenModeLeft) {
    garden::gardenMainActiveForSave(garden::gardenMainGetGarden()) = 0;
  }
  inst->modeReason = reason;
  PopLoadingScene();
}

}  // namespace

// entitySceneControlPinataGarden_meInstMessage(inst, msg): the garden's messages: live session errors and sign in
// changes (131, 134 to 139, 245, 246, 251, 252, 338) panic or warn through the factory and the sign in character,
// 160 takes a removed totem head or fence post out of the garden, 163 and 173 give the garden to its player, 167 and
// 181 end the scene's traps (167 also stops the garden), 182 sets the garden's 15 second timer, 669 and 670 get and
// set the garden's mode reason. Then the scene controller's handling.
void entitySceneControlPinataGarden_meInstMessage(entitySceneControlPinataGardenInst_s* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kLineHostSignedOut = 247;
  constexpr uint32_t kLineSignedOut = 243;
  constexpr uint32_t kLineUserJoined = 249;
  switch (static_cast<int32_t>(msg->id)) {
    case 131:
      SessionError(inst, AsMsg<entityScenePinataGardenMsgLiveError_s>(msg));
      break;
    case 134:
      if (AsMsg<entityScenePinataGardenMsgSessionState_s>(msg)->session->state == 1) {
        inst->sessionErrorKind = 0;
      }
      break;
    case 135: {
      auto* const signedOut = AsMsg<entityScenePinataGardenMsgSignedOut_s>(msg);
      if (signedOut->handled != 0 || CurrentSessionKind() == 1) {
        break;
      }
      const bool hostLeft = signedOut->host == 1 && live::liveSessionInstIsHosting(0) != 0;
      game::gameEventSendCharacterFromTableWithArgs(kCharacterSignIn, hostLeft ? kLineHostSignedOut : kLineSignedOut, 0, nullptr, 0, 1, meHandleSignInChange, inst, 0, kNone);
      signedOut->shown = 1;
      signedOut->handled = 1;
      break;
    }
    case 136:
      if (AsMsg<entityScenePinataGardenMsgFlag_s>(msg)->flag == 0) {
        meEntitySceneControlPinataGardenPanicButton(inst, 12);
      } else if (live::liveSessionInstIsClient(0) != 0) {
        meEntitySceneControlPinataGardenPanicButton(inst, 17);
      }
      break;
    case 137:
      if (AsMsg<entityScenePinataGardenMsgFlag_s>(msg)->flag == 1) {
        meReturnPlayerToGarden();
      }
      break;
    case 138:
      support::supportPinataMsg_meShowLiveError(msg, 0, 0, nullptr, nullptr, nullptr);
      break;
    case 139: {
      auto* const joined = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      if (joined->flag == 0 && SayUserLine(joined->value, kLineUserJoined)) {
        joined->flag = 1;
      }
      break;
    }
    case 160:
      AvatarRemoved(AsMsg<entityScenePinataGardenMsgAvatar_s>(msg)->avatar);
      break;
    case 163:
      GardenLoaded(inst);
      break;
    case 167:
      GardenEnded(inst);
      break;
    case 173:
      GardenReady(inst);
      break;
    case 181:
      traps::trapsManagerSceneEnded(inst->base.scene);
      break;
    case 182:
      SetGardenUpdateFlag();
      inst->saveTimer = kGardenTimer;
      break;
    case 245: {
      auto* const value = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      if (value->value != 0) {
        meEntitySceneControlPinataGardenPanicButton(inst, 2);
        value->flag = 1;
      }
      break;
    }
    case 246:
      ControllersChanged(inst, AsMsg<entityScenePinataGardenMsgControllers_s>(msg));
      break;
    case 251: {
      auto* const lost = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      if (lost->value == 0 && CurrentSessionKind() != 1) {
        meHandleConnectionLost(inst);
        lost->value = 1;
      }
      break;
    }
    case 252: {
      auto* const lost = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      if (lost->value == 0 && CurrentSessionKind() != 1) {
        meHandleConnectionLost(inst);
        lost->value = 1;
      }
      lost->value = 1;
      break;
    }
    case 338: {
      auto* const error = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      app::appScene_s* const scene = inst->base.scene;
      inst->sessionErrorKind = error->value;
      if (scene != nullptr && app::appSceneGetMode(scene) != 9 && error->flag != 0 && inst->panicking == 0) {
        meEntitySceneControlPinataGardenPanicButton(inst, 1);
      }
      break;
    }
    case 669:
      AsMsg<entityScenePinataGardenMsgGetReason_s>(msg)->reason = &inst->modeReason;
      break;
    case 670: {
      const auto* const set = AsMsg<entityScenePinataGardenMsgValue_s>(msg);
      inst->modeReason = static_cast<int32_t>(set->value);
      inst->modeValue = set->flag;
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823D5858, entitySceneControlPinataGarden_meInstMessage);

// entitySceneControlPinataGarden_meInstTick(inst): the garden's save timer counts down outside a pending session and,
// run out, tells the open garden timer scene; then the garden's mode steps: 0 and 10 start the live controller, 2 ends
// a live game, 3 saves when it is safe, 4 and 5 leave the garden once their alert was seen, 8 asks to save once nothing
// blocks it. The garden's day counter counts the passings of hour 0.99 and the controller's clock steps on. While the
// garden panics only the clock steps.
void entitySceneControlPinataGarden_meInstTick(entitySceneControlPinataGardenInst_s* inst) {
  if (live::liveSessionsGetByKey(1) == nullptr && !(inst->saveTimer < 0.0f) && inst->base.scene != nullptr) {
    const float timer = inst->saveTimer - SceneStepWhileRunning(inst->base.scene);
    inst->saveTimer = timer;
    if (!(timer > 0.0f)) {
      inst->saveTimer = kTimerOff;
      ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
      if (system != nullptr) {
        ui::uiHandleManager_s* const manager = ui::uiXuiSystemGetUiHandleManager(system);
        const uint32_t handle = FirstHandle(manager, kListGardenTimer);
        if (handle != kNone) {
          ui::uiXuiObject_s* const scene = SceneOf(system, handle);
          if (scene != nullptr) {
            ui::uiXuiSceneOnGardenTimer(scene, 0);
          }
        }
      }
    }
  }
  if (inst->panicking != 0) {
    SceneControlTick(&inst->base, SceneStep(inst->base.scene));
    return;
  }
  if (inst->runningSent == 0) {
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgGardenRunning);
    ui::uiSystemMessageHandler(&msg);
    inst->runningSent = 1;
  }
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  switch (inst->mode) {
    case kGardenModeStart:
      garden::gardenMainActiveForSave(garden::gardenMainGetGarden()) = 1;
      inst->mode = kGardenModeStarted;
      if (static_cast<int32_t>(live::liveSessionInstIsActive(0)) != 0) {
        game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
      }
      break;
    case kGardenModeStartLive:
      inst->mode = kGardenModeLive;
      support::supportPinataMsg_Send_StartLiveController();
      break;
    case kGardenModeLive:
      EndLiveGame(inst);
      break;
    case kGardenModeSave:
      SaveWhenSafe(inst, system);
      break;
    case kGardenModeLeaveAlert:
      LeaveOnAlertSeen(inst, kGardenModeLeft, 4);
      break;
    case kGardenModePanicAlert:
      LeaveOnAlertSeen(inst, kGardenModeLeftPanic, 5);
      break;
    case kGardenModeEnding:
      if (scene::scenePinataSavingGetWorkspace()->gardenRequest == 0 && serialise::serialiseManagerSerialiseType() == 0 && static_cast<int32_t>(serialise::serialiseManagerStage()) < 2) {
        ShowSaveAlert(inst);
      }
      break;
    case kGardenModeStarted:
      inst->mode = kGardenModeStartLive;
      break;
    default:
      break;
  }
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (support::supportPinataTimeGetJustPassedTime(garden::gardenMainGetClockState(garden), kDayHour) != 0) {
    ++inst->dayCount;
  }
  // Native only: a client in the host's garden has no visitor generator, whose frame runs the test options.
  if (IsClient() && garden::gardenMainGetGenerator(garden) == nullptr) {
    generator2::generator2GeneratorTickTestOptions(garden, nullptr);
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823D6390, entitySceneControlPinataGarden_meInstTick);

namespace {

// meLiveMessageHandler(sender, msg, offset, address, context): the garden's live messages (the garden as the context): 428
// starts a competition (pending, and whether this box hosts it) after returning the player to the garden, 431 leaves
// one (the session told, the competition lobby closed). Always 0.
uint32_t meLiveMessageHandler([[maybe_unused]] live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset, [[maybe_unused]] const live::liveNetworkAddress_s* address, void* context) {
  Inst* const inst = static_cast<Inst*>(context);
  uint32_t header[4] = {};
  entityScenePinataGardenCompetitionData_s data{};
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, header, 0, offset);
  const int32_t id = static_cast<int32_t>(header[0] & 0xFFFF);
  if (id == kLiveMsgStartCompetition) {
    live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &data, nullptr, nullptr, offset);
    inst->competitionPending = 1;
    inst->competitionHost = data.host;
    support::supportPinataCompetitionGetWorkspace()->state = 0;
    meReturnPlayerToGarden();
    meStartPendingCompetition(inst, &data);
    return 0;
  }
  if (id != kLiveMsgLeaveCompetition) {
    return 0;
  }
  support::supportPinataMsg_Send_LeavingCompetition(app::appSceneGetActiveScene(), 1, 0);
  ui::uiHandleManager_s* const manager = ui::uiXuiSystemGetUiHandleManager(ui::uiSystemInstGetXuiSystem());
  const uint32_t handle = FirstHandle(manager, kListLobby);
  if (handle != kNone) {
    const uint32_t object = ui::uiHandleManagerGetObject(manager, handle);
    ui::CompetitionLobby__Close(static_cast<ui::uiCompetitionLobby_s*>(CompetitionLobby__GetObjectFromHandle(object)), 0);
  }
  inst->competitionPending = 0;
  inst->competitionHost = 0;
  return 0;
}
DETIP_NATIVE(sub_823D6A70, meLiveMessageHandler);

// meStartPendingCompetition(inst, header): a pending competition started: as its host the factory adds the
// competition manager (kind 6) with the pad lock pushed; as a guest the host's competition (the session's id, the
// second id, a word, 60 bytes of details and the join flag) is joined and the session's properties switched to it.
void meStartPendingCompetition(Inst* inst, const entityScenePinataGardenCompetitionData_s* header) {
  constexpr uint32_t kFactoryCompetition = 6;
  if (inst->competitionPending == 0) {
    return;
  }
  const uint32_t host = inst->competitionHost;
  inst->competitionPending = 0;
  support::supportPinataCompetitionWorkspace_s* const competition = support::supportPinataCompetitionGetWorkspace();
  if (host != 0) {
    entitySceneControlPinataFactoryInst_s* const factory = scene::scenePinataGetFactory(app::appSceneGetPinata(inst->base.scene));
    obj::objParams_s* const params = entitySceneControlPinataFactoryGetParams(factory, kFactoryCompetition);
    entitySceneControlPinataCompetitionManagerParams_s* const setup = CompetitionManagerParamsOf(params);
    setup->user = kNone;
    setup->hosting = 0;
    setup->joining = 0;
    setup->owner = nullptr;
    setup->invited = 1;
    setup->parentScene = kNone;
    const uint32_t locked = competition->padLocked;
    competition->state = 0;
    competition->lobbyState1 = 0;
    competition->lobbyState2 = 0;
    if (static_cast<int32_t>(locked) != 1) {
      competition->padLocked = 1;
      *pad::padManagerGetLockPushes() = *pad::padManagerGetLockPushes() + 1;
    }
    competition->invite = 0;
    obj::objInst_s* const manager = entitySceneControlPinataFactoryAddNewObject(factory, params, kFactoryCompetition);
    gl::glMemFree(params);
    competition->manager = reinterpret_cast<scene::sceneControlObjInst_s*>(manager);
    return;
  }
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
  const uint64_t id = (static_cast<uint64_t>(header->sessionId[0]) << 32) | header->sessionId[1];
  const int32_t key = static_cast<int8_t>(live::liveSessionGroupGetSessionKeyFromId(session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr, id));
  if (key <= -1) {
    return;
  }
  const uint32_t extra = header->extra;
  live::liveSessionJoin_s* const join = live::liveSessionsGetJoin(ui::uiSystemInstGetUserIndex());
  join->pending = 1;
  join->extra = extra;
  join->ready = 0;
  if (static_cast<const void*>(join->details) != static_cast<const void*>(header->details)) {
    std::memcpy(join->details, header->details, sizeof(join->details));
  }
  join->sessionId[0] = header->sessionId[0];
  join->sessionId[1] = header->sessionId[1];
  join->secondId[0] = header->secondId[0];
  join->secondId[1] = header->secondId[1];
  join->ready = 1;
  live::liveSessionInst_s* const running = live::liveSessionsGetByKey(0);
  live::liveSessionGroup_s* const members = running != nullptr ? live::liveSessionInstGetMembers(running) : nullptr;
  const uint32_t joinFlag = header->joinFlag;
  const uint32_t owner = live::liveSessionUserGetOwner(live::liveSessionGroupGetUser(members, key));
  int32_t mode = *game::gameLiveSessionPropertiesMode();
  *game::gameLiveSessionPropertiesJoinFlag() = joinFlag;
  if (mode != 0) {
    game::gameLiveSessionPropertiesSetMode(0);
    mode = *game::gameLiveSessionPropertiesMode();
  }
  const uint32_t flags = game::gameSessionFlags();
  *game::gameLiveSessionPropertiesOwner() = owner;
  *game::gameLiveSessionPropertiesJoining() = 1;
  *game::gameLiveSessionPropertiesOnline() = 1;
  game::gameSessionFlags() = flags & ~1u;
  if (mode != 1) {
    game::gameLiveSessionPropertiesSetMode(1);
  }
}
DETIP_NATIVE(sub_823D6BC0, meStartPendingCompetition);

// meEntitySceneControlPinataGardenPanicButton(inst, reason): the garden panics for `reason`: the save memory freed,
// the bag tool and the journal's photos dealt with, the profile's mode reset (reasons 2 to 7) or a client's auto save
// made (8 to 10), the panic reason kept (mode reason 5), the competition's pad lock released, the session's properties
// refreshed and the loading scene popped.
void meEntitySceneControlPinataGardenPanicButton(Inst* inst, uint32_t reason) {
  inst->panicking = 1;
  const uint32_t saveMemory = serialise::serialiseManagerSaveMemoryInUse();
  *ui::uiGameGetPanicReason() = reason;
  scene::scenePinataSavingGetWorkspace()->gardenRequest = 0;
  if (saveMemory != 0) {
    serialise::meFreeSaveMemory(&serialise::serialiseManagerSaveGame());
    serialise::serialiseManagerLoadData() = nullptr;
    serialise::serialiseManagerSaveMemoryInUse() = 0;
  }
  CancelBagAndPhotos();
  if (reason - 2 <= 8) {
    if (reason - 2 <= 5) {
      if (game::gameProfileGetActive() != 0) {
        game::meGameProfileSetMode(0);
      }
    } else if (IsClient()) {
      support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, 0, 0);
    }
  }
  inst->modeReason = 5;
  support::supportPinataCompetitionWorkspace_s* const competition = support::supportPinataCompetitionGetWorkspace();
  const uint32_t locked = competition->padLocked;
  competition->joining = 0;
  if (locked != 0) {
    const int32_t pushes = *pad::padManagerGetLockPushes();
    competition->padLocked = 0;
    *pad::padManagerGetLockPushes() = pushes - 1;
  }
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  PopLoadingScene();
}
DETIP_NATIVE(sub_823D6DC8, meEntitySceneControlPinataGardenPanicButton);

// meReturnPlayerToGarden(): every local player's cursor brought back to the garden: out of a shop (its purchases
// undone, the shop left and its tool closed) and out of a service, its tool reopened and any live reply no longer
// awaited; then the journal, house and shop borders closed, the garden's name shown again and the ui's scene lists 88
// and 89 destroyed.
void meReturnPlayerToGarden() {
  constexpr int32_t kCursorKeys = 4;
  constexpr uint32_t kNoService = 0xFFFFFFFEu;
  garden::gardenMain_s* const garden = SceneGarden(app::appSceneGetActiveScene());
  CancelBagAndPhotos();
  ui::JournalBorder__CloseOpenJournal();
  for (int32_t key = 0; key < kCursorKeys; key = static_cast<int8_t>(key + 1)) {
    cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetTopMostGardenScene());
    cursor::cursorInst_s* const cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(key));
    if (cursor == nullptr) {
      continue;
    }
    const obj::gameIdComplete_s& cursorId = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
    if (static_cast<int8_t>(obj::objIdIsLocal(cursorId.key, cursorId.save)) != -1) {
      continue;
    }
    const uint8_t* const keys = garden::gardenMainGetPlayerKeys();
    uint32_t shop = kNoSlot;
    for (uint32_t i = 0; i < 9; ++i) {
      if (static_cast<int8_t>(keys[i]) == key) {
        shop = i;
        break;
      }
    }
    uint32_t service = kNoSlot;
    for (uint32_t i = 10; i < 12; ++i) {
      if (static_cast<int8_t>(keys[i]) == key) {
        service = i;
        break;
      }
    }
    if (shop != kNoSlot) {
      cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
      cursor::cursorMarkerShopUndoAll(marker, marker->cursor->target->info.avatar.get());
      cursor::cursorMarkerShopExit(cursor::cursorInstGetMarker(cursor), 0);
      if (IsClient()) {
        support::supportPinataServiceClientHandleBeingKickedFromShop(shop, static_cast<uint32_t>(key));
      }
      support::supportPinataServiceLeavingShop(shop, static_cast<uint32_t>(key), 0);
      Ptr<cursor::cursorTool_s>* const toolSlot = cursor::cursorInstGetToolSlot(cursor);
      cursor::cursorTool_s* const tool = *toolSlot;
      if (tool == nullptr || cursor::cursorToolGetKind(tool) != 0 || cursor::cursorToolGetState(tool) != 1) {
        *cursor::cursorInstGetToolReopen(cursor) = 1;
        *cursor::cursorInstGetToolReopenKind(cursor) = 0;
        if (tool != nullptr) {
          cursor::cursorToolKill(toolSlot, 1);
          cursor::cursor_meSetCursorMode(cursor, 0, 0);
        }
        cursor::cursor_meSetCursorMode(cursor, 2, 0);
      }
      if (IsClient()) {
        support::supportPinataServiceSetServiceInUse(0, shop, kNoService);
      }
    }
    if (service != kNoSlot) {
      support::supportPinataService_meLeaveService(service, 0, kNone);
      support::supportPinataServiceSetServiceInUse(0, service, kNoService);
    }
    cursor::cursorTool_s* const tool = *cursor::cursorInstGetToolSlot(cursor);
    if (tool != nullptr) {
      const int32_t kind = cursor::cursorToolGetKind(tool);
      if (kind == 1 || kind == 3 || kind == 7) {
        cursor::cursorOpenTool(cursor, 0);  // r5 (1) is left over
      }
    }
    if (IsClient()) {
      cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
      if (marker->busy != 0) {
        marker->replyAction = 0;
        cursor::cursorMarkerSetWaitingForLiveReply(marker, 0, 0);
      }
    }
  }
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  if (system != nullptr) {
    ui::uiHandleManager_s* const manager = ui::uiXuiSystemGetUiHandleManager(system);
    const uint32_t handle = FirstHandle(manager, kListHouse);
    if (handle != kNone) {
      // The house border returns now while its leave ability is on, else once it has swept out.
      ui::uiHouseBorder_s* const house = reinterpret_cast<ui::uiHouseBorder_s*>(SceneOf(system, handle));
      if (house != nullptr) {
        const uint32_t* const abilities = house->border.scene.abilities.get();
        if (abilities != nullptr && abilities[kAbilityLeave] == 1) {
          ui::HouseBorder__ReturnToGarden(house);
        } else {
          house->returnPending = 1;
        }
      }
    }
  }
  // The open tag editor closed, its help line's alert first; then the open shop requirements.
  ui::uiTagEditorMainMenu_s* const editor = ui::TagEditorMainMenuOpen();
  if (editor != nullptr) {
    const uint32_t handle = static_cast<uint32_t>(editor->helpLine);
    if (static_cast<int32_t>(handle) != -1 && system != nullptr) {
      ui::uiXuiObject_s* const scene = SceneOf(system, handle);
      if (scene != nullptr) {
        ui::uiSceneCloseFromHandle(scene);
        const uint32_t child = ui::uiHandleManagerGetObject(ui::uiXuiSceneGetHandleManager(scene), ui::uiXuiSceneGetChildHandle(scene));
        if (child != 0) {
          ui::uiSceneInterruptTransitions(child);
          ui::uiXuiDestroyObject(child);
        }
      }
    }
    ui::XuiClass_Scene__Close(&editor->scene.scene);
  }
  ui::uiShopRequirements_s* const requirements = ui::ShopRequirementsOpen();
  if (requirements != nullptr) {
    ui::XuiClass_Scene__Close(&requirements->scene.scene);
  }
  if (garden::gardenMainGetNameId(garden) != -1 && system != nullptr) {
    ui::uiHandleManager_s* const manager = ui::uiXuiSystemGetUiHandleManager(system);
    const uint32_t handle = FirstHandle(manager, kListGardenName);
    if (handle != kNone) {
      ui::uiXuiObject_s* const scene = SceneOf(system, handle);
      if (scene != nullptr) {
        // The garden name's border is a MateMiniGameBorder: it shows the name once it is done, and a border already
        // done swoops the name in now.
        auto* const border = reinterpret_cast<ui::uiMateMiniGameBorder_s*>(scene);
        const uint32_t wasFinished = border->finished;
        border->showGardenName = 1;
        if (wasFinished != 0) {
          border->finished = 0;
          garden::gardenNameShowBorder(garden::gardenMainGetGarden());
        }
      }
    }
  }
  // Retail reads the handle manager through the system even when there is none (guest address 84); natively the
  // accessor is handed the null system as it is.
  ui::uiHandleManagerDestroyScenesInList(ui::uiXuiSystemGetUiHandleManager(system), kSceneListA);
  ui::uiHandleManagerDestroyScenesInList(ui::uiXuiSystemGetUiHandleManager(system), kSceneListB);
}
DETIP_NATIVE(sub_823D70C0, meReturnPlayerToGarden);

}  // namespace

// The garden's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataGardenInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataGarden, entitySceneControlPinataGardenClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataGarden), serialise::SerialiseFuncOf<entitySceneControlPinataGardenInst_s, entitySceneControlPinataGardenInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
