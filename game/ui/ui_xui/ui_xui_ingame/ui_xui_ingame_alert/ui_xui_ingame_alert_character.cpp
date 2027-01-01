// ui_xui_ingame_alert_character, native: IngameAlertCharacter, the alert of a character (a visitor or a garden
// character) with its pip, its icon and its remote camera on the character's target, the Leafos log its pips fill, and
// the remote camera scene's getter and the alerts' shared rex_Null the link placed here.

#include <cstring>
#include <string>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_character.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mail.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneCharacter = 134;
constexpr uint32_t kSceneRemoteCamera = 32;
constexpr uint32_t kPipCue = 22;

constexpr uint32_t kAbilityShowCharacter = 88;
constexpr uint32_t kAbilityView = 90;
constexpr uint32_t kAbilityWarp = 91;
constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kAbilityLeave = 82;
constexpr int32_t kTagNoWarp = 385;
constexpr int32_t kTagLeafos = 1;
constexpr int32_t kSpeakerLeafos = 383;
constexpr int32_t kSpeakerLangston = 173;
constexpr int32_t kSpeakerJardiniero = 400;
constexpr uint32_t kNoLine = 0xFFFFFFFFu;

constexpr uint32_t kMsgAvatarReplaced = 159;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgWarpOff = 314;
constexpr uint32_t kMsgWarpCheck = 315;
constexpr uint32_t kMsgCameraShown = 668;
constexpr uint32_t kMsgCursorWarped = 661;

constexpr uint32_t kStatProduceSeen = 9383;
constexpr uint32_t kLevelCues = 43;   // the levels with a cue of their own
constexpr uint32_t kLeafosLogMax = 50;

constexpr const char16_t* kNameRemoteCamera = u"IngameRemoteCamera";             // 0x8214CD94
constexpr const char16_t* kNameXuiScene = u"XuiScene";                            // 0x82127A3C
constexpr const char16_t* kFormatNumber = u"%d";                                  // 0x82119BF4
constexpr const char16_t* kEmptyText = u"";                                       // 0x82119F44
constexpr const char16_t* kIdLeafGreen = u"leafGreen";                            // 0x8214CDEC
constexpr const char16_t* kIdLeafOrange = u"leafOrange";                          // 0x8214CE00
constexpr const char* kFormatLevelCue = "XACT_CUE_SPEECHDEDOS_LEVEL_%u";          // 0x8214CDBC
constexpr const char* kFormatProduceCue = "XACT_CUE_SPEECHDEDOS_PRODUCE_%s";      // 0x8214CE3C
constexpr const char* kIconPlayerLevel = "playerLevelIcon";                       // 0x8214CDDC
constexpr const char* kIconLangston = "langstonHead";                             // 0x8214A1CC
constexpr const char* kIconJardiniero = "jardinieroHead";                         // 0x8214A1DC
constexpr const char* kAidProduceReady = "aid_pip_pinata_alert_produceready";     // 0x8214CE18
constexpr const char* kFormatSubject = "%s_%s";                                   // 0x8212AEC0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kGroupCharacter = "character";                              // 0x8214CE5C
constexpr const char* kGroupPip = "pip";                                          // 0x8213031C
constexpr const char* kTagSummary = "summary";                                    // 0x82130314
constexpr const char* kTagZero = "0";                                             // 0x82119BDC
constexpr const char* kTagSubject = "subject";                                    // 0x8214CE68
constexpr const char* kTagOne = "1";                                              // 0x8211661C

// 159: an avatar replaced by another.
struct AvatarReplacedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> old;
  Ptr<avatar::avatarInst_s> replacement;
};

IngameAlertCharacter_s* CharacterOf(IngameAlert_s* alert) {
  return reinterpret_cast<IngameAlertCharacter_s*>(alert);
}

// The alerts bar the alert sits on.
IngameAlertsBar_s* AlertsBarOf(IngameAlert_s* alert) {
  return IngameAlertsBar__GetObjectFromHandle(uiXuiHandleManagerGetObj(alert->base.scene.system->handleManager, alert->init.alertsBar));
}

// Whether the top garden scene is a sub garden.
bool InSubGarden() {
  return support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0;
}

// Whether the target is in the scene of the active state (the first scene slot in state 1).
bool TargetInActiveScene(const avatar::avatarInst_s* target) {
  return target->scene.get() == app::appSceneGetSceneInState(1);
}

// Whether the 8 byte aid is all zero.
bool IsZeroAid(const uint8_t* aid) {
  static constexpr uint8_t kZero[8] = {};
  return std::memcmp(aid, kZero, sizeof(kZero)) == 0;
}

// The index of the 8 byte aid among a list's items (an aidlist asset), -1 when it is not there (or there is no list).
// The original tested its list's first entry before it looked for the end, so an empty list, whose first entry was the
// zero aid that ended it, finds a zero aid at index 0.
int32_t PipIndex(const asset::assetList_s* list, const uint8_t* aid) {
  if (list == nullptr) {
    return -1;
  }
  if (list->items.empty()) {
    return IsZeroAid(aid) ? 0 : -1;
  }
  for (size_t index = 0; index < list->items.size(); ++index) {
    if (std::memcmp(list->items[index].aid, aid, 8) == 0) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

// A text added to an argument list, its length given as `extra` past the text's.
void AddTextArg(uiLocTextArgList_s* args, const char16_t* text, uint32_t extra) {
  uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(std::char_traits<char16_t>::length(text)) + extra);
}

// A wide string that is not there or empty.
bool IsEmptyText(const char16_t* text) {
  return text == nullptr || text[0] == 0;
}

// The first text of the pip's character group for the character (its shortest name the text's name), with the
// alert's text arguments.
const char16_t* CharacterText(IngameAlertCharacter_s* self) {
  uiXuiDsPip_s* pip = uiXuiDsPipInit(self->pip);
  uiLocTextArgList_s* args = self->textArgs;
  const char* name = support::supportPinataTagGetResourceName(self->character);
  const char16_t* text = uiXuiDsPipGetFirstText(pip, kGroupCharacter, name, args);
  uiXuiDsPipRelease(pip);
  return text;
}

// The warp command off while the scene's ui game has a second cursor (a couch player).
void WarpOffWithSecondCursor(IngameAlertCharacter_s* self) {
  if (GardenCursor(self->alert.base.scene.system->scene, 1) != nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, 0);
  }
}

}  // namespace

// The produce ready pip's aid (the ui system instance's +24856, 8 bytes), looked up by the first character alert's
// init. (Declared as in ui_xui_ingame_alert_classes_pending.h.) Native only.
uint8_t* uiSystemInstGetProduceReadyAid() {
  static uint8_t aid[8] = {};
  return aid;
}

// IngameAlertCharacter's vtable (vtbl_IngameAlertCharacter 0x8214CE70): IngameAlert's, with the character's init,
// destroy and game message handler, its bundle slots (+156 loaded, +160 and +204 the bundle's busy flag), command,
// automatic action, enable, subject line and warp test (+200); +184 and +192 hold rex_Null (this file's
// IngameAlertCharacter__Null), +172 ReturnOne and +176 nullsub_1.
const IngameAlertFuncs_s* IngameAlertCharacterGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertCharacter__OnInit(AlertOf<IngameAlertCharacter_s>(scene), static_cast<IngameAlertParams_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { IngameAlertCharacter__OnDestroy(AlertOf<IngameAlertCharacter_s>(scene)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertCharacter__GameMessageHandler(AlertOf<IngameAlertCharacter_s>(scene), msg); };
    funcs->bundleLoaded = +[](IngameAlert_s* alert) { IngameAlertCharacter___MeBundleLoaded(CharacterOf(alert)); };
    funcs->canUnloadBundle = +[](IngameAlert_s* alert) { return IngameAlertCharacter___MeCanUnloadBundle(CharacterOf(alert)); };
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertCharacter__HandleCommand(CharacterOf(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertCharacter__AutomaticAction(CharacterOf(alert)); };
    funcs->alertViewed = AlertSlotOneWord;
    funcs->customOnTick = AlertSlotNothingTick;
    // The original takes no enable word and answers what r3 held, which no caller of EnableCommands reads.
    funcs->customEnableCommands = +[](IngameAlert_s* alert, [[maybe_unused]] uint32_t enable) {
      IngameAlertCharacter__CustomEnableCommands(CharacterOf(alert));
      return 0u;
    };
    funcs->createSaveableAlert = AlertSlotNoSave;
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) { return IngameAlertCharacter__GetSubjectLineText(CharacterOf(alert), key, args, outTag, outName); };
    funcs->takeNewName = AlertSlotNoName;
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = +[](IngameAlert_s* alert) { return IngameAlertCharacter__WarpCursorToTarget(CharacterOf(alert)); };
    funcs->barSwitchKind = +[](IngameAlert_s* alert) { return IngameAlertCharacter___MeCanUnloadBundle(CharacterOf(alert)); };
    return funcs;
  }();
  return table;
}

// The alerts' empty answer (IDA: rex_Null)(): 0. Every alert class's vtable holds it in its unused slots; natively
// those slots hold the shared AlertSlot functions of ui_xui_ingame_alert_support.h, which answer the same.
uint32_t IngameAlertCharacter__Null() {
  return 0;
}
DETIP_NATIVE(sub_825CE718, IngameAlertCharacter__Null);

// IngameAlertCharacter::CreateInstance(hObj, out): a new character alert (scene 134). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertCharacter__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertCharacter_s* self = NewSceneInstance<IngameAlertCharacter_s>(out);
  if (self == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&self->alert, kSceneCharacter);
  self->alert.base.scene.vtable = SceneFuncsOf(IngameAlertCharacterGetFuncs());
  return BindSceneInstance(&self->alert.base, object, out);
}
DETIP_NATIVE(sub_825CE720, IngameAlertCharacter__CreateInstance);

// IngameRemoteCamera::GetObjectFromHandle (IDA: rex_IngameRemoteCamera_MeEnsureIngameRemoteCamera)(hObj): the remote
// camera scene object of the handle. The class and its base are looked up by name once, as the original's ensure does.
IngameRemoteCamera_s* IngameRemoteCamera__GetObjectFromHandle(uiXuiHandle handle) {
  static const bool lookedUp = [] {
    uiXuiFindClass(kNameRemoteCamera);
    uiXuiFindClass(kNameXuiScene);
    return true;
  }();
  static_cast<void>(lookedUp);
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<IngameRemoteCamera_s*>(object);
}
DETIP_NATIVE(sub_825CE798, IngameRemoteCamera__GetObjectFromHandle);

// IngameAlertCharacter::_MeCanUnloadBundle(this): the bundle's busy flag.
uint32_t IngameAlertCharacter___MeCanUnloadBundle(IngameAlertCharacter_s* self) {
  return static_cast<uint32_t>(self->bundleBusy);
}
DETIP_NATIVE(sub_825CECA8, IngameAlertCharacter___MeCanUnloadBundle);

// IngameAlertCharacter::_MeBundleLoaded(this): the first time, a Leafos alert without text arguments adds its pip's
// lines to the Leafos log. The bundle then counts as done.
void IngameAlertCharacter___MeBundleLoaded(IngameAlertCharacter_s* self) {
  if (self->bundleDone == 0 && self->textArgs == nullptr && self->character == kTagLeafos) {
    IngameAlertCharacter___MeAddLeafosLogEntry(self);
  }
  self->bundleDone = 1;
}
DETIP_NATIVE(sub_825CECB0, IngameAlertCharacter___MeBundleLoaded);

// IngameAlertCharacter::OnDestroy(this): the alert's, then its text arguments released, its icon's unit closed and its
// bundle no longer busy.
void IngameAlertCharacter__OnDestroy(IngameAlertCharacter_s* self) {
  IngameAlert__OnDestroy(&self->alert);
  if (self->textArgs != nullptr) {
    uiLocTextArgListRelease(self->textArgs);
    self->textArgs = nullptr;
  }
  if (self->unit != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(self->unit));
    self->unit = nullptr;
  }
  if (self->bundleBusy != 0) {
    self->bundleBusy = 0;
  }
}
DETIP_NATIVE(sub_825CEE60, IngameAlertCharacter__OnDestroy);

// IngameAlertCharacter::ShowTarget(this): the remote camera (32) on the character's target; from a sub garden with
// the target in the active scene the alert is followed to the main garden first.
void IngameAlertCharacter__ShowTarget(IngameAlertCharacter_s* self) {
  const avatar::avatarInst_s* target = self->target;
  if (target == nullptr) {
    return;
  }
  if (InSubGarden() && TargetInActiveScene(target)) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraInit_s init = {};
  init.canLeave = 1;
  init.unknown_1C = 0;
  init.target = self->target.get();
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneRemoteCamera, &init);
}
DETIP_NATIVE(sub_825CF2F8, IngameAlertCharacter__ShowTarget);

// IngameAlertCharacter::WarpCursorToTarget(this): whether the alert may appear by itself (the vtable's +200): only from
// a sub garden, at once when the target is in the active scene, else while the bundle is held (1).
uint32_t IngameAlertCharacter__WarpCursorToTarget(IngameAlertCharacter_s* self) {
  if (!InSubGarden()) {
    return 0;
  }
  const avatar::avatarInst_s* target = self->target;
  if (target != nullptr && TargetInActiveScene(target)) {
    return 1;
  }
  return self->bundleBusy == 1 ? 1u : 0u;
}
DETIP_NATIVE(sub_825CF4F0, IngameAlertCharacter__WarpCursorToTarget);

// IngameAlertCharacter::AutomaticAction(this): the target shown, or the character without one.
void IngameAlertCharacter__AutomaticAction(IngameAlertCharacter_s* self) {
  if (self->hasTarget != 0) {
    IngameAlertCharacter__ShowTarget(self);
    return;
  }
  IngameAlertCharacter___MeShowCharacter(self);
}
DETIP_NATIVE(sub_825CF598, IngameAlertCharacter__AutomaticAction);

// IngameAlertCharacter::CustomEnableCommands(this): without a target the view and warp commands are off; with one,
// the warp command is off for a target of tag 385 and while the scene's ui game has a second cursor.
void IngameAlertCharacter__CustomEnableCommands(IngameAlertCharacter_s* self) {
  const avatar::avatarInst_s* target = self->target;
  if (target == nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityView, 0);
  } else if (target->_pinata.tag != kTagNoWarp) {
    if (GardenCursor(self->alert.base.scene.system->scene, 1) == nullptr) {
      return;
    }
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, 0);
}
DETIP_NATIVE(sub_825CF760, IngameAlertCharacter__CustomEnableCommands);

// IngameAlertCharacter::OnInit(this, params): the alert takes its pip, target, speaker, character's avatar, text,
// whether its action shows the target, the pip's lines and line from the params (fields 0 to 9), its view and warp
// commands off without a target (warp off too with a second cursor); a produce ready pip holds the bundle (and is
// automatic, unless player stat 9383 counts it and was already set), the player level pips get their number and level
// cue, the icon is the player level's or the speaker's, the leaf shows orange when asked, a produce ready pip speaks
// the produce's cue, and the bundle loads. Returns 1.
uint32_t IngameAlertCharacter__OnInit(IngameAlertCharacter_s* self, IngameAlertParams_s* params) {
  const support::supportPinataGameEventField_u* fields = params->fields;
  std::memcpy(self->pip, fields[0].pointer.get(), sizeof(self->pip));
  avatar::avatarInst_s* target = static_cast<avatar::avatarInst_s*>(fields[1].pointer.get());
  self->target = target;
  self->speaker = fields[2].value;
  self->speakerObject = static_cast<avatar::avatarInst_s*>(fields[3].pointer.get());
  self->hasTarget = fields[5].value;
  self->alert.pipLines = fields[7].word;
  self->pipLine = fields[8].word;
  if (target == nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityView, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, 0);
  }
  WarpOffWithSecondCursor(self);

  // A produce ready pip holds the bundle; one player stat 9383 counts is automatic only until the stat is set.
  const bool produce = PipIndex(uiSystemPinataGetKnownPips(1), self->pip) != -1;
  self->bundleBusy = produce ? 1 : 0;
  if (produce) {
    if (PipIndex(uiSystemPinataGetKnownPips(0), self->pip) != -1) {
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatProduceSeen, player::playerInstGetCurrentPlayer()) == 0) {
        params->init.automatic = 1;
      }
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatProduceSeen, 1);
    } else {
      params->init.automatic = 1;
      params->init.keepOpen = 0;
    }
  }
  IngameAlert__OnInit(&self->alert, &params->init);

  // The player level pips: the level shown as text, with its own cue up to level 43.
  const uiXuiHandle handle = self->alert.base.scene.handle;
  if (fields[6].value > 0) {
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatNumber, fields[6].value);
    uiSetText(handle, text);
    const uint32_t level = fields[6].word;
    if (static_cast<int32_t>(level) > static_cast<int32_t>(kLevelCues)) {
      self->cue[0] = 0;
    } else {
      audio::audioCueIdPrintf(self->cue, kFormatLevelCue, level);
    }
  } else {
    uiSetText(handle, kEmptyText);
    self->cue[0] = 0;
  }

  // The icon: the player level's, Langston's or Jardiniero's head, else the speaker's image.
  uint8_t iconAid[8] = {};
  int32_t found = 0;
  if (fields[6].value > 0) {
    found = game::gameAssetRefGetAid(kIconPlayerLevel, iconAid);
  } else if (self->speaker == kSpeakerLangston) {
    found = game::gameAssetRefGetAid(kIconLangston, iconAid);
  } else if (self->speaker == kSpeakerJardiniero) {
    found = game::gameAssetRefGetAid(kIconJardiniero, iconAid);
  } else {
    found = static_cast<int32_t>(uiGameGetImageFromTag(self->speaker, iconAid));
  }
  if (found != 0) {
    void* unit = asset::assetManOpen_821D1CD0(iconAid);
    self->unit = unit;
    uiXuiSystemControlSetTexture_Obj(handle, unit);
  } else {
    self->unit = nullptr;
  }

  const auto* textArgs = static_cast<const uiLocTextArgList_s*>(fields[4].pointer.get());
  if (textArgs != nullptr) {
    uiLocTextArgList_s* args = uiLocTextArgListInit();
    self->textArgs = args;
    uiLocTextArgListCopy(args, textArgs);
  } else {
    self->textArgs = nullptr;
  }
  const avatar::avatarInst_s* shownTarget = self->target;
  self->targetKind = shownTarget != nullptr ? shownTarget->_pinata.tag : 1;
  const avatar::avatarInst_s* speakerObject = self->speakerObject;
  self->character = speakerObject != nullptr ? speakerObject->_pinata.tag : 1;
  self->character = support::supportPinataAnimalGetBaseTag(self->character);

  // The leaf: orange when asked (the green one hidden).
  if (fields[9].word != 0) {
    uiXuiHandle visual = 0;
    uiXuiHandle leafGreen = 0;
    uiXuiHandle leafOrange = 0;
    if (uiXuiControlGetVisual(handle, &visual) < 0) {
      uiXuiControlAttachVisual(handle);
      uiXuiControlGetVisual(handle, &visual);
    }
    uiXuiElementGetChildById(visual, kIdLeafGreen, &leafGreen);
    uiXuiElementGetChildById(visual, kIdLeafOrange, &leafOrange);
    uiXuiElementSetShow(leafGreen, 0);
    uiXuiElementSetShow(leafOrange, 1);
  }

  // The produce ready pip speaks the produce's cue; its aid is looked up once.
  self->bundleDone = 0;
  uint8_t* produceReady = uiSystemInstGetProduceReadyAid();
  if (IsZeroAid(produceReady)) {
    char aidName[128];
    libcmt::strncpy_s(aidName, sizeof(aidName), kAidProduceReady, sizeof(aidName) - 1);
    asset::statsCommonGetStatsAidFromTag(aidName, produceReady);
  }
  if (std::memcmp(self->pip, produceReady, sizeof(self->pip)) == 0) {
    audio::audioCueIdPrintf(self->cue, kFormatProduceCue, support::supportPinataTagGetResourceName(self->character));
  }
  IngameAlert___MeLoadBundle(&self->alert, self->pip);
  return 1;
}
DETIP_NATIVE(sub_825CE810, IngameAlertCharacter__OnInit);

// IngameAlertCharacter::_MeAddLeafosLogEntry(this): each text record of the pip of a Leafos alert (speaker 383) that
// the player's Leafos log (the lines heard from pips) does not have yet is added to it, the oldest line dropped when it
// holds 50. The items are walked with the pip's cursor; a pip whose bundles are still loading has none (the original
// then reads guest address 0), and natively nothing is added.
void IngameAlertCharacter___MeAddLeafosLogEntry(IngameAlertCharacter_s* self) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  ds::dsList2_s* log = &player::playerInstGetProfile(player)->conversations->pipItems;
  uiXuiDsPip_s* pip = uiXuiDsPipInit(self->pip);
  while (pip->data != nullptr && pip->data->items[pip->next].type != kPipItemEnd) {
    const uiPipItem_s& item = pip->data->items[pip->next++];
    if (item.type != kPipItemText || self->speaker != kSpeakerLeafos) {
      continue;
    }
    const auto* end = reinterpret_cast<const player::playerConversationsItem_s*>(log->top.get());
    bool known = false;
    for (const auto* logged = reinterpret_cast<const player::playerConversationsItem_s*>(log->base.get()); logged < end; ++logged) {
      if (logged->talkerTag == kSpeakerLeafos && asset::assetIdIsEqual(item.text.loc, logged->loctextId) != 0) {
        known = true;
        break;
      }
    }
    if (known) {
      continue;
    }
    if (log->listSize == kLeafosLogMax) {
      ds::dsList2RemoveBlock(log, log->base);
    }
    auto* added = static_cast<player::playerConversationsItem_s*>(ds::dsList2Insert(log));
    libcmt::strncpy_s(added->loctextId, sizeof(added->loctextId), item.text.loc, sizeof(added->loctextId) - 1);
    added->talkerTag = kSpeakerLeafos;
  }
  uiXuiDsPipRelease(pip);
}
DETIP_NATIVE(sub_825CED08, IngameAlertCharacter___MeAddLeafosLogEntry);

// IngameAlertCharacter::HandleCommand(this, command): 88 shows the character (after confirming a return to the main
// garden from a sub garden while the bundle is held), 90 shows the target and 91 warps the cursor to it (after
// confirming a return when the target is in neither the main garden nor this scene). Whether it was handled (91 says
// no).
uint32_t IngameAlertCharacter__HandleCommand(IngameAlertCharacter_s* self, uint32_t command) {
  const int32_t which = static_cast<int32_t>(command);
  if (which == static_cast<int32_t>(kAbilityShowCharacter)) {
    if (self->bundleBusy != 0 && InSubGarden()) {
      IngameAlert___MeConfirmReturnToMainGarden(&self->alert, IngameAlertCharacter___MeShowCharacterCallback);
      return 1;
    }
    IngameAlertCharacter___MeShowCharacter(self);
    return 1;
  }
  if (which != static_cast<int32_t>(kAbilityView) && which != static_cast<int32_t>(kAbilityWarp)) {
    return 0;
  }
  const uint32_t handled = which == static_cast<int32_t>(kAbilityView) ? 1u : 0u;
  const avatar::avatarInst_s* target = self->target;
  if (target == nullptr) {
    return handled;
  }
  app::appScene_s* scene = self->alert.base.scene.system->scene;
  if (support::supportSceneIsThisTheMainGardenScene(scene) == 0 && target->scene.get() != scene) {
    const IngameAlertReturnFunc callback = which == static_cast<int32_t>(kAbilityView) ? IngameAlertCharacter___MeShowTargetCallback : IngameAlertCharacter___MeWarpCallback;
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, callback);
    return handled;
  }
  if (which == static_cast<int32_t>(kAbilityView)) {
    IngameAlertCharacter__ShowTarget(self);
  } else {
    IngameAlertCharacter___MeWarpCursorToTargetRequest(self);
  }
  return handled;
}
DETIP_NATIVE(sub_825CEED8, IngameAlertCharacter__HandleCommand);

// IngameAlertCharacter::GameMessageHandler(this, msg): the alert's handler; then the target replaced (159) is
// followed, the target gone (160) turns view and warp off, 314 turns warp off, 315 turns it on for a target that
// allows it, and the remote camera shown (668) gets its back and leave commands. Then the pinata scene's handler runs.
void IngameAlertCharacter__GameMessageHandler(IngameAlertCharacter_s* self, obj::objMsg_s* msg) {
  IngameAlert__GameMessageHandler(&self->alert, msg);
  switch (msg->id) {
    case kMsgAvatarReplaced: {
      const auto* replaced = reinterpret_cast<const AvatarReplacedMsg_s*>(msg);
      if (self->target.get() == replaced->old.get()) {
        self->target = replaced->replacement.get();
      }
      break;
    }
    case kMsgAvatarGone:
      if (self->target.get() == reinterpret_cast<const support::supportPinataMsgAvatar_s*>(msg)->avatar.get()) {
        self->target = nullptr;
        XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityView, 0);
        XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, 0);
      }
      break;
    case kMsgWarpOff:
      XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, 0);
      break;
    case kMsgWarpCheck: {
      const avatar::avatarInst_s* target = self->target;
      const bool allowed = target != nullptr && target->_pinata.tag != kTagNoWarp;
      XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityWarp, allowed ? 1u : 0u);
      break;
    }
    case kMsgCameraShown: {
      const uiXuiHandle object = uiXuiHandleManagerGetObj(self->alert.base.scene.system->handleManager, self->alert.remoteCamera);
      if (object != 0) {
        IngameRemoteCamera_s* camera = IngameRemoteCamera__GetObjectFromHandle(object);
        XuiClass_Scene_Pinata__ModifyAbility(&camera->base, kAbilityBack, 1);
        XuiClass_Scene_Pinata__ModifyAbility(&camera->base, kAbilityLeave, camera->canLeave != 0 ? 1u : 0u);
      }
      break;
    }
    default:
      break;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->alert.base, msg);
}
DETIP_NATIVE(sub_825CF040, IngameAlertCharacter__GameMessageHandler);

// IngameAlertCharacter::_MeShowCharacter(this): the pip shown (from a sub garden while the bundle is held, the alert
// followed to the main garden first): with a character other than Leafos and a character text, that text as the
// pip's argument (its length without the terminator, as retail passes it) and the character's tag as its c word
// unless the target or the character classifies (1 then); otherwise the pip with the alert's own text arguments. The
// pip's line is used up. The original returns what its last call leaves in r3, which no caller reads.
void IngameAlertCharacter___MeShowCharacter(IngameAlertCharacter_s* self) {
  if (self->bundleBusy != 0 && InSubGarden()) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiLocTextArgList_s* args = nullptr;
  bool shown = false;
  if (self->character > kTagLeafos) {
    const char16_t* text = CharacterText(self);
    if (text != nullptr) {
      args = uiLocTextArgListInit();
      AddTextArg(args, text, 0);
      const avatar::avatarInst_s* target = self->target;
      const int32_t kind = target != nullptr ? static_cast<int32_t>(target->_pinata.tagClass) : support::supportPinataTagClassify(self->character);
      const uint32_t speaker = kind == 0 ? static_cast<uint32_t>(self->character) : 1u;
      if (args != nullptr) {
        IngameAlert___MeShowPip(&self->alert, static_cast<uint32_t>(self->speaker), 0, 1, self->pip, args, speaker, static_cast<uint32_t>(self->targetKind), 2, 0, self->pipLine, kPipCue, self->cue);
        shown = true;
      }
    }
  }
  if (!shown) {
    IngameAlert___MeShowPip(&self->alert, static_cast<uint32_t>(self->speaker), 0, 1, self->pip, self->textArgs, 1, static_cast<uint32_t>(self->targetKind), 0, 0, self->pipLine, kPipCue, self->cue);
  }
  self->pipLine = kNoLine;
  if (args != nullptr) {
    uiLocTextArgListRelease(args);
  }
}
DETIP_NATIVE(sub_825CF168, IngameAlertCharacter___MeShowCharacter);

// IngameAlertCharacter::_MeWarpCursorToTargetRequest(this): the cursor of the target's scene warped to the target
// (from a sub garden with the target in the active scene, the alert followed to the main garden first; the alerts bar
// left while the player is on it and nothing is open), done talking, its targets ticked, and the ui told (661). The
// original goes on with a null cursor when the target's scene has none.
void IngameAlertCharacter___MeWarpCursorToTargetRequest(IngameAlertCharacter_s* self) {
  const avatar::avatarInst_s* target = self->target;
  if (target == nullptr) {
    return;
  }
  if (InSubGarden() && TargetInActiveScene(target)) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  IngameAlertsBar_s* bar = AlertsBarOf(&self->alert);
  if (bar->onBar != 0 && bar->viewing == 0) {
    IngameAlertsBar___MeSwitchFromAlertsBar(bar);
  }
  cursor::cursorInst_s* cursor = GardenCursor(self->target->scene, 0);
  cursor::cursorInstStopTalkingToTarget(cursor);
  ml::mlVec position;
  avatar::avatarPosGet(self->target, &position);
  cursor->destination = position;
  cursor::cursorInstSetPosAndRot(cursor, &position, nullptr, 1);
  cursor::cursorToolBagTickTargets(cursor->target);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgCursorWarped);
  uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_825CF3A8, IngameAlertCharacter___MeWarpCursorToTargetRequest);

// IngameAlertCharacter::GetSubjectLineText(this, key, args, outTag, outName): the "character" subject line, its text
// the pip's summary; failing that, for a character other than Leafos with both outputs, the character's text; failing
// that the pip's line "0". Found, it is the subject's argument (with its terminator); else the outputs get "subject"
// and "1". Returns 1.
uint32_t IngameAlertCharacter__GetSubjectLineText(IngameAlertCharacter_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) {
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kGroupCharacter);
  uiXuiDsPip_s* pip = uiXuiDsPipInit(self->pip);
  uiLocTextArgList_s* pipArgs = self->textArgs;
  const char16_t* text = nullptr;
  char summaryId[128];
  if (uiXuiDsPipGetFirstTextId(summaryId, pip) != 0) {
    text = uiXuiIngameAlertTrapTriggeredFormArgList(summaryId, kGroupPip, kTagSummary, pipArgs);
  }
  if (IsEmptyText(text) && self->character > kTagLeafos && outTag != nullptr && outName != nullptr) {
    text = CharacterText(self);
  }
  if (IsEmptyText(text)) {
    char lineId[128];
    text = uiXuiDsPipGetFirstTextId(lineId, pip) != 0 ? uiLocTextPinataGetParsedText(lineId, kGroupPip, kTagZero, self->textArgs) : nullptr;
  }
  uiXuiDsPipRelease(pip);
  if (text != nullptr) {
    AddTextArg(args, text, 1);
    return 1;
  }
  if (outTag != nullptr) {
    *outTag = kTagSubject;
  }
  if (outName != nullptr) {
    *outName = kTagOne;
  }
  return 1;
}
DETIP_NATIVE(sub_825CF5B0, IngameAlertCharacter__GetSubjectLineText);

}  // namespace detip::native::ui
