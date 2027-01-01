// ui_xui_ingame_alert_firstsighting, native: IngameAlertFirstSighting, the alert of an animal species seen for the
// first time (its remote camera on the animal, its intro cutscene, and the pip with the requirements the species
// meets), and the fight alert's return confirmation the link placed here.

#include <cstring>
#include <string>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_fight.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_firstsighting.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneFirstSighting = 129;
constexpr uint32_t kSceneAnimalCamera = 32;
constexpr uint32_t kSceneIntroCamera = 33;
constexpr uint32_t kAbilityView = 88;
constexpr uint32_t kAbilityIntro = 89;
constexpr uint32_t kSavedKindFirstSighting = 4;

constexpr uint32_t kMsgAnimalGone = 160;
constexpr uint32_t kMsgSpeciesSeen = 659;

constexpr uint32_t kSetUnblock = 25;        // the requirement set a blocked species' unblock is in
constexpr uint32_t kSetInitial = 7;         // the initial requirement, else the approach (0)
constexpr uint32_t kSetApproach = 0;
constexpr uint32_t kStatSighted = 1;
constexpr uint32_t kCharacter = 403;        // the character told of a blocked species, and its line
constexpr uint32_t kCharacterLine = 122;
constexpr uint32_t kPipMessage = 383;
constexpr uint32_t kNoUser = 0xFFFFFFFFu;
constexpr uint32_t kPipCueBlocked = 3;
constexpr uint32_t kPipCue = 22;
constexpr uint32_t kRequirementKinds = 44;  // the counts of each requirement entry type the lines are numbered by
constexpr float kIntroScale = 1.0f;         // 0x8215C734

constexpr const char* kFormatSubject = "%s_%s%s";                                 // 0x8214D6B0
constexpr const char* kAidSubjectLines = "aid_loctext_pinata_text_ui_alert_subjectline";  // 0x8214D680
constexpr const char* kTagFirstSighting = "firstsighting";                        // 0x8214D0C4
constexpr const char* kTagBranch = "branch_*";                                    // 0x8214D674
constexpr const char* kAidBranchLines = "aid_loctext_pinata_speech_pip_alert_firstsightingbranch_*";  // 0x8214D074
constexpr const char* kPipName = "firstSightingPip";                              // 0x8214D0B0
constexpr const char* kFormatCount = "%u";                                        // 0x82116614

IngameAlertFirstSighting_s* SightingOf(IngameAlert_s* alert) {
  return reinterpret_cast<IngameAlertFirstSighting_s*>(alert);
}

// The scene the animal is in. The original reads it without testing for the animal (guest address 248 once the animal
// is gone); natively a missing animal has no scene.
app::appScene_s* AnimalScene(const IngameAlertFirstSighting_s* self) {
  const avatar::avatarInst_s* animal = self->animal;
  return animal != nullptr ? animal->scene.get() : nullptr;
}

// Whether the top garden scene is a sub garden.
bool InSubGarden() {
  return support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0;
}

// A text added to an argument list with its terminator.
void AddTextArg(uiLocTextArgList_s* args, const char16_t* text) {
  uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(std::char_traits<char16_t>::length(text)) + 1);
}

// A number argument added to an argument list, as the original inlines it: a new block of the list (a dsList2_s of
// argument pointers) holding a new 8 byte argument of type 2.
void AddNumberArg(uiLocTextArgList_s* args, int32_t value) {
  auto* slot = static_cast<Ptr<uiLocTextArgNumber_s>*>(ds::dsList2Insert(reinterpret_cast<ds::dsList2_s*>(args)));
  auto* arg = static_cast<uiLocTextArgNumber_s*>(gl::glMemAlloc(sizeof(uiLocTextArgNumber_s)));
  *slot = arg;
  arg->type = kLocTextArgNumber;
  arg->value = value;
}

// The lines of the requirement entries the animal meets, in order: entry types 3 to 7 are skipped, each other type's
// line is its key numbered by how many of that type came before, added when the entry is met and the lines' aid is
// set.
void AddMetRequirementLines(IngameAlertFirstSighting_s* self, uiLocTextArgList_s* args, const requirements::reqAnimal_Structure_s* requirements, const uint8_t* aid, uint8_t* counts) {
  static constexpr uint8_t kNoAid[8] = {};
  for (const requirements::reqAnimal_Structure_s* requirement = requirements; requirement->type != requirements::kEntryEnd; ++requirement) {
    const int32_t kind = static_cast<int32_t>(requirement->type);
    if (kind < 3 || kind > 7) {
      char line[128] = {};
      const char* key = requirements::requirementsGetLoctextKey(static_cast<uint32_t>(kind));
      libcmt::sprintf_s(line, sizeof(line), kFormatCount, static_cast<uint32_t>(counts[kind]));
      counts[requirement->type] = static_cast<uint8_t>(counts[requirement->type] + 1);
      garden::gardenMain_s* garden = garden::gardenMainGetTopMostGarden();
      const requirements::reqAnimal_Structure_s* tested = requirement;
      int32_t percent = 0;
      if (requirements::requirementsMetEntry(garden, &tested, &percent, 0, 0, nullptr, 0, self->animal, nullptr, nullptr) != 0 && std::memcmp(aid, kNoAid, sizeof(kNoAid)) != 0) {
        const char16_t* text = uiLocTextGetTextById(aid, key, line);
        if (text != nullptr) {
          AddTextArg(args, text);
        }
      }
    }
  }
}

}  // namespace

// IngameAlertFirstSighting's vtable (vtbl_IngameAlertFirstSighting 0x8214D0D8): IngameAlert's, with the sighting's
// init and game message handler, command, automatic action, viewed handler, enable, saved alert, subject line, the
// animal test at +200 and ReturnOne at +204; +156 and +176 hold nullsub_1, +160 and +192 rex_Null.
const IngameAlertFuncs_s* IngameAlertFirstSightingGetFuncs() {
  static const IngameAlertFuncs_s* const table = [] {
    IngameAlertFuncs_s* funcs = New<IngameAlertFuncs_s>();
    *funcs = *IngameAlertGetFuncs();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameAlertFirstSighting__OnInit(AlertOf<IngameAlertFirstSighting_s>(scene), static_cast<IngameAlertParams_s*>(init)); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameAlertFirstSighting__GameMessageHandler(AlertOf<IngameAlertFirstSighting_s>(scene), msg); };
    funcs->bundleLoaded = AlertSlotNothing;
    funcs->canUnloadBundle = AlertSlotZero;
    funcs->handleCommand = +[](IngameAlert_s* alert, uint32_t command) { return IngameAlertFirstSighting__HandleCommand(SightingOf(alert), command); };
    funcs->automaticAction = +[](IngameAlert_s* alert) { IngameAlertFirstSighting__AutomaticAction(SightingOf(alert)); };
    funcs->alertViewed = +[](IngameAlert_s* alert, uint32_t exit) { return IngameAlertFirstSighting__AlertViewed(SightingOf(alert), exit); };
    funcs->customOnTick = AlertSlotNothingTick;
    // The original takes no enable word and answers what r3 held, which no caller of EnableCommands reads.
    funcs->customEnableCommands = +[](IngameAlert_s* alert, [[maybe_unused]] uint32_t enable) {
      IngameAlertFirstSighting__CustomEnableCommands(SightingOf(alert));
      return 0u;
    };
    funcs->createSaveableAlert = +[](IngameAlert_s* alert) { return IngameAlertFirstSighting__CreateSaveableAlert(SightingOf(alert)); };
    funcs->getSubjectLineText = +[](IngameAlert_s* alert, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) { return IngameAlertFirstSighting__GetSubjectLineText(SightingOf(alert), key, args, outTag, outName); };
    funcs->takeNewName = AlertSlotNoName;
    funcs->canBeRemoved = IngameAlert__CanBeRemoved;
    funcs->isDue = +[](IngameAlert_s* alert) { return IngameAlertFirstSighting___MeAnimalInActiveScene(SightingOf(alert)); };
    funcs->barSwitchKind = AlertSlotOne;
    return funcs;
  }();
  return table;
}

// IngameAlertFight::_MeViewFightCallback(alert, result, cancelled) (name proposed): the fight viewed unless the return
// was cancelled. The original returns the alert when cancelled, which the pip drops.
void IngameAlertFight___MeViewFightCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertFight__ViewFight(reinterpret_cast<IngameAlertFight_s*>(alert));
}
DETIP_NATIVE(sub_825CFCA8, IngameAlertFight___MeViewFightCallback);

// IngameAlertFirstSighting::CreateInstance(hObj, out): a new first sighting alert (scene 129). S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertFirstSighting__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertFirstSighting_s* self = NewSceneInstance<IngameAlertFirstSighting_s>(out);
  if (self == nullptr) {
    return kXuiOutOfMemory;
  }
  IngameAlert__IngameAlert(&self->alert, kSceneFirstSighting);
  self->alert.base.scene.vtable = SceneFuncsOf(IngameAlertFirstSightingGetFuncs());
  return BindSceneInstance(&self->alert.base, object, out);
}
DETIP_NATIVE(sub_825CFCB8, IngameAlertFirstSighting__CreateInstance);

// IngameAlertFirstSighting::OnInit(this, params): the animal (field 0) kept before the alert's init (which asks the
// animal test), then the species, its intro cutscene (with its bundle loading when it has one) and the flags cleared.
// Returns 1.
uint32_t IngameAlertFirstSighting__OnInit(IngameAlertFirstSighting_s* self, IngameAlertParams_s* params) {
  self->animal = static_cast<avatar::avatarInst_s*>(params->fields[0].pointer.get());
  IngameAlert__OnInit(&self->alert, &params->init);
  const avatar::avatarInst_s* animal = self->animal;
  self->pipShown = 0;
  const int32_t species = support::supportPinataAnimalGetBaseTag(animal->_pinata.tag);
  self->species = species;
  const int32_t cutscene = uiGameGetFirstSightingCutscene(species, self->bundle);
  self->cutscene = cutscene;
  if (cutscene != 0) {
    IngameAlert___MeLoadBundle(&self->alert, self->bundle);
  }
  self->introSeen = 0;
  self->viewed = 0;
  return 1;
}
DETIP_NATIVE(sub_825CFD30, IngameAlertFirstSighting__OnInit);

// IngameAlertFirstSighting::GameMessageHandler(this, msg): the alert's handling; the animal gone (160) turns the view
// off and removes the alert; a new sighting of the species (659) before this one was viewed is answered as handled.
// Then the pinata scene's handler runs.
void IngameAlertFirstSighting__GameMessageHandler(IngameAlertFirstSighting_s* self, obj::objMsg_s* msg) {
  IngameAlert__GameMessageHandler(&self->alert, msg);
  if (msg->id == kMsgAnimalGone) {
    if (self->animal.get() == reinterpret_cast<const support::supportPinataMsgAvatar_s*>(msg)->avatar.get()) {
      self->animal = nullptr;
      XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityView, 0);
      IngameAlert___MeRemoveFromAlertsBar(&self->alert);
    }
  } else if (msg->id == kMsgSpeciesSeen) {
    auto* seen = reinterpret_cast<support::supportPinataMsgWords2_s*>(msg);
    if (self->animal != nullptr && self->species == static_cast<int32_t>(seen->first) && self->viewed == 0) {
      seen->second = 1;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->alert.base, msg);
}
DETIP_NATIVE(sub_825CFDA0, IngameAlertFirstSighting__GameMessageHandler);

// IngameAlertFirstSighting::CustomEnableCommands(this): without the animal the view command is off; the intro command
// is off once seen or without a cutscene.
void IngameAlertFirstSighting__CustomEnableCommands(IngameAlertFirstSighting_s* self) {
  if (self->animal == nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityView, 0);
  }
  if (self->introSeen != 0 || self->cutscene == 0) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->alert.base, kAbilityIntro, 0);
  }
}
DETIP_NATIVE(sub_825CFE60, IngameAlertFirstSighting__CustomEnableCommands);

// IngameAlertFirstSighting::AutomaticAction(this): the intro when there is one, else the animal viewed (the alert not
// automatic meanwhile).
void IngameAlertFirstSighting__AutomaticAction(IngameAlertFirstSighting_s* self) {
  if (self->cutscene != 0) {
    IngameAlertFirstSighting__ShowIntro(self);
    return;
  }
  self->alert.init.automatic = 0;
  IngameAlertFirstSighting__ViewAnimal(self);
  self->alert.init.automatic = 1;
}
DETIP_NATIVE(sub_825CFFD0, IngameAlertFirstSighting__AutomaticAction);

// IngameAlertFirstSighting::ViewAnimal(this): the remote camera (32) on the animal, after following the alert to the
// main garden from a sub garden when the animal is in the active scene. The alert counts as viewed.
void IngameAlertFirstSighting__ViewAnimal(IngameAlertFirstSighting_s* self) {
  if (InSubGarden() && AnimalScene(self) == app::appSceneGetSceneInState(1)) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraInit_s init = {};
  init.unknown_1C = 0;
  init.canLeave = 1;
  init.target = self->animal.get();
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneAnimalCamera, &init);
  self->viewed = 1;
}
DETIP_NATIVE(sub_825D04A8, IngameAlertFirstSighting__ViewAnimal);

// IngameAlertFirstSighting::_MeAnimalInActiveScene(this) (name proposed): whether the alert may appear by itself (the
// vtable's +200): from a sub garden, when the animal is in the active scene.
uint32_t IngameAlertFirstSighting___MeAnimalInActiveScene(IngameAlertFirstSighting_s* self) {
  if (!InSubGarden()) {
    return 0;
  }
  return AnimalScene(self) == app::appSceneGetSceneInState(1) ? 1u : 0u;
}
DETIP_NATIVE(sub_825D0560, IngameAlertFirstSighting___MeAnimalInActiveScene);

// IngameAlertFirstSighting::CreateSaveableAlert(this): a saved alert of kind 4 with the species. Returns it.
uiGameAlertSaved_s* IngameAlertFirstSighting__CreateSaveableAlert(IngameAlertFirstSighting_s* self) {
  uiGameAlertSaved_s* saved = uiGameAlertSavedInit(kSavedKindFirstSighting);
  reinterpret_cast<uiGameAlertSavedFirstSighting_s*>(saved)->tag = self->species;
  return saved;
}
DETIP_NATIVE(sub_825D05E0, IngameAlertFirstSighting__CreateSaveableAlert);

// IngameAlertFirstSighting::GetSubjectLineText(this, key, args, outTag, outName): the "firstsighting" subject line
// (with any branch) with the species as a number argument, and with both outputs "firstsighting" and the species'
// name. Returns 1.
uint32_t IngameAlertFirstSighting__GetSubjectLineText(IngameAlertFirstSighting_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName) {
  asset::assetIdPrintf(key, kFormatSubject, kAidSubjectLines, kTagFirstSighting, kTagBranch);
  AddNumberArg(args, self->species);
  if (outTag != nullptr && outName != nullptr) {
    *outTag = kTagFirstSighting;
    *outName = support::supportPinataTagGetResourceName(self->species);
  }
  return 1;
}
DETIP_NATIVE(sub_825D0618, IngameAlertFirstSighting__GetSubjectLineText);

// IngameAlertFirstSighting::HandleCommand(this, command): view (88) or intro (89) of the sighted animal; away from the
// main garden and the animal's scene the player is asked to return first (with the view or intro confirmation). Returns
// whether the command was handled.
uint32_t IngameAlertFirstSighting__HandleCommand(IngameAlertFirstSighting_s* self, uint32_t command) {
  const int32_t which = static_cast<int32_t>(command);
  if (which != static_cast<int32_t>(kAbilityView) && which != static_cast<int32_t>(kAbilityIntro)) {
    return 0;
  }
  app::appScene_s* scene = self->alert.base.scene.system->scene;
  if (support::supportSceneIsThisTheMainGardenScene(scene) == 0 && AnimalScene(self) != scene) {
    const IngameAlertReturnFunc callback = which == static_cast<int32_t>(kAbilityView) ? IngameAlertFirstSighting___MeViewAnimalCallback : IngameAlertFirstSighting___MeShowIntroCallback;
    IngameAlert___MeConfirmReturnToMainGarden(&self->alert, callback);
    return 1;
  }
  if (which == static_cast<int32_t>(kAbilityView)) {
    IngameAlertFirstSighting__ViewAnimal(self);
  } else {
    IngameAlertFirstSighting__ShowIntro(self);
  }
  return 1;
}
DETIP_NATIVE(sub_825CFEC8, IngameAlertFirstSighting__HandleCommand);

// IngameAlertFirstSighting::ShowIntro(this): the species' first sighting played in the intro camera (scene 33) with its
// bundle, audio cue and name; from a sub garden with the animal in the active scene the alert is followed to the main
// garden first. The species' stats are looked up for the name and their use count dropped again; without stats the
// original drops a count at guest address 8, which natively is skipped.
void IngameAlertFirstSighting__ShowIntro(IngameAlertFirstSighting_s* self) {
  char cueSource[128];
  char cue[128];
  const char* source = support::supportPinataTagGetFirstSightingAudioCue(cueSource, self->species);
  std::memcpy(cue, source, sizeof(cue));
  if (InSubGarden() && AnimalScene(self) == app::appSceneGetSceneInState(1)) {
    support::supportPinataScenePrepareToFollowAlertToMainGarden();
  }
  uiRemoteCameraIntroInit_s init = {};
  init.scale = kIntroScale;
  init.bundle = self->bundle;
  init.canLeave = 1;
  init.cue = cue;
  init.unknown_28 = 1;
  init.scene = AnimalScene(self);
  stats::statsManagerUnit_s* stats = stats::meLoadStats(self->species);
  const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats != nullptr ? stats->common.get() : nullptr);
  if (stats != nullptr) {
    stats->refCount -= 1;
  }
  init.name = name;
  init.unlocked = support::supportPinataPermissions_meIsTagUnlocked(self->species);
  init.species = self->species;
  IngameAlert___MeShowRemoteCamera(&self->alert, kSceneIntroCamera, &init);
  self->introSeen = 1;
}
DETIP_NATIVE(sub_825D0388, IngameAlertFirstSighting__ShowIntro);

// IngameAlertFirstSighting::AlertViewed(this, exit): the alert counts as viewed; the first time, unless exiting, in
// the just for fun mode or after the pip showed, a species with an unblock requirement has its character speak, and
// with the animal still there the sighting is counted and the first sighting pip shows with the species' name and a
// line for each entry of its initial requirement (or else its approach) that it meets. Returns 0 when the pip showed,
// else 1.
uint32_t IngameAlertFirstSighting__AlertViewed(IngameAlertFirstSighting_s* self, uint32_t exit) {
  self->viewed = 1;
  if (exit != 0 || player::playerInstGetJustForFunFlag() != 0 || self->pipShown != 0) {
    return 1;
  }
  if (requirements::requirementsExist(self->species, kSetUnblock) != 0) {
    game::gameEventSendCharacterFromTable(kCharacter, kCharacterLine, nullptr, nullptr, nullptr, 1);
  }
  if (self->animal == nullptr) {
    return 1;
  }
  support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatSighted, self->species, player::playerInstGetCurrentPlayer());
  uint8_t counts[kRequirementKinds] = {};
  uint8_t pipAid[8] = {};
  game::gameAssetRefGetAid(kPipName, pipAid);
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  char group[128];
  libcmt::strncpy_s(group, sizeof(group), kAidBranchLines, sizeof(group) - 1);
  const char16_t* name = uiLocTextGetText(group, kTagFirstSighting, support::supportPinataTagGetResourceName(self->species));
  if (name != nullptr) {
    AddTextArg(args, name);
  }

  // The species' initial requirement, else its approach, and the aid of that set's lines.
  avatar::avatarInst_s* animal = self->animal;
  uint32_t set = kSetInitial;
  const requirements::reqAnimal_Structure_s* requirements = pinataactor::pinataactorGetRequirements(animal, kSetInitial);
  if (requirements == nullptr) {
    set = kSetApproach;
    requirements = pinataactor::pinataactorGetRequirements(animal, kSetApproach);
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(animal->_teamData.get());
  const stats::statsManagerUnit_s* statsUnit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  const auto* stats = stats::StatsAs<stats::statsActorAnimal_s>(statsUnit != nullptr ? statsUnit->common.get() : nullptr);
  uint8_t aid[8] = {};
  stats::statsActorAnimalGetReqLoctextAidForMode(stats, set, aid);
  if (requirements != nullptr) {
    AddMetRequirementLines(self, args, requirements, aid, counts);
  }

  const uint32_t cue = requirements::requirementsExist(self->species, kSetUnblock) != 0 ? kPipCueBlocked : kPipCue;
  const uint32_t species = static_cast<uint32_t>(self->species);
  IngameAlert___MeShowPip(&self->alert, kPipMessage, 1, 0, pipAid, args, species, species, 1, 0, kNoUser, cue, nullptr);
  uiLocTextArgListRelease(args);
  self->pipShown = 1;
  return 0;
}
DETIP_NATIVE(sub_825D0030, IngameAlertFirstSighting__AlertViewed);

}  // namespace detip::native::ui
