// ui_xui_ingame_alert_fight, native: IngameAlertFight, the alert of a fight between two animals (their names, its
// remote camera on them, its end), and the character alert's return confirmations the link placed here.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/garden/garden.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_character.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_fight.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mate.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneFight = 130;
constexpr uint32_t kSceneFightCamera = 34;
constexpr uint32_t kCommandView = 88;
constexpr int32_t kStateRemoteCamera = 6;
constexpr uint32_t kSavedKindFight = 3;

constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAnimalEvent = 482;
constexpr uint32_t kEventFightOver = 4;

constexpr const char* kFormatSubject = "%s_%s";                                   // 0x8212AEC0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagFight = "fight";                                        // 0x8214CF64

IngameAlertFight_s* FightOf(IngameAlert_s* alert) {
  return reinterpret_cast<IngameAlertFight_s*>(alert);
}

// A fighter's name copied (35 characters at most): its user defined name, else its tag's name.
void CopyFighterName(const avatar::avatarInst_s* fighter, char16_t* name) {
  const char16_t* text = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<const pinatajuice::pinatajuiceInst_s*>(fighter->_teamData.get()));
  if (text == nullptr) {
    text = pinataobj::pinataobjGetLocName(fighter->_pinata.tag);
  }
  if (name != nullptr) {
    libcmt::wcsncpy_s(name, kFighterNameChars, text, kFighterNameChars - 1);
  }
}

}  // namespace

// IngameAlertFight's vtable (vtbl_IngameAlertFight 0x8214CF70): IngameAlert's, with the fight's init and game message
// handler, command, automatic action, saved alert and subject line, and the mate alert's sub garden test at +200;
// the bundle, viewed, tick and enable slots keep the shared do nothing functions, +192 and +204 rex_Null.
const IngameAlertFuncs_s* IngameAlertFightGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertFight__OnInit(AlertOf<IngameAlertFight_s>(scene), static_cast<IngameAlertParams_s*>(init)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertFight__GameMessageHandler(AlertOf<IngameAlertFight_s>(scene), msg); };
    funcs->bundleLoaded = AlertSlotNothing;
    funcs->canUnloadBundle = AlertSlotZero;
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertFight__HandleCommand(FightOf(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertFight__AutomaticAction(FightOf(alert)); };
    funcs->alertViewed = AlertSlotOneWord;
    funcs->customOnTick = AlertSlotNothingTick;
    // nullsub_1: its answer is what r3 held, which no caller of EnableCommands reads.
    funcs->customEnableCommands = AlertSlotZeroWord;
    funcs->createSaveableAlert = +[](IngameAlert_s* alert) { return IngameAlertFight__CreateSaveableAlert(FightOf(alert)); };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) { return IngameAlertFight__GetSubjectLineText(FightOf(alert), key, args, outTag, outName); };
    funcs->takeNewName = AlertSlotNoName;
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = +[]([[maybe_unused]] IngameAlert_s* alert) { return IngameAlertMate___MeInSubGarden(); };
    funcs->barSwitchKind = AlertSlotZero;
    return funcs;
  }();
  return table;
}

// IngameAlertCharacter::_MeShowTargetCallback(alert, result, cancelled) (name proposed): the character alert's target
// shown unless the return was cancelled. The original returns the alert when cancelled, which the pip drops.
void IngameAlertCharacter___MeShowTargetCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertCharacter__ShowTarget(reinterpret_cast<IngameAlertCharacter_s*>(alert));
}
DETIP_NATIVE(sub_825CF7F0, IngameAlertCharacter___MeShowTargetCallback);

// IngameAlertCharacter::_MeShowCharacterCallback(alert, result, cancelled) (name proposed): the character shown unless
// the return was cancelled.
void IngameAlertCharacter___MeShowCharacterCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertCharacter___MeShowCharacter(reinterpret_cast<IngameAlertCharacter_s*>(alert));
}
DETIP_NATIVE(sub_825CF800, IngameAlertCharacter___MeShowCharacterCallback);

// IngameAlertCharacter::_MeWarpCallback(alert, result, cancelled) (name proposed): the cursor warped to the target
// unless the return was cancelled.
void IngameAlertCharacter___MeWarpCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertCharacter___MeWarpCursorToTargetRequest(reinterpret_cast<IngameAlertCharacter_s*>(alert));
}
DETIP_NATIVE(sub_825CF810, IngameAlertCharacter___MeWarpCallback);

// IngameAlertFight::CreateInstance(hObj, out): a new fight alert (scene 130). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertFight__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertFight_s* self = NewSceneInstance<IngameAlertFight_s>(out);
  if (self == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&self->alert, kSceneFight);
  self->alert.base.scene.vtable = SceneFuncsOf(IngameAlertFightGetFuncs());
  return BindSceneInstance(&self->alert.base, object, out);
}
DETIP_NATIVE(sub_825CF820, IngameAlertFight__CreateInstance);

// IngameAlertFight::OnInit(this, params): the alert's, then the two fighters (fields 0 and 1), their tags and names;
// the alert is not timed. Returns 1.
uint32_t IngameAlertFight__OnInit(IngameAlertFight_s* self, IngameAlertParams_s* params) {
  IngameAlert__OnInit(&self->alert, &params->init);
  avatar::avatarInst_s* fighterA = static_cast<avatar::avatarInst_s*>(params->fields[0].pointer.get());
  self->fighterA = fighterA;
  avatar::avatarInst_s* fighterB = static_cast<avatar::avatarInst_s*>(params->fields[1].pointer.get());
  self->fighterB = fighterB;
  self->tagA = fighterA->_pinata.tag;
  self->tagB = fighterB->_pinata.tag;
  CopyFighterName(fighterA, self->nameA);
  CopyFighterName(self->fighterB, self->nameB);
  self->alert.init.timed = 0;
  return 1;
}
DETIP_NATIVE(sub_825CF898, IngameAlertFight__OnInit);

// IngameAlertFight::HandleCommand(this, command): command 88 views the fight in the main garden, or asks to return
// there first. Whether it was handled.
uint32_t IngameAlertFight__HandleCommand(IngameAlertFight_s* self, uint32_t command) {
  if (static_cast<int32_t>(command) != static_cast<int32_t>(kCommandView)) {
    return 0;
  }
  if (support::supportSceneIsThisTheMainGardenScene(self->alert.base.scene.system->scene) != 0) {
    IngameAlertFight__ViewFight(self);
  } else {
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, IngameAlertFight___MeViewFightCallback);
  }
  return 1;
}
DETIP_NATIVE(sub_825CFA98, IngameAlertFight__HandleCommand);

// IngameAlertFight::ViewFight(this): the fight camera (34) on the two fighters, after following the alert to the main
// garden from a sub garden.
void IngameAlertFight__ViewFight(IngameAlertFight_s* self) {
  if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraPairInit_s init = {};
  init.canLeave = 1;
  init.unknown_20 = 0;
  init.closes = 1;
  init.target = self->fighterA.get();
  init.second = self->fighterB.get();
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneFightCamera, &init);
}
DETIP_NATIVE(sub_825CFB20, IngameAlertFight__ViewFight);

// IngameAlertFight::AutomaticAction(this): the fight viewed (a thunk to ViewFight).
void IngameAlertFight__AutomaticAction(IngameAlertFight_s* self) {
  IngameAlertFight__ViewFight(self);
}
DETIP_NATIVE(sub_825CFB18, IngameAlertFight__AutomaticAction);

// IngameAlertFight::CreateSaveableAlert(this): a saved alert of kind 3 with the two fighters' tags. Returns it.
uiGameAlertSaved_s* IngameAlertFight__CreateSaveableAlert(IngameAlertFight_s* self) {
  uiGameAlertSaved_s* saved = uiGameAlertSavedInit(kSavedKindFight);
  auto* fight = reinterpret_cast<uiGameAlertSavedFight_s*>(saved);
  fight->tagA = self->tagA;
  fight->tagB = self->tagB;
  fight->unknown_1C = 0;
  return saved;
}
DETIP_NATIVE(sub_825CFB90, IngameAlertFight__CreateSaveableAlert);

// IngameAlertFight::GetSubjectLineText(this, key, args, outTag, outName): the "fight" subject line with both names;
// with one fighter gone, the remaining one's name, and the outputs get "fight" and the gone one's tag name. Returns 1.
uint32_t IngameAlertFight__GetSubjectLineText(IngameAlertFight_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) {
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kTagFight);
  if (self->fighterA != nullptr && self->fighterB != nullptr) {
    uiLocTextArgListAddTextArg(args, self->nameA, kFighterNameChars);
    uiLocTextArgListAddTextArg(args, self->nameB, kFighterNameChars);
    return 1;
  }
  const bool bRemains = self->fighterB != nullptr;
  *outName = support::supportPinataTagGetResourceName(bRemains ? self->tagA : self->tagB);
  *outTag = kTagFight;
  uiLocTextArgListAddTextArg(args, bRemains ? self->nameB : self->nameA, kFighterNameChars);
  return 1;
}
DETIP_NATIVE(sub_825CFBD8, IngameAlertFight__GetSubjectLineText);

// IngameAlertFight::GameMessageHandler(this, msg): the alert's handler; a fighter gone (160) is forgotten, and with
// either gone the alert is no longer kept open and leaves the alerts bar unless its remote camera shows. The end of this
// fight (event 4, its third field clear, of these two fighters) lets go of the alert too: a showing remote camera
// plays back out and the cursor is let go, else the alert leaves the bar. Then the pinata scene's handler runs.
void IngameAlertFight__GameMessageHandler(IngameAlertFight_s* self, obj::objMsg_s* msg) {
  IngameAlert__GameMessageHandler(&self->alert, msg);
  if (msg->id == kMsgAvatarGone) {
    const avatar::avatarInst_s* avatar = reinterpret_cast<const support::supportPinataMsgAvatar_s*>(msg)->avatar;
    if (avatar == self->fighterA.get()) {
      self->fighterA = nullptr;
    } else if (avatar == self->fighterB.get()) {
      self->fighterB = nullptr;
    }
    if (self->fighterA == nullptr || self->fighterB == nullptr) {
      self->alert.init.keepOpen = 0;
      if (self->alert.subState != kStateRemoteCamera) {
        IngameAlert___MeRemoveFromAlertsBar(&self->alert);
      }
    }
  } else if (msg->id == kMsgAnimalEvent) {
    const support::supportPinataGameEvent_s* event = reinterpret_cast<const support::supportPinataMsgGameEvent_s*>(msg)->event;
    if (event->type == kEventFightOver && event->fields[2].value == 0 && event->fields[0].pointer.get() == self->fighterA.get() && event->fields[1].pointer.get() == self->fighterB.get()) {
      self->alert.init.keepOpen = 0;
      if (self->alert.subState == kStateRemoteCamera) {
        const uiXuiHandle camera = uiXuiHandleManagerGetObj(self->alert.base.scene.system->handleManager, self->alert.remoteCamera);
        if (camera != 0) {
          uiXuiSceneInterruptTransitions(camera);
          uiXuiScenePlayBackFromTransition(camera);
        }
        IngameAlert___MeSetCursorHijacked(&self->alert, 0);
      } else {
        IngameAlert___MeRemoveFromAlertsBar(&self->alert);
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->alert.base, msg);
}
DETIP_NATIVE(sub_825CF960, IngameAlertFight__GameMessageHandler);

}  // namespace detip::native::ui
