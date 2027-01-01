// ui_xui_ingame_startmenu, native: StartMenu (scene 80), the pause menu of the start button: the player's rank, cash,
// garden value and played time, the control options and the save and quit buttons; and the XDK check box helpers the
// link places beside it.

#include <cstdint>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_scene.h"
#include "game/cursor/cursor.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/support/support_pinata_garden.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_startmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_startmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

// XuiControlSetEnable (sub_82368730): native in entity_avatar_pinata_slotmachine_display.cpp. (As in
// entity_avatar_pinata_slotmachine.h.)
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 80;
constexpr uint32_t kKeyBack = 22548;          // VK_PAD_B's code the back button answers to
constexpr uint32_t kStatCanSave = 9052;       // the player stat that says a save may go ahead
constexpr uint32_t kMsgPaused = 242;
constexpr uint32_t kMsgClose = 660;
constexpr uint32_t kMsgCheckstateGet = 2000;  // XM_GET_CHECKSTATE
constexpr uint32_t kMsgCheckstateSet = 2001;  // XM_SET_CHECKSTATE
constexpr uint32_t kCharacterTable = 383;
constexpr uint32_t kVisitingCategory = 9;
constexpr uint32_t kVisitingLevel = 9999;
constexpr uint32_t kVisitingCash = 999999999;

// A close message (660): its handled word (+12).
struct StartMenuCloseMsg_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t handled;   // +12
};

// The just for fun game is on and the player is its guest (the visiting player shows no rank or cash of its own).
bool IsVisitingPlayer(const player::playerInst_s* player) {
  const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
  return workspace->justForFunFlag != 0 && workspace->tutorialPlayer.get() == player;
}

// The main garden's player cursor (the drawn unit's scene, g_appSceneWorkspace +3172; its pinata workspace's cursor
// block +20), null when there is no unit, scene or cursor block.
cursor::cursorInst_s* MainGardenCursor() {
  const app::appSceneUnit_s* unit = app::appSceneGetWorkspace()->reallyActiveScene;
  if (unit == nullptr) {
    return nullptr;
  }
  const app::appScene_s* scene = unit->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 0) : nullptr;
}

// The alert of a confirmation box seen: a new mode by the player's save stat (`ifSaving` when a save may go ahead, else
// back to idle) and no alert waited on any more.
void FinishConfirmation(uiStartMenu_s* self, uint32_t ifSaving) {
  if (uiGameAlertCheckViewed(self->msgBox) == 0) {
    return;
  }
  const uint32_t canSave = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanSave, player::playerInstGetCurrentPlayer());
  StartMenu___MeSetMode(self, canSave != 0 ? ifSaving : kStartMenuModeIdle);
  self->msgBox = 0xFFFFFFFFu;
}

// A confirmation box for a button: the character's event from table 383 sent about the scene's owner, the alert kept
// and the mode set.
void Confirm(uiStartMenu_s* self, uint32_t event, uint32_t mode) {
  self->msgBox = game::gameEventSendCharacterFromTable(kCharacterTable, event, nullptr, reinterpret_cast<avatar::avatarInst_s*>(self->scene.scene.owner.get()), nullptr, 1);
  StartMenu___MeSetMode(self, mode);
}

// The element's text from the scene's text table set on the element through uiSetText.
void SetTextFromTable(uiStartMenu_s* self, uiXuiHandle* element) {
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, element, nullptr);
  uiSetText(*element, uiTextBuffer());
}

// StartMenu's table (vtbl_StartMenu 0x82159730): the pinata scene's with the menu's init, destroy, tick, press and
// message handler.
const uiXuiSceneFuncs_s* StartMenuFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return StartMenu__OnInit(SceneAs<uiStartMenu_s>(scene), init); };
    table.onDestroy = +[](uiXuiScene_s* scene) { StartMenu__OnDestroy(SceneAs<uiStartMenu_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { StartMenu__OnTick(SceneAs<uiStartMenu_s>(scene), seconds); };
    table.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t, uint32_t) { return StartMenu__OnPress(SceneAs<uiStartMenu_s>(scene), control); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { StartMenu__GameMessageHandler(SceneAs<uiStartMenu_s>(scene), msg); };
  });
}

}  // namespace

// StartMenu::CreateInstance(handle, out): a new start menu, its elements cleared and the scene raised.
int32_t StartMenu__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiStartMenu_s>(object, out, kSceneId, StartMenuFuncs(), [](uiStartMenu_s* menu) {
    for (uiXuiHandle* element = &menu->btnBack; element <= &menu->imgGamerpiccy; ++element) {
      *element = 0;
    }
    menu->scene.scene.raised = 1;
  });
}
DETIP_NATIVE(sub_8263C580, StartMenu__CreateInstance);

// StartMenu::OnInit(this, initData): the elements found, the back button pressed by the B key, the check boxes set from
// the player's options and the main garden's cursor, the gamertag, rank, cash, garden value and played time shown, the
// menu idle with the credits up, the xui system's pause override count taken over and the texts set. Returns 1.
uint32_t StartMenu__OnInit(uiStartMenu_s* self, [[maybe_unused]] void* init) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"button_Back", &self->btnBack);
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_SaveAndQuit", &self->btnSaveAndQuit);
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_SaveAndContinue", &self->btnSaveAndContinue);
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_Quit", &self->btnQuit);
  uiXuiElementGetChildById(self->scene.scene.handle, u"check_InvertX", &self->chkInvertX);
  uiXuiElementGetChildById(self->scene.scene.handle, u"check_InvertY", &self->chkInvertY);
  uiXuiElementGetChildById(self->scene.scene.handle, u"check_AdvancedControls", &self->chkAdvControls);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_Gamertag", &self->txtGamertag);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_RankData", &self->txtRankData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_CashData", &self->txtCashData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_ValueData", &self->txtValueData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_DaysData", &self->txtDaysData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_HoursData", &self->txtHoursData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_MinutesData", &self->txtMinutesData);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text_Duration", &self->txtDuration);
  uiXuiElementGetChildById(self->scene.scene.handle, u"image_Gamerpiccy", &self->imgGamerpiccy);

  // The back button answers the B key.
  const uiXuiHandle back = self->btnBack;
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* button = nullptr;
  uiXuiObjectFromHandle(back, &button);
  XuiClass_Button_c__SetPressKey(static_cast<uiXuiButton_s*>(button), kKeyBack);

  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const player::profileInst_s* options = player->profile;
  self->ignoreInput = 1;
  self->mode = 0;
  XuiCheckboxSetCheck(self->chkInvertX, options->unknown_10);
  XuiCheckboxSetCheck(self->chkInvertY, options->unknown_14);
  uint32_t advanced = 0;
  const cursor::cursorInst_s* cursor = MainGardenCursor();
  if (cursor != nullptr) {
    const uint32_t controlType = cursor->controls->type;
    advanced = (controlType == 0 || controlType == 2) ? 1u : 0u;
  }
  XuiCheckboxSetCheck(self->chkAdvControls, advanced);

  // The gamertag of the signed in user.
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  const int32_t user = static_cast<int32_t>(uiSystemInstGetUserIndex());
  if (user > -1) {
    const char16_t* gamertag = live::liveUserGroupGetName(static_cast<uint32_t>(user));
    if (gamertag != nullptr) {
      XuiTextElementSetText(&self->txtGamertag, gamertag);
    }
  }

  // The rank: the title of the player's category and its level (category 9 at level 9999 for the visiting player).
  const uint32_t category = IsVisitingPlayer(player) ? kVisitingCategory : player->category;
  player::playerTitleGetTextForCategory(category, text, kUiTextBufferSize);
  const uint32_t level = IsVisitingPlayer(player) ? kVisitingLevel : player->level;
  char16_t levelText[5];
  gl::glStringUnicodePrintf(levelText, 5, u" %u", level);
  libcmt::wcsncat_s(text, kUiTextBufferSize, levelText, kUiTextBufferSize - 1);
  XuiTextElementSetText(&self->txtRankData, text);

  // The cash (999999999 for the visiting player) and the garden's value.
  const uint32_t cash = IsVisitingPlayer(player) ? kVisitingCash : player->credits;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", cash);
  XuiTextElementSetText(&self->txtCashData, text);
  player::playerInstCalculateGardenValue(player);
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", player->gardenValue);
  XuiTextElementSetText(&self->txtValueData, text);

  StartMenu___MeUpdateTime(self);
  self->ignoreInput = 0;
  entity::XuiControlSetEnable(self->btnBack, 1);
  StartMenu___MeSetMode(self, kStartMenuModeIdle);
  uiGameShowCredits(self->scene.localPlayer);
  obj::objMsg_s msg = {};
  obj::objMsgInit(&msg, kMsgPaused);
  uiSystemMessageHandler(&msg);
  uiXuiSystem_s* system = self->scene.scene.system;
  self->pauseOverrideCount = system->unknown_74;
  system->unknown_74 = 0;

  SetTextFromTable(self, &self->btnBack);
  SetTextFromTable(self, &self->btnQuit);
  SetTextFromTable(self, &self->btnSaveAndQuit);
  SetTextFromTable(self, &self->btnSaveAndContinue);
  SetTextFromTable(self, &self->chkInvertX);
  SetTextFromTable(self, &self->chkInvertY);
  SetTextFromTable(self, &self->chkAdvControls);
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, &self->txtDuration, nullptr);
  XuiTextElementSetText(&self->txtDuration, uiTextBuffer());
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Title", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Cash", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Value", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Days", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Hours", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Minutes", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"text_Rank", nullptr);
  self->msgBox = 0xFFFFFFFFu;
  return 1;
}
DETIP_NATIVE(sub_8263C640, StartMenu__OnInit);

// StartMenu::_MeUpdateTime(this): the player's played time split into days, hours and minutes, each shown as an integer.
void StartMenu___MeUpdateTime(uiStartMenu_s* self) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  float parts[3] = {};
  float seconds = 0.0f;
  player::meSplitPlayedTime(player->time.playedPinataSecs, &parts[0], &parts[1], &parts[2], &seconds);
  uiXuiHandle* const elements[] = {&self->txtDaysData, &self->txtHoursData, &self->txtMinutesData};
  for (uint32_t index = 0; index < 3; ++index) {
    const int32_t value = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(parts[index]));
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%i", value);
    XuiTextElementSetText(elements[index], text);
  }
}
DETIP_NATIVE(sub_8263CC20, StartMenu___MeUpdateTime);

// StartMenu::OnDestroy(this): the credits closed and the xui system's pause override count given back.
void StartMenu__OnDestroy(uiStartMenu_s* self) {
  uiGameCloseCredits();
  self->scene.scene.system->unknown_74 = self->pauseOverrideCount;
}
DETIP_NATIVE(sub_8263CD30, StartMenu__OnDestroy);

// StartMenu::OnTick(this, seconds): a confirmation box's answer acted on (modes 2 to 4), a save's end waited for (modes
// 5 and 6, an error or the end of mode 6 closing the menu), then the played time refreshed.
void StartMenu__OnTick(uiStartMenu_s* self, [[maybe_unused]] float seconds) {
  switch (self->mode - 2u) {
    case 0:
      FinishConfirmation(self, kStartMenuModeFrontend);
      break;
    case 1:
      FinishConfirmation(self, kStartMenuModeSavingToQuit);
      break;
    case 2:
      FinishConfirmation(self, kStartMenuModeSavingToContinue);
      break;
    case 3:
      if (scene::scenePinataSavingHasError() != 0) {
        StartMenu___MeSetMode(self, kStartMenuModeClose);
      } else if (scene::scenePinataSavingIsActive() == 0) {
        StartMenu___MeSetMode(self, kStartMenuModeFrontend);
      }
      break;
    case 4:
      if (scene::scenePinataSavingHasError() != 0 || scene::scenePinataSavingIsActive() == 0) {
        StartMenu___MeSetMode(self, kStartMenuModeClose);
      }
      break;
    default:
      break;
  }
  StartMenu___MeUpdateTime(self);
}
DETIP_NATIVE(sub_8263CD68, StartMenu__OnTick);

// StartMenu::OnPress(this, source): while idle with input taken, quit, save and continue and save and quit ask for a
// confirmation (modes 2, 4 and 3) and back closes the menu. Whether the press was the menu's.
uint32_t StartMenu__OnPress(uiStartMenu_s* self, uiXuiHandle source) {
  if (self->ignoreInput != 0 || self->mode != kStartMenuModeIdle) {
    return 0;
  }
  if (source == self->btnQuit) {
    Confirm(self, 149, kStartMenuModeConfirmQuit);
    return 1;
  }
  if (source == self->btnSaveAndContinue) {
    Confirm(self, 159, kStartMenuModeConfirmSaveAndContinue);
    return 1;
  }
  if (source == self->btnSaveAndQuit) {
    Confirm(self, 158, kStartMenuModeConfirmSaveAndQuit);
    return 1;
  }
  if (source == self->btnBack) {
    StartMenu___MeSetMode(self, kStartMenuModeClose);
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_8263CF68, StartMenu__OnPress);

// StartMenu::GameMessageHandler(this, msg): message 660 is left unhandled, then the scene's handling.
void StartMenu__GameMessageHandler(uiStartMenu_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgClose) {
    reinterpret_cast<StartMenuCloseMsg_s*>(msg)->handled = 0;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_8263D0D0, StartMenu__GameMessageHandler);

// StartMenu::_MeSetMode(this, mode): a new mode acted on: 5 and 6 auto save, 7 saves the settings and goes to the
// frontend, 8 pauses again and saves the settings; 7 and 8 close the menu.
void StartMenu___MeSetMode(uiStartMenu_s* self, uint32_t mode) {
  if (self->mode == mode) {
    return;
  }
  self->mode = mode;
  switch (mode - 5u) {
    case 0:
    case 1:
      support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 0);
      return;
    case 2:
      StartMenu__SaveSettings(self);
      uiGameGotoFrontendEx(0);
      break;
    case 3:
      app::appMainPauseInit();
      StartMenu__SaveSettings(self);
      break;
    default:
      return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_8263D0E8, StartMenu___MeSetMode);

// StartMenu::SaveSettings(this): the invert check boxes written to the player's options (an auto save when either
// changed) and the advanced controls check box to the main garden's cursor.
void StartMenu__SaveSettings(uiStartMenu_s* self) {
  uint32_t changed = 0;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    player::profileInst_s* options = player->profile;
    const uint32_t invertX = XuiCheckboxIsChecked(self->chkInvertX);
    const uint32_t oldInvertX = options->unknown_10;
    options->unknown_10 = invertX;
    changed = invertX != oldInvertX ? 1u : 0u;
    const uint32_t invertY = XuiCheckboxIsChecked(self->chkInvertY);
    const uint32_t oldInvertY = options->unknown_14;
    options->unknown_14 = invertY;
    changed |= invertY != oldInvertY ? 1u : 0u;
  }
  cursor::cursorInst_s* cursor = MainGardenCursor();
  if (cursor != nullptr) {
    cursor::cursorInstSetControlType(cursor, XuiCheckboxIsChecked(self->chkAdvControls));
  }
  if (changed != 0) {
    support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 0);
  }
}
DETIP_NATIVE(sub_8263D1A8, StartMenu__SaveSettings);

// XuiCheckboxIsChecked(handle): the check box asked for its check state. The state.
uint32_t XuiCheckboxIsChecked(uiXuiHandle handle) {
  uiXuiMessage_s msg = {};
  uint32_t checked = 0;
  XuiMessageGetCheckstate(&msg, &checked);
  uiXuiSendMessage(handle, &msg);
  return checked;
}
DETIP_NATIVE(sub_8263D2B8, XuiCheckboxIsChecked);

// XuiMessageGetCheckstate(msg, data): msg made an XM_GET_CHECKSTATE with its 4 byte answer at data (the game's copy of
// XuiMessage, sub_82290870, is the UI service's message init).
void XuiMessageGetCheckstate(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kMsgCheckstateGet);
  XuiMessageExtra4(msg, data);
}
DETIP_NATIVE(sub_8263D2F8, XuiMessageGetCheckstate);

// XuiCheckboxSetCheck(handle, check): the check box sent an XM_SET_CHECKSTATE. What XuiSendMessage answers.
int32_t XuiCheckboxSetCheck(uiXuiHandle handle, uint32_t check) {
  uiXuiMessage_s msg = {};
  uint32_t data = 0;
  XuiMessageSetCheckstate(&msg, &data, check);
  return uiXuiSendMessage(handle, &msg);
}
DETIP_NATIVE(sub_8263D330, XuiCheckboxSetCheck);

// XuiMessageSetCheckstate(msg, data, check): msg made an XM_SET_CHECKSTATE with its 4 byte data at data, set to check.
void XuiMessageSetCheckstate(uiXuiMessage_s* msg, uint32_t* data, uint32_t check) {
  uiXuiMessageInit(msg, kMsgCheckstateSet);
  XuiMessageExtra4(msg, data);
  *data = check;
}
DETIP_NATIVE(sub_8263D370, XuiMessageSetCheckstate);

}  // namespace detip::native::ui
