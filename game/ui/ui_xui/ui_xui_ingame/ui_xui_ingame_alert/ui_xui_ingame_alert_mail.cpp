// ui_xui_ingame_alert_mail, native: IngameAlertMail, the alert of a letter or crate in the mail box (and of a sprung
// trap): its pip, its saved alert, the post office it opens and the crate it collects; the text argument helpers of the
// trap and mail pips, and the first sighting alert's return confirmations the link placed here.

#include <cstring>
#include <string>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/player/player.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_firstsighting.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mail.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_mate.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMail = 132;
constexpr uint32_t kSavedKindMail = 5;
constexpr int32_t kKindArcticTrap = 33;
constexpr int32_t kKindDesertTrap = 34;
constexpr uint32_t kFlagsLetter = 0x40;
constexpr uint32_t kFlagsLetterToo = 0x100;

constexpr uint32_t kCommandShowMail = 88;
constexpr uint32_t kCommandPostOffice = 93;
constexpr uint32_t kCommandCollectCrate = 125;
constexpr uint32_t kAbilityGift = 93;
constexpr uint32_t kAbilityCollectCrate = 125;
constexpr uint32_t kAbilityCrateToken = 194;
constexpr uint32_t kPipMessage = 1831;
constexpr uint32_t kNoUser = 0xFFFFFFFFu;
constexpr uint32_t kPipCue = 22;
constexpr uint32_t kMsgCrateGone = 699;
constexpr uint32_t kStatPostOfficeOpen = 4633;
constexpr int32_t kStateGarden = 1;
constexpr uint32_t kSceneSubGardenMainBorder = 117;  // XuiScene_Pinata_Ingame_SubGarden_Main_Border
constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kDateChars = 32;

// The crate tool the collected crate opens in (cursorInstOpenToolEx's kind 0, level 5): a cursor tool of type 13 for
// the crate item (172).
constexpr int32_t kCrateToolType = 13;
constexpr int32_t kCrateToolTag = 172;
constexpr uint32_t kCrateToolLevel = 5;

// The gift slot keys the mail alert reads (g_pinataGiftSlotKeys, the services workspace's slot keys): the key of
// service 1, which gifts and the post office wait on, and the mail crate's user; -2 (254) when nobody holds them.
constexpr uint32_t kGiftSlot = 1;
constexpr uint32_t kGiftSlotKey = support::kServiceCrateUser;

constexpr const char* kGroupPip = "pip";                                          // 0x8213031C
constexpr const char* kFormatSubject = "%s_%s";                                   // 0x8212AEC0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagTrapTriggered = "traptriggered";                        // 0x8214D1DC
constexpr const char* kTagMail = "mail";                                          // 0x8214D1EC
constexpr const char* kPipMail = "mailPip";                                       // 0x82149E88
constexpr const char* kPipTrapTriggered = "trapTriggeredPip";                     // 0x8214D1C8
constexpr const char* kTagArctic = "arctic";                                      // 0x8212AEA8
constexpr const char* kTagDesert = "desert";                                      // 0x8212AEB0

IngameAlertMail_s* MailOf(IngameAlert_s* alert) {
  return reinterpret_cast<IngameAlertMail_s*>(alert);
}

// The alerts bar the alert sits on.
IngameAlertsBar_s* AlertsBarOf(IngameAlert_s* alert) {
  return IngameAlertsBar__GetObjectFromHandle(uiXuiHandleManagerGetObj(alert->base.scene.system->handleManager, alert->init.alertsBar));
}

// A gift slot key, signed.
int32_t GiftSlotKey(uint32_t index) {
  return static_cast<int8_t>(support::supportPinataServiceGetWorkspace()->slotKeys[index]);
}

// The garden cursor of the scene in the garden state (its ui game's first cursor), null without one.
cursor::cursorInst_s* GardenStateCursor() {
  return GardenCursor(app::appSceneGetSceneInState(kStateGarden), 0);
}

// The id of the first scene unit holding the scene, 29 when none does.
int32_t SceneUnitId(const app::appScene_s* scene) {
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (const app::appSceneUnit_s& unit : workspace->scenes) {
    if (unit.scene.get() == scene) {
      return unit.id;
    }
  }
  return app::kAppSceneIdNone;
}

// The index of a crate in the crate table, -1 when it is not there (or there is no crate).
int32_t CrateIndex(const void* crate) {
  if (crate == nullptr) {
    return -1;
  }
  const uint32_t count = support::supportPinataCrateTableGetCount();
  for (uint32_t index = 0; index < count; ++index) {
    if (support::supportPinataCrateGetData(support::supportPinataCrateTableGetCrate(static_cast<int32_t>(index))) == crate) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

// The post office's shop opened over a garden for a cursor.
void OpenPostOffice(garden::gardenMain_s* garden, cursor::cursorInst_s* cursor) {
  garden::gardenShopOpenShop(garden, cursor, 1, 0, kNoUser, nullptr);
}

// The mail pip (1831) shown with its text arguments.
void ShowMailPip(IngameAlertMail_s* self, uiLocTextArgList_s* args) {
  IngameAlert___MeShowPip(&self->alert, kPipMessage, 0, 1, self->pipAid, args, 1, 1, 0, 0, kNoUser, kPipCue, nullptr);
}

}  // namespace

// The mail alert the post office has open (the ui system instance's +24852). (Declared as in
// ui_xui_ingame_alert_classes_pending.h.) Native only.
Ptr<IngameAlertMail_s>* uiSystemInstGetOpenMailAlert() {
  static Ptr<IngameAlertMail_s> open;
  return &open;
}

// IngameAlertMail's vtable (vtbl_IngameAlertMail 0x8214D1F8): IngameAlert's, with the mail's init, destroy and game
// message handler, command, automatic action, its commands refreshed each tick (+176), enable, saved alert and subject
// line; +156 holds nullsub_1, +160, +192, +200 and +204 rex_Null, +172 ReturnOne.
const IngameAlertFuncs_s* IngameAlertMailGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertMail__OnInit(AlertOf<IngameAlertMail_s>(scene), static_cast<IngameAlertMailParams_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { IngameAlertMail__OnDestroy(AlertOf<IngameAlertMail_s>(scene)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertMail__GameMessageHandler(AlertOf<IngameAlertMail_s>(scene), msg); };
    funcs->bundleLoaded = AlertSlotNothing;
    funcs->canUnloadBundle = AlertSlotZero;
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertMail__HandleCommand(MailOf(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertMail__AutomaticAction(MailOf(alert)); };
    funcs->alertViewed = AlertSlotOneWord;
    funcs->customOnTick = +[](IngameAlert_s* alert, [[maybe_unused]] float seconds) { IngameAlertMail___MeEnableCommands(MailOf(alert)); };
    // The original answers what r3 held, which no caller of EnableCommands reads.
    funcs->customEnableCommands = +[](IngameAlert_s* alert, uint32_t enable) {
      IngameAlertMail__CustomEnableCommands(MailOf(alert), enable);
      return 0u;
    };
    funcs->createSaveableAlert = +[](IngameAlert_s* alert) { return IngameAlertMail__CreateSaveableAlert(MailOf(alert)); };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, [[maybe_unused]] uiLocTextArgList_s* args, [[maybe_unused]] const char** group, [[maybe_unused]] const char** tag) { return IngameAlertMail__GetSubjectLineText(MailOf(alert), key); };
    funcs->takeNewName = AlertSlotNoName;
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = AlertSlotZero;
    funcs->barSwitchKind = AlertSlotZero;
    return funcs;
  }();
  return table;
}

// uiXuiIngameAlertTrapTriggeredFormArgList(aid, group, tag, args): the pip text `tag` of the loc asset (always from the
// "pip" group; the group argument is not read) printed into the shared text buffer and its tokens parsed into the
// arguments. Returns the text, null without one.
const char16_t* uiXuiIngameAlertTrapTriggeredFormArgList(const char* aid, [[maybe_unused]] const char* group, const char* tag, uiLocTextArgList_s* args) {
  char16_t* text = uiTextBuffer();
  if (loc::locMainGetStringFromTag(aid, kGroupPip, tag, text, kTextChars) == 0) {
    return nullptr;
  }
  meParseLoctextBuffer(text, args);
  return text;
}
DETIP_NATIVE(sub_825B5378, uiXuiIngameAlertTrapTriggeredFormArgList);

// IngameAlertFirstSighting::_MeShowIntroCallback(alert, result, cancelled) (name proposed): the intro shown unless the
// return was cancelled. The original returns the alert when cancelled, which the pip drops.
void IngameAlertFirstSighting___MeShowIntroCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertFirstSighting__ShowIntro(reinterpret_cast<IngameAlertFirstSighting_s*>(alert));
}
DETIP_NATIVE(sub_825D06C0, IngameAlertFirstSighting___MeShowIntroCallback);

// IngameAlertFirstSighting::_MeViewAnimalCallback(alert, result, cancelled) (name proposed): the animal viewed unless
// the return was cancelled.
void IngameAlertFirstSighting___MeViewAnimalCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertFirstSighting__ViewAnimal(reinterpret_cast<IngameAlertFirstSighting_s*>(alert));
}
DETIP_NATIVE(sub_825D06D0, IngameAlertFirstSighting___MeViewAnimalCallback);

// IngameAlertMail::CreateInstance(hObj, out): a new mail alert (scene 132). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertMail__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertMail_s* self = NewSceneInstance<IngameAlertMail_s>(out);
  if (self == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&self->alert, kSceneMail);
  self->alert.base.scene.vtable = SceneFuncsOf(IngameAlertMailGetFuncs());
  return BindSceneInstance(&self->alert.base, object, out);
}
DETIP_NATIVE(sub_825D06E0, IngameAlertMail__CreateInstance);

// IngameAlertMail::OnDestroy(this): the post office forgets the alert if it had it open. The original does not call
// IngameAlert's OnDestroy, so the pip's bundle is not freed here.
void IngameAlertMail__OnDestroy(IngameAlertMail_s* self) {
  Ptr<IngameAlertMail_s>* open = uiSystemInstGetOpenMailAlert();
  if (open->get() == self) {
    *open = nullptr;
  }
}
DETIP_NATIVE(sub_825D0758, IngameAlertMail__OnDestroy);

// IngameAlertMail::_MeEnableCommands(this) (name proposed): the commands refreshed, and the gift command on while
// service 1's key is free (-2). The vtable calls it every tick the alert rests on the bar.
void IngameAlertMail___MeEnableCommands(IngameAlertMail_s* self) {
  IngameAlertMail_meRefreshCommands(self);
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityGift, GiftSlotKey(kGiftSlot) == support::kServiceKeyNobody ? 1u : 0u);
}
DETIP_NATIVE(sub_825D0D88, IngameAlertMail___MeEnableCommands);

// IngameAlertMail::GetSubjectLineText(this, key): the "traptriggered" subject line for a sprung trap, else "mail".
// Returns 1.
uint32_t IngameAlertMail__GetSubjectLineText(IngameAlertMail_s* self, char* key) {
  const int32_t kind = self->kind;
  const char* tag = (kind == kKindArcticTrap || kind == kKindDesertTrap) ? kTagTrapTriggered : kTagMail;
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, tag);
  return 1;
}
DETIP_NATIVE(sub_825D0F68, IngameAlertMail__GetSubjectLineText);

// IngameAlertMail::GameMessageHandler(this, msg): a crate gone (699) with the index of the alert's crate in the crate
// table (-1 for none) removes the alert; then the alert's handling.
void IngameAlertMail__GameMessageHandler(IngameAlertMail_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgCrateGone) {
    const int32_t index = CrateIndex(self->crate);
    if (static_cast<int32_t>(reinterpret_cast<const support::supportPinataMsgWords2_s*>(msg)->second) == index) {
      self->crate = nullptr;
      IngameAlert___MeRemoveFromAlertsBar(&self->alert);
    }
  }
  IngameAlert__GameMessageHandler(&self->alert, msg);
}
DETIP_NATIVE(sub_825D0FD0, IngameAlertMail__GameMessageHandler);

// uiXuiIngameAlertMailFormArgList(args, sent, sender, text): a letter's text arguments: the sender (16 characters), the
// local date and time it was sent and its text (256 characters).
void uiXuiIngameAlertMailFormArgList(uiLocTextArgList_s* args, const platform::SystemTime_s* sent, const char16_t* sender, const char16_t* text) {
  uiLocTextArgListAddTextArg(args, sender, kSavedMailSenderChars);
  platform::SystemTime_s local = {};
  platform::SystemTimeToLocalTime(sent, &local);
  char date[kDateChars];
  support::supportFormatDateTime(date, kDateChars, local.hour, local.minute, local.day, local.month, local.year);
  char16_t* converted = uiTextBuffer();
  gl::glStringUnicodeConvertAnsi2Unicode(converted, date, kDateChars);
  const uint32_t length = static_cast<uint32_t>(std::char_traits<char16_t>::length(converted));
  uiLocTextArgListAddTextArg(args, converted, length + 1);
  uiLocTextArgListAddTextArg(args, text, kSavedMailTextChars);
}
DETIP_NATIVE(sub_825D1240, uiXuiIngameAlertMailFormArgList);

// IngameAlertMail::CreateSaveableAlert(this): a saved alert of kind 5 with the time the mail was sent, its sender,
// text and kind (its flag word set). Returns it.
uiGameAlertSaved_s* IngameAlertMail__CreateSaveableAlert(IngameAlertMail_s* self) {
  uiGameAlertSaved_s* saved = uiGameAlertSavedInit(kSavedKindMail);
  auto* mail = reinterpret_cast<uiGameAlertSavedMail_s*>(saved);
  std::memcpy(&mail->sent, &self->sent, sizeof(mail->sent));
  libcmt::wcsncpy_s(mail->sender, kSavedMailSenderChars, self->sender, kSavedMailSenderChars - 1);
  libcmt::wcsncpy_s(mail->text, kSavedMailTextChars, self->text, kSavedMailTextChars - 1);
  mail->received = 1;
  mail->kind = self->kind;
  return saved;
}
DETIP_NATIVE(sub_825D0EC0, IngameAlertMail__CreateSaveableAlert);

// IngameAlertMail::AutomaticAction(this): the mail shown, as when the alert is opened (a jump to _MeShowMail).
void IngameAlertMail__AutomaticAction(IngameAlertMail_s* self) {
  IngameAlertMail___MeShowMail(self);
}
DETIP_NATIVE(sub_825D0C88, IngameAlertMail__AutomaticAction);

// IngameAlertMail::OnInit(this, params): the alert's, then the sender, text, sent time, id, kind, crate and flags taken
// from the params; with flag 0x40 or 0x100 it is a letter. The pip's bundle ("mailPip" for a letter, else
// "trapTriggeredPip") loaded. Returns 1.
uint32_t IngameAlertMail__OnInit(IngameAlertMail_s* self, IngameAlertMailParams_s* params) {
  IngameAlert__OnInit(&self->alert, &params->init);
  libcmt::wcsncpy_s(self->sender, kSavedMailSenderChars, static_cast<const char16_t*>(params->sender.pointer.get()), kSavedMailSenderChars - 1);
  libcmt::wcsncpy_s(self->text, kSavedMailTextChars, static_cast<const char16_t*>(params->text.pointer.get()), kSavedMailTextChars - 1);
  std::memcpy(&self->sent, params->mailId, sizeof(self->sent));
  std::memcpy(self->id, params->sentId, sizeof(self->id));
  self->kind = params->kind.value;
  self->crate = params->crate.pointer.get();
  const uint32_t flags = params->flags.word;
  self->flags = flags;
  std::memset(self->pipAid, 0, sizeof(self->pipAid));
  const char* pip = nullptr;
  if ((flags & kFlagsLetter) != 0 || (flags & kFlagsLetterToo) != 0) {
    self->kind = kMailKindLetter;
    pip = kPipMail;
  } else {
    pip = self->kind == kMailKindLetter ? kPipMail : kPipTrapTriggered;
  }
  game::gameAssetRefGetAid(pip, self->pipAid);
  IngameAlert___MeLoadBundle(&self->alert, self->pipAid);
  return 1;
}
DETIP_NATIVE(sub_825D0778, IngameAlertMail__OnInit);

// IngameAlertMail::HandleCommand(this, command): 88 shows the mail, 93 goes to the post office, 125 collects the crate
// while the alert has that ability (in the main garden at once, elsewhere once the return to it is confirmed). Returns
// 1 when handled.
uint32_t IngameAlertMail__HandleCommand(IngameAlertMail_s* self, uint32_t command) {
  const int32_t id = static_cast<int32_t>(command);
  if (id == static_cast<int32_t>(kCommandShowMail)) {
    IngameAlertMail___MeShowMail(self);
    return 1;
  }
  if (id == static_cast<int32_t>(kCommandPostOffice)) {
    IngameAlertMail___MeGoToPostOffice(self);
    return 1;
  }
  if (id != static_cast<int32_t>(kCommandCollectCrate)) {
    return 0;
  }
  const uint32_t* abilities = self->alert.base.abilities;
  if (abilities == nullptr || abilities[kAbilityCollectCrate] == 0) {
    return 0;
  }
  if (support::supportSceneIsThisTheMainGardenScene(self->alert.base.scene.system->scene) != 0) {
    IngameAlertMail_meCollectCrate(self);
  } else {
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, IngameAlertMail___MeGoToPostOfficeCallback);
  }
  return 1;
}
DETIP_NATIVE(sub_825D08A8, IngameAlertMail__HandleCommand);

// IngameAlertMail::_MeShowMail(this): the mail pip shown: a letter with its sender, date and text, or a sprung trap
// with the pip's first text for the arctic or desert trap. A client cannot go to the post office from it.
void IngameAlertMail___MeShowMail(IngameAlertMail_s* self) {
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  if (self->kind == kMailKindLetter) {
    uiXuiIngameAlertMailFormArgList(args, &self->sent, self->sender, self->text);
  } else {
    char textId[128];
    uiXuiDsPip_s* pip = uiXuiDsPipInit(self->pipAid);
    uiXuiDsPipGetFirstTextId(textId, pip);
    uiXuiDsPipRelease(pip);
    const char* tag = self->kind == kKindArcticTrap ? kTagArctic : kTagDesert;
    const char16_t* text = uiXuiIngameAlertTrapTriggeredFormArgList(textId, kGroupPip, tag, nullptr);
    uiLocTextArgListAddTextArg(args, text, kSavedMailTextChars);
  }
  ShowMailPip(self, args);
  uiLocTextArgListRelease(args);
  if (live::liveSessionInstIsClient(0) != 0) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityGift, 0);
  }
}
DETIP_NATIVE(sub_825D0988, IngameAlertMail___MeShowMail);

// IngameAlertMail::_MeGoToPostOffice(this): while service 1's key is free, in the main garden the post office's shop
// opens at once over the top garden (for the garden state's cursor); elsewhere once the return to the main garden is
// confirmed.
void IngameAlertMail___MeGoToPostOffice(IngameAlertMail_s* self) {
  if (GiftSlotKey(kGiftSlot) != support::kServiceKeyNobody) {
    return;
  }
  if (support::supportSceneIsThisTheMainGardenScene(self->alert.base.scene.system->scene) == 0) {
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, meReturnToMainGardenAndEnterPostOfficeCallback);
    return;
  }
  cursor::cursorInst_s* cursor = GardenStateCursor();
  app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
  OpenPostOffice(top != nullptr ? top->game->garden.get() : nullptr, cursor);
}
DETIP_NATIVE(sub_825D0AE8, IngameAlertMail___MeGoToPostOffice);

// IngameAlertMail_meCollectCrate(this) (name proposed): the alert becomes the post office's open mail alert; a client
// asks the host for the crate; a host with the crate's user free gives it the user's session key (-1 when the user is
// not signed in), takes the crate and lets the alert leave the alerts bar.
void IngameAlertMail_meCollectCrate(IngameAlertMail_s* self) {
  Ptr<IngameAlertMail_s>* open = uiSystemInstGetOpenMailAlert();
  *open = self;
  if (live::liveSessionInstIsClient(0) != 0) {
    support::supportPinataServiceNetSync_meRequestCrate();
    return;
  }
  if (GiftSlotKey(kGiftSlotKey) != support::kServiceKeyNobody) {
    return;
  }
  const uint32_t user = uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupGetMember(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0);
  }
  support::supportPinataServiceGetWorkspace()->slotKeys[kGiftSlotKey] = static_cast<uint8_t>(key);
  IngameAlertMail_meTakeCrate(self);
  IngameAlert___MeRemoveFromAlertsBar(&open->get()->alert);
  *open = nullptr;
}
DETIP_NATIVE(sub_825D0BD0, IngameAlertMail_meCollectCrate);

// IngameAlertMail_meRefreshCommands(this) (name proposed): collecting the crate is allowed while the alert has a crate,
// no crate is in the garden of the garden state's scene (by its scene unit's id), service 1's key is neither -1 nor
// a player's (0 to 3) and the crate's user is free.
void IngameAlertMail_meRefreshCommands(IngameAlertMail_s* self) {
  uint32_t allow = self->crate != nullptr ? 1u : 0u;
  if (allow != 0) {
    const int32_t sceneId = SceneUnitId(app::appSceneGetSceneInState(kStateGarden));
    allow = 0;
    if (support::meIsAnyCrateInGarden(sceneId) == 0) {
      const int32_t slot = GiftSlotKey(kGiftSlot);
      if ((slot < -1 || slot >= 4) && GiftSlotKey(kGiftSlotKey) == support::kServiceKeyNobody) {
        allow = 1;
      }
    }
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityCollectCrate, allow);
}
DETIP_NATIVE(sub_825D0C90, IngameAlertMail_meRefreshCommands);

// IngameAlertMail::CustomEnableCommands(this, enable): when enabling, going to the post office is allowed on a host
// whose player has the post office open (player stat 4633), in the just for fun mode only while a digital object waits
// to be handled, and while service 1's key is free; then the commands refresh.
void IngameAlertMail__CustomEnableCommands(IngameAlertMail_s* self, uint32_t enable) {
  if (enable == 0) {
    return;
  }
  uint32_t allow = 0;
  if (live::liveSessionInstIsClient(0) == 0) {
    uint32_t result = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPostOfficeOpen, player::playerInstGetCurrentPlayer());
    if (result != 0) {
      if (player::playerInstGetJustForFunFlag() != 0) {
        result = game::gameDigitalObjectsHasUnhandled();
      }
      if (result != 0) {
        result = GiftSlotKey(kGiftSlot) == support::kServiceKeyNobody ? 1u : 0u;
      }
    }
    allow = result;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityGift, allow);
  IngameAlertMail_meRefreshCommands(self);
}
DETIP_NATIVE(sub_825D0DE0, IngameAlertMail__CustomEnableCommands);

// IngameAlertMail_meTakeCrate(alert) (name proposed): the crate of the post office's open mail alert (not the alert
// passed) found in the crate table; from a sub garden the main border (117) opens to go back to the garden and the
// cursor's active token gets ability 194; the garden state's cursor is clamped to the garden and opens the crate tool
// on the crate; then the alerts bar is left while the player is on it and nothing is open. Returns 1, 0 when the alert has no crate or the
// crate is not in the table. The original goes on with a null cursor when the garden scene has none.
uint32_t IngameAlertMail_meTakeCrate([[maybe_unused]] IngameAlertMail_s* alert) {
  IngameAlertMail_s* open = uiSystemInstGetOpenMailAlert()->get();
  if (open->crate == nullptr) {
    return 0;
  }
  const int32_t index = CrateIndex(open->crate);
  if (index == -1) {
    return 0;
  }
  cursor::cursorInst_s* cursor = GardenStateCursor();
  if (support::supportSceneIsThisASubGardenScene(open->alert.base.scene.system->scene) != 0) {
    entity::entityAvatarPinataSignpostOpenSubGardenBorder(0, nullptr, kSceneSubGardenMainBorder);
    avatar::avatarInst_s* token = cursor::cursorMarkerGetActiveToken(cursor->marker);
    support::supportPinataMsg_Send_AbilityModify(token, kAbilityCrateToken, 1);
  }
  // The original leaves the tool block's count, image and look words as its frame held them; natively they are clear.
  cursor::cursorToolCursorOpenParams_s tool = {};
  tool.price = 0;
  tool.type = kCrateToolType;
  tool.tag = kCrateToolTag;
  tool.player = player::playerInstGetCurrentPlayer();
  tool.extra = static_cast<uint32_t>(index);
  tool.owner = nullptr;
  cursor::cursorInstClampToGarden(cursor, 1);
  cursor::cursorMarkerResetPlacedCount(cursor->marker);
  cursor::cursorInstOpenToolEx(cursor, 0, kCrateToolLevel, 1, &tool, static_cast<uint32_t>(sizeof(tool)));
  IngameAlertsBar_s* bar = AlertsBarOf(&open->alert);
  if (bar->onBar != 0 && bar->viewing == 0) {
    IngameAlertsBar___MeSwitchFromAlertsBar(bar);
  }
  return 1;
}
DETIP_NATIVE(sub_825D1080, IngameAlertMail_meTakeCrate);

// meReturnToMainGardenAndEnterPostOfficeCallback(alert, result, cancelled): confirmed while service 1's key is free,
// the return is counted (in the sub garden's ui state, or the main garden's while the current state is 1) and the post
// office's shop opens over the main garden for the garden state's cursor.
void meReturnToMainGardenAndEnterPostOfficeCallback([[maybe_unused]] IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0 || GiftSlotKey(kGiftSlot) != support::kServiceKeyNobody) {
    return;
  }
  const uint32_t inSubGarden = static_cast<uint32_t>(support::supportSceneIsThisASubGardenScene(app::appSceneGetSceneInState(kStateGarden)));
  if (inSubGarden == 0 || uiStateGetCurrentIndex() == 1) {
    *uiStateGetWordAt(inSubGarden, 184) += 1;
    *uiStateGetWordAt(inSubGarden, 244) += 1;
  }
  cursor::cursorInst_s* cursor = GardenStateCursor();
  OpenPostOffice(garden::gardenMainGetGarden(), cursor);
}
DETIP_NATIVE(sub_825D12F0, meReturnToMainGardenAndEnterPostOfficeCallback);

}  // namespace detip::native::ui
