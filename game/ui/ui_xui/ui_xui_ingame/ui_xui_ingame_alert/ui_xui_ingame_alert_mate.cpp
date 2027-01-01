// ui_xui_ingame_alert_mate, native: IngameAlertMate (scene 133), the alert of two animals ready to romance in a house:
// opened, it launches the mate cutscene through the mate remote camera (in the main garden, after a return there when
// asked from elsewhere); it expires after ten seconds and goes when an animal or the house does. Also the mail alert's
// post office callbacks, which the link placed here.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mate.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_newresident.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_scenes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMate = 133;
constexpr uint32_t kSceneRemoteCameraMate = 35;
constexpr int32_t kSubStateRemoteCamera = 6;
constexpr uint32_t kCommandView = 88;
constexpr uint32_t kStatRomanceSeen = 4632;
constexpr uint32_t kCharacterMessage = 383;
constexpr uint32_t kLineRomanceSeen = 151;

constexpr float kTimeToExpire = 10.0f;  // 0x8210A9F4
constexpr float kExpired = 0.0f;        // 0x8215C724
constexpr float kQuitVolume = 1.0f;     // 0x8215C734

// The objMsg ids the mate alert takes and sends.
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgGameEvent = 482;
constexpr uint32_t kMsgMateCancelled = 674;  // sent to the ui system with the house

// The game events the alert follows (gameEventId_e): a mate event, and the mating done.
constexpr uint32_t kGameEventMate = 8;
constexpr uint32_t kGameEventMateDone = 9;

constexpr const char* kFormatSubject = "%s_%s";                                         // 0x8212AEC0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagMate = "mate";                                                 // 0x821313F4
constexpr const char* kQuitCue = "XACT_CUE_RECORDSCRATCH_RECORDSCRATCH";                 // 0x820D3220

// The house's no mating user (matingUser) and the cleared mate controller id's box (its key, 0xFF for this one).
constexpr int8_t kNoMatingUser = -2;
constexpr uint8_t kThisBox = 0xFF;

// A romancing animal's name: its user defined name, else its tag's localised name.
const char16_t* AnimalName(avatar::avatarInst_s* animal) {
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<pinatajuice::pinatajuiceInst_s*>(animal->_teamData.get()));
  return name != nullptr ? name : pinataobj::pinataobjGetLocName(animal->_pinata.tag);
}

}  // namespace

// IngameAlertMate's vtable (vtbl_IngameAlertMate 0x8214D2E8): IngameAlert's with the mate's handlers; its due test is
// _MeInSubGarden.
const IngameAlertFuncs_s* IngameAlertMateGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertMate__OnInit(AlertOf<IngameAlertMate_s>(scene), static_cast<IngameAlertMateParams_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { IngameAlertMate__OnDestroy(AlertOf<IngameAlertMate_s>(scene)); };
    funcs->scene.onCloseStart = +[](uiXuiScene_s* scene, uint32_t closing) { IngameAlertMate__OnClosing(AlertOf<IngameAlertMate_s>(scene), closing); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertMate__GameMessageHandler(AlertOf<IngameAlertMate_s>(scene), msg); };
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertMate__HandleCommand(reinterpret_cast<IngameAlertMate_s*>(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertMate__AutomaticAction(reinterpret_cast<IngameAlertMate_s*>(alert)); };
    funcs->customOnTick = +[](IngameAlert_s* alert, float step) { IngameAlertMate__CustomOnTick(reinterpret_cast<IngameAlertMate_s*>(alert), step); };
    // The original leaves what its last call put in r3 as the answer; nothing reads it.
    funcs->customEnableCommands = +[](IngameAlert_s* alert, [[maybe_unused]] uint32_t enable) {
      IngameAlertMate__CustomEnableCommands(reinterpret_cast<IngameAlertMate_s*>(alert));
      return 0u;
    };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, [[maybe_unused]] const char** label, [[maybe_unused]] const char** tag) { return IngameAlertMate__GetSubjectLineText(reinterpret_cast<IngameAlertMate_s*>(alert), key, args); };
    funcs->isDue = +[]([[maybe_unused]] IngameAlert_s* alert) { return IngameAlertMate___MeInSubGarden(); };
    return funcs;
  }();
  return table;
}

// The mail alert's post office confirmation (name proposed: IngameAlertMail::_MeGoToPostOfficeCallback)(this, result,
// cancelled): the post office visited unless cancelled.
void IngameAlertMail___MeGoToPostOfficeCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertMail_meCollectCrate(reinterpret_cast<IngameAlertMail_s*>(alert));
}
DETIP_NATIVE(sub_825D13F8, IngameAlertMail___MeGoToPostOfficeCallback);

// The post office's answer for the open mail alert (name proposed: IngameAlertMail_meCrateTakenCallback)(accepted): an
// accepted crate is taken and its alert leaves the bar, a refused one plays the denied sound. The post office forgets
// the alert.
void IngameAlertMail_meCrateTakenCallback(uint32_t accepted) {
  Ptr<IngameAlertMail_s>* open = uiSystemInstGetOpenMailAlert();
  if (accepted != 0) {
    IngameAlertMail_meTakeCrate(open->get());
    IngameAlert___MeRemoveFromAlertsBar(reinterpret_cast<IngameAlert_s*>(open->get()));
  } else {
    player::mePlayAccessDeniedSound();
  }
  *open = nullptr;
}
DETIP_NATIVE(sub_825D1408, IngameAlertMail_meCrateTakenCallback);

// IngameAlertMate::CreateInstance(hObj, out): a new mate alert (scene 133). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertMate__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertMate_s* mate = NewSceneInstance<IngameAlertMate_s>(out);
  if (mate == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&mate->alert, kSceneMate);
  mate->alert.base.scene.vtable = SceneFuncsOf(IngameAlertMateGetFuncs());
  return BindSceneInstance(&mate->alert.base, object, out);
}
DETIP_NATIVE(sub_825D1478, IngameAlertMate__CreateInstance);

// IngameAlertMate::OnDestroy(this): a house still there is freed from the mating (its mating room, mating user and
// mate controller id cleared) and the ui system told with message 674; then the alert's.
void IngameAlertMate__OnDestroy(IngameAlertMate_s* self) {
  avatar::avatarInst_s* house = self->house;
  if (house != nullptr) {
    entity::entityAvatarPinataHomeInst_s* home = entity::HomeOf(house);
    home->matingRoomBusy = 0;
    home->matingUser = kNoMatingUser;
    home->mateControllerId.key = kThisBox;
    home->mateControllerId.id = 0;
    home->mateControllerId.unknown_03 = 0;
    home->mateControllerId.save = 0;
    support::supportPinataMsgAvatar_s msg;
    obj::objMsgInit(&msg.head, kMsgMateCancelled);
    msg.avatar = house;
    uiSystemMessageHandler(&msg);
  }
  IngameAlert__OnDestroy(&self->alert);
}
DETIP_NATIVE(sub_825D15A0, IngameAlertMate__OnDestroy);

// IngameAlertMate::OnClosing(this, closing): closing, when the current player has seen a romance (stat 4632) the
// character line 383, 151 is said.
void IngameAlertMate__OnClosing([[maybe_unused]] IngameAlertMate_s* self, uint32_t closing) {
  if (closing == 0) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRomanceSeen, player::playerInstGetCurrentPlayer()) != 0) {
    game::gameEventSendCharacterFromTable(kCharacterMessage, kLineRomanceSeen, nullptr, nullptr, nullptr, 1);
  }
}
DETIP_NATIVE(sub_825D1628, IngameAlertMate__OnClosing);

// IngameAlertMate::CustomOnTick(this, step): the alert's time runs down; once it runs out it counts as timed and viewed
// and leaves the bar. An expired alert's time stays below 0 (a NaN never runs down).
void IngameAlertMate__CustomOnTick(IngameAlertMate_s* self, float step) {
  const float time = self->timeLeft;
  if (time < kExpired) {
    return;
  }
  self->timeLeft = time - step;
  if (!(self->timeLeft < kExpired)) {
    return;
  }
  self->alert.viewed = 1;
  self->alert.init.timed = 1;
  IngameAlert___MeRemoveFromAlertsBar(&self->alert);
}
DETIP_NATIVE(sub_825D17A0, IngameAlertMate__CustomOnTick);

// IngameAlertMate::CustomEnableCommands(this): an expired alert has no view command (whether the commands go on or
// off).
void IngameAlertMate__CustomEnableCommands(IngameAlertMate_s* self) {
  if (!(self->timeLeft < kExpired)) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kCommandView, 0);
}
DETIP_NATIVE(sub_825D17D8, IngameAlertMate__CustomEnableCommands);

// IngameAlertMate::HandleCommand(this, command): the view command (88), while the mate cutscene can be launched, sets
// the cutscene's uid and views the scene in the main garden, or asks to return there first. Whether it was handled.
uint32_t IngameAlertMate__HandleCommand(IngameAlertMate_s* self, uint32_t command) {
  if (command != kCommandView || support::supportPinataSceneCanLaunchMateCutscene() == 0) {
    return 0;
  }
  support::supportPinataSceneSetUidForMateCutscene(&self->uid);
  self->launched = 1;
  if (support::supportSceneIsThisTheMainGardenScene(self->alert.base.scene.system->scene) != 0) {
    IngameAlertMate__ViewMateScene(self);
  } else {
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, IngameAlertMate___MeViewMateSceneCallback);
  }
  return 1;
}
DETIP_NATIVE(sub_825D1800, IngameAlertMate__HandleCommand);

// Whether the player is in a sub garden (name proposed: IngameAlertMate::_MeInSubGarden)(): the due test of the mate,
// fight and new resident alerts.
uint32_t IngameAlertMate___MeInSubGarden() {
  return support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825D1988, IngameAlertMate___MeInSubGarden);

// IngameAlertMate::AutomaticAction(this): the mating scene viewed, as when the alert is opened (a jump to
// ViewMateScene).
void IngameAlertMate__AutomaticAction(IngameAlertMate_s* self) {
  IngameAlertMate__ViewMateScene(self);
}
DETIP_NATIVE(sub_825D18A8, IngameAlertMate__AutomaticAction);

// IngameAlertMate::OnInit(this, params): not kept open, the alert's own set up, then the house's tag, the two parents,
// the house and the mating's uid taken; not timed nor launched, ten seconds before it expires. Returns 1.
uint32_t IngameAlertMate__OnInit(IngameAlertMate_s* self, IngameAlertMateParams_s* params) {
  params->init.keepOpen = 0;
  IngameAlert__OnInit(&self->alert, &params->init);
  self->houseTag = params->house.value;
  self->parentA = static_cast<avatar::avatarInst_s*>(params->parentA.pointer.get());
  self->parentB = static_cast<avatar::avatarInst_s*>(params->parentB.pointer.get());
  self->house = static_cast<avatar::avatarInst_s*>(params->animal.pointer.get());
  std::memcpy(&self->uid, params->uid, sizeof(params->uid));
  self->alert.init.timed = 0;
  self->launched = 0;
  self->timeLeft = kTimeToExpire;
  return 1;
}
DETIP_NATIVE(sub_825D14F0, IngameAlertMate__OnInit);

// IngameAlertMate::GameMessageHandler(this, msg): the alert's handler first; then a parent or the house gone (160) is
// forgotten and quits the cutscene or the alert, as the mating done (482, event 9) does; a mate event of a house of the
// same tag that does not count (event 8, its field 6 clear) takes the alert off the bar. Then the pinata scene's handler
// runs.
void IngameAlertMate__GameMessageHandler(IngameAlertMate_s* self, obj::objMsg_s* msg) {
  IngameAlert__GameMessageHandler(&self->alert, msg);
  bool quit = false;
  if (msg->id == kMsgAvatarGone) {
    const avatar::avatarInst_s* gone = reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar;
    for (Ptr<avatar::avatarInst_s>* field : {&self->parentA, &self->parentB, &self->house}) {
      if (field->get() == gone) {
        *field = nullptr;
        quit = true;
        break;
      }
    }
  } else if (msg->id == kMsgGameEvent) {
    const support::supportPinataGameEvent_s* event = reinterpret_cast<support::supportPinataMsgGameEvent_s*>(msg)->event;
    if (event->type == kGameEventMate) {
      if (event->fields[5].value == self->houseTag && event->fields[6].value == 0) {
        IngameAlert___MeRemoveFromAlertsBar(&self->alert);
      }
    } else if (event->type == kGameEventMateDone) {
      quit = true;
    }
  }
  if (quit) {
    IngameAlertMate___MeQuitCutSceneOrAlert(self);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->alert.base, msg);
}
DETIP_NATIVE(sub_825D16B0, IngameAlertMate__GameMessageHandler);

// IngameAlertMate::ViewMateScene(this): the cutscene's uid set and the alert launched (from a sub garden the scene gets
// ready to follow the alert to the main garden), then the mate remote camera (35) shown on the parents and the house.
void IngameAlertMate__ViewMateScene(IngameAlertMate_s* self) {
  support::supportPinataSceneSetUidForMateCutscene(&self->uid);
  self->launched = 1;
  if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraMateInit_s camera = {};
  camera.parentA = self->parentA;
  camera.parentB = self->parentB;
  camera.house = self->house;
  camera.houseTag = self->houseTag;
  camera.uid = self->uid;
  camera.canLeave = 1;
  camera.unknown_30 = 0;
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneRemoteCameraMate, &camera);
}
DETIP_NATIVE(sub_825D18B0, IngameAlertMate__ViewMateScene);

// IngameAlertMate::GetSubjectLineText(this, key, args): with both parents, the subject line's key ("mate" of the subject
// lines) and the two parents' names as its arguments (each copied through the ui's text buffer). Returns 1, 0 without
// them.
uint32_t IngameAlertMate__GetSubjectLineText(IngameAlertMate_s* self, char* key, uiLocTextArgList_s* args) {
  if (self->parentA == nullptr || self->parentB == nullptr) {
    return 0;
  }
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kTagMate);
  char16_t* text = uiGetTextBuffer();
  for (avatar::avatarInst_s* parent : {self->parentA.get(), self->parentB.get()}) {
    if (parent != nullptr) {
      libcmt::wcsncpy_s(text, kUiTextBufferChars, AnimalName(parent), kUiTextBufferChars - 1);
    }
    uiLocTextArgListAddTextArg(args, text, kUiTextBufferChars);
  }
  return 1;
}
DETIP_NATIVE(sub_825D19B8, IngameAlertMate__GetSubjectLineText);

// IngameAlertMate::_MeQuitCutSceneOrAlert(this): during the cutscene (sub state 6) the mating ends in the house
// interior's scene (when there is an interior controller) and the record scratch plays; otherwise the alert leaves the
// bar. (The original passes the mating's uid to supportPinataHouseEndMating too, which takes only the scene.)
void IngameAlertMate___MeQuitCutSceneOrAlert(IngameAlertMate_s* self) {
  if (self->alert.subState != kSubStateRemoteCamera) {
    IngameAlert___MeRemoveFromAlertsBar(&self->alert);
    return;
  }
  scene::sceneControlObjInst_s* controller = support::supportPinataSceneGetMateHouseInteriorController();
  if (controller != nullptr) {
    support::supportPinataHouseEndMating(controller->scene);
  }
  app::appScene_s* sound = uiXuiSystemGetSceneWorkspace(self->alert.base.scene.system, 0);
  const uint32_t token = audio::audioCueIdGetToken(kQuitCue);
  scene::sceneSfxOneShotHash(sound, &token, nullptr, nullptr, kQuitVolume);
}
DETIP_NATIVE(sub_825D1AC0, IngameAlertMate___MeQuitCutSceneOrAlert);

}  // namespace detip::native::ui
