// ui_xui_ingame_alert_newresident, native: IngameAlertNewResident (scene 135), the alert of an animal that became a
// resident: opened, it shows the animal through the remote camera (in the main garden, after a return there when asked
// from elsewhere), follows the animal when it is replaced and goes when it does; the first animal with a named species
// a player views brings up the evolve pip. Also the mate alert's view callback, which the link placed here.

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/player/player.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_character.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mate.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_newresident.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_scenes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_subjectline.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneNewResident = 135;
constexpr uint32_t kSceneRemoteCamera = 32;
constexpr int32_t kSubStateRemoteCamera = 6;
constexpr uint32_t kCommandView = 88;
constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kAbilityLeave = 82;
constexpr uint32_t kStatEvolveSeen = 9134;
constexpr uint32_t kCharacterMessage = 383;
constexpr uint32_t kNoUser = 0xFFFFFFFFu;
constexpr uint32_t kPipLine = 22;

// The objMsg ids the alert takes.
constexpr uint32_t kMsgAvatarReplaced = 159;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgGameEvent = 482;

// The game events the alert follows (gameEventId_e): the animal became a resident, and it settled.
constexpr uint32_t kGameEventResident = 3;
constexpr uint32_t kGameEventSettled = 11;

constexpr const char* kFormatSubject = "%s_%s%s";                                       // 0x8214D6B0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagNewResident = "newresident";                                   // 0x8214D3E8
constexpr const char* kTagBranch = "branch_*";                                           // 0x8214D674
constexpr const char* kPipEvolve = "evolvePip";                                          // 0x8214D3F4

// 159: an avatar replaced by another (the old one at +4, the new one at +8).
struct AvatarReplacedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<avatar::avatarInst_s> replacement;
};

// The remote camera scene the alert opened.
IngameRemoteCamera_s* RemoteCameraOf(IngameAlertNewResident_s* self) {
  return IngameRemoteCamera__GetObjectFromHandle(uiXuiHandleManagerGetObj(self->alert.base.scene.system->handleManager, self->alert.remoteCamera));
}

// Whether an animal event is the alert's: the alert has its animal, the event is of it (field 0) and unflagged (field
// 1), and the remote camera shows.
bool IsOwnCameraEvent(const IngameAlertNewResident_s* self, const support::supportPinataGameEvent_s* event) {
  const avatar::avatarInst_s* animal = self->animal;
  return animal != nullptr && event->fields[0].pointer.get() == animal && event->fields[1].value == 0 && self->alert.subState == kSubStateRemoteCamera;
}

}  // namespace

// IngameAlertNewResident's vtable (vtbl_IngameAlertNewResident 0x8214D400): IngameAlert's with the new resident's
// handlers; its due test is the mate alert's _MeInSubGarden, and it proposes the bar switch of kind 1.
const IngameAlertFuncs_s* IngameAlertNewResidentGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertNewResident__OnInit(AlertOf<IngameAlertNewResident_s>(scene), static_cast<IngameAlertParams_s*>(init)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertNewResident__GameMessageHandler(AlertOf<IngameAlertNewResident_s>(scene), msg); };
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertNewResident__HandleCommand(reinterpret_cast<IngameAlertNewResident_s*>(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertNewResident__AutomaticAction(reinterpret_cast<IngameAlertNewResident_s*>(alert)); };
    funcs->alertViewed = +[](IngameAlert_s* alert, uint32_t cancelled) { return IngameAlertNewResident__AlertViewed(reinterpret_cast<IngameAlertNewResident_s*>(alert), cancelled); };
    // The original leaves what its last call put in r3 as the answer; nothing reads it.
    funcs->customEnableCommands = +[](IngameAlert_s* alert, [[maybe_unused]] uint32_t enable) {
      IngameAlertNewResident__CustomEnableCommands(reinterpret_cast<IngameAlertNewResident_s*>(alert));
      return 0u;
    };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, const char** label, const char** tag) { return IngameAlertNewResident__GetSubjectLineText(reinterpret_cast<IngameAlertNewResident_s*>(alert), key, args, label, tag); };
    funcs->isDue = +[]([[maybe_unused]] IngameAlert_s* alert) { return IngameAlertMate___MeInSubGarden(); };
    funcs->barSwitchKind = AlertSlotOne;
    return funcs;
  }();
  return table;
}

// The mate alert's view confirmation (name proposed: IngameAlertMate::_MeViewMateSceneCallback)(this, result,
// cancelled): the mate scene viewed unless cancelled.
void IngameAlertMate___MeViewMateSceneCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertMate__ViewMateScene(reinterpret_cast<IngameAlertMate_s*>(alert));
}
DETIP_NATIVE(sub_825D1B68, IngameAlertMate___MeViewMateSceneCallback);

// IngameAlertNewResident::CreateInstance(hObj, out): a new new resident alert (scene 135). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertNewResident__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertNewResident_s* resident = NewSceneInstance<IngameAlertNewResident_s>(out);
  if (resident == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&resident->alert, kSceneNewResident);
  resident->alert.base.scene.vtable = SceneFuncsOf(IngameAlertNewResidentGetFuncs());
  return BindSceneInstance(&resident->alert.base, object, out);
}
DETIP_NATIVE(sub_825D1B78, IngameAlertNewResident__CreateInstance);

// IngameAlertNewResident::OnInit(this, params): the alert's own set up, then the animal (field 0) and its species: the
// event's tag (field 2) when it names one (field 1), else the animal's, taken back to its base tag. Returns 1.
uint32_t IngameAlertNewResident__OnInit(IngameAlertNewResident_s* self, IngameAlertParams_s* params) {
  IngameAlert__OnInit(&self->alert, &params->init);
  self->animal = static_cast<avatar::avatarInst_s*>(params->fields[0].pointer.get());
  self->hasTag = params->fields[1].value;
  self->species = self->hasTag != 0 ? params->fields[2].value : self->animal->_pinata.tag;
  self->species = support::supportPinataAnimalGetBaseTag(self->species);
  return 1;
}
DETIP_NATIVE(sub_825D1BF0, IngameAlertNewResident__OnInit);

// IngameAlertNewResident::CustomEnableCommands(this): without the animal the view command is off (whether the commands
// go on or off).
void IngameAlertNewResident__CustomEnableCommands(IngameAlertNewResident_s* self) {
  if (self->animal != nullptr) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kCommandView, 0);
}
DETIP_NATIVE(sub_825D1E10, IngameAlertNewResident__CustomEnableCommands);

// IngameAlertNewResident::HandleCommand(this, command): the view command (88) views the animal in the main garden, or
// asks to return there first. Whether it was handled.
uint32_t IngameAlertNewResident__HandleCommand(IngameAlertNewResident_s* self, uint32_t command) {
  if (command != kCommandView) {
    return 0;
  }
  if (support::supportSceneIsThisTheMainGardenScene(self->alert.base.scene.system->scene) != 0) {
    IngameAlertNewResident__ViewAnimal(self);
  } else {
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, IngameAlertNewResident___MeViewAnimalCallback);
  }
  return 1;
}
DETIP_NATIVE(sub_825D1E30, IngameAlertNewResident__HandleCommand);

// IngameAlertNewResident::ViewAnimal(this): from a sub garden the scene gets ready to follow the alert to the main
// garden; then the remote camera (32) shown on the animal, one the player may leave.
void IngameAlertNewResident__ViewAnimal(IngameAlertNewResident_s* self) {
  if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraInit_s camera = {};
  camera.canLeave = 1;
  camera.unknown_1C = 0;
  camera.target = self->animal.get();
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneRemoteCamera, &camera);
}
DETIP_NATIVE(sub_825D1EB8, IngameAlertNewResident__ViewAnimal);

// IngameAlertNewResident::GetSubjectLineText(this, key, args, label, tag): the "newresident" subject line with the
// species as its number argument; with both outputs asked for, the label "newresident" and the species' shortest name
// as its tag. Returns 1.
uint32_t IngameAlertNewResident__GetSubjectLineText(IngameAlertNewResident_s* self, char* key, uiLocTextArgList_s* args, const char** label, const char** tag) {
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kTagNewResident, kTagBranch);
  uiLocTextArgListAddNumberArg(args, self->species);
  if (label != nullptr && tag != nullptr) {
    *label = kTagNewResident;
    *tag = support::supportPinataTagGetResourceName(self->species);
  }
  return 1;
}
DETIP_NATIVE(sub_825D1F20, IngameAlertNewResident__GetSubjectLineText);

// IngameAlertNewResident::AutomaticAction(this): the new resident viewed, as when the alert is opened (a jump to
// ViewAnimal).
void IngameAlertNewResident__AutomaticAction(IngameAlertNewResident_s* self) {
  IngameAlertNewResident__ViewAnimal(self);
}
DETIP_NATIVE(sub_825D1EB0, IngameAlertNewResident__AutomaticAction);

// IngameAlertNewResident::GameMessageHandler(this, msg): the alert's handler first; then the animal replaced (159) is
// followed (its species looked up again), the animal gone (160) takes the alert off the bar, and the animal's events
// while the remote camera shows it: becoming a resident (3, with a named species) lets the camera go back and leave as
// it may, settling (11) closes the camera of an automatic alert. Then the pinata scene's handler runs.
void IngameAlertNewResident__GameMessageHandler(IngameAlertNewResident_s* self, obj::objMsg_s* msg) {
  IngameAlert__GameMessageHandler(&self->alert, msg);
  bool updateCamera = false;
  if (msg->id == kMsgAvatarReplaced) {
    const AvatarReplacedMsg_s* replaced = reinterpret_cast<AvatarReplacedMsg_s*>(msg);
    if (self->animal == replaced->avatar.get()) {
      avatar::avatarInst_s* animal = replaced->replacement;
      self->animal = animal;
      self->species = support::supportPinataAnimalGetBaseTag(animal->_pinata.tag);
      updateCamera = self->alert.subState == kSubStateRemoteCamera;
    }
  } else if (msg->id == kMsgAvatarGone) {
    if (self->animal == reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get()) {
      self->animal = nullptr;
      IngameAlert___MeRemoveFromAlertsBar(&self->alert);
    }
  } else if (msg->id == kMsgGameEvent) {
    const support::supportPinataGameEvent_s* event = reinterpret_cast<support::supportPinataMsgGameEvent_s*>(msg)->event;
    if (event->type == kGameEventResident) {
      updateCamera = self->hasTag != 0 && IsOwnCameraEvent(self, event);
    } else if (event->type == kGameEventSettled && IsOwnCameraEvent(self, event)) {
      IngameRemoteCamera_s* camera = RemoteCameraOf(self);
      if (self->alert.init.automatic != 0) {
        XuiClass_Scene__Close(&camera->base.scene);
      }
    }
  }
  if (updateCamera) {
    IngameRemoteCamera_s* camera = RemoteCameraOf(self);
    XuiClass_Scene_Pinata__ModifyAbility(&camera->base, kAbilityBack, 1);
    XuiClass_Scene_Pinata__ModifyAbility(&camera->base, kAbilityLeave, camera->canLeave != 0 ? 1u : 0u);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->alert.base, msg);
}
DETIP_NATIVE(sub_825D1C68, IngameAlertNewResident__GameMessageHandler);

// IngameAlertNewResident::AlertViewed(this, cancelled): the first time a player views an animal with a named species
// (stat 9134), the evolve pip (383) shows and the stat is set. Returns 0 when the pip showed, else 1.
uint32_t IngameAlertNewResident__AlertViewed(IngameAlertNewResident_s* self, uint32_t cancelled) {
  if (cancelled != 0 || self->hasTag == 0) {
    return 1;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatEvolveSeen, player::playerInstGetCurrentPlayer()) != 0) {
    return 1;
  }
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kPipEvolve, aid);
  IngameAlert___MeShowPip(&self->alert, kCharacterMessage, 1, 0, aid, nullptr, 1, 1, 0, 0, kNoUser, kPipLine, nullptr);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatEvolveSeen);
  return 0;
}
DETIP_NATIVE(sub_825D1FC8, IngameAlertNewResident__AlertViewed);

}  // namespace detip::native::ui
