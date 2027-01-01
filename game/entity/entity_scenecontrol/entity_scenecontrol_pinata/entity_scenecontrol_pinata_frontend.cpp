// entity_scenecontrol_pinata_frontend, native: the title screen's frontend controller. Its modes (meSetFrontendMode)
// run the profile check, the frontend's XUI scenes and lists (search, options, keyboard), the eight signposts the
// cursor moves between, the camera avatar that flies to a chosen signpost, and the setting up and loading of a game.

#include <bit>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/debug/debug_load_garden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/light/light.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_online.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataFrontendInst_s;
using TitleGarden_s = entitySceneControlPinataTitleGardenInst_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;

// The frontend's modes and its pending event's none.
constexpr int32_t kModeNone = 31;
constexpr uint32_t kNoPendingEvent = 30;

// Its signposts' tags, one each from 2170 to 2177, and the abilities it switches.
constexpr int32_t kSignpostTagFirst = 2170;
constexpr uint32_t kAbilityShown = 80;
constexpr uint32_t kAbilityEnabled = 83;
constexpr uint32_t kAbilityButtonMenu = 194;
constexpr int32_t kTagLive = 36;
constexpr uint32_t kStatProfileUsed = 9052;   // the player stat of a profile that has played
constexpr uint32_t kCharacterFactory = 173;
constexpr uint32_t kEventProfilePopup = 270;  // the popup shown while the profile is checked
constexpr uint32_t kLiveSession = 101;
constexpr int32_t kTaskBusy = 7;
constexpr uint32_t kCueNameBytes = 128;

constexpr char kNameFrontend[] = "frontend";                                // 0x82130FC8
constexpr char kNameCrossIcon[] = "crossIcon";                              // 0x82130FB0
constexpr char kStartCam[] = "aid_cutscene_pinata_startcam";                // 0x82130F90
constexpr char kCueSaveRefused[] = "XACT_SOUNDBANK_ALERTS_FERTILISERBAD";   // 0x82130FE4
constexpr char kCueElephantFart[] = "XACT_CUE_ELEPHANT_FART";               // 0x82149FBC
constexpr char16_t kNamePinataPeople[] = u"Piñata People";             // 0x82149FA0

// The frontend's own functions, defined further down.
void meEntitySceneControlPinataFrontendPanicButton(Inst* inst, uint32_t reason);
void meGetSignposts(Inst* inst);
void meSetUpFrontendButtonMenu(Inst* inst);
int32_t entitySceneControlPinataFrontend_meStartLoadingGame(Inst* inst);
void meCloseScene(Inst* inst, uint32_t* handle);
void meSetButtonMenuEnable(Inst* inst, uint32_t enable, uint32_t handle);
void meSetStarMenuAbilities(Inst* inst, uint32_t enable, uint32_t handle);
void meSetButtonMenuIgnoresCursor(Inst* inst);
void meSetCrossIcon(avatar::avatarInst_s* button, uint32_t clear);

// ---------------------------------------------------------------------------------------------------------------------
// Small pieces
// ---------------------------------------------------------------------------------------------------------------------

// What every X__GetObjectFromHandle (and X__MeEnsureX) of the ui classes inlines: on the first call the class and its
// XuiScene base are looked up by name into their two statics, then the object of the handle. The original leaves its
// frame's slot as it was when the handle is not an object; here that is null.
void* XuiObjectOfClass(uint32_t handle, ui::uiXuiClass_s*& classSlot, ui::uiXuiClass_s*& baseSlot, const char16_t* className) {
  if (classSlot == nullptr) {
    classSlot = ui::uiXuiFindClass(className);
    baseSlot = ui::uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  ui::uiXuiObjectFromHandle(handle, &object);
  return object;
}

// The XUI system's handle manager the frontend's handles belong to.
ui::uiXuiHandleManager_s* Handles(const Inst* inst) {
  return ui::uiXuiSystemGetHandleManager(inst->xuiSystem);
}

// The scene a handle of the frontend stands for, null when it is gone.
ui::uiXuiScene_s* SceneOf(const Inst* inst, uint32_t handle) {
  return ui::uiXuiSystemGetInstance(Handles(inst), handle);
}

void SetFrontendMode(Inst* inst, uint32_t mode) {
  meSetFrontendMode(inst, mode);
}

void PanicButton(Inst* inst, uint32_t reason) {
  meEntitySceneControlPinataFrontendPanicButton(inst, reason);
}

// A popup's done callback as gameEventCreateButtonsAndPopup holds it: the frontend is its context.
template <void (*F)(Inst*)>
void PopupCallback(void* context) {
  F(static_cast<Inst*>(context));
}

// nullsub_1 (0x8249E9D0), the done callback of the popups and lines that need none.
void NullPopupCallback([[maybe_unused]] void* context) {}

// gameEventCreateButtonsAndPopup(handle, pip, inst, event, callback, context).
void Popup(uint32_t* handle, uint32_t* pip, Inst* inst, uint32_t event, game::gameEventPopupFunc callback, void* context) {
  game::gameEventCreateButtonsAndPopup(handle, pip, inst, event, callback, context);
}

// A popup into the frontend's pip slot whose callback hears from it when it is done.
void PipPopup(Inst* inst, uint32_t event, game::gameEventPopupFunc callback) {
  Popup(nullptr, &inst->pip, inst, event, callback, inst);
}

// The profile check's popup in the frontend's popup slot, with no pip and no callback.
void ProfilePopup(Inst* inst) {
  Popup(&inst->popup, nullptr, inst, kEventProfilePopup, nullptr, nullptr);
}

// XuiSystem_c::OpenScene of a scene with no navigation flags: the scene's handle.
uint32_t OpenFrontendScene(ui::uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner) {
  return ui::uiXuiSystemOpenScene(system, id, data, user, owner, 0, kNone, 0, 0, 0, 0);
}

uint32_t SignedInUser() {
  return ui::uiSystemInstGetUserIndex();
}

cursor::cursorInst_s* FrontendCursor(const Inst* inst) {
  return inst->cursor;
}

// Whether the current player's profile has played (player stat 9052).
bool ProfileHasPlayed() {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatProfileUsed, player::playerInstGetCurrentPlayer()) != 0;
}

// Whether the frontend is in mode 3 or 4 (the modes a lost profile or controller does not interrupt).
bool InProfileModes(const Inst* inst) {
  return inst->mode >= 3 && inst->mode <= 4;
}

// The title garden's scene controller in the active scene. The original looks it up in the controllers of a null
// scene when there is none; natively there is then no title garden.
TitleGarden_s* TitleGarden() {
  constexpr uint32_t kTitleGardenId = 162;
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<TitleGarden_s*>(scene::sceneControlFindControllerFromObjDefId(app::appSceneGetControllers(scene), kTitleGardenId));
}

// The pinata camera body of the camera avatar.
entity::entityBodyPincamInst_s* CameraBody(avatar::avatarInst_s* camera) {
  return reinterpret_cast<entity::entityBodyPincamInst_s*>(actor::ActorOf(camera)->body.get());
}

// The popup scene of the frontend closed and destroyed with its transitions interrupted, the handle set to -1.
void ClosePopup(Inst* inst) {
  uint32_t* const slot = &inst->popup;
  if (*slot == kNone) {
    return;
  }
  ui::uiXuiScene_s* const scene = ui::uiXuiSystemGetInstance(ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem()), *slot);
  if (scene != nullptr) {
    ui::uiXuiSceneMeCloseFromHandle(scene);
    const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(ui::uiXuiSceneGetSystem(scene)), ui::uiXuiSceneGetHandle(scene));
    if (object != 0) {
      ui::uiXuiSceneInterruptTransitions(object);
      ui::uiXuiDestroyObject(object);
    }
  }
  *slot = kNone;
}

// The factory's line about a user (`line`, the user's name as its text argument), when the user is signed in.
void SayUserLine(uint32_t user, uint32_t line) {
  if (live::liveUserGroupIsSignedIn(user) == 0) {
    return;
  }
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(args, live::liveUserGroupGetName(user), 16);
  game::gameEventSendCharacterFromTableEx(kCharacterFactory, line, kNone, 0, nullptr, 0, nullptr, nullptr, args, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
}

// The inlined copy of a cue's name into a 128 byte buffer: its `length` bytes, the rest cleared.
void CopyCueName(char (&buffer)[kCueNameBytes], const char* name, uint32_t length) {
  std::memcpy(buffer, name, length);
  std::memset(buffer + length, 0, kCueNameBytes - length);
}

// The cue named in `name` played once in `scene` at full volume, by its token.
void PlayCueByToken(app::appScene_s* scene, const char* name) {
  const uint32_t token = audio::audioCueIdGetToken(name);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}

// The save warnings of the local box (the saving's first unit) and of the clients (its second) cleared: each unit's
// auto save asked, its flags and its force.
void ClearSaveWarnings() {
  scene::scenePinataSavingWorkspace_s* const saving = scene::scenePinataSavingGetWorkspace();
  for (uint32_t i = 0; i < 2; ++i) {
    saving->units[i].autoSave = 0;
    saving->units[i].autoSaveFlags = 0;
    saving->units[i].autoSaveForce = 0;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The cursor and the signposts
// ---------------------------------------------------------------------------------------------------------------------

// Whether the cursor's garden is busy with task 7.
bool CursorTaskBusy(const cursor::cursorUi_s* ui) {
  const cursor::cursorUiTask_s* const task = cursor::cursorUiGetTask(ui);
  return task != nullptr && cursor::cursorUiTaskGetKind(task) == kTaskBusy;
}

// The can do counters the front end holds: a signpost is chosen (+0x70 of the set), the cursor is taken (+0x88).
constexpr uint32_t kCanDoSignpost = 0x70;
constexpr uint32_t kCanDoCursorTaken = 0x88;

// The cursor taken from the player (unless its garden is busy or it is taken already): its pips hidden with their
// effects stopped, the can do counts of the garden's set up one (for a sub garden only while set 1 is the current one),
// and the cursor marked taken.
void TakeCursor(cursor::cursorUi_s* ui) {
  if (CursorTaskBusy(ui) || *cursor::cursorUiGetTaken(ui) == 1) {
    return;
  }
  for (uint32_t pip = 0; pip < 2; ++pip) {
    avatar::avatarInst_s* const cursor = cursor::cursorUiGetPip(ui, pip);
    entity::entityAvatarPinataCursorSetTokenShown(cursor, 0);
    entity::entityAvatarPinataCursorSetShown(cursor, 0);
    entity::entityAvatarPinataCursor_meStopFx(cursor);
  }
  const int32_t subGarden = support::supportSceneIsThisASubGardenScene(cursor::cursorUiGetScene(ui));
  if (subGarden == 0 || ui::uiGameCanDoGetCurrentSet() == 1) {
    ui::uiGameCanDoSet_s* const set = ui::uiGameCanDoGetSet(static_cast<uint32_t>(subGarden));
    set->counts[kCanDoCursorTaken / 4] += 1;
    set->holdCount += 1;
  }
  *cursor::cursorUiGetTakenToo(ui) = 1;
  *cursor::cursorUiGetTaken(ui) = 1;
}

// The cursor handed back to the player (unless its garden is busy or it is not taken): its pips shown with their
// effects started again, the scene's can do set released, and the cursor marked free.
void HandBackCursor(cursor::cursorUi_s* ui) {
  if (CursorTaskBusy(ui) || *cursor::cursorUiGetTaken(ui) == 0) {
    return;
  }
  for (uint32_t pip = 0; pip < 2; ++pip) {
    avatar::avatarInst_s* const cursor = cursor::cursorUiGetPip(ui, pip);
    entity::entityAvatarPinataCursorSetTokenShown(cursor, 1);
    entity::entityAvatarPinataCursorSetShown(cursor, 1);
    if (entity::entityAvatarPinataCursorGetEffect(cursor) != nullptr) {
      entity::entityAvatarPinataCursor_meStartFx(cursor);
    }
  }
  ui::uiGameCanDoReleaseForScene88(cursor::cursorUiGetScene(ui));
  *cursor::cursorUiGetTakenToo(ui) = 0;
  *cursor::cursorUiGetTaken(ui) = 0;
}

// The cursor taken and its target's info filled again.
void TakeCursorAndTarget(Inst* inst) {
  TakeCursor(cursor::cursorInstGetUi(FrontendCursor(inst)));
  cursor::meFillTargetInfoStructureEx(cursor::cursorInstGetTarget(FrontendCursor(inst)), 0, 0, 1, 0);
}

// The cursor put where the frontend keeps it, with its position's copy.
void PlaceCursor(Inst* inst) {
  cursor::cursorInstSetPosAndRot(FrontendCursor(inst), &inst->cursorPos, nullptr, 0);
  *cursor::cursorInstGetPosCopy(FrontendCursor(inst)) = inst->cursorPos;
}

// The button menu ability (194) of each of the frontend's signposts switched.
void SetSignpostsButtonMenu(Inst* inst, uint32_t enable) {
  for (avatar::avatarInst_s* const signpost : inst->signposts) {
    if (signpost != nullptr) {
      support::supportPinataMsg_Send_AbilityModify(signpost, kAbilityButtonMenu, enable);
    }
  }
}

// The chosen signpost left: the current can do set's counts down one (not below 0) for set 0 or 1, the frontend's
// hold on the cursor let go, the signpost's button menu back on and its own texture shown, the title garden's animals
// free to follow the cursor again, and no signpost chosen.
void LeaveSignpost(Inst* inst) {
  const int32_t current = ui::uiGameCanDoGetCurrentSet();
  if (current == 0 || current == 1) {
    ui::uiGameCanDoSet_s* const set = ui::uiGameCanDoGetSet(static_cast<uint32_t>(current));
    if (set->counts[kCanDoSignpost / 4] > 0) {
      set->counts[kCanDoSignpost / 4] -= 1;
    }
    if (set->holdCount > 0) {
      --set->holdCount;
    }
  }
  cursor::cursorInst_s* const cursor = FrontendCursor(inst);
  int32_t* const held = cursor::cursorInstGetFrontendHeld(cursor);
  if (*held != 0) {
    int32_t* const holds = cursor::cursorInstGetHoldCount(cursor);
    const int32_t count = *holds;
    *held = 0;
    *holds = count - 1;
  }
  support::supportPinataMsg_Send_AbilityModify(inst->signpost, kAbilityButtonMenu, 1);
  entity::entityAvatarPinataSignpostShowOwnTexture(inst->signpost);
  TitleGarden()->cursorHold = 0;
  inst->signpost = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// The class
// ---------------------------------------------------------------------------------------------------------------------

// meGetSize(sizeInfo): an instance and its parameters (2592 and 712 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataFrontendParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823D0A30, meGetSize);

// meInstDestruct(inst): one frontend less, and the frontend's notify node taken out of its list and freed.
void meInstDestruct(Inst* inst) {
  game::gameNotifyNode_s* const node = inst->notify;
  int32_t* const count = ui::uiGameGetFrontendCount();
  --*count;
  scene::SceneListUnlink(game::gameNotifyNodeGetLink(node));
  gl::glMemFree(node);
}
DETIP_NATIVE(sub_823D0F10, meInstDestruct);

// meSetCrossIcon(button, clear): the button's icon cleared, or set to the cross icon.
void meSetCrossIcon(avatar::avatarInst_s* button, uint32_t clear) {
  if (clear != 0) {
    entity::entityAvatarPinataSignpostShowOwnTexture(button);
    return;
  }
  char aid[kFrontendAidChars];
  game::gameAssetRefGetAidString(kNameCrossIcon, aid);
  entity::entityAvatarPinataSignpostShowAssetTexture(button, aid);
}
DETIP_NATIVE(sub_823D0F60, meSetCrossIcon);

// meSetButtonMenuIgnoresCursor(inst): the frontend's button menu (its popup slot, -1 for none) made to ignore the
// cursor.
void meSetButtonMenuIgnoresCursor(Inst* inst) {
  const uint32_t handle = inst->popup;
  if (handle == kNone) {
    return;
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem()), handle);
  ui::uiButtonMenu_s* const menu = ui::uiButtonMenuGetObjectFromHandle(object);
  ui::uiButtonMenuSetIgnoresCursor(menu, 1);
}
DETIP_NATIVE(sub_823D2448, meSetButtonMenuIgnoresCursor);

// meSetButtonMenuEnable(inst, enable, handle): the button menu ability (194) of the pinata scene behind a handle
// switched, when the handle is valid.
void meSetButtonMenuEnable(Inst* inst, uint32_t enable, uint32_t handle) {
  const uint32_t object = ui::uiXuiHandleManagerGetObj(Handles(inst), handle);
  if (ui::uiXuiHandleIsValid(object) == 0) {
    return;
  }
  void* const pinataScene = XuiClass_Scene_Pinata__GetObjectFromHandle(object);
  ui::uiXuiScenePinataModifyAbility(pinataScene, kAbilityButtonMenu, enable);
}
DETIP_NATIVE(sub_823D4820, meSetButtonMenuEnable);

// meSetStarMenuAbilities(inst, enable, handle): the star menu scene of the handle (not -1) has its abilities 81, 84
// and 80 enabled or not.
void meSetStarMenuAbilities(Inst* inst, uint32_t enable, uint32_t handle) {
  if (handle == kNone) {
    return;
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(Handles(inst), handle);
  if (object == 0) {
    return;
  }
  void* const scene = XuiClass_Scene_Pinata__GetObjectFromHandle(object);
  ui::uiXuiScenePinataModifyAbility(scene, 81, enable);
  ui::uiXuiScenePinataModifyAbility(scene, 84, enable);
  ui::uiXuiScenePinataModifyAbility(scene, 80, enable);
}
DETIP_NATIVE(sub_823D4880, meSetStarMenuAbilities);

// meStartFrontendFade(data): the frontend's notify callback; unless the frontend (its context) is in mode 3, its
// signposts' fade starts over 2 seconds.
void meStartFrontendFade(const game::gameNotifyData_s* data) {
  Inst* const frontend = static_cast<Inst*>(game::gameNotifyDataGetContext(data));
  if (frontend->mode == 3) {
    return;
  }
  frontend->fading = 1;
  frontend->fadeTime = 2.0f;  // 0x820E6F80
}
DETIP_NATIVE(sub_823D4908, meStartFrontendFade);

// meCloseScene(inst, handle): the scene behind *handle closed (when it still exists) and the handle set to -1.
void meCloseScene(Inst* inst, uint32_t* handle) {
  const uint32_t id = *handle;
  if (id == kNone) {
    return;
  }
  ui::uiXuiScene_s* const scene = SceneOf(inst, id);
  if (scene != nullptr) {
    ui::uiXuiSceneClose(scene);
  }
  *handle = kNone;
}
DETIP_NATIVE(sub_823D4DA0, meCloseScene);

// meEntitySceneControlPinataFrontendRefreshFrontend(inst): the star menu rebuilt now, or flagged for a refresh while it
// is busy.
void meEntitySceneControlPinataFrontendRefreshFrontend(Inst* inst) {
  const uint32_t object = ui::uiXuiHandleManagerGetObj(Handles(inst), inst->starMenu);
  ui::uiStarMenu_s* const menu = StarMenu__MeEnsureStarMenu(object);
  if (ui::uiStarMenuGetBusy(menu) != 0) {
    ui::uiStarMenuSetRefresh(menu, 1);
    return;
  }
  ui::uiStarMenuMeRefreshOrBuildMenu(menu, 0, 0, 0);
}
DETIP_NATIVE(sub_823D5540, meEntitySceneControlPinataFrontendRefreshFrontend);

// ---------------------------------------------------------------------------------------------------------------------
// Callbacks of the lists, the keyboard and the popups
// ---------------------------------------------------------------------------------------------------------------------

// meProcessOptionsListFinishedCallback(inst, result, choice): the options list closed: 1 keeps the choice and 0 or 1
// go to frontend mode 14; 2 and 3 notify event 4, 4 notifies event 3.
void meProcessOptionsListFinishedCallback(Inst* inst, uint32_t result, uint32_t choice) {
  switch (result) {
    case 1:
      inst->optionsChoice = choice;
      SetFrontendMode(inst, 14);
      break;
    case 0:
      SetFrontendMode(inst, 14);
      break;
    case 2:
    case 3:
      entitySceneControlPinataFrontendNotifyEx(inst, 4);
      break;
    case 4:
      entitySceneControlPinataFrontendNotifyEx(inst, 3);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823D4930, meProcessOptionsListFinishedCallback);

// meSearchListFinishedCallback(inst, result, choice): the search list closed: 1 keeps the choice and goes to frontend
// mode 29, 0 to mode 14; 2 and 3 notify event 4, 4 notifies event 3.
void meSearchListFinishedCallback(Inst* inst, uint32_t result, uint32_t choice) {
  switch (result) {
    case 1:
      inst->searchChoice = choice;
      SetFrontendMode(inst, 29);
      break;
    case 0:
      SetFrontendMode(inst, 14);
      break;
    case 2:
    case 3:
      entitySceneControlPinataFrontendNotifyEx(inst, 4);
      break;
    case 4:
      entitySceneControlPinataFrontendNotifyEx(inst, 3);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823D4990, meSearchListFinishedCallback);

// meKeyboardFinishedCallback(inst, result, first, second): 1 keeps both words; the other results clear the pending
// name and go to frontend mode 14 (0) or notify event 4 (2, 3) or 3 (4).
void meKeyboardFinishedCallback(Inst* inst, uint32_t result, uint32_t first, uint32_t second) {
  switch (result) {
    case 1:
      inst->keyboardResult[0] = first;
      inst->keyboardResult[1] = second;
      break;
    case 0:
      inst->namePending = 0;
      SetFrontendMode(inst, 14);
      break;
    case 2:
    case 3:
      inst->namePending = 0;
      entitySceneControlPinataFrontendNotifyEx(inst, 4);
      break;
    case 4:
      inst->namePending = 0;
      entitySceneControlPinataFrontendNotifyEx(inst, 3);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823D49F0, meKeyboardFinishedCallback);

// The frontend's options callback (inst, choice, value): 0 goes on to mode 25 after a name change or else 14, 1 keeps
// the value and goes to mode 28, 2 and 3 notify event 4 and 4 event 3 with the change forgotten. (The original's
// tail calls pass the value on in r5, which the callees do not read.)
void meFrontendOptionsCallback(Inst* inst, uint32_t choice, uint64_t value) {
  switch (choice) {
    case 0:
      inst->optionsOpen = 0;
      SetFrontendMode(inst, inst->namePending != 0 ? 25u : 14u);
      break;
    case 1:
      inst->searchChoice = static_cast<uint32_t>(value);
      SetFrontendMode(inst, 28);
      break;
    case 2:
    case 3:
    case 4:
      inst->namePending = 0;
      inst->optionsOpen = 0;
      entitySceneControlPinataFrontendNotifyEx(inst, choice == 4 ? 3u : 4u);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823D4A60, meFrontendOptionsCallback);

// meLoggedInPipFinishedCallback(inst): unless the scene's mode is 9, a frontend in mode 4 drops its pending pip and
// goes to mode 7.
void meLoggedInPipFinishedCallback(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  if (scene == nullptr || app::appSceneGetMode(scene) == 9) {
    return;
  }
  if (inst->mode != 4) {
    return;
  }
  inst->pip = kNone;
  SetFrontendMode(inst, 7);
}
DETIP_NATIVE(sub_823D4AF0, meLoggedInPipFinishedCallback);

// meClearPendingPip(inst): no pip pending.
void meClearPendingPip(Inst* inst) {
  inst->pip = kNone;
}
DETIP_NATIVE(sub_823D4B28, meClearPendingPip);

// mePipPanicFinishedCallback(inst): the pending pip dropped; outside modes 3 and 4 the frontend panics (reason 19).
void mePipPanicFinishedCallback(Inst* inst) {
  const int32_t mode = inst->mode;
  inst->pip = kNone;
  if (mode >= 3 && mode <= 4) {
    return;
  }
  PanicButton(inst, 19);
}
DETIP_NATIVE(sub_823D4B38, mePipPanicFinishedCallback);

// meLoggedInPipWipeProfileFinishedCallback(inst): in mode 15 the pip is dropped; a profile that has played is wiped
// (the player reset, saved to the default spot) and goes to mode 18, else to mode 14.
void meLoggedInPipWipeProfileFinishedCallback(Inst* inst) {
  if (inst->mode != 15) {
    return;
  }
  inst->pip = kNone;
  if (!ProfileHasPlayed()) {
    SetFrontendMode(inst, 14);
    return;
  }
  player::playerInstReset_8252C200(player::playerInstGetCurrentPlayer(), 1);
  player::playerInstReset_82593398();
  support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, 0, 0);
  SetFrontendMode(inst, 18);
}
DETIP_NATIVE(sub_823D4B60, meLoggedInPipWipeProfileFinishedCallback);

// meLoggedInPipWarnDestructiveActionProfileFinishedCallback(inst): in mode 16 the pip is dropped and the frontend goes
// to mode 18 for a profile that has played, else 14.
void meLoggedInPipWarnDestructiveActionProfileFinishedCallback(Inst* inst) {
  if (inst->mode != 16) {
    return;
  }
  inst->pip = kNone;
  SetFrontendMode(inst, ProfileHasPlayed() ? 18u : 14u);
}
DETIP_NATIVE(sub_823D4C48, meLoggedInPipWarnDestructiveActionProfileFinishedCallback);

// meLoggedInPipRecommendTutorialFinishedCallback(inst): in mode 17 the pip is dropped and the frontend goes to mode 18
// for a profile that has played, else 14.
void meLoggedInPipRecommendTutorialFinishedCallback(Inst* inst) {
  if (inst->mode != 17) {
    return;
  }
  inst->pip = kNone;
  SetFrontendMode(inst, ProfileHasPlayed() ? 18u : 14u);
}
DETIP_NATIVE(sub_823D4CD8, meLoggedInPipRecommendTutorialFinishedCallback);

// meLoggedInPipExplainJustForFunFinishedCallback(inst): in mode 6 the pip is dropped, the just for fun scene opens
// with its explanation and the frontend goes to mode 11; in mode 8 only the pip is dropped.
void meLoggedInPipExplainJustForFunFinishedCallback(Inst* inst) {
  const int32_t mode = inst->mode;
  if (mode == 6) {
    inst->pip = kNone;
    inst->sceneStep = 1;
    SetFrontendMode(inst, 11);
  } else if (mode == 8) {
    inst->pip = kNone;
  }
}
DETIP_NATIVE(sub_823D4D68, meLoggedInPipExplainJustForFunFinishedCallback);

// The popup's finished callback back to mode 7: the pip dropped, the popup closed.
void mePopupFinishedToMode7(Inst* inst) {
  inst->pip = kNone;
  ClosePopup(inst);
  SetFrontendMode(inst, 7);
}
DETIP_NATIVE(sub_823D5168, mePopupFinishedToMode7);

// The popup's finished callback back to mode 2: the pip dropped, the popup closed.
void mePopupFinishedToMode2(Inst* inst) {
  inst->pip = kNone;
  ClosePopup(inst);
  SetFrontendMode(inst, 2);
}
DETIP_NATIVE(sub_823D54B0, mePopupFinishedToMode2);

// meEntitySceneControlPinataFrontendBadProfileWarning(inst): the bad profile popup (event 270) shown and the profile
// marked bad; mode 4 goes to 7, mode 0 to 2, and mode 10 in a game session of mode 2 sets the session mode 3.
void meEntitySceneControlPinataFrontendBadProfileWarning(Inst* inst) {
  inst->pip = kNone;
  Popup(&inst->popup, nullptr, inst, kEventProfilePopup, nullptr, nullptr);
  *ui::uiGameGetBadProfile() = 1;
  const int32_t mode = inst->mode;
  if (mode == 4) {
    SetFrontendMode(inst, 7);
  } else if (mode == 10) {
    if (game::gameSessionGetWorkspace()->mode == 2) {
      game::meGameSessionSetMode(3);
    }
  } else if (mode == 0) {
    SetFrontendMode(inst, 2);
  }
}
DETIP_NATIVE(sub_823D51F8, meEntitySceneControlPinataFrontendBadProfileWarning);

// meEntitySceneControlPinataFrontendLostEthernetConnectionWarning(inst): the pip dropped, the frontend refreshed, and
// on to mode 14 for a profile that has played, else 18.
void meEntitySceneControlPinataFrontendLostEthernetConnectionWarning(Inst* inst) {
  inst->pip = kNone;
  meEntitySceneControlPinataFrontendRefreshFrontend(inst);
  SetFrontendMode(inst, ProfileHasPlayed() ? 14u : 18u);
}
DETIP_NATIVE(sub_823D52B0, meEntitySceneControlPinataFrontendLostEthernetConnectionWarning);

// meEntitySceneControlPinataFrontendCancelSaveWarningFromName(inst): the pip dropped, the frontend refreshed, and on
// to mode 14 for a profile that has played, else 19.
void meEntitySceneControlPinataFrontendCancelSaveWarningFromName(Inst* inst) {
  inst->pip = kNone;
  meEntitySceneControlPinataFrontendRefreshFrontend(inst);
  SetFrontendMode(inst, ProfileHasPlayed() ? 14u : 19u);
}
DETIP_NATIVE(sub_823D5338, meEntitySceneControlPinataFrontendCancelSaveWarningFromName);

// meEntitySceneControlPinataFrontendCancelSaveWarningFromOptions(inst): the pip dropped and the frontend refreshed;
// for a profile that has played the star menu navigates back to its scene (when it has a valid one) or closes, and
// the drive the first save unit holds on to is let go.
void meEntitySceneControlPinataFrontendCancelSaveWarningFromOptions(Inst* inst) {
  inst->pip = kNone;
  meEntitySceneControlPinataFrontendRefreshFrontend(inst);
  if (!ProfileHasPlayed()) {
    return;
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(Handles(inst), inst->starMenu);
  ui::uiStarMenu_s* const menu = StarMenu__MeEnsureStarMenu(object);
  auto* const menuScene = reinterpret_cast<ui::uiXuiScene_s*>(menu);
  const uint32_t back = ui::uiXuiSceneGetBackScene(menuScene);
  if (back != kNone && back != 0xEEEEEEEEu && (back & 0xFFFF0000u) < 0x00960000u) {
    ui::uiXuiSceneNavigateBackToScene(menuScene, back, 0);
  } else {
    ui::uiXuiSceneClose(menuScene);
  }
  scene::scenePinataSavingUnit_s& unit = scene::scenePinataSavingGetWorkspace()->units[0];
  app::appMainFileReservedDevice_s* const device = unit.reservedDevice;
  if (device != nullptr) {
    app::appMainFileReservedDeviceClear(device);
    unit.reservedDevice = nullptr;
  }
}
DETIP_NATIVE(sub_823D53C0, meEntitySceneControlPinataFrontendCancelSaveWarningFromOptions);

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

// Message 163 (after a load): the camera avatar made again where the frontend's camera was and the two point camera
// set on it; the garden's first cursor taken over (its pips stopped and the can do counts counted once unless it is
// busy or taken already) and pointed at the frontend.
void RebuildCamera(Inst* inst) {
  inst->cameraPos = inst->params.cameraPos;
  inst->cameraRot = {inst->params.cameraPitch, inst->params.cameraYaw, 0.0f};
  const ml::mlVec pos = {0.0f, 0.0f, 0.0f};
  const ml::mlRot_s rot = {0.0f, 0.0f, 0.0f};
  avatar::avatarInst_s* const avatar = support::supportActorCreateFromStatsTag(inst->base.scene, &pos, &rot, inst->params.cameraTag);
  inst->cameraAvatar = avatar;
  entity::entityBodyPincamSetLineOfSightUnknown678(CameraBody(avatar), 0);
  // The camera's rotation is the second point support reads (three floats, as a vector).
  support::supportCameronTwoPointCam(&inst->cameraAvatar->objectInstance, &inst->cameraPos, reinterpret_cast<const ml::mlVec*>(&inst->cameraRot), 0);
  static_cast<pinatajuice::pinatajuiceInst_s*>(inst->cameraAvatar->_teamData.get())->objToNotifyOnSceneInsert = reinterpret_cast<avatar::avatarInst_s*>(inst);
  app::appScene_s* const scene = inst->base.scene;
  cursor::cursorInst_s* const cursor = scene != nullptr ? scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0) : nullptr;
  inst->cursor = cursor;
  cursor::cursorUi_s* const ui = cursor::cursorInstGetUi(cursor);
  TakeCursor(ui);
  cursor::cursorUiSetFrontend(ui, inst);
  inst->cameraReady = 1;
}

// Message 253, the camera avatar moved by the game: it goes back to the frontend's camera position and rotation, the
// camera and view are updated, the signposts found again and the cursor put at the frontend's cursor position.
void RestoreCamera(Inst* inst) {
  actor::actorPosSet(inst->cameraAvatar, &inst->cameraPos);
  avatar::avatarInst_s* const avatar = inst->cameraAvatar;
  avatar::avatarRotSetPYR(avatar, &inst->cameraRot);
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  if (body != nullptr) {
    actor::actorBodyRotationClearWantedRotation(body);
  }
  entity::entityBodyPincamInstUpdateCamPosRot(CameraBody(inst->cameraAvatar));
  cam::camMainGetWorkspace()->viewIsDirty = 1;
  cam::meCalculateView();
  meGetSignposts(inst);
  PlaceCursor(inst);
}

// Message 246, controllers changed: losing the signed in user's controller panics (3), unless in mode 3 with no
// profile; otherwise the factory names the first user now missing (line 250). The message is marked handled.
void ControllersChanged(Inst* inst, entitySceneControlPinataFrontendMsgControllers_s* msg) {
  constexpr uint32_t kLineUserLeft = 250;
  const uint32_t user = SignedInUser();
  const uint32_t mask = (user & 0x20) != 0 ? 0u : (1u << (user & 0x1F));
  if ((mask & msg->lost) != 0) {
    if (inst->mode != 3 || game::gameProfileGetSignedIn() != 0) {
      PanicButton(inst, 3);
    }
    msg->handled = 1;
    return;
  }
  if (msg->handled == 0 && game::gameProfileGetSignedIn() != 0) {
    const uint32_t missing = msg->missing;
    for (uint32_t i = 0; i < 4; ++i) {
      if (((1u << i) & missing) != 0) {
        SayUserLine(i, kLineUserLeft);
        break;
      }
    }
  }
  msg->handled = 1;
}

// entitySceneControlPinataFrontend_meInstMessage(inst, msg): the frontend's messages: 135 a profile signed in (the pip
// popup, or a panic (19) outside modes 3 and 4 when signed out), 138 a live error shown, 139 a user signed in named by
// the factory (line 249), 163 the camera rebuilt after a load, 182 leaves mode 12 for 9, 245 and 246 panics for lost
// controllers, 249 and 250 panic (7, 6) for their reason 1, 251 and 252 panic (19) outside modes 3 and 4, 253 puts
// the camera back, 669 answers with the frontend's load block and 670 sets its kind and who. Then the scene
// controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kLineUserJoined = 249;
  switch (msg->id) {
    case 135: {
      const uint8_t state = AsMsg<entitySceneControlPinataFrontendMsgSignIn_s>(msg)->state;
      inst->signInState = state;
      if (game::gameProfileGetSignedIn() == 0) {
        break;
      }
      if (state != 0) {
        inst->namePending = 0;
        inst->optionsOpen = 0;
        Popup(nullptr, &inst->pip, inst, 242, PopupCallback<mePipPanicFinishedCallback>, inst);
      } else if (!InProfileModes(inst)) {
        PanicButton(inst, 19);
      }
      break;
    }
    case 138:
      inst->signInState = 2;
      support::supportPinataMsg_meShowLiveError(msg, &inst->popup, &inst->pip, inst, PopupCallback<meEntitySceneControlPinataFrontendBadProfileWarning>, inst);
      break;
    case 139: {
      auto* const joined = AsMsg<entitySceneControlPinataFrontendMsgUser_s>(msg);
      if (joined->handled != 0 || game::gameProfileGetSignedIn() == 0 || live::liveUserGroupIsSignedIn(joined->user) == 0) {
        break;
      }
      SayUserLine(joined->user, kLineUserJoined);
      joined->handled = 1;
      break;
    }
    case 163:
      RebuildCamera(inst);
      break;
    case 182:
      if (inst->mode == 12) {
        SetFrontendMode(inst, 9);
      }
      break;
    case 245: {
      auto* const flag = AsMsg<entitySceneControlPinataFrontendMsgFlag_s>(msg);
      if (flag->value != 0) {
        PanicButton(inst, 2);
        flag->handled = 1;
      }
      break;
    }
    case 246:
      ControllersChanged(inst, AsMsg<entitySceneControlPinataFrontendMsgControllers_s>(msg));
      break;
    case 249:
      if (AsMsg<entitySceneControlPinataFrontendMsgFlag_s>(msg)->value == 1) {
        PanicButton(inst, 7);
      }
      break;
    case 250:
      if (AsMsg<entitySceneControlPinataFrontendMsgFlag_s>(msg)->value == 1) {
        PanicButton(inst, 6);
      }
      break;
    case 251:
    case 252:
      if (!InProfileModes(inst)) {
        PanicButton(inst, 19);
      }
      break;
    case 253:
      if (AsMsg<entitySceneControlPinataFrontendMsgAvatar_s>(msg)->avatar.get() == inst->cameraAvatar.get()) {
        RestoreCamera(inst);
      }
      break;
    case 669:
      AsMsg<entitySceneControlPinataFrontendMsgGetLoad_s>(msg)->load = &inst->load;
      break;
    case 670: {
      const auto* const set = AsMsg<entitySceneControlPinataFrontendMsgSetLoad_s>(msg);
      inst->load.kind = set->kind;
      inst->load.who = set->who;
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823D1598, meInstMessage);

// ---------------------------------------------------------------------------------------------------------------------
// meSetFrontendMode's steps
// ---------------------------------------------------------------------------------------------------------------------

// What leaving a mode undoes (mode is the one coming).
void LeaveFrontendMode(Inst* inst, int32_t old, uint32_t mode) {
  switch (old) {
    case 3:
      PlaceCursor(inst);
      meCloseScene(inst, &inst->frontendScene);
      break;
    case 6:
      if (static_cast<int32_t>(mode) != 8 && static_cast<int32_t>(mode) != 11) {
        TakeCursorAndTarget(inst);
      }
      SetSignpostsButtonMenu(inst, 0);
      break;
    case 10:
      TakeCursorAndTarget(inst);
      LeaveSignpost(inst);
      break;
    case 9:
      LeaveSignpost(inst);
      break;
    case 12:
      ProfilePopup(inst);
      cursor::cursorMarkerRecoil(cursor::cursorInstGetUi(FrontendCursor(inst)), 0, 0);
      break;
    case 13:
      cursor::cursorMarkerRecoil(cursor::cursorInstGetUi(FrontendCursor(inst)), 0, 0);
      break;
    case 18:
    case 19:
    case 23:
      meSetButtonMenuEnable(inst, 1, inst->starMenu);
      break;
    case 20:
    case 21:
    case 22:
      meSetStarMenuAbilities(inst, 1, inst->starMenu);
      break;
    case 28:
    case 29:
      ui::uiGamePlayBackScene(0, inst->loadingScene);
      inst->loadingScene = kNone;
      break;
    default:
      break;
  }
}

// Mode 0, the start: by the bad profile state straight on to mode 2 (state 0) or mode 7 (1, 12, 18 and 19), or a
// popup about the profile whose end goes on to mode 2 or 7, the button menu then ignoring the cursor. The state is 1
// afterwards.
void EnterStart(Inst* inst) {
  struct StatePopup {
    uint32_t event;  // 0: none
    game::gameEventPopupFunc callback;
  };
  constexpr game::gameEventPopupFunc kToMode2 = PopupCallback<mePopupFinishedToMode2>;
  constexpr game::gameEventPopupFunc kToMode7 = PopupCallback<mePopupFinishedToMode7>;
  static constexpr StatePopup kPopups[] = {
      {0, nullptr},     {0, nullptr},   {52, kToMode2},  {226, kToMode2}, {23, kToMode7},  {22, kToMode7},
      {23, kToMode2},   {22, kToMode2}, {81, kToMode7},  {80, kToMode7},  {100, kToMode7}, {69, kToMode7},
      {0, nullptr},     {69, kToMode7}, {0, nullptr},    {0, nullptr},    {0, nullptr},    {242, kToMode2},
  };
  inst->subScene = kNone;
  uint32_t* const badProfile = ui::uiGameGetBadProfile();
  const uint32_t state = *badProfile;
  switch (state) {
    case 0:
      SetFrontendMode(inst, 2);
      break;
    case 1:
    case 12:
    case 18:
    case 19:
      SetFrontendMode(inst, 7);
      break;
    default:
      if (state < std::size(kPopups) && kPopups[state].event != 0) {
        Popup(&inst->popup, &inst->pip, inst, kPopups[state].event, kPopups[state].callback, inst);
        meSetButtonMenuIgnoresCursor(inst);
      }
      break;
  }
  *badProfile = 1;
}

// Mode 3, the frontend's scene up: the popup closed, no sub scene or star menu, session kind 2, the typed name
// cleared and every signpost showing its own texture.
void EnterFrontend(Inst* inst) {
  meCloseScene(inst, &inst->popup);
  inst->subScene = kNone;
  inst->starMenu = kNone;
  inst->load.sessionKind = 2;
  inst->keyboardText[0] = 0;
  for (avatar::avatarInst_s* const signpost : inst->signposts) {
    if (signpost != nullptr) {
      entity::entityAvatarPinataSignpostShowOwnTexture(signpost);
    }
  }
}

// Mode 4, the profile check: its popup and the title garden's pinatas sent away; without tag 36 usable on to mode 7.
// With a profile that can save, unless a pip is pending, character 1 greets the user by name (line 242 when the
// profile signed in as 1, else 98), meLoggedInPipFinishedCallback hearing when it is done; without one, a signed in
// user whose +4 word is 0 goes on to mode 7 and anyone else gets popup 99.
void EnterProfileCheck(Inst* inst) {
  constexpr uint32_t kCharacterGreeting = 1;
  constexpr uint32_t kLineWelcome = 98;
  constexpr uint32_t kLineWelcomeBack = 242;
  constexpr uint32_t kEventNoSaveProfile = 99;
  ProfilePopup(inst);
  const uint32_t user = SignedInUser();
  TitleGarden_s* const title = TitleGarden();
  for (entitySceneControlPinataTitleGardenSlot_s& slot : title->slots) {
    slot.leaveNow = 1;
  }
  // Natively a garden that is to be opened by itself is not held up by the greeting either.
  if (support::supportPinataTagIsUsable(kTagLive) == 0 || (debug::debugLoadGardenWanted() && game::gameProfileIsAvailableForSave() != 0)) {
    SetFrontendMode(inst, 7);
    return;
  }
  if (game::gameProfileIsAvailableForSave() != 0) {
    if (inst->pip != kNone) {
      return;
    }
    ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
    ui::uiLocTextArgListAddTextArg(args, live::liveUserGroupGetName(user), 16);
    const uint32_t line = inst->signInState == 1 ? kLineWelcomeBack : kLineWelcome;
    // r5 is the original's li -1.
    inst->pip = game::gameEventSendCharacterFromTableEx(kCharacterGreeting, line, kNone, 0, inst, 0, PopupCallback<meLoggedInPipFinishedCallback>, inst, args, 0, 0, 1, 1, kNone, 0, kNone);
    ui::uiLocTextArgListRelease(args);
    return;
  }
  if (live::liveUserGroupIsSignedIn(user) != 0 && live::liveUserGroupGetUserWord4(user) == 0) {
    SetFrontendMode(inst, 7);
    return;
  }
  PipPopup(inst, kEventNoSaveProfile, PopupCallback<meLoggedInPipFinishedCallback>);
}

// Mode 5, back to the garden: the autosave cleared, the profile popup, the frontend's button menu set up, the cursor
// handed back and its tool bag's targets ticked; on to mode 6.
void EnterBackToGarden(Inst* inst) {
  scene::scenePinataSavingAutoSaveSet(0, nullptr, nullptr);
  ProfilePopup(inst);
  cursor::cursorUi_s* const ui = cursor::cursorInstGetUi(FrontendCursor(inst));
  meSetUpFrontendButtonMenu(inst);
  HandBackCursor(ui);
  cursor::cursorToolBagTickTargets(cursor::cursorInstGetTarget(FrontendCursor(inst)));
  SetFrontendMode(inst, 6);
}

// Mode 7: with no player, or with a player whose cursor (by the session key in its first byte) the scene's cursors do
// not have, back to mode 2; else on to mode 5 once the camera was made again.
void EnterCheckPlayer(Inst* inst) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  app::appScene_s* const scene = inst->base.scene;
  if (player == nullptr) {
    SetFrontendMode(inst, 2);
    return;
  }
  if (scene != nullptr && cursor::cursorMainGetCursor(scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)), player::playerInstGetKey(player)) == nullptr) {
    SetFrontendMode(inst, 2);
    return;
  }
  if (inst->cameraReady == 0) {
    return;
  }
  SetFrontendMode(inst, 5);
}

// Mode 8, a signpost chosen: the camera avatar told to go to it (message 241: the signpost, the camera position for
// it and 1), the signpost's button menu off, the current can do set's counts up one for set 0 or 1, the title
// garden's animals kept from the cursor, the cursor held once, and a signpost of tag 2170 to 2176 (not 2172) showing
// the frontend's asset texture.
void EnterSignpostChosen(Inst* inst) {
  constexpr uint32_t kMsgGoToSignpost = 241;
  constexpr uint32_t kTagUntextured = 2172;
  avatar::avatarInst_s* const camera = inst->cameraAvatar;
  entitySceneControlPinataFrontendMsgGoToSignpost_s msg;
  obj::objMsgInit(&msg.header, kMsgGoToSignpost);
  msg.signpost = inst->signpost;
  msg.flag = 1;
  msg.pos = inst->params.signpostCameraPos;
  SendMsg(&camera->objectInstance, &msg.header);
  support::supportPinataMsg_Send_AbilityModify(inst->signpost, kAbilityButtonMenu, 0);
  const int32_t current = ui::uiGameCanDoGetCurrentSet();
  if (current == 0 || current == 1) {
    ui::uiGameCanDoSet_s* const set = ui::uiGameCanDoGetSet(static_cast<uint32_t>(current));
    set->counts[kCanDoSignpost / 4] += 1;
    ++set->holdCount;
  }
  TitleGarden()->cursorHold = 1;
  cursor::cursorInst_s* const cursor = FrontendCursor(inst);
  int32_t* const held = cursor::cursorInstGetFrontendHeld(cursor);
  if (*held == 0) {
    int32_t* const holds = cursor::cursorInstGetHoldCount(cursor);
    const int32_t count = *holds;
    *held = 1;
    *holds = count + 1;
  }
  avatar::avatarInst_s* const chosen = inst->signpost;
  const uint32_t kind = static_cast<uint32_t>(chosen->_pinata.tag) - static_cast<uint32_t>(kSignpostTagFirst);
  if (kind <= 6 && kind != kTagUntextured - static_cast<uint32_t>(kSignpostTagFirst)) {
    entity::entityAvatarPinataSignpostShowAssetTexture(chosen, inst->params.signpostTexture);
  }
}

// Mode 18, a name typed: the star menu's button menu off and the guide's keyboard run for the profile's name, its
// default text the frontend's "SaveGameDefaultText" with the user's name, its title and description the frontend's
// texts, into the typed name (28 characters).
void EnterNameKeyboard(Inst* inst) {
  constexpr uint32_t kTextChars = 256;
  constexpr uint32_t kKeyboardChars = 28;
  meSetButtonMenuEnable(inst, 0, inst->starMenu);
  const char16_t* const name = live::liveUserGroupGetName(SignedInUser());
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(args, name, static_cast<uint32_t>(xapi::lstrlenW(name) + 1));
  char16_t defaultText[kTextChars];
  char16_t title[kTextChars];
  char16_t description[kTextChars];
  const char16_t* const parsed = ui::uiLocTextPinataGetParsedText(inst->textAid, kNameFrontend, "SaveGameDefaultText", args);
  gl::glStringUnicodePrintf(defaultText, kTextChars, u"%s", parsed);  // 0x8212D438
  inst->keyboardText[0] = 0;
  libcmt::wcsncpy_s(title, kTextChars, ui::uiLocTextGetText(inst->textAid, kNameFrontend, "SaveGameTitleText"), kTextChars - 1);
  libcmt::wcsncpy_s(description, kTextChars, ui::uiLocTextGetText(inst->textAid, kNameFrontend, "SaveGameDescriptionText"), kTextChars - 1);
  app::appMainGuideRunKeyboard(kNone, 0, defaultText, title, description, inst->keyboardText, kKeyboardChars, 0, 0, 1);
  ui::uiLocTextArgListRelease(args);
}

// A list scene of the frontend made by XuiSystem_c::CreateScene over `parent`, with the user, the frontend and the
// scene's own block.
uint32_t CreateListScene(Inst* inst, uint32_t id, uint32_t parent, void* block) {
  uint32_t created = 0;
  ui::uiXuiSceneCreateInit_s init{};
  init.parent = parent;
  init.user = static_cast<uint8_t>(SignedInUser());
  init.rendersToTexture = 0;
  init.owner = &inst->base.objInstance;
  init.data = block;
  return ui::uiXuiSystemCreateScene(inst->xuiSystem, id, &created, &init, 0, 0);
}

// The scene of a handle navigated on to a new scene.
void NavigateTo(Inst* inst, uint32_t handle, uint32_t scene) {
  ui::uiXuiScene_s* const from = SceneOf(inst, handle);
  ui::uiXuiSceneNavigateToScene(from, scene);
}

// A list scene over the star menu, its block filled by the caller.
void OpenStarMenuList(Inst* inst, uint32_t id, void* block) {
  const uint32_t scene = CreateListScene(inst, id, inst->starMenu, block);
  NavigateTo(inst, inst->starMenu, scene);
}

// Mode 26, the options: unless they are open already, the options scene (111) with its block (meFrontendOptionsCallback,
// the frontend, the session kind, and the keyboard's result while a name is pending) over the star menu, or over the
// name's scene while a name is pending. The search choice is forgotten either way.
void EnterOptions(Inst* inst) {
  constexpr uint32_t kSceneOptions = 111;
  if (inst->optionsOpen == 0) {
    entitySceneControlPinataFrontendOptionsBlock_s block{};
    block.inst = inst;
    block.keyboardResult[0] = 0;
    block.callback = meFrontendOptionsCallback;
    block.sessionKind = inst->load.sessionKind;
    block.keyboardResult[1] = 0;
    uint32_t parent;
    if (inst->namePending != 0) {
      block.keyboardResult[0] = inst->keyboardResult[0];
      block.keyboardResult[1] = inst->keyboardResult[1];
      parent = inst->nameParent;
    } else {
      parent = inst->starMenu;
    }
    inst->optionsScene = CreateListScene(inst, kSceneOptions, parent, &block);
    NavigateTo(inst, parent, inst->optionsScene);
    inst->optionsOpen = 1;
  }
  inst->searchChoice = kNone;
}

// Modes 28 and 29, a live game chosen: the live session's properties let go when in use, the load set up as a live
// game (7) for the user and the search choice, the game session given join mode 2, the kind (none for a session
// flagged just for fun), the user (the first live user when none is signed in) and the choice, flagged 4 and set to
// mode 1, and the loading scene (143) opened.
void EnterLiveGame(Inst* inst) {
  constexpr int32_t kLoadLiveGame = 7;
  constexpr uint32_t kSceneLoading = 143;
  if (game::gameLiveSessionPropertiesInUse() != 0) {
    game::gameLiveSessionPropertiesSetMode(0);
  }
  game::gameSession_s* const session = game::gameSessionGetWorkspace();
  const uint32_t choice = inst->searchChoice;
  const uint32_t kind = inst->load.sessionKind;
  inst->load.kind = kLoadLiveGame;
  session->joinMode = 2;
  inst->load.choice = choice;
  session->kind = kind;
  inst->load.who.user = SignedInUser();
  uint32_t user = SignedInUser();
  if (user == kNone) {
    user = live::liveUserGroupGetFirstUser();
  }
  session->user = user;
  const uint32_t flags = session->flags;
  if ((flags & 1) != 0) {
    session->kind = 0;
  }
  session->choice = choice;
  session->flags = flags | 4;
  game::meGameSessionSetMode(1);
  inst->loadingScene = OpenFrontendScene(ui::uiSystemInstGetXuiSystem(), kSceneLoading, nullptr, SignedInUser(), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// The signposts' neighbours
// ---------------------------------------------------------------------------------------------------------------------

constexpr float kQuarterTurn = std::bit_cast<float>(0x3FC90FDBu);            // 0x82161234: pi / 2
constexpr float kMinusQuarterTurn = std::bit_cast<float>(0xBFC90FDBu);       // 0x82161230: -pi / 2
constexpr float kHalfTurn = std::bit_cast<float>(0x40490FDBu);               // 0x8216123C: pi
constexpr float kThreeQuarterTurn = std::bit_cast<float>(0x4096CBE4u);       // 0x82161470: 3 pi / 2
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0: 0.49999999
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);       // 0x821612B0: 2 pi from a float

// The signpost search's filter (the record at 0x820DA08C: nothing asked for, nothing ignored) and the origin it
// searches from (mlVecConstOrigin).
constexpr scene::scenePinataSearchFlags_s kSignpostSearchFilter = {0, 0, 0};
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

// An arc of yaw from one angle to another, in radians.
struct YawArc {
  float from;
  float to;
};

// A direction of the camera's view: its entry in a signpost's neighbours, its narrow arc (the half width either side
// of the direction) and its quarter.
struct SignpostDirection {
  uint32_t entry;
  YawArc narrow;
  YawArc quarter;
};

// The four directions in the original's order: ahead (entry 0), a quarter turn (2), behind (1) and three quarters
// (3). The first narrow arc starts at the negated half width, as the original's fneg has it.
SignpostDirection Direction(uint32_t index, float halfWidth) {
  switch (index) {
    case 0:
      return {0, {-halfWidth, halfWidth}, {kMinusQuarterTurn, kQuarterTurn}};
    case 1:
      return {2, {kQuarterTurn - halfWidth, halfWidth + kQuarterTurn}, {0.0f, kHalfTurn}};
    case 2:
      return {1, {kHalfTurn - halfWidth, halfWidth + kHalfTurn}, {kQuarterTurn, kMinusQuarterTurn}};
    default:
      return {3, {kThreeQuarterTurn - halfWidth, halfWidth + kThreeQuarterTurn}, {kHalfTurn, 0.0f}};
  }
}

// An angle in turns wrapped by its whole turns (rounded from just under a half below it) and back to radians, the
// compiler's inlined fmodf by 2 pi.
float WrapTurns(float turns) {
  const double whole = static_cast<double>(static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf)));
  return static_cast<float>((static_cast<double>(turns) - whole) * kTwoPi);
}

// Whether a yaw lies in an arc, both wrapped from the arc's start: 1 when the offset is not negative and short of the
// arc's span, by the original's fsel pair.
int32_t InArc(float yaw, const YawArc& arc) {
  const float span = WrapTurns((arc.to - arc.from) * ml::kInverseTwoPi);
  const float offset = WrapTurns((yaw - arc.from) * ml::kInverseTwoPi);
  const float belowSpan = offset >= span ? 0.0f : 1.0f;
  return ml::fpu::ConvertToInt32TowardZero(offset >= 0.0f ? belowSpan : 0.0f);
}

// A neighbour offered to a direction's entry: taken when the entry is empty, when it is in the narrow arc and the
// entry's is not, or when both are alike and it is nearer.
void OfferNeighbour(entitySceneControlPinataFrontendNeighbour_s* entry, uint32_t index, float distance, int32_t narrow) {
  if (entry->found != 0) {
    const int32_t entryNarrow = static_cast<int32_t>(entry->narrow);
    if (narrow == 0 && entryNarrow != 0) {
      return;
    }
    const bool better = narrow != 0 && entryNarrow == 0;
    if (!better && !(distance < entry->distance)) {
      return;
    }
  }
  entry->distance = distance;
  entry->index = index;
  entry->found = 1;
  entry->narrow = static_cast<uint32_t>(narrow);
}

// The neighbours of signpost `self` within range, each offered to the direction it lies in from the camera's yaw.
void FindSignpostNeighbours(Inst* inst, uint32_t self, avatar::avatarInst_s* selfSignpost, float cameraYaw) {
  entitySceneControlPinataFrontendNeighbour_s* const block = inst->neighbours[self];
  ml::mlVec selfPos;
  avatar::avatarPosGet(selfSignpost, &selfPos);
  for (uint32_t other = 0; other < kFrontendSignposts; ++other) {
    avatar::avatarInst_s* const signpost = inst->signposts[other];
    if (signpost == nullptr || other == self) {
      continue;
    }
    ml::mlVec otherPos;
    avatar::avatarPosGet(signpost, &otherPos);
    const float range = inst->neighbourRange;
    const ml::mlVec offset = otherPos - selfPos;
    const float distance = Length(offset);
    if (range < distance) {
      continue;
    }
    const float halfWidth = inst->neighbourArcDegrees * ml::kDegreesToRadians;
    float yaw = 0.0f;
    ml::mlVecGetYaw(&offset, &yaw);
    const float relativeYaw = yaw - cameraYaw;
    for (uint32_t index = 0; index < kFrontendDirections; ++index) {
      const SignpostDirection direction = Direction(index, halfWidth);
      const int32_t narrow = InArc(relativeYaw, direction.narrow);
      if (narrow == 0 && InArc(relativeYaw, direction.quarter) == 0) {
        continue;
      }
      OfferNeighbour(&block[direction.entry], other, distance, narrow);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The tick's steps
// ---------------------------------------------------------------------------------------------------------------------

// Whether the camera avatar is still on its way to where it was sent.
bool CameraTravelling(const Inst* inst) {
  return entity::entityBodyPincamGetBlending(CameraBody(inst->cameraAvatar)) != 0;
}

// Mode 6 of the tick: with Live usable the System Link signpost (tag 2174) is enabled (ability 83) while the user is
// signed in and the network linked, the online signpost (2173) while the user is online ready; one whose state
// changes gets its cross icon set or cleared.
void UpdateOnlineSignposts(Inst* inst) {
  const auto match = [](avatar::avatarInst_s* signpost, uint32_t enabled) {
    if (enabled == static_cast<uint32_t>(support::supportPinataMsg_Send_AbilityQuery(signpost, kAbilityEnabled, 0, player::playerMainGetHost()))) {
      return;
    }
    support::supportPinataMsg_Send_AbilityModify(signpost, kAbilityEnabled, enabled);
    meSetCrossIcon(signpost, enabled);
  };
  if (support::supportPinataTagIsUsable(kTagLive) == 0) {
    return;
  }
  const uint32_t user = SignedInUser();
  uint32_t linked = 0;
  if (platform::online::GetSignInState(user) != platform::online::SignInState::kNotSignedIn) {
    linked = live::liveSystemLinkGetMode() == 2 ? 1u : 0u;
  }
  match(inst->signposts[4], linked);
  const uint32_t ready = static_cast<uint32_t>(support::IsUserOnlineReady(user));
  match(inst->signposts[3], ready);
}

// The tick's camera avatar step: ticked at its scene's rate by its class, its matrix, proximity sphere and partition
// updated (unless it is a static object of the partition, its +856), and the main camera's view made again.
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(avatar::avatarInst_s, _partition.instance.staticObject) == 856 && offsetof(avatar::avatarInst_s, _pinata.tag) == 132);
#endif
void TickCameraAvatar(Inst* inst) {
  avatar::avatarInst_s* const camera = inst->cameraAvatar;
  if (camera == nullptr) {
    return;
  }
  app::appScene_s* const scene = camera->scene;
  if (scene == nullptr) {
    return;
  }
  const float step = SceneStep(scene);
  camera->_timer.secs = camera->_timer.scalar * step;
  reinterpret_cast<const avatar::avatarFunc_s*>(camera->objectInstance.func.get())->tickX(camera);
  avatar::avatarMtxBuild(camera);
  avatar::avatarExtentUpdateProximitySphereScale(camera);
  if (camera->_partition.instance.staticObject == 0) {
    avatar::avatarPartitionUpdateOccupancy(camera, 0);
  }
  cam::camMainGetWorkspace()->viewIsDirty = 1;
  cam::meCalculateView();
}

// The tick's fade of the signposts: counted down on the scene's clock while it lasts; once over in mode 6 the
// signposts show their own textures again and the button menu is set up anew.
void TickSignpostFade(Inst* inst) {
  constexpr float kFadeOver = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0: 0.001
  if (inst->fading == 0) {
    return;
  }
  if (!(inst->fadeTime < kFadeOver)) {
    scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->fadeTime);
  }
  if (inst->mode != 6) {
    return;
  }
  if (!(inst->fadeTime < kFadeOver)) {
    return;
  }
  for (avatar::avatarInst_s* const signpost : inst->signposts) {
    if (signpost != nullptr) {
      entity::entityAvatarPinataSignpostShowOwnTexture(signpost);
    }
  }
  meSetUpFrontendButtonMenu(inst);
  inst->fading = 0;
}

// Mode 18 of the tick, once the guide's keyboard is gone: no name goes to mode 22. A name of "Pinata People" (any
// case) plays the elephant fart, sets player stat 9130 (which opens signpost 2177) and marks it; in just for fun mode
// the name gets the frontend's "SaveGameJff" text appended. Then on to choosing a device (19).
void TickNameTyped(Inst* inst) {
  constexpr uint32_t kGuideKeyboard = 2;
  constexpr uint32_t kStatPinataPeople = 9130;
  constexpr uint32_t kNameChars = 40;
  if ((app::appMainGuideGetActiveBlades() & kGuideKeyboard) != 0) {
    return;
  }
  char16_t* const name = inst->keyboardText;
  if (name[0] == 0) {
    SetFrontendMode(inst, 22);
    return;
  }
  if (libcmt::wcsicoll(name, kNamePinataPeople) == 0) {
    char cue[kCueNameBytes];
    CopyCueName(cue, kCueElephantFart, 23);
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatPinataPeople, 1);
    PlayCueByToken(app::appSceneGetActiveScene(), cue);
    ui::uiGameSetPinataPeopleNamed(1);
  }
  if (player::playerInstGetJustForFunFlag() != 0) {
    const char16_t* const jff = ui::uiLocTextGetText(inst->textAid, kNameFrontend, "SaveGameJff");
    // Retail quirk: the name is printed into itself.
    gl::glStringUnicodePrintf(name, kNameChars, u"%ls %ls", name, jff);  // 0x82130FD4
  }
  SetFrontendMode(inst, 19);
}

// Mode 19 of the tick, once the device selector is done: a connected device with a profile that can save is reserved
// for the autosave and the game loads (27); otherwise the save is cancelled (21).
void TickSaveDevice(Inst* inst) {
  fs::fsGameDeviceWorkspace_s* const device = fs::fsGameDeviceGetWorkspace();
  if (device->deviceChanged != 0) {
    return;
  }
  if (fs::fsGameDeviceIsValidDeviceId(&device->deviceId) != 0 && game::gameProfileIsAvailableForSave() != 0) {
    scene::scenePinataSavingAutoSaveReserveDrive(0, device->deviceId);
    SetFrontendMode(inst, 27);
    return;
  }
  SetFrontendMode(inst, 21);
}

// Modes 28 and 29 of the tick, a live game being joined: without a profile the game session leaves mode 2 for 3 and
// the frontend goes back to mode 10; else once the live session is active the loading border opens (30), and when it
// failed the frontend goes back to the options (from 28) or notifies event 4 (from the search, 29).
void TickJoiningLiveGame(Inst* inst, bool fromSearch) {
  if (game::gameProfileGetSignedIn() == 0) {
    if (game::gameSessionGetWorkspace()->mode == 2) {
      game::meGameSessionSetMode(3);
    }
    SetFrontendMode(inst, 10);
    return;
  }
  if (game::gameLiveSessionIsActive(kLiveSession) != 0) {
    SetFrontendMode(inst, 30);
    return;
  }
  if (game::gameLiveSessionIsInactive(kLiveSession) == 0) {
    return;
  }
  if (fromSearch) {
    entitySceneControlPinataFrontendNotifyEx(inst, 4);
  } else {
    SetFrontendMode(inst, 26);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The events' steps
// ---------------------------------------------------------------------------------------------------------------------

// Events 3 and 4: the game being set up forgotten: offline, session kind 1, no save warnings, the session's just for
// fun flag (bit 0) off, the tutorial and just for fun modes off and the high scores reassessed; no scene over the
// frontend.
void ForgetGameSetup(Inst* inst) {
  inst->load.online = 0;
  inst->load.sessionKind = 1;
  ClearSaveWarnings();
  game::gameSession_s* const session = game::gameSessionGetWorkspace();
  session->flags &= ~1u;
  player::playerInstSetTutorialFlag(0);
  player::playerInstSetJustForFunFlag(0);
  player::playerMainReassessHighScores();
  inst->subScene = kNone;
}

// Event 4: the game set up forgotten and the camera sent back (mode 9) unless it is there or on its way (9, 10).
void ForgetGameSetupAndReturn(Inst* inst) {
  ForgetGameSetup(inst);
  const int32_t mode = inst->mode;
  if (mode != 9 && mode != 10) {
    SetFrontendMode(inst, 9);
  }
}

// Event 1: the bad profile state handled, the player reset, and on to the profile check (mode 4) for a profile that
// signed in, else back to the garden (5); the sign in state is 2 afterwards.
void ProfileSignedIn(Inst* inst) {
  *ui::uiGameGetBadProfile() = 1;
  player::playerInstReset_82593398();
  SetFrontendMode(inst, inst->signInState != 0 ? 4u : 5u);
  inst->signInState = 2;
}

// Event 2: outside mode 0 the profile is checked again from the start (the bad profile state 0, mode 0).
void RestartProfile(Inst* inst) {
  if (inst->mode == 0) {
    return;
  }
  *ui::uiGameGetBadProfile() = 0;
  SetFrontendMode(inst, 0);
}

// Events 5 and 6: the camera sent back (mode 9) unless it is on its way already (10).
void ReturnCamera(Inst* inst) {
  if (inst->mode != 10) {
    SetFrontendMode(inst, 9);
  }
}

// The player of a new game reset (playerInstReset_8252C200 with 1, then playerInstReset_82593398), when there is one.
void ResetNewGamePlayer(player::playerInst_s* player) {
  if (player == nullptr) {
    return;
  }
  player::playerInstReset_8252C200(player, 1);
  player::playerInstReset_82593398();
}

// Event 9: a chosen save on a device still connected is loaded (mode 27), the autosave reserving its device and the
// star menu's handle set. False when there is no such save.
bool LoadChosenSave(Inst* inst, uint32_t starMenu) {
  entitySceneControlPinataFrontendContent_s* const content = &inst->saveContent;
  if (inst->saveChosen == 0 || fs::fsGameDeviceIsValidDeviceId(&content->deviceId) == 0) {
    return false;
  }
  const uint32_t device = content->deviceId;
  inst->loadSaved = 1;
  scene::scenePinataSavingAutoSaveReserveDrive(0, device);
  inst->starMenu = starMenu;
  SetFrontendMode(inst, 27);
  return true;
}

// Native only: the garden that is to be opened by itself (game/debug/debug_load_garden.h), once the front end is up. The
// game is set up as the signpost of the saves sets it up (the Just for Fun one's for a garden of that kind), and the
// garden's save, once found, is loaded as one chosen on the Saved Gardens ring is.
void TickGardenAsked(Inst* inst) {
  if (!debug::debugLoadGardenWanted()) {
    return;
  }
  if (game::gameProfileIsAvailableForSave() == 0) {
    debug::debugLoadGardenDone("the profile cannot save");
    return;
  }
  platform::ContentData_s save;
  const debug::LoadGardenSearch search = debug::debugLoadGardenFind(save);
  if (search == debug::LoadGardenSearch::kLooking) {
    return;
  }
  if (search == debug::LoadGardenSearch::kMissing) {
    debug::debugLoadGardenDone("it is not among the saves");
    return;
  }
  ForgetGameSetup(inst);
  if (debug::debugLoadGardenIsJustForFun()) {
    game::gameSession_s* const session = game::gameSessionGetWorkspace();
    session->flags |= 1u;
    player::playerInstSetJustForFunFlag(1);
    player::playerMainReassessHighScores();
  }
  static_assert(sizeof(inst->saveContent) == sizeof(save));
  std::memcpy(&inst->saveContent, &save, sizeof(save));
  inst->saveChosen = 1;
  debug::debugLoadGardenDone(LoadChosenSave(inst, kNone) ? "" : "its device is gone");
}

// The star menu's handle set and the frontend on to `mode`.
void SetStarMenuAndMode(Inst* inst, uint32_t starMenu, uint32_t mode) {
  inst->starMenu = starMenu;
  SetFrontendMode(inst, mode);
}

// Event 16: the options (mode 26), the handle kept as the name's parent while a name is pending, else as the star menu.
void OpenOptions(Inst* inst, uint32_t handle) {
  if (inst->namePending != 0) {
    inst->nameParent = handle;
  } else {
    inst->starMenu = handle;
  }
  SetFrontendMode(inst, 26);
}

// Event 20: the scene 81 opened over the frontend, its data the frontend itself.
void OpenScene81(Inst* inst) {
  constexpr uint32_t kScene = 81;
  OpenFrontendScene(inst->xuiSystem, kScene, inst, SignedInUser(), inst);
}

// Event 22: the save warnings and the tutorial mode cleared.
void ClearSaveWarningsAndTutorial() {
  ClearSaveWarnings();
  player::playerInstSetTutorialFlag(0);
}

// ---------------------------------------------------------------------------------------------------------------------
// The rest of the class
// ---------------------------------------------------------------------------------------------------------------------

// entitySceneControlPinataFrontend_meStartLoadingGame(inst): the frontend's scenes closed (the star menu, the scene
// over it, the name's parent scene, its own scene and the popup), then what the game being loaded starts as: 1 when
// the profile cannot save, a named garden (2, the chosen save, its slot number scanned from its display name into the
// current player's save slot) or a new one (0, its name the typed one). The loading border opens. Returns 1.
int32_t entitySceneControlPinataFrontend_meStartLoadingGame(Inst* inst) {
  for (uint32_t* const field : {&inst->starMenu, &inst->subScene, &inst->nameParent, &inst->frontendScene, &inst->popup}) {
    const uint32_t handle = *field;
    if (handle == kNone) {
      continue;
    }
    ui::uiXuiScene_s* const scene = SceneOf(inst, handle);
    if (scene != nullptr) {
      ui::uiXuiSceneClose(scene);
    }
    *field = kNone;
  }
  if (game::gameProfileIsAvailableForSave() == 0) {
    inst->load.kind = 1;
  } else if (inst->loadSaved != 0) {
    int32_t* const saveSlot = player::playerInstGetSaveSlot(player::playerInstGetCurrentPlayer());
    inst->load.kind = 2;
    inst->load.who.data = &inst->saveContent;
    int32_t slot = 0;
    if (libcmt::swscanf_s(inst->saveContent.displayName, u"%d", &slot) == 1) {  // 0x82119BF4
      *saveSlot = slot;
    }
  } else {
    inst->load.who.data = inst->keyboardText;
    inst->load.kind = 0;
  }
  ui::uiGameOpenLoadingBorder();
  return 1;
}
DETIP_NATIVE(sub_823D0AD0, entitySceneControlPinataFrontend_meStartLoadingGame);

// entitySceneControlPinataFrontend_meInstConstruct(inst, params): the params copied in, the frontend's fields set (no
// scenes, no pip, no signposts, the camera at rest, the name cleared), its text asset named from the params, mode 0
// set, the save units' auto save requests and the players' tutorial and just for fun state cleared, one frontend more,
// the high scores reassessed and users 0 and 1 cleared; the start camera's bundles loaded and the frontend's notify
// callback registered. Returns 1.
int32_t entitySceneControlPinataFrontend_meInstConstruct(Inst* inst, const entitySceneControlPinataFrontendParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  char name[kFrontendAidChars];
  uint8_t aid[obj::kAidSize];
  std::memcpy(name, kStartCam, sizeof(kStartCam));
  std::memset(name + sizeof(kStartCam), 0, sizeof(name) - sizeof(kStartCam));
  inst->params = *params;
  inst->sceneStep = 14;
  inst->popup = kNone;
  inst->frontendScene = kNone;
  inst->subScene = kNone;
  inst->xuiSystem = ui::uiSystemInstGetXuiSystem();
  inst->pip = kNone;
  inst->unknown_448 = 0;
  inst->cameraReady = 0;
  inst->cursor = nullptr;
  inst->cursorPos = {};
  inst->cameraAvatar = nullptr;
  inst->pendingEvent = kNoPendingEvent;
  inst->signpost = nullptr;
  for (uint32_t i = 0; i < kFrontendSignposts; ++i) {
    inst->signposts[i] = nullptr;
    gl::glMemClear1(inst->neighbours[i], 0, sizeof(inst->neighbours[i]));
  }
  inst->neighbourArcDegrees = params->neighbourArcDegrees;
  inst->starMenu = kNone;
  inst->neighbourRange = params->neighbourRange;
  inst->load.sessionKind = 2;
  inst->keyboardText[0] = 0;
  inst->namePending = 0;
  inst->keyboardResult[0] = 0;
  inst->keyboardResult[1] = 0;
  inst->unknown_5E4 = -1;
  inst->optionsChoice = 0;
  inst->signInState = 2;
  inst->optionsOpen = 0;
  inst->searchChoice = kNone;
  inst->optionsScene = kNone;
  inst->loadingScene = kNone;
  inst->loadSaved = 0;
  gl::glMemClear1(&inst->saveContent, 0, sizeof(inst->saveContent));
  inst->saveChosen = 0;
  libcmt::strncpy_s(inst->textAid, kFrontendAidChars, params->textAid, kFrontendAidChars - 1);
  inst->mode = kModeNone;
  meSetFrontendMode(inst, 0);
  scene::scenePinataSavingWorkspace_s* const saving = scene::scenePinataSavingGetWorkspace();
  saving->units[0].autoSave = 0;
  saving->units[0].autoSaveForce = 0;
  saving->units[1].autoSaveForce = 0;
  saving->units[0].autoSaveFlags = 0;
  saving->units[1].autoSave = 0;
  saving->units[1].autoSaveFlags = 0;
  player::playerInstSetTutorialFlag(0);
  player::playerInstSetJustForFunFlag(0);
  int32_t* const count = ui::uiGameGetFrontendCount();
  ++*count;
  player::playerMainReassessHighScores();
  // The inlined user lookup of users 0 and 1 (101 would be the session's own user, which these never are).
  for (uint32_t user = 0; user < 2; ++user) {
    game::gameUserStateClearWord2C(user);
  }
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &inst->loadUnit.unit, 1, 0);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(&inst->loadUnit.unit);
  inst->fadeTime = 0.0f;
  inst->fading = 0;
  game::gameNotifyCallbackInit(&inst->notify, 1, 0x02000001u, meStartFrontendFade, inst);
  return 1;
}
DETIP_NATIVE(sub_823D0C78, entitySceneControlPinataFrontend_meInstConstruct);

// meSetUpFrontendButtonMenu(inst): each signpost is lit and shown or not by what it opens (its tag 2170 to 2177):
// always for 2170, 2171 and 2176; Live (2172) with tag 36 usable; online play (2173) unless the tag is usable and the
// user is not online ready; System Link (2174) unless the tag is usable and the user is signed in without the network
// linked; the saves (2175) while the profile can save; 2177 with stat 9130 and the tag. A signpost it can enable (2173,
// 2174, 2177) is enabled to match, and one not shown wears the cross icon.
void meSetUpFrontendButtonMenu(Inst* inst) {
  char cross[kFrontendAidChars];
  game::gameAssetRefGetAidString(kNameCrossIcon, cross);
  for (uint32_t i = 0; i < kFrontendSignposts; ++i) {
    avatar::avatarInst_s* const signpost = inst->signposts[i];
    const uint32_t user = SignedInUser();
    if (signpost == nullptr) {
      continue;
    }
    entity::entityAvatarPinataSignpostSetLit(signpost);
    bool shown = false;
    bool canEnable = false;
    const auto tagUsable = [] { return support::supportPinataTagIsUsable(kTagLive) != 0; };
    switch (static_cast<uint32_t>(signpost->_pinata.tag) - static_cast<uint32_t>(kSignpostTagFirst)) {
      case 0:
      case 1:
      case 6:
        shown = true;
        break;
      case 2:
        shown = tagUsable();
        break;
      case 3:
        shown = !tagUsable() || support::IsUserOnlineReady(user) != 0;
        canEnable = true;
        break;
      case 4:
        shown = !tagUsable() || (platform::online::GetSignInState(user) != platform::online::SignInState::kNotSignedIn && live::liveSystemLinkGetMode() == 2);
        canEnable = true;
        break;
      case 5:
        shown = game::gameProfileIsAvailableForSave() != 0;
        break;
      case 7:
        shown = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9130, player::playerInstGetCurrentPlayer()) != 0 && tagUsable();
        canEnable = true;
        break;
      default:
        break;
    }
    support::supportPinataMsg_Send_AbilityModify(signpost, kAbilityShown, shown || canEnable ? 1u : 0u);
    if (canEnable) {
      support::supportPinataMsg_Send_AbilityModify(signpost, kAbilityEnabled, shown ? 1u : 0u);
    }
    if (!shown) {
      entity::entityAvatarPinataSignpostShowAssetTexture(signpost, cross);
    }
  }
}
DETIP_NATIVE(sub_823D2250, meSetUpFrontendButtonMenu);

// meEntitySceneControlPinataFrontendPanicButton(inst, reason): the frontend backs out to a safe mode. The reason is
// kept (+508 of the can do sets); unless it is 10, 13 to 16 or 19 the profile's mode goes back to 0. The popup and its
// buttons go, the star menu, the scene over the frontend and the name's parent scene close, and by the frontend's
// mode: from 0 to 2; from 3 the star menu's child scene closes and back to 0; from 4, 6 and 7 back to 0; from 5 the
// cursor is taken back first; most others go to 10 (9 sets it without its start), and 1, 2, 10, 12 and 17 stay.
void meEntitySceneControlPinataFrontendPanicButton(Inst* inst, uint32_t reason) {
  static ui::uiXuiClass_s* starMenuClass = nullptr;      // 0x83D1F908, L"TitleScreen StarMenu"
  static ui::uiXuiClass_s* starMenuBaseClass = nullptr;  // 0x83D1F904, its XuiScene base
  ui::uiGameCanDoSetPanicReason(reason);
  const uint32_t kind = reason - 10;
  const bool keepsProfile = kind <= 9 && (kind == 0 || (kind >= 3 && kind <= 6) || kind == 9);
  if (!keepsProfile && game::gameProfileGetSignedIn() != 0) {
    game::meGameProfileSetMode(0);
  }
  game::gameEventDestroyButtonsAndPopup(&inst->popup, &inst->pip, 1);
  for (uint32_t* const field : {&inst->starMenu, &inst->subScene, &inst->starMenu, &inst->nameParent}) {
    const uint32_t handle = *field;
    if (handle == kNone) {
      continue;
    }
    ui::uiXuiScene_s* const scene = SceneOf(inst, handle);
    if (scene != nullptr) {
      ui::uiXuiSceneClose(scene);
    }
    *field = kNone;
  }
  switch (static_cast<uint32_t>(inst->mode)) {
    case 0:
      SetFrontendMode(inst, 2);
      return;
    case 3: {
      const uint32_t object = ui::uiXuiHandleManagerGetObj(Handles(inst), inst->frontendScene);
      auto* const menu = static_cast<ui::uiStarMenu_s*>(XuiObjectOfClass(object, starMenuClass, starMenuBaseClass, u"TitleScreen StarMenu"));
      const uint32_t child = ui::uiStarMenuGetChildScene(menu);
      if (child != kNone) {
        ui::uiXuiScene_s* const scene = SceneOf(inst, child);
        if (scene != nullptr) {
          ui::uiXuiSceneSetBackScene(scene, kNone);
          ui::uiXuiSceneClose(scene);
        }
      }
      SetFrontendMode(inst, 0);
      return;
    }
    case 4:
    case 6:
    case 7:
      SetFrontendMode(inst, 0);
      return;
    case 5:
      TakeCursorAndTarget(inst);
      SetFrontendMode(inst, 0);
      return;
    case 9:
      inst->mode = 10;
      return;
    case 8:
    case 11:
    case 13:
    case 14:
    case 15:
    case 16:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
      SetFrontendMode(inst, 10);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823D4DF8, meEntitySceneControlPinataFrontendPanicButton);

// meGetSignposts(inst): the frontend's eight signposts found again (the nearest of each tag 2170 to 2177 from the
// origin), each one's nearest neighbour per direction of the camera's view recorded for the cursor's navigation, the
// cursor's position put at the first signpost and every signpost's button menu switched off. Stage 1 passes the
// search filter as the distance out (r8); the original passes no distance and the filter as the flags (r9).
void meGetSignposts(Inst* inst) {
  for (uint32_t i = 0; i < kFrontendSignposts; ++i) {
    inst->signposts[i] = scene::scenePinataSearchFindClosestPinataTag(inst->base.scene, nullptr, &kOrigin, kSignpostTagFirst + static_cast<int32_t>(i), 0, nullptr, &kSignpostSearchFilter, 0, 0.0f);
  }
  const ml::mlVec direction = cam::camMainGetWorkspace()->dirVec;
  float yaw = 0.0f;
  ml::mlVecGetYaw(&direction, &yaw);
  const float cameraYaw = yaw;
  for (uint32_t i = 0; i < kFrontendSignposts; ++i) {
    avatar::avatarInst_s* const signpost = inst->signposts[i];
    if (signpost != nullptr) {
      FindSignpostNeighbours(inst, i, signpost, cameraYaw);
    }
  }
  // Retail quirk: the first signpost's position is read even when it was not found (from guest address 0); natively
  // the cursor's position is then left as it was.
  if (inst->signposts[0].get() != nullptr) {
    avatar::avatarPosGet(inst->signposts[0], &inst->cursorPos);
  }
  SetSignpostsButtonMenu(inst, 0);
}
DETIP_NATIVE(sub_823D1E80, meGetSignposts);

// meInstFrontendTick(inst): the camera avatar ticked and the signposts' fade run, then by the frontend's mode: the
// online signposts kept up to date (6), the cursor handed back once free (7), the chosen signpost's event sent once
// the camera arrives (8), back to the garden (9) or to the start (10, with no game session or one in mode 3) once it
// stops, the typed name checked (18), the save device waited for (19) and the live game joined (28, 29). The shadows
// focus on the params' point.
void meInstFrontendTick(Inst* inst) {
  TickCameraAvatar(inst);
  TickSignpostFade(inst);
  switch (inst->mode) {
    case 6:
      UpdateOnlineSignposts(inst);
      TickGardenAsked(inst);
      break;
    case 7: {
      cursor::cursorInst_s* const cursor = FrontendCursor(inst);
      if (cursor::cursorInstGetReady(cursor) != 0 && cursor::cursorInstIsBusy(cursor) == 0) {
        SetFrontendMode(inst, 5);
      }
      break;
    }
    case 8: {
      const int32_t event = static_cast<int32_t>(inst->pendingEvent);
      if (event < static_cast<int32_t>(kNoPendingEvent) && !CameraTravelling(inst)) {
        entitySceneControlPinataFrontendNotifyEx(inst, static_cast<uint32_t>(event));
        inst->pendingEvent = kNoPendingEvent;
      }
      break;
    }
    case 9:
      if (!CameraTravelling(inst)) {
        SetFrontendMode(inst, 5);
      }
      break;
    case 10:
      if (!CameraTravelling(inst)) {
        const int32_t session = game::gameSessionGetWorkspace()->mode;
        if (session == 0 || session == 3) {
          SetFrontendMode(inst, 0);
        }
      }
      break;
    case 18:
      TickNameTyped(inst);
      break;
    case 19:
      TickSaveDevice(inst);
      break;
    case 28:
      TickJoiningLiveGame(inst, false);
      break;
    case 29:
      TickJoiningLiveGame(inst, true);
      break;
    default:
      break;
  }
  light::lightShadowGetShadowBufferDual()->focusPoint = inst->params.shadowFocus;
}
DETIP_NATIVE(sub_823D0FC8, meInstFrontendTick);

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// What other files call
// ---------------------------------------------------------------------------------------------------------------------

// XuiClass_Scene_Pinata__GetObjectFromHandle(handle): the XuiClass_Scene_Pinata object of a handle.
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle) {
  static ui::uiXuiClass_s* classSlot = nullptr;  // 0x83D1F8B8
  static ui::uiXuiClass_s* baseSlot = nullptr;   // 0x83D1F8B4
  return XuiObjectOfClass(handle, classSlot, baseSlot, u"XuiClass_Scene_Pinata");
}
DETIP_NATIVE(sub_823D0940, XuiClass_Scene_Pinata__GetObjectFromHandle);

// StarMenu__MeEnsureStarMenu(handle): the StarMenu object of a handle.
ui::uiStarMenu_s* StarMenu__MeEnsureStarMenu(uint32_t handle) {
  static ui::uiXuiClass_s* classSlot = nullptr;  // 0x83D216B0
  static ui::uiXuiClass_s* baseSlot = nullptr;   // 0x83D216AC
  return static_cast<ui::uiStarMenu_s*>(XuiObjectOfClass(handle, classSlot, baseSlot, u"StarMenu"));
}
DETIP_NATIVE(sub_823D09B8, StarMenu__MeEnsureStarMenu);

// CompetitionLobby__GetObjectFromHandle(handle): the CompetitionLobby object of a handle.
void* CompetitionLobby__GetObjectFromHandle(uint32_t handle) {
  static ui::uiXuiClass_s* classSlot = nullptr;  // 0x83D1FAD4
  static ui::uiXuiClass_s* baseSlot = nullptr;   // 0x83D1FAD0
  return XuiObjectOfClass(handle, classSlot, baseSlot, u"CompetitionLobby");
}
DETIP_NATIVE(sub_823D55A8, CompetitionLobby__GetObjectFromHandle);

// entitySceneControlPinataFrontendClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataFrontendClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataFrontend_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstFrontendTick>;
  });
}
DETIP_NATIVE(sub_823D0A48, entitySceneControlPinataFrontendClassFuncGet);

// meSetFrontendMode(inst, mode): the frontend moves to a new mode. Leaving the old one undoes it (the cursor handed
// back or taken, the chosen signpost left, the menus' abilities back on, the loading scene played back), then the new
// one starts: popups, pips and lines about the profile, the frontend's scenes and lists (search, options, keyboard),
// the signposts, the camera, and the loading of a live game. Several modes go straight on to another by a call of
// their own.
void meSetFrontendMode(Inst* inst, uint32_t mode) {
  constexpr uint32_t kSceneFrontend = 90;
  constexpr uint32_t kSceneStarMenu = 77;
  constexpr uint32_t kSceneTwelve = 142;
  constexpr uint32_t kSceneSafetyVideo = 140;
  const int32_t old = inst->mode;
  if (old == static_cast<int32_t>(mode)) {
    return;
  }
  LeaveFrontendMode(inst, old, mode);
  inst->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case 0:
      EnterStart(inst);
      break;
    case 1:
      Popup(&inst->popup, &inst->pip, inst, 52, PopupCallback<mePopupFinishedToMode2>, inst);
      break;
    case 2: {
      // The frontend's scene (90), its data the frontend; on to mode 3.
      entitySceneControlPinataFrontendSceneData_s data;
      data.inst = inst;
      inst->frontendScene = OpenFrontendScene(inst->xuiSystem, kSceneFrontend, &data, 255, inst);
      SetFrontendMode(inst, 3);
      break;
    }
    case 3:
      EnterFrontend(inst);
      break;
    case 4:
      EnterProfileCheck(inst);
      break;
    case 5:
      EnterBackToGarden(inst);
      break;
    case 6:
      HandBackCursor(cursor::cursorInstGetUi(FrontendCursor(inst)));
      SetSignpostsButtonMenu(inst, 1);
      break;
    case 7:
      EnterCheckPlayer(inst);
      break;
    case 8:
      EnterSignpostChosen(inst);
      break;
    case 9:
    case 10:
      support::supportCameronTwoPointCam(&inst->cameraAvatar->objectInstance, &inst->cameraPos, reinterpret_cast<const ml::mlVec*>(&inst->cameraRot), 1);
      break;
    case 11: {
      // The star menu (77) opened as the front end's (type 4) with the frontend, its step (14 afterwards), no title,
      // slot or list, and no cursor item menu to tell when it goes; on to mode 8. The block is the menu's own init, so
      // it is laid out as the menu reads it with pointers of either width.
      ui::uiStarMenuInit_s data{};
      data.type = ui::kStarMenuFrontend;
      data.data = inst;
      data.mode = static_cast<uint32_t>(inst->sceneStep);
      data.title = 0;
      data.slot = kNone;
      data.list = nullptr;
      data.selection = 0;
      data.talking = 0;
      inst->subScene = OpenFrontendScene(inst->xuiSystem, kSceneStarMenu, &data, 255, inst);
      inst->sceneStep = 14;
      SetFrontendMode(inst, 8);
      break;
    }
    case 12: {
      meCloseScene(inst, &inst->popup);
      ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
      if (system != nullptr) {
        OpenFrontendScene(system, kSceneTwelve, nullptr, SignedInUser(), nullptr);
      }
      break;
    }
    case 13: {
      // The safety video scene (140), its data the video's aid followed by 1, 1 and the frontend.
      entitySceneControlPinataFrontendVideoData_s data;
      data.inst = inst;
      data.unknown_80 = 1;
      data.unknown_84 = 1;
      game::gameAssetRefGetAidString("safetyVideo", data.aid);  // 0x82131048
      OpenFrontendScene(inst->xuiSystem, kSceneSafetyVideo, &data, SignedInUser(), inst);
      break;
    }
    case 15:
      PipPopup(inst, 145, PopupCallback<meLoggedInPipWipeProfileFinishedCallback>);
      break;
    case 16:
      PipPopup(inst, 140, PopupCallback<meLoggedInPipWarnDestructiveActionProfileFinishedCallback>);
      break;
    case 17:
      PipPopup(inst, 143, PopupCallback<meLoggedInPipRecommendTutorialFinishedCallback>);
      break;
    case 18:
      EnterNameKeyboard(inst);
      break;
    case 19:
      meSetButtonMenuEnable(inst, 0, inst->starMenu);
      if (game::gameProfileIsAvailableForSave() != 0) {
        fs::fsGameDeviceSelect(static_cast<int32_t>(SignedInUser()), 0, support::supportPinataSaveGameGetBytesRequired());
      }
      break;
    case 20:
      meSetStarMenuAbilities(inst, 0, inst->starMenu);
      PipPopup(inst, 141, PopupCallback<meEntitySceneControlPinataFrontendLostEthernetConnectionWarning>);
      break;
    case 21:
      meSetStarMenuAbilities(inst, 0, inst->starMenu);
      PipPopup(inst, 141, PopupCallback<meEntitySceneControlPinataFrontendCancelSaveWarningFromName>);
      break;
    case 22:
      meSetStarMenuAbilities(inst, 0, inst->starMenu);
      PipPopup(inst, 227, PopupCallback<meEntitySceneControlPinataFrontendLostEthernetConnectionWarning>);
      break;
    case 23: {
      // The search list (112).
      entitySceneControlPinataFrontendSearchBlock_s block;
      block.inst = inst;
      block.callback = meSearchListFinishedCallback;
      OpenStarMenuList(inst, 112, &block);
      break;
    }
    case 24: {
      // The options list (109), its block led by the options choice.
      entitySceneControlPinataFrontendOptionsListBlock_s block;
      block.inst = inst;
      block.unknown_04 = 0;
      block.choice = inst->optionsChoice;
      block.callback = meProcessOptionsListFinishedCallback;
      OpenStarMenuList(inst, 109, &block);
      break;
    }
    case 25: {
      // The name's keyboard list (110), unless a name is pending already.
      if (inst->namePending != 0) {
        break;
      }
      entitySceneControlPinataFrontendKeyboardBlock_s block;
      block.inst = inst;
      block.callback = meKeyboardFinishedCallback;
      OpenStarMenuList(inst, 110, &block);
      inst->namePending = 1;
      inst->keyboardResult[0] = 0;
      inst->keyboardResult[1] = 0;
      break;
    }
    case 26:
      EnterOptions(inst);
      break;
    case 27:
      entitySceneControlPinataFrontend_meStartLoadingGame(inst);
      break;
    case 28:
    case 29:
      EnterLiveGame(inst);
      break;
    case 30:
      ui::uiGameOpenLoadingBorder();
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823D3398, meSetFrontendMode);

// entitySceneControlPinataFrontendNotifyNavigation(inst, direction, pos): the position of the signpost the cursor's
// target's neighbour block gives in a direction (24 to 27), when that entry is set: 1 with *pos its avatar's position,
// else 0. Retail quirk: another direction reads its entry at guest address 0, and a target that is not one of the
// eight signposts reads its block from elsewhere in the instance; natively both answer 0.
int32_t entitySceneControlPinataFrontendNotifyNavigation(Inst* inst, uint32_t direction, ml::mlVec* pos) {
  avatar::avatarInst_s* const side = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(inst->cursor));
  if (side == nullptr) {
    return 0;
  }
  const uint32_t block = static_cast<uint32_t>(side->_pinata.tag) - static_cast<uint32_t>(kSignpostTagFirst);
  const uint32_t index = direction - 24;
  if (block >= kFrontendSignposts || index > 3) {
    return 0;
  }
  const entitySceneControlPinataFrontendNeighbour_s& entry = inst->neighbours[block][index];
  if (entry.found == 0) {
    return 0;
  }
  avatar::avatarPosGet(inst->signposts[entry.index], pos);
  return 1;
}
DETIP_NATIVE(sub_823D32C0, entitySceneControlPinataFrontendNotifyNavigation);

// entitySceneControlPinataFrontendSignpostSelected(inst, signpost): the signpost's tag (2170 to 2177) picks the
// frontend's next mode and the game session to set up: a new garden (7, tutorial on), a Live game (11) or a System Link
// game (12) when the host may use the signpost (else a popup: signed in with the network linked 240, else 241), the
// saves (13), a just for fun garden (23, the first time with its explaining pip) and 18 when the host may use it (else
// popup 239). The signpost and the mode are kept and the frontend moves on (mode 8 from step 14 on, else 11).
void entitySceneControlPinataFrontendSignpostSelected(Inst* inst, avatar::avatarInst_s* signpost) {
  constexpr uint32_t kStatJustForFunSeen = 9176;
  static constexpr uint32_t kModes[] = {13, 7, 19, 11, 12, 20, 23, 18};  // by signpost tag from 2170
  const uint32_t state = static_cast<uint32_t>(signpost->_pinata.tag) - static_cast<uint32_t>(kSignpostTagFirst);
  const uint32_t mode = state <= 7 ? kModes[state] : 30u;
  inst->sceneStep = 14;
  const auto hostMayUse = [&] { return support::supportPinataMsg_Send_AbilityQuery(signpost, kAbilityEnabled, 0, player::playerMainGetHost()) != 0; };
  const auto session = [](bool justForFun) {
    game::gameSession_s* const workspace = game::gameSessionGetWorkspace();
    const uint32_t flags = workspace->flags;
    workspace->flags = justForFun ? flags | 1u : flags & ~1u;
  };
  const auto popup = [&](uint32_t event) {
    if (inst->pip == kNone) {
      game::gameEventCreateButtonsAndPopup(nullptr, &inst->pip, inst, event, PopupCallback<meClearPendingPip>, inst);
    }
  };
  bool explain = false;
  switch (mode) {
    case 7:
      inst->load.online = 0;
      inst->loadSaved = 0;
      inst->load.sessionKind = 1;
      inst->sceneStep = 7;
      player::playerInstSetTutorialFlag(1);
      session(true);
      break;
    case 11:
      if (!hostMayUse()) {
        const uint32_t user = SignedInUser();
        popup(platform::online::GetSignInState(user) != platform::online::SignInState::kNotSignedIn && live::liveSystemLinkGetMode() == 2 ? 240u : 241u);
        return;
      }
      inst->load.sessionKind = 1;
      inst->load.online = 1;
      inst->sceneStep = 2;
      session(false);
      break;
    case 12:
      if (!hostMayUse()) {
        popup(241);
        return;
      }
      inst->load.sessionKind = 2;
      inst->load.online = 1;
      inst->sceneStep = 4;
      session(false);
      break;
    case 13:
      inst->load.online = 0;
      inst->load.sessionKind = 1;
      inst->sceneStep = 1;
      session(false);
      break;
    case 18:
      if (!hostMayUse()) {
        popup(239);
        return;
      }
      break;
    case 23: {
      const bool firstTime = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatJustForFunSeen, player::playerInstGetCurrentPlayer()) == 0;
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatJustForFunSeen, 1);
      inst->load.online = 0;
      inst->load.sessionKind = 1;
      player::playerInstSetJustForFunFlag(1);
      session(true);
      player::playerMainReassessHighScores();
      if (firstTime) {
        explain = true;
      } else {
        inst->sceneStep = 1;
      }
      break;
    }
    default:
      break;
  }
  inst->signpost = signpost;
  inst->pendingEvent = mode;
  if (explain) {
    game::gameEventCreateButtonsAndPopup(nullptr, &inst->pip, inst, 86, PopupCallback<meLoggedInPipExplainJustForFunFinishedCallback>, inst);
    return;
  }
  meSetFrontendMode(inst, inst->sceneStep < 14 ? 11u : 8u);
}
DETIP_NATIVE(sub_823D2F48, entitySceneControlPinataFrontendSignpostSelected);

// entitySceneControlPinataFrontendNotifyEx(inst, event): the frontend's events (1 to 29) from its menus and lists,
// with the star menu's handle forgotten (-1) where one is kept: the profile signed in (1) or checked again (2), the
// game set up forgotten (3, 4: then the camera sent back), the camera sent back (5, 6), the saves (8: a new game named
// or loaded), a chosen save loaded or refused with a sound (9), the frontend's lists and scenes (10 to 20: modes 23,
// 14, 24, 25, the options 26, loading 27, 12, 13, scene 81), the save cancelled popup (21), the save warnings cleared
// (22), a popup (28) or the handle alone (29). Returns 1.
int32_t entitySceneControlPinataFrontendNotifyEx(Inst* inst, uint32_t event) {
  constexpr uint32_t kEventCancelSave = 141;
  constexpr uint32_t kEventProfileNotice = 135;
  switch (event) {
    case 1:
      ProfileSignedIn(inst);
      break;
    case 2:
      RestartProfile(inst);
      break;
    case 3:
      ForgetGameSetup(inst);
      break;
    case 4:
      ForgetGameSetupAndReturn(inst);
      break;
    case 5:
    case 6:
      ReturnCamera(inst);
      break;
    case 7:
    case 11:
    case 12:
    case 13:
    case 23:
      SetFrontendMode(inst, 14);
      break;
    case 8:
      if (inst->mode != 14) {
        break;
      }
      inst->loadSaved = 0;
      inst->starMenu = kNone;
      if (game::gameProfileIsAvailableForSave() != 0) {
        SetFrontendMode(inst, 18);
        break;
      }
      ResetNewGamePlayer(ui::uiXuiScenePinataGetCurrentPlayer());
      SetStarMenuAndMode(inst, kNone, 27);
      break;
    case 9:
      if (!LoadChosenSave(inst, kNone)) {
        char cue[kCueNameBytes];
        CopyCueName(cue, kCueSaveRefused, 36);
        scene::sceneSfxOneShotPlay(inst->base.scene, cue, nullptr, nullptr, 1.0f);
      }
      break;
    case 10:
      SetStarMenuAndMode(inst, kNone, 23);
      break;
    case 14:
      SetStarMenuAndMode(inst, kNone, 24);
      break;
    case 15:
      SetStarMenuAndMode(inst, kNone, 25);
      break;
    case 16:
      OpenOptions(inst, kNone);
      break;
    case 17:
      SetStarMenuAndMode(inst, kNone, 27);
      break;
    case 18:
      SetFrontendMode(inst, 12);
      break;
    case 19:
      SetFrontendMode(inst, 13);
      break;
    case 20:
      OpenScene81(inst);
      break;
    case 21:
      inst->starMenu = kNone;
      PipPopup(inst, kEventCancelSave, PopupCallback<meEntitySceneControlPinataFrontendCancelSaveWarningFromOptions>);
      break;
    case 22:
      ClearSaveWarningsAndTutorial();
      break;
    case 28:
      inst->starMenu = kNone;
      PipPopup(inst, kEventProfileNotice, NullPopupCallback);
      break;
    case 29:
      inst->starMenu = kNone;
      break;
    default:
      break;
  }
  return 1;
}
DETIP_NATIVE(sub_823D2490, entitySceneControlPinataFrontendNotifyEx);

// entitySceneControlPinataFrontendNotify(inst, handle, event): the star menu's events, numbered from 0 (NotifyEx's
// event less one) and keeping `handle` as the star menu (or the name's parent) where NotifyEx forgets it. It differs
// from NotifyEx in two events: a refused save plays its cue by token (8), and event 27 has character 1 say line 135
// into the pip slot when no pip is pending instead of a popup. Returns 1. Retail quirk: the original has no range
// check on the event (its jump table is read past for one above 28); those do nothing here.
int32_t entitySceneControlPinataFrontendNotify(Inst* inst, uint32_t handle, uint32_t event) {
  constexpr uint32_t kEventCancelSave = 141;
  constexpr uint32_t kCharacterGreeting = 1;  // the character EnterProfileCheck's greeting comes from
  constexpr uint32_t kLineProfileNotice = 135;
  switch (event) {
    case 0:
      ProfileSignedIn(inst);
      break;
    case 1:
      RestartProfile(inst);
      break;
    case 2:
      ForgetGameSetup(inst);
      break;
    case 3:
      ForgetGameSetupAndReturn(inst);
      break;
    case 4:
    case 5:
      ReturnCamera(inst);
      break;
    case 6:
    case 10:
    case 11:
    case 12:
    case 22:
      SetFrontendMode(inst, 14);
      break;
    case 7:
      if (inst->mode != 14) {
        break;
      }
      inst->starMenu = handle;
      inst->loadSaved = 0;
      if (game::gameProfileIsAvailableForSave() != 0) {
        SetFrontendMode(inst, 18);
        break;
      }
      ResetNewGamePlayer(player::playerInstGetCurrentPlayer());
      SetStarMenuAndMode(inst, handle, 27);
      break;
    case 8:
      if (!LoadChosenSave(inst, handle)) {
        char cue[kCueNameBytes];
        CopyCueName(cue, kCueSaveRefused, 36);
        PlayCueByToken(inst->base.scene, cue);
      }
      break;
    case 9:
      SetStarMenuAndMode(inst, handle, 23);
      break;
    case 13:
      SetStarMenuAndMode(inst, handle, 24);
      break;
    case 14:
      SetStarMenuAndMode(inst, handle, 25);
      break;
    case 15:
      OpenOptions(inst, handle);
      break;
    case 16:
      SetStarMenuAndMode(inst, handle, 27);
      break;
    case 17:
      SetFrontendMode(inst, 12);
      break;
    case 18:
      SetFrontendMode(inst, 13);
      break;
    case 19:
      OpenScene81(inst);
      break;
    case 20:
      inst->starMenu = handle;
      PipPopup(inst, kEventCancelSave, PopupCallback<meEntitySceneControlPinataFrontendCancelSaveWarningFromOptions>);
      break;
    case 21:
      ClearSaveWarningsAndTutorial();
      break;
    case 27: {
      inst->starMenu = handle;
      if (inst->pip != kNone) {
        break;
      }
      // r5 is the original's li -1.
      inst->pip = game::gameEventSendCharacterFromTableEx(kCharacterGreeting, kLineProfileNotice, kNone, 0, inst, 0, NullPopupCallback, inst, nullptr, 0, 0, 1, 1, kNone, 0, kNone);
      break;
    }
    case 28:
      inst->starMenu = handle;
      break;
    default:
      break;
  }
  return 1;
}
DETIP_NATIVE(sub_823D2980, entitySceneControlPinataFrontendNotify);

void entitySceneControlPinataFrontendInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataFrontend, entitySceneControlPinataFrontendClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
