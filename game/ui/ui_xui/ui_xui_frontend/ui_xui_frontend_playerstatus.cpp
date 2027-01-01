// ui_xui_frontend_playerstatus, native: FrontendPlayerStatus (scene 81), the front end's status of the garden's player:
// the gamer picture and gamertag, the title and level, the cash and the play time.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_label.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 81;
constexpr uint32_t kNotifyClosed = 5;  // what the front end is told when the status is left

// What the status shows of the just for fun game's visiting player: the top category, level 9999 and the most cash.
constexpr uint32_t kVisitorCategory = 9;
constexpr uint32_t kVisitorLevel = 9999;
constexpr uint32_t kVisitorCash = 999999999;

constexpr uint32_t kLevelChars = 5;
constexpr const char16_t* kFormatSpaceUnsigned = u" %u";  // 0x8214C130
constexpr const char16_t* kFormatUnsigned = u"%u";        // 0x82134290
constexpr const char16_t* kFormatInt = u"%i";             // 0x8214B4CC

constexpr const char16_t* kLabels[] = {u"text_Title", u"text_Cash", u"text_Days", u"text_Hours", u"text_Minutes", u"text_Rank", u"text_Duration"};  // 0x8214C138 to 0x8214C1C0

uiXuiScene_s* SceneOf(uiFrontendPlayerStatus_s* self) {
  return &self->base.scene;
}

// Whether the player is the just for fun game's visiting player (the flag set and the player the tutorial player).
bool IsVisitingPlayer(const player::playerInst_s* player) {
  return player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player;
}

}  // namespace

// vtbl_FrontendPlayerStatus (0x8214C1E0): XuiClass_Scene_Pinata's with the status's init, closing and game message
// handler; its open slot is the search list's open show, which the link folded with this scene's identical one.
const uiXuiSceneFuncs_s* FrontendPlayerStatusGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = FrontendNewFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return FrontendPlayerStatus__OnInit(SceneAs<uiFrontendPlayerStatus_s>(scene), static_cast<uiFrontendControl_s*>(init)); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { FrontendSearchList__OnOpenShow(SceneAs<uiXuiScenePinata_s>(scene)); };
    funcs->onCloseStart = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t back) { FrontendPlayerStatus__OnClosing(SceneAs<uiXuiScenePinata_s>(scene)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { FrontendPlayerStatus__GameMessageHandler(SceneAs<uiFrontendPlayerStatus_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// FrontendPlayerStatus::CreateInstance(hObj, out): a new player status scene (scene 81), its elements cleared. kXuiOk,
// or kXuiOutOfMemory.
int32_t FrontendPlayerStatus__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiFrontendPlayerStatus_s>(object, out, kSceneId, FrontendPlayerStatusGetFuncs(), [](uiFrontendPlayerStatus_s* scene) {
    scene->gamertagText = 0;
    scene->rankText = 0;
    scene->cashText = 0;
    scene->daysText = 0;
    scene->hoursText = 0;
    scene->minutesText = 0;
    scene->gamerPicture = 0;
  });
}
DETIP_NATIVE(sub_825C77F0, FrontendPlayerStatus__CreateInstance);

// FrontendPlayerStatus::OnClosing(this) (name proposed; the options list's closing too): the focus it was given handed
// back, and the texture it renders to taken off its owner signpost.
void FrontendPlayerStatus__OnClosing(uiXuiScenePinata_s* self) {
  uiXuiScene_s* scene = &self->scene;
  if (scene->takesFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
  if (scene->rendersToTexture != 0) {
    entity::entityAvatarPinataSignpostReleaseTexture(reinterpret_cast<avatar::avatarInst_s*>(scene->owner.get()), scene->dbTexture.get());
  }
}
DETIP_NATIVE(sub_825C7B58, FrontendPlayerStatus__OnClosing);

// FrontendPlayerStatus::_MeUpdateTime(this): the current player's played time split into days, hours and minutes, each
// shown as an integer.
void FrontendPlayerStatus___MeUpdateTime(uiFrontendPlayerStatus_s* self) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  float parts[3];
  float seconds = 0.0f;
  player::meSplitPlayedTime(player->time.playedPinataSecs, &parts[0], &parts[1], &parts[2], &seconds);
  uiXuiHandle* const texts[] = {&self->daysText, &self->hoursText, &self->minutesText};
  for (uint32_t part = 0; part < 3; ++part) {
    const int32_t value = static_cast<int32_t>(parts[part]);
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatInt, value);
    XuiTextElementSetText(texts[part], text);
  }
}
DETIP_NATIVE(sub_825C7BC8, FrontendPlayerStatus___MeUpdateTime);

// FrontendPlayerStatus::OnInit(this, control): the front end control (the init data itself) kept and the elements found;
// the gamer picture, the signed in user's gamertag, the current player's title with its level and the player's cash
// shown (the visiting player's fixed ones), the play time, and the labels set. Returns 1.
uint32_t FrontendPlayerStatus__OnInit(uiFrontendPlayerStatus_s* self, uiFrontendControl_s* control) {
  self->control = control;
  const uiXuiHandle handle = SceneOf(self)->handle;
  uiXuiElementGetChildById(handle, u"text_Gamertag", &self->gamertagText);     // 0x8214C058
  uiXuiElementGetChildById(handle, u"text_RankData", &self->rankText);         // 0x8214C074
  uiXuiElementGetChildById(handle, u"text_CashData", &self->cashText);         // 0x8214C090
  uiXuiElementGetChildById(handle, u"text_DaysData", &self->daysText);         // 0x8214C0AC
  uiXuiElementGetChildById(handle, u"text_HoursData", &self->hoursText);       // 0x8214C0C8
  uiXuiElementGetChildById(handle, u"text_MinutesData", &self->minutesText);   // 0x8214C0E8
  uiXuiElementGetChildById(handle, u"image_Gamerpiccy", &self->gamerPicture);  // 0x8214C10C
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  uiXuiSystemImageElementSetTexture(self->gamerPicture, support::gardenMainGetLabels(0xFFFFFFFFu));
  XuiTextElementSetText(&self->gamertagText, platform::online::liveUserGroupGetGamertag(uiSystemInstGetUserIndex()));
  player::playerTitleGetTextForCategory(IsVisitingPlayer(player) ? kVisitorCategory : player->category, text, kUiTextBufferSize);
  char16_t levelText[kLevelChars];
  gl::glStringUnicodePrintf(levelText, kLevelChars, kFormatSpaceUnsigned, IsVisitingPlayer(player) ? kVisitorLevel : player->level);
  libcmt::wcsncat_s(text, kUiTextBufferSize, levelText, kUiTextBufferSize - 1);
  XuiTextElementSetText(&self->rankText, text);
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatUnsigned, IsVisitingPlayer(player) ? kVisitorCash : player->credits);
  XuiTextElementSetText(&self->cashText, text);
  FrontendPlayerStatus___MeUpdateTime(self);
  for (const char16_t* label : kLabels) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, label, nullptr);
  }
  return 1;
}
DETIP_NATIVE(sub_825C7880, FrontendPlayerStatus__OnInit);

// FrontendPlayerStatus::GameMessageHandler(this, msg): a press, a pad message with its word set or the pads changing for
// the signed in user closes the scene; back and exit tell the front end (5), then back goes back to the scene it nests
// in (or closes) and exit closes, answered. Then the pinata scene's handler.
void FrontendPlayerStatus__GameMessageHandler(uiFrontendPlayerStatus_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kFrontendMsgPress) {
    XuiClass_Scene__Close(SceneOf(self));
  } else if (id == kFrontendMsgPad) {
    if (reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value != 0) {
      XuiClass_Scene__Close(SceneOf(self));
    }
  } else if (id == kFrontendMsgUserPads) {
    if (FrontendUserInMask(reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value)) {
      XuiClass_Scene__Close(SceneOf(self));
    }
  } else if (id == kFrontendMsgAction && FrontendHasAction(msg)) {
    const uint32_t action = FrontendActionOf(msg);
    if (action == kFrontendActionBack || action == kFrontendActionExit) {
      uiFrontendControl_s* control = self->control;
      if (control != nullptr) {
        entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(control, kNotifyClosed);
      }
      if (action == kFrontendActionBack) {
        FrontendBackOrClose(SceneOf(self));
      } else {
        XuiClass_Scene__Close(SceneOf(self));
      }
      FrontendAnswerAction(msg);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825C7CD0, FrontendPlayerStatus__GameMessageHandler);

}  // namespace detip::native::ui
