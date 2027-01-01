// ui_xui_ingame_alert_award, native: IngameAlertAward, the alert of an award the player earned (its rosette, its pip
// and its subject line), and the front end's class unregistration the link placed here.

#include <cstring>
#include <string>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_award.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneAward = 131;
constexpr uint32_t kCommandShowAward = 88;
constexpr uint32_t kPipAward = 383;
constexpr uint32_t kNoUser = 0xFFFFFFFFu;
constexpr uint32_t kPipCue = 22;
constexpr uint32_t kSavedKindAward = 1;

constexpr const char* kTextParty = "party";                                           // 0x8214CC84
constexpr const char* kFormatSubject = "%s_%s%s";                                     // 0x8214D6B0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagAward = "award";                                            // 0x8214CC8C
constexpr const char* kTagBranch = "branch_*";                                        // 0x8214D674
constexpr const char* kGroupAwards = "awards";                                        // 0x82131780
constexpr const char* kUnderscore = "_";                                              // 0x82113610
constexpr const char* kFormatJoin = "%s%s";                                           // 0x82111144
constexpr const char16_t* kEmptyText = u"";                                           // 0x82119F44

// The front end's classes unregistered before and after the attract sequence's lists.
constexpr const char16_t* kFrontendNamesBefore[] = {
    u"AttractSequence",  // 0x8213BCBC
};
constexpr const char16_t* kFrontendNamesAfter[] = {
    u"FrontendOptionsList",       // 0x8214BE60
    u"FrontendOptionsListItems",  // 0x8214BE2C
    u"FrontendPlayerStatus",      // 0x8214C02C
    u"PressStart",                // 0x8214C27C
    u"SearchOptions",             // 0x8214C60C
    u"FrontendSearchList",        // 0x8214C3E0
    u"FrontendSearchListItems",   // 0x8214C3B0
    u"SearchQuick",               // 0x8214C8B4
    u"TitleScreen",               // 0x82130F64
};

// A text added to an argument list with its terminator.
void AddTextArg(uiLocTextArgList_s* args, const char16_t* text) {
  uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(std::char_traits<char16_t>::length(text)) + 1);
}

// A static list of the ui system destroyed and freed, the static cleared, as the unregistration inlines it.
void DestroyStaticList2(Ptr<ds::dsList2_s>* holder) {
  ds::dsList2_s* list = *holder;
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
  *holder = nullptr;
}

}  // namespace

// IngameAlertAward's vtable (vtbl_IngameAlertAward 0x8214CC98): IngameAlert's, with the award's init, destroy, command,
// automatic action, saved alert, subject line and new name; the bundle, viewed, tick and enable slots keep the shared
// do nothing functions, +200 and +204 rex_Null.
const IngameAlertFuncs_s* IngameAlertAwardGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertAward__OnInit(AlertOf<IngameAlertAward_s>(scene), static_cast<IngameAlertParams_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { IngameAlertAward__OnDestroy(AlertOf<IngameAlertAward_s>(scene)); };
    funcs->bundleLoaded = AlertSlotNothing;
    funcs->canUnloadBundle = AlertSlotZero;
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertAward__HandleCommand(reinterpret_cast<IngameAlertAward_s*>(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertAward__AutomaticAction(reinterpret_cast<IngameAlertAward_s*>(alert)); };
    funcs->alertViewed = AlertSlotOneWord;
    funcs->customOnTick = AlertSlotNothingTick;
    // nullsub_1: its answer is what r3 held, which no caller of EnableCommands reads.
    funcs->customEnableCommands = AlertSlotZeroWord;
    funcs->createSaveableAlert = +[](IngameAlert_s* alert) { return IngameAlertAward__CreateSaveableAlert(reinterpret_cast<IngameAlertAward_s*>(alert)); };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, const char** group, const char** tag) { return IngameAlertAward__GetSubjectLineText(reinterpret_cast<IngameAlertAward_s*>(alert), key, args, group, tag); };
    funcs->takeNewName = +[](IngameAlert_s* alert) { return IngameAlertAward___MeTakeNewName(reinterpret_cast<IngameAlertAward_s*>(alert)); };
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = AlertSlotZero;
    funcs->barSwitchKind = AlertSlotZero;
    return funcs;
  }();
  return table;
}

// uiXuiFrontendUnRegisterClasses(): the front end's classes unregistered and the attract sequence's two video name lists
// destroyed.
void uiXuiFrontendUnRegisterClasses() {
  for (const char16_t* name : kFrontendNamesBefore) {
    uiXuiUnregisterClass(name);
  }
  DestroyStaticList2(uiSystemInstGetAttractVideoList(0));
  DestroyStaticList2(uiSystemInstGetAttractVideoList(1));
  for (const char16_t* name : kFrontendNamesAfter) {
    uiXuiUnregisterClass(name);
  }
}
DETIP_NATIVE(sub_825CE0C0, uiXuiFrontendUnRegisterClasses);

// IngameAlertAward::CreateInstance(hObj, out): a new award alert (scene 131). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertAward__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertAward_s* self = NewSceneInstance<IngameAlertAward_s>(out);
  if (self == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&self->alert, kSceneAward);
  self->alert.base.scene.vtable = SceneFuncsOf(IngameAlertAwardGetFuncs());
  return BindSceneInstance(&self->alert.base, object, out);
}
DETIP_NATIVE(sub_825CE198, IngameAlertAward__CreateInstance);

// IngameAlertAward::OnDestroy(this): the alert's, and the rosette texture's unit closed.
void IngameAlertAward__OnDestroy(IngameAlertAward_s* self) {
  IngameAlert__OnDestroy(&self->alert);
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->unit));
  self->unit = nullptr;
}
DETIP_NATIVE(sub_825CE328, IngameAlertAward__OnDestroy);

// IngameAlertAward::HandleCommand(this, command): command 88 shows the award (1); others are not handled (0).
uint32_t IngameAlertAward__HandleCommand(IngameAlertAward_s* self, uint32_t command) {
  if (static_cast<int32_t>(command) != static_cast<int32_t>(kCommandShowAward)) {
    return 0;
  }
  IngameAlertAward___MeShowAward(self);
  return 1;
}
DETIP_NATIVE(sub_825CE368, IngameAlertAward__HandleCommand);

// IngameAlertAward::_MeShowAward(this): the award's pip (383) shown with the award's text as its argument; a party
// award passes 1 as the pip's f word.
void IngameAlertAward___MeShowAward(IngameAlertAward_s* self) {
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiXuiIngameAlertAwardGetAwardText(self->reqsAid, args, nullptr, nullptr);
  const uint32_t party = std::strstr(self->award.catId.string, kTextParty) != nullptr ? 1u : 0u;
  IngameAlert___MeShowPip(&self->alert, kPipAward, 0, 1, self->bundleAid, args, 1, 1, 0, party, kNoUser, kPipCue, nullptr);
  uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_825CE3A8, IngameAlertAward___MeShowAward);

// IngameAlertAward::CreateSaveableAlert(this): a saved alert of kind 1 with the rosette's bundle aid and the award's
// stats aid. Returns it.
uiGameAlertSaved_s* IngameAlertAward__CreateSaveableAlert(IngameAlertAward_s* self) {
  uiGameAlertSaved_s* saved = uiGameAlertSavedInit(kSavedKindAward);
  auto* award = reinterpret_cast<uiGameAlertSavedAward_s*>(saved);
  std::memcpy(award->pipAid, self->bundleAid, sizeof(award->pipAid));
  std::memcpy(award->awardAid, self->statsAid, sizeof(award->awardAid));
  return saved;
}
DETIP_NATIVE(sub_825CE480, IngameAlertAward__CreateSaveableAlert);

// IngameAlertAward::GetSubjectLineText(this, key, args, group, tag): the subject line's text key ("award" with any
// branch) and the award's text argument (its loc group and key handed out when both are asked for). Returns 1.
uint32_t IngameAlertAward__GetSubjectLineText(IngameAlertAward_s* self, char* key, uiLocTextArgList_s* args, const char** group, const char** tag) {
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kTagAward, kTagBranch);
  uiXuiIngameAlertAwardGetAwardText(self->reqsAid, args, group, tag);
  return 1;
}
DETIP_NATIVE(sub_825CE540, IngameAlertAward__GetSubjectLineText);

// IngameAlertAward::_MeTakeNewName(this) (name proposed): the award once after its name became new (the flag cleared),
// else null.
const award::awardId_s* IngameAlertAward___MeTakeNewName(IngameAlertAward_s* self) {
  if (self->nameNew == 0) {
    return nullptr;
  }
  self->nameNew = 0;
  return &self->award;
}
DETIP_NATIVE(sub_825CE5A8, IngameAlertAward___MeTakeNewName);

// IngameAlertAward::AutomaticAction(this): the award shown, as when the alert is opened (a jump to _MeShowAward).
void IngameAlertAward__AutomaticAction(IngameAlertAward_s* self) {
  IngameAlertAward___MeShowAward(self);
}
DETIP_NATIVE(sub_825CE478, IngameAlertAward__AutomaticAction);

// IngameAlertAward::OnInit(this, params): the alert's, its text cleared, the award (field 0) and whether its name is
// new (field 1) taken, its rosette's bundle loaded and its texture shown, and the stats aid and requirements aid made
// from "aid_reqspinata_pinata_awards_<name>". Returns 1.
uint32_t IngameAlertAward__OnInit(IngameAlertAward_s* self, IngameAlertParams_s* params) {
  IngameAlert__OnInit(&self->alert, &params->init);
  uiSetText(self->alert.base.scene.handle, kEmptyText);
  award::awardIdCopy(&self->award, static_cast<const award::awardId_s*>(params->fields[0].pointer.get()));
  self->nameNew = params->fields[1].value;
  // The rosette's bundle is the category entry's second aid (+8). The original copies from guest address 8 when the
  // category is not found; natively the aid is cleared.
  const award::awardCategory_Insert_Structure_s* rosette = award::awardCategoryGetRosetteTexture(self->award.catId.string);
  if (rosette != nullptr) {
    std::memcpy(self->bundleAid, rosette->pip, sizeof(self->bundleAid));
  } else {
    std::memset(self->bundleAid, 0, sizeof(self->bundleAid));
  }
  IngameAlert___MeLoadBundle(&self->alert, self->bundleAid);
  // The texture is the category entry's first aid (+0), the entry handed over as it is.
  const auto* texture = reinterpret_cast<const uint8_t*>(award::awardCategoryGetRosetteTexture(self->award.catId.string));
  void* unit = asset::assetManOpen_821D1CD0(texture);
  self->unit = unit;
  uiXuiSystemControlSetTexture_Obj(self->alert.base.scene.handle, unit);
  char aid[kAwardReqsAidSize];
  asset::assetIdPrintf(aid, kFormatJoin, award::kReqsAidPrefix, self->award.string);
  asset::statsCommonGetStatsAidFromTag(aid, self->statsAid);
  award::awardIdStripValueDivisionFromReqsAid(self->reqsAid, aid);
  return 1;
}
DETIP_NATIVE(sub_825CE210, IngameAlertAward__OnInit);

// uiXuiIngameAlertAwardGetAwardText(reqsAid, args, group, key): the award's loc text (group "awards", its key the aid
// past "aid_reqspinata_pinata_awards_") read from the loc asset of the key's first part and added to the arguments. The
// group and key go out when both are asked for. Returns 1 when the text was added.
uint32_t uiXuiIngameAlertAwardGetAwardText(const char* reqsAid, uiLocTextArgList_s* args, const char** group, const char** key) {
  const char* name = reqsAid + award::kReqsAidPrefixLength;
  if (group != nullptr && key != nullptr) {
    *group = kGroupAwards;
    *key = name;
  }
  const uint32_t nameLength = static_cast<uint32_t>(std::strlen(name));
  // The original measures the tail from the first underscore without testing for one (a name without any measures the
  // string at guest address 0); natively that tail is empty.
  const char* tail = std::strstr(name, kUnderscore);
  const uint32_t tailLength = tail != nullptr ? static_cast<uint32_t>(std::strlen(tail)) : 0u;
  char first[128];
  char assetName[128];
  char asset[128];
  libcmt::strncpy_s(first, sizeof(first), name, nameLength - tailLength);
  libcmt::sprintf_s(assetName, sizeof(assetName), kFormatJoin, award::kReqsAidPrefix, first);
  if (game::gameAssetRefGetAidString(assetName, asset) == 0 || args == nullptr) {
    return 0;
  }
  const char16_t* text = uiLocTextGetText(asset, kGroupAwards, name);
  if (text == nullptr) {
    return 0;
  }
  AddTextArg(args, text);
  return 1;
}
DETIP_NATIVE(sub_825CE5D0, uiXuiIngameAlertAwardGetAwardText);

}  // namespace detip::native::ui
