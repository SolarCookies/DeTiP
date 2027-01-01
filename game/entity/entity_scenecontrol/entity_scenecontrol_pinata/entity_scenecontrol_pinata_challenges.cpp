// entity_scenecontrol_pinata_challenges, native: the pinata challenges scene controller: the factory that makes crates
// of pinatas, the world challenges of the party map's countries, the challenges tutorial and the completed records
// theme. Everything but the controller's own class slots works on its runtime, the context the party map and the
// strategies are handed.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/actor/actor_body_types.h"
#include "game/avatar/avatar_types.h"
#include "game/award/award.h"
#include "game/award/award_types.h"
#include "game/budget/budget.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fs/fs.h"
#include "game/fs/fs_game/fs_game_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataChallengesInst_s;
using Runtime = entitySceneControlPinataChallengesRuntime_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr int32_t kNoIndex = -1;
constexpr uint32_t kCharacterFactory = 173;
constexpr int32_t kTagFactoryCrate = 173;

// The theme the completed records unlock (a vincedata asset).
constexpr const char* kCompletedRecordsTheme = "aid_vincedata_pinata_themes_completedrecords";

constexpr uint32_t kCountries = challenge::kChallengeCountries;

// The tutorial's running script (kept untyped in the runtime).
pinatascript::pinatascriptInst_s* TutorialScript(void* script) {
  return static_cast<pinatascript::pinatascriptInst_s*>(script);
}

// The controller's own steps, defined further down.
void meSetTutorialMode(Inst* inst, int32_t mode);
void meCrateSentToWorldChallenge(Inst* inst);
void meSendPinata(Inst* inst, avatar::avatarInst_s* pinata);
void meTickFactoryChallenges(Inst* inst);
void meTickTutorialChallenges(Inst* inst);
void meOpenChallenges(Inst* inst);
int32_t meMakeFactoryCrate(Inst* inst);

// The controller of the challenges (0x83DBDBE4), null when there is none.
Inst*& ChallengesController() {
  static Inst* controller = nullptr;
  return controller;
}

// The owner of a runtime.
Inst* OwnerOf(const Runtime* context) {
  return context->owner;
}

// The host's challenge requirements, null without a host. Retail quirk: some callers read them through address 0 when
// there is no host; natively they get null.
challenge::challengeRequirementInst_s* HostReqs() {
  player::playerInst_s* const host = player::playerMainGetHost();
  return host != nullptr ? player::playerInstGetChallengeReqs(host) : nullptr;
}

// The current tutorial requirement of the challenge requirements: the tutorial entry open (+1900) in their list
// (+1880), null when none is open or there are no requirements. Read inline by the original.
challenge::challengeRequirementTutorial_s* CurrentTutorialRequirement(challenge::challengeRequirementInst_s* reqs) {
  if (reqs == nullptr || reqs->open == kNoIndex) {
    return nullptr;
  }
  ds::dsList2_s& list = reqs->tutorials;
  return reinterpret_cast<challenge::challengeRequirementTutorial_s*>(list.base.get() + list.blockSize * static_cast<uint32_t>(reqs->open));
}

// The asset id of one of a tutorial requirement's scripts, by its offset in the guest's entry: +24 the script run when
// the challenge is unlocked, +32 after it, +40 the one run when it is accepted and +48 after it.
const uint8_t* TutorialScriptAid(const challenge::challengeRequirementTutorial_s* entry, uint32_t offset) {
  switch (offset) {
    case 24:
      return entry->aid18;
    case 32:
      return entry->aid20;
    case 40:
      return entry->aid28;
    default:
      return entry->aid30;
  }
}

// The eight stack words of a gameEventSendCharacterFromTableEx call by the factory's character, about nobody.
void SayFactoryLine(uint32_t line, avatar::avatarInst_s* avatar, void* about, ui::uiLocTextArgList_s* args) {
  game::gameEventSendCharacterFromTableEx(kCharacterFactory, line, kNone, avatar, about, 0, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone);
}

// The challenge of a country's requirement (its +0x3C) when it is valid, else -1.
int32_t CountryChallenge(challenge::challengeRequirementInst_s* reqs, uint32_t country) {
  const challenge::challengeRequirementCountry_s& entry = reqs->countries[country];
  return entry.inUse != 0 ? entry.openIndex : kNoIndex;
}

// The inlined copy of an 8 byte destination: nothing onto itself. (The original copies with XMemCpy, or byte by byte
// above 0x7FFFFFFF.)
void CopyDestination(challengeDestination_s* dst, const challengeDestination_s* src) {
  if (dst == src) {
    return;
  }
  std::memcpy(dst, src, sizeof(challengeDestination_s));
}

// The party map sent to the other boxes in a multiplayer game.
void SendOpenPartyMap() {
  if (live::liveSessionInstIsMultiplayerGame(0) != 0) {
    player::playerNetSyncSendOpenPartyMap(player::playerMainGetHost(), nullptr, 0);
  }
}

// The guide text's state reset (three words at 0x82BA1844, the pinata ui system's state from +0x22C): no guide text
// scene, no alert and no speaker shown.
void ResetGuideTextState() {
  ui::uiSystemPinataState_s* const state = ui::uiSystemPinataGetState();
  state->guideTextScene = kNone;
  state->guideShownAlert = kNone;
  state->guideShownSpeaker = nullptr;
}

// An xui handle as the pointer the scene navigation calls take it in.
void* HandleAsPointer(uint32_t handle) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
}

// The class's getSize.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataChallengesParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823AB750, meGetSize);

// meInstallCompletedRecordsTheme(inst): the completed records theme installed for the ui's user on the save device,
// with the saving icon up while it runs. On the console the dashboard was handed the theme's package by path
// (GAME:\\Beta\\VinceData\\completedrecords.theme); natively the theme is a vincedata asset, and the platform, which has
// no dashboard to install it to, is handed its name (its first display name) to report.
void meInstallCompletedRecordsTheme(Inst* inst) {
  entitySceneControlPinataChallengesThemeUnlock_s& unlock = inst->runtime.themeUnlock;
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(kCompletedRecordsTheme, aid);
  const auto* const theme = static_cast<const entitySceneControlPinataChallengesTheme_s*>(asset::assetManOpen_821D1CD0(aid));
  const char* const name = theme != nullptr && !theme->displayNames.empty() ? theme->displayNames.front().c_str() : kCompletedRecordsTheme;
  platform::ContentInstall(ui::uiSystemInstGetUserIndex(), fs::fsGameDeviceGetWorkspace()->deviceId, name, &unlock.install);
  if (theme != nullptr) {
    asset::assetManCloseData(theme);
  }
  unlock.waiting = 1;
  unlock.saving = ui::uiGameShowSaving(inst);
}
DETIP_NATIVE(sub_823AC300, meInstallCompletedRecordsTheme);

}  // namespace

// meGetChallengeReqs(): the host player's challenge requirements, null without a host. The party map
// (support_pinata_challenges.cpp) reads them through it too.
challenge::challengeRequirementInst_s* meGetChallengeReqs() {
  return HostReqs();
}
DETIP_NATIVE(sub_823AC7A0, meGetChallengeReqs);

namespace {

// meLoadFactoryCrateBundles(inst): the factory crate's bundles loaded into the runtime's unit, when it is loaded.
void meLoadFactoryCrateBundles(Inst* inst) {
  asset::assetDbPackageManagerLoadUnit_s* const unit = &inst->runtime.bundles.unit;
  if (asset::assetDbPackageManagerIsUnitLoaded(unit) == 0) {
    return;
  }
  char name[128];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(kTagFactoryCrate, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 0);
}
DETIP_NATIVE(sub_823AD738, meLoadFactoryCrateBundles);

// sub_823ABDE0(inst) (name proposed: meAttachCrateToFactory): the crate goes to the factory's first locator of type 2
// (in its pose when it has a model), held at a height of -40 while the factory's animation is below 0.1 of its cycle,
// and its matrix is built again.
void meAttachCrateToFactory(Inst* inst) {
  constexpr uint32_t kLocatorType = 2;
  constexpr float kCycleShown = 0.1f;   // 0x8215C720
  constexpr float kHiddenY = -40.0f;    // 0x821618FC
  ml::mlVec pos;
  avatar::avatarInst_s* const factory = inst->runtime.trapdoor;
  const db::dbLocatorUnit_s* const locator = avatar::avatarModelLocatorGetFirst(factory, kLocatorType);
  model::modelInst_s* const model = factory->_model.draw;
  const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  db::dbLocatorGetPosition(locator, &factory->_mtx.basis, pose, &pos);
  const float cycle = avatar::avatarAnimGetStreamCycle(inst->runtime.trapdoor);
  if (!(cycle >= kCycleShown)) {
    pos.y = kHiddenY;
  }
  avatar::avatarPosSet(inst->runtime.crate, &pos);
  avatar::avatarMtxBuild(inst->runtime.crate);
}
DETIP_NATIVE(sub_823ABDE0, meAttachCrateToFactory);

// meSetFactoryMode(inst, mode): leaving mode 3 clears the intro pip; leaving mode 5 finishes a crate sent to a world
// challenge, or has the factory's character say line 33 unless the tutorial is in mode 6. Mode 2 loads the factory
// crate's bundles and sets the tutorial mode to 1.
void meSetFactoryMode(Inst* inst, int32_t mode) {
  Runtime& runtime = inst->runtime;
  const int32_t current = runtime.factory.mode;
  if (current == 3) {
    if (runtime.factory.showIntroPipOnCrateCreation != 0) {
      runtime.factory.showIntroPipOnCrateCreation = 0;
    }
  } else if (current == 5) {
    if (runtime.world.met != 0) {
      meCrateSentToWorldChallenge(inst);
    } else if (runtime.tutorial.mode != 6) {
      SayFactoryLine(33, nullptr, nullptr, nullptr);
    }
  }
  runtime.factory.mode = mode;
  if (mode == 2) {
    meLoadFactoryCrateBundles(inst);
    meSetTutorialMode(inst, 1);
  }
}
DETIP_NATIVE(sub_823AD7A0, meSetFactoryMode);

// meOpenTutorialScript(inst, first): the current tutorial requirement's first or second script asset started for the
// scene, kept as the tutorial's script. Nothing without a current requirement or asset.
void meOpenTutorialScript(Inst* inst, uint32_t first) {
  const challenge::challengeRequirementTutorial_s* const entry = CurrentTutorialRequirement(HostReqs());
  if (entry == nullptr) {
    return;
  }
  const uint8_t* const aid = TutorialScriptAid(entry, first != 0 ? 24u : 40u);
  uint64_t value = 0;
  std::memcpy(&value, aid, sizeof(value));
  if (value == 0 || aid == nullptr) {
    return;
  }
  inst->runtime.tutorial.script = pinatascript::pinatascriptInstInitEx(aid, inst->base.scene, inst, nullptr, 0, nullptr, nullptr);
}
DETIP_NATIVE(sub_823ADD38, meOpenTutorialScript);

// meSendCrate(inst, crate, result): on the host, a factory crate's pinatas sent: each one to its challenge (unless a
// live session is in play), its juice's value multiplier 4 raised by the challenge's bonus for the result (results 1
// and 3, or 2), its happy meter held; then the crate is sent (mode 2).
void meSendCrate(Inst* inst, avatar::avatarInst_s* crate, const challengeDestination_s* result) {
  if (live::liveSessionInstIsClient(0) != 0) {
    return;
  }
  const uint32_t count = entity::entityAvatarPinataCrateGetPinataCount(crate);
  for (uint32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* const pinata = entity::entityAvatarPinataCrateGetPinata(crate, i);
    if (!IsSessionInPlay()) {
      meSendPinata(inst, pinata);
    }
    const int32_t kind = result->type;
    auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(pinata->_teamData.get());
    if (kind == 1 || kind == 2 || kind == 3) {
      const float bonus = kind == 2 ? inst->runtime.settings.bonusResult2 : inst->runtime.settings.bonusResult13;
      pinatajuice::pinatajuiceSetValueMultiplier(juice, 4, juice->extraValueBreakdown.multiply[4] + bonus);
    }
    actor::actorBodyInst_s* const body = actor::ActorOf(pinata)->body;
    entity::entityHappyMeter_s* const meter = entity::entityBodyGetHappyMeter(reinterpret_cast<entity::entityBodyPinataInst_s*>(body));
    entity::entityHappyMeterClearEvents(meter);
    entity::meRecalcHappyMeterValue(body->actor.get(), meter);
  }
  entity::entityAvatarPinataCrateInstSend(crate, 0, nullptr, 2);
}
DETIP_NATIVE(sub_823AC360, meSendCrate);

// mePartyMapFinishedCallback(context, result, data): a party map closed with a choice (result 1): the challenge chosen
// (kind 2, its destination copied) takes its requirement's challenge (-1 without one) and the party map goes to the
// other boxes in a multiplayer game; kind 3 sets the tutorial mode to 4.
void mePartyMapFinishedCallback(Runtime* context, uint32_t result, const challengeDestination_s* data) {
  if (static_cast<int32_t>(result) != 1) {
    return;
  }
  context->world.chosen = 1;
  const int32_t kind = data->type;
  if (kind == 2) {
    CopyDestination(&context->world.currentDestination, data);
    context->world.latestCountryChallengeIndex = CountryChallenge(meGetChallengeReqs(), static_cast<uint32_t>(data->detail));
    SendOpenPartyMap();
  } else if (kind == 3) {
    meSetTutorialMode(OwnerOf(context), 4);
  }
}
DETIP_NATIVE(sub_823ACCF8, mePartyMapFinishedCallback);

// meInstConstruct(inst, params, isSerialising): no challenges in the tutorial (0). A client only marks them done.
// Else the bundles' unit is set up, a new instance starts idle, the host's latest requirements are opened for the 22
// countries, the challenge settings are copied from the params' asset, the client destination set to 255s and the
// controller remembered. 1 on success.
int32_t meInstConstruct(Inst* inst, const entitySceneControlPinataChallengesParams_s* params, int32_t isSerialising) {
  Runtime& runtime = inst->runtime;
  if (player::playerInstGetTutorialFlag() != 0) {
    return 0;
  }
  gl::glMemClear1(runtime.unknown_04, 0, sizeof(runtime.unknown_04));
  asset::assetDbPackageManagerInitLoadUnit(&runtime.bundles.unit);
  if (live::liveSessionInstIsClient(0) != 0) {
    runtime.clientDestination.type = 1;
    runtime.clientDone = 1;
    ChallengesController() = inst;
    return 1;
  }
  if (isSerialising == 0) {
    runtime.owner = inst;
    runtime.gotSceneBegin = 0;
    runtime.lastRandomAccessory = 1;
    runtime.factory.setup = 0;
    runtime.trapdoor = nullptr;
    runtime.crate = nullptr;
    runtime.factory.showIntroPipOnCrateCreation = 0;
    runtime.factory.mode = 0;
    gl::glMemClear1(&runtime.world.currentDestination, 0, sizeof(challengeDestination_s));
    runtime.world.met = 0;
    runtime.world.latestCountryChallengeIndex = kNoIndex;
    runtime.tutorial.mode = 0;
    runtime.tutorial.script = nullptr;
    runtime.tutorial.challengeIndex = kNoIndex;
    runtime.themeUnlock.waiting = 0;
  }
  runtime.themeUnlock.saving = kNone;
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host != nullptr) {
    challenge::challengeRequirementInst_s* const reqs = player::playerInstGetChallengeReqs(host);
    for (uint32_t country = 1; country < kCountries; ++country) {
      challenge::challengeRequirementInstOpenLatestForCountry(reqs, country);
    }
  }
  void* const data = asset::assetManOpen(params->settingsAid);
  if (static_cast<void*>(&runtime.settings) != data) {
    std::memcpy(&runtime.settings, data, sizeof(runtime.settings));
  }
  asset::assetManCloseData(data);
  gl::glMemClear1(&runtime.clientDestination, 255, sizeof(challengeDestination_s));
  runtime.clientDone = 0;
  ChallengesController() = inst;
  return 1;
}
DETIP_NATIVE(sub_823AB7F0, meInstConstruct);

// meInstDestruct(inst): the host's 22 country requirements and its current tutorial requirement let go of their
// assets, the guide text scene closed, the party's runtime reset, and on the host the bundles freed and the tutorial
// script released; the controller forgotten.
void meInstDestruct(Inst* inst) {
  challenge::challengeRequirementInst_s* const reqs = HostReqs();
  if (reqs != nullptr) {
    for (uint32_t country = 1; country < kCountries; ++country) {
      challenge::challengeRequirementCountry_s& entry = reqs->countries[country];
      if (entry.inUse == 0) {
        continue;
      }
      if (entry.openAsset.get() != nullptr) {
        asset::assetManCloseData(entry.openAsset);
        entry.openAsset = nullptr;
      }
      std::memset(entry.openAid, 0, obj::kAidSize);
      entry.openIndex = kNoIndex;
    }
  }
  challenge::challengeRequirementInst_s* const tutorialReqs = HostReqs();
  if (tutorialReqs != nullptr) {
    challenge::challengeRequirementTutorial_s* const entry = CurrentTutorialRequirement(tutorialReqs);
    if (entry != nullptr) {
      if (entry->asset.get() != nullptr) {
        asset::assetManCloseData(entry->asset);
        entry->asset = nullptr;
      }
      tutorialReqs->open = kNoIndex;
    }
  }
  void* const guide = ui::uiSystemPinataGetGuideTextScene();
  if (guide != nullptr) {
    ui::uiXuiSceneClose(guide);
  }
  ResetGuideTextState();
  if (live::liveSessionInstIsClient(0) == 0) {
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->runtime.bundles.unit);
    void* const script = inst->runtime.tutorial.script;
    if (script != nullptr) {
      pinatascript::pinatascriptInstRelease(TutorialScript(script));
      inst->runtime.tutorial.script = nullptr;
    }
  }
  ChallengesController() = nullptr;
}
DETIP_NATIVE(sub_823AB968, meInstDestruct);

// meInstMessage(inst, msg): 163 makes these the garden's challenges (and on the host marks the scene begun), 167
// forgets them, 173 opens the challenges, 160 and 316 forget the factory or crate avatar removed, and 658 removes an
// alert from the tutorial script. Then the scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 167:
      garden::gardenMainSetChallenges(ControllerGarden(&inst->base), nullptr);
      break;
    case 163:
      garden::gardenMainSetChallenges(ControllerGarden(&inst->base), &inst->runtime);
      if (live::liveSessionInstIsClient(0) == 0) {
        inst->runtime.gotSceneBegin = 1;
      }
      break;
    case 173:
      meOpenChallenges(inst);
      break;
    case 160:
    case 316: {
      avatar::avatarInst_s* const avatar = AsMsg<entitySceneControlPinataChallengesMsgAvatar_s>(msg)->avatar;
      if (avatar == nullptr) {
        break;
      }
      if (avatar == inst->runtime.trapdoor.get()) {
        inst->runtime.trapdoor = nullptr;
      } else if (avatar == inst->runtime.crate.get()) {
        inst->runtime.crate = nullptr;
      }
      break;
    }
    case 658: {
      void* const script = inst->runtime.tutorial.script;
      if (script != nullptr) {
        pinatascript::pinatascriptInstRemoveAlert(TutorialScript(script), AsMsg<entitySceneControlPinataChallengesMsgAlert_s>(msg)->alert);
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823AD468, meInstMessage);

// meInstTick(inst): on the host with challenges running, the factory and tutorial challenges tick, and once the
// completed records theme install has finished (no longer 997, pending) the saving icon goes, and the install answering
// 0 has the factory's character say line 38. Else, while a live session is in play and its host connection is up, a
// crate in state 2 stays on the factory. Then the clock steps on and the net sync ticks.
void meInstTick(Inst* inst) {
  constexpr uint32_t kInstallPending = 997;  // ERROR_IO_PENDING
  Runtime& runtime = inst->runtime;
  if (player::playerMainGetHost() != nullptr && live::liveSessionInstIsClient(0) == 0 && runtime.clientDone == 0) {
    meTickFactoryChallenges(inst);
    meTickTutorialChallenges(inst);
    if (runtime.themeUnlock.waiting != 0 && runtime.themeUnlock.install.internalLow != kInstallPending) {
      const uint32_t saving = runtime.themeUnlock.saving;
      runtime.themeUnlock.waiting = 0;
      ui::uiGameCloseSaving(saving);
      runtime.themeUnlock.saving = kNone;
      // Stage 1 oddity kept: the line is said when the result is 0, ERROR_SUCCESS.
      if (platform::AsyncGetResult(&runtime.themeUnlock.install, nullptr, 0) == 0) {
        game::gameEventSendCharacterFromTable(kCharacterFactory, 38, nullptr, nullptr, nullptr, 1);
      }
    }
  } else if (IsSessionInPlay()) {
    live::liveSessionInst_s* const session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
    const int32_t member = live::liveSessionInstGetHostMember(session);
    if (member > -1 && IsMemberConnected(session, member)) {
      avatar::avatarInst_s* const crate = runtime.crate;
      if (crate != nullptr && runtime.trapdoor.get() != nullptr && entity::entityAvatarPinataCrateGetState(crate) == 2) {
        meAttachCrateToFactory(inst);
      }
    }
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823AD588, meInstTick);

// The countries' completion over the host's requirements: every country (1 to 22) valid and done, always in just for
// fun mode.
uint32_t EveryCountryDone(challenge::challengeRequirementInst_s* reqs) {
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 1;
  }
  for (uint32_t country = 1; country < kCountries; ++country) {
    const challenge::challengeRequirementCountry_s& entry = reqs->countries[country];
    if (entry.inUse == 0 || entry.allPassed == 0) {
      return 0;
    }
  }
  return 1;
}

}  // namespace

// sub_823AC598(context, owner, user) (name proposed: meShowCrateResult): the crate result scene (87) shown for the user
// as the first scene: its destination is the current challenge's (kind 3 while the tutorial mode is 4 or 5, kind 1
// without a challenge; a client's own), with whether every country is done when the tutorial mode is 7, and the
// host's requirements.
void meShowCrateResult(Runtime* context, void* owner, uint32_t user) {
  constexpr uint32_t kSceneCrateResult = 87;
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  if (xui == nullptr) {
    return;
  }
  entitySceneControlPinataChallengesResultData_s data;
  ui::uiXuiSceneCreateInit_s params{};
  uint32_t created = 0;
  data.one = 1;
  data.reqs = HostReqs();
  challengeDestination_s* const destination = &data.destination;
  if (live::liveSessionInstIsClient(0) == 0) {
    const int32_t mode = context->tutorial.mode;
    if (mode == 4 || mode == 5) {
      destination->type = 3;
    } else if (context->world.latestCountryChallengeIndex == kNoIndex) {
      destination->type = 1;
    } else {
      CopyDestination(destination, &context->world.currentDestination);
    }
  } else {
    CopyDestination(destination, &context->clientDestination);
  }
  if (context->tutorial.mode == 7) {
    data.allDone = EveryCountryDone(static_cast<challenge::challengeRequirementInst_s*>(data.reqs.get()));
  } else {
    data.allDone = 0;
  }
  params.owner = static_cast<obj::objInst_s*>(owner);
  params.rendersToTexture = 0;
  params.user = static_cast<uint8_t>(user);
  params.parent = kNone;
  params.data = &data;
  ui::uiXuiSystemCreateScene(xui, kSceneCrateResult, &created, &params, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootPointer(xui), HandleAsPointer(created), params.user);
}
DETIP_NATIVE(sub_823AC598, meShowCrateResult);

namespace {

// sub_823AC0F8(inst) (name proposed: meOpenChallenges): message 173: the factory crate's bundles loaded in factory modes
// 2 to 5; the tutorial requirement follows the player's stat 9180: when it changed since it was opened the tutorial
// mode goes back to 1 (in tutorial modes 2 to 6, the opened one forgotten; mode 1 opens it again), else the latest one
// is opened (modes 2 and 4 also open its first or second script). Tutorial modes 1 to 6 (and any above 7) open the
// guide text scene. A chosen destination of kind 2 whose challenge no longer matches is cleared, and a pending theme
// install starts.
void meOpenChallenges(Inst* inst) {
  constexpr uint32_t kStatTutorial = 9180;
  Runtime& runtime = inst->runtime;
  const int32_t mode = runtime.factory.mode;
  if (mode >= 2 && mode <= 5) {
    meLoadFactoryCrateBundles(OwnerOf(&runtime));
  }
  const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorial, player::playerInstGetCurrentPlayer());
  const uint32_t opened = static_cast<uint32_t>(runtime.tutorial.challengeIndex);
  const bool changed = opened != kNone && stat != opened;
  const auto openLatest = [] { return challenge::challengeRequirementInstOpenLatestTutorial(meGetChallengeReqs()); };
  bool guide = true;
  switch (static_cast<uint32_t>(runtime.tutorial.mode)) {
    case 0:
    case 7:
      guide = false;
      break;
    case 1:
      if (changed) {
        runtime.tutorial.challengeIndex = openLatest();
      }
      break;
    case 2:
    case 4:
      if (changed) {
        runtime.tutorial.challengeIndex = kNoIndex;
        meSetTutorialMode(OwnerOf(&runtime), 1);
      } else {
        openLatest();
        meOpenTutorialScript(OwnerOf(&runtime), runtime.tutorial.mode == 2 ? 1u : 0u);
      }
      break;
    case 3:
    case 5:
    case 6:
      if (changed) {
        runtime.tutorial.challengeIndex = kNoIndex;
        meSetTutorialMode(OwnerOf(&runtime), 1);
      } else {
        openLatest();
      }
      break;
    default:
      break;
  }
  if (guide) {
    ui::uiSystemPinataOpenGuideTextScene();
  }
  challengeDestination_s* const destination = &runtime.world.currentDestination;
  if (destination->type == 2) {
    const int32_t challenge = CountryChallenge(HostReqs(), static_cast<uint32_t>(destination->detail));
    if (challenge != runtime.world.latestCountryChallengeIndex) {
      gl::glMemClear1(destination, 0, sizeof(challengeDestination_s));
      runtime.world.latestCountryChallengeIndex = kNoIndex;
      runtime.world.met = 0;
    }
  }
  if (runtime.themeUnlock.waiting != 0) {
    meInstallCompletedRecordsTheme(OwnerOf(&runtime));
  }
}
DETIP_NATIVE(sub_823AC0F8, meOpenChallenges);

// meCrateSentToWorldChallenge(inst): a crate sent to the chosen country's challenge: its stat (5172 plus the country)
// and stat 9249 set, the country's latest requirement opened. When the stat reached the challenge's goal and its tag
// (62) is usable, the challenge completes (game event 16 for the country, stat 9179 set, line 204, the continent's
// completion updated), else line 205. Either way the destination is cleared, the party map goes to the other boxes in
// a multiplayer game and the choice is marked; the factory's character says the line with the country's name.
void meCrateSentToWorldChallenge(Inst* inst) {
  constexpr uint32_t kStatCountryBase = 5172;
  constexpr uint32_t kStatCrateSent = 9249;
  constexpr uint32_t kStatChallengeDone = 9179;
  constexpr int32_t kTagChallenge = 62;
  constexpr uint32_t kGameEventChallengeDone = 16;
  constexpr uint32_t kLineDone = 204;
  constexpr uint32_t kLineNotDone = 205;
  Runtime& runtime = inst->runtime;
  uint32_t event[2];
  uint8_t aid[obj::kAidSize];
  const uint32_t country = static_cast<uint32_t>(runtime.world.currentDestination.detail);
  const uint32_t stat = country + kStatCountryBase;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatCrateSent);
  challenge::challengeRequirementInst_s* const reqs = HostReqs();
  challenge::challengeRequirementInstOpenLatestForCountry(reqs, country);
  bool done = false;
  uint32_t line = kLineNotDone;
  const uint32_t value = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
  if (value == runtime.settings.goal && support::supportPinataTagIsUsable(kTagChallenge) != 0) {
    event[1] = country;
    event[0] = kGameEventChallengeDone;
    support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const support::supportPinataGameEvent_s*>(event));
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatChallengeDone);
    done = true;
    line = kLineDone;
  }
  gl::glMemClear1(&runtime.world.currentDestination, 0, sizeof(challengeDestination_s));
  runtime.world.met = 0;
  runtime.world.latestCountryChallengeIndex = kNoIndex;
  SendOpenPartyMap();
  runtime.world.chosen = 1;
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  game::gameAssetRefGetAid("challengeCountryLoctext", aid);
  const char16_t* const text = ui::uiLocTextGetTextById(aid, "country", challenge::challengeGetCountryName(country));
  ui::uiLocTextArgListAddTextArg(args, text, 2048);
  SayFactoryLine(line, nullptr, nullptr, args);
  ui::uiLocTextArgListRelease(args);
  if (!done) {
    return;
  }
  const challenge::challengeRequirementCountry_s& entry = reqs->countries[country];
  challenge::challengeRequirementInstUpdateContinentCompleted(reqs, entry.inUse != 0 ? entry.continent : 0);
}
DETIP_NATIVE(sub_823AC9C8, meCrateSentToWorldChallenge);

// meTickTutorialChallenges(inst): the tutorial moves on by its mode: 1 goes to 7 once nothing was opened (-1), or to 2
// once the crate exists; 2 and 4 go to 3 and 5 once their script (in the current scene) has finished, or at once
// without one; 6 goes back to 1 once the crate is gone.
void meTickTutorialChallenges(Inst* inst) {
  Runtime& runtime = inst->runtime;
  app::appScene_s* const scene = inst->base.scene;
  const auto scriptDone = [&runtime, scene] {
    void* const script = runtime.tutorial.script;
    if (script == nullptr) {
      return true;
    }
    return app::appSceneGetCurrentScene() == scene && pinatascript::pinatascriptInstTick(TutorialScript(script)) != 0;
  };
  switch (static_cast<uint32_t>(runtime.tutorial.mode)) {
    case 1:
      if (runtime.tutorial.challengeIndex == kNoIndex) {
        meSetTutorialMode(inst, 7);
      } else if (runtime.crate.get() != nullptr) {
        meSetTutorialMode(inst, 2);
      }
      break;
    case 2:
      if (scriptDone()) {
        meSetTutorialMode(inst, 3);
      }
      break;
    case 4:
      if (scriptDone()) {
        meSetTutorialMode(inst, 5);
      }
      break;
    case 6:
      if (runtime.crate.get() == nullptr) {
        meSetTutorialMode(inst, 1);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823AD328, meTickTutorialChallenges);

// meTickFactoryChallenges(inst): on the host with the factory opening, the factory moves on by its mode: 0 goes to 2
// once the player has its stat 9113 (else 1) when the scene has begun; 1 goes to 2 once the host's level (9999 for the
// just for fun player) reaches the factory's, setting the stat; 2 goes to 3 once the crate's bundles are loaded; 3 goes
// to 4 once a crate is made; 4 and 5 without a crate wait for the bundles again (to 3), and 4 keeps the crate on the
// factory.
void meTickFactoryChallenges(Inst* inst) {
  constexpr uint32_t kStatFactoryOpen = 9113;
  constexpr uint32_t kJustForFunLevel = 9999;
  Runtime& runtime = inst->runtime;
  if (runtime.settings.factoryOpens == 0 || live::liveSessionInstIsClient(0) != 0) {
    return;
  }
  const int32_t mode = runtime.factory.mode;
  const auto bundlesLoaded = [inst] {
    if (asset::assetDbPackageManagerIsUnitLoaded(&inst->runtime.bundles.unit) != 0) {
      meSetFactoryMode(inst, 3);
    }
  };
  switch (static_cast<uint32_t>(mode)) {
    case 0:
      if (runtime.gotSceneBegin != 0) {
        const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFactoryOpen, player::playerInstGetCurrentPlayer());
        meSetFactoryMode(inst, stat != 0 ? 2 : 1);
      }
      break;
    case 1: {
      player::playerInst_s* const host = player::playerMainGetHost();
      if (host == nullptr) {
        break;
      }
      uint32_t level = player::playerInstGetLevel(host);
      if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == host) {
        level = kJustForFunLevel;
      }
      if (level < runtime.settings.factoryLevel) {
        break;
      }
      std::memset(runtime.unknown_04, 0, 4);
      runtime.factory.setup = 1;
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatFactoryOpen, 1);
      runtime.factory.showIntroPipOnCrateCreation = 1;
      meSetFactoryMode(inst, 2);
      break;
    }
    case 2:
      bundlesLoaded();
      break;
    case 3:
      if (runtime.trapdoor.get() != nullptr && meMakeFactoryCrate(inst) != 0) {
        meSetFactoryMode(inst, 4);
      }
      break;
    case 4:
    case 5:
      if (runtime.trapdoor.get() == nullptr) {
        break;
      }
      if (runtime.crate.get() == nullptr) {
        bundlesLoaded();
      } else if (mode == 4) {
        meAttachCrateToFactory(inst);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823AD140, meTickFactoryChallenges);

// entitySceneControlPinataChallenges_mePartyMapGetAbilitiesCallback(context, data, a, b, c, d, chosen, f): what the
// party map may offer for its page (kind 2 the world challenges, 3 the tutorial, 4 neither): the flags a, b, c and d
// (cleared, d set), the context's choice handed over (and cleared), f set while a challenge is chosen or the tutorial
// mode is 4 to 6. The tutorial page sets a and b by the mode (0 and 1: a; 2 and 3: both; 4 and 5: b; none on a client);
// the world page sets c for a chosen challenge not met yet, and a unless a destination of kind 2 is chosen or this is
// a client (then d is cleared).
void mePartyMapGetAbilitiesCallback(Runtime* context, const challengeDestination_s* data, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t* d, uint32_t* chosen, uint32_t* f) {
  *a = 0;
  *b = 0;
  *d = 1;
  *c = 0;
  *chosen = context->world.chosen;
  const int32_t challenge = context->world.latestCountryChallengeIndex;
  context->world.chosen = 0;
  if (challenge != kNoIndex) {
    *f = 1;
  } else {
    const uint32_t mode = static_cast<uint32_t>(context->tutorial.mode);
    if (mode <= 7) {
      *f = mode >= 4 && mode <= 6 ? 1u : 0u;
    }
  }
  if (data == nullptr) {
    return;
  }
  const int32_t kind = data->type;
  if (kind == 4) {
    *b = 0;
    *a = 0;
  } else if (kind == 3) {
    if (live::liveSessionInstIsClient(0) != 0) {
      *a = 0;
      *b = 0;
      return;
    }
    switch (static_cast<uint32_t>(context->tutorial.mode)) {
      case 0:
      case 1:
        *a = 1;
        *b = 0;
        break;
      case 2:
      case 3:
        *a = 1;
        *b = 1;
        break;
      case 4:
      case 5:
        *a = 0;
        *b = 1;
        break;
      case 6:
      case 7:
        *a = 0;
        *b = 0;
        break;
      default:
        break;
    }
  } else if (kind == 2) {
    *b = 0;
    if (*f != 0 && context->world.met == 0) {
      *c = 1;
    }
    if (context->world.currentDestination.type == 2 || live::liveSessionInstIsClient(0) != 0) {
      *a = 0;
      *d = 0;
    } else {
      *a = 1;
    }
  }
}
DETIP_NATIVE(sub_823ACE08, mePartyMapGetAbilitiesCallback);

// entitySceneControlPinataChallenges_mePartyMapSkipChallengeCallback(context, data, skip): the tutorial page (kind 3)
// in modes 2 to 5 skips the tutorial (stat 9180 and the tutorial's step stat from 9330 set unless skipped already) and
// goes back to mode 1. The world page (kind 2) drops the chosen challenge when skipping, else takes the destination,
// its requirement's challenge, marks it met and sends the crate to it; the party map then goes to the other boxes in a
// multiplayer game.
void mePartyMapSkipChallengeCallback(Runtime* context, const challengeDestination_s* data, uint32_t skip) {
  constexpr uint32_t kStatTutorial = 9180;
  constexpr uint32_t kStatTutorialStepBase = 9330;
  const int32_t kind = data->type;
  if (kind == 3) {
    const int32_t mode = context->tutorial.mode;
    if (mode < 2 || mode > 5) {
      return;
    }
    if (skip == 0) {
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTutorial);
      support::supportPinataMsg_Send_SetClearPlayerStat(static_cast<uint32_t>(context->tutorial.challengeIndex) + kStatTutorialStepBase, 1);
    }
    Inst* const owner = OwnerOf(context);
    context->tutorial.challengeIndex = kNoIndex;
    meSetTutorialMode(owner, 1);
    return;
  }
  if (kind != 2) {
    return;
  }
  if (skip != 0) {
    gl::glMemClear1(&context->world.currentDestination, 0, sizeof(challengeDestination_s));
    context->world.latestCountryChallengeIndex = kNoIndex;
    context->world.chosen = 1;
  } else {
    CopyDestination(&context->world.currentDestination, data);
    context->world.latestCountryChallengeIndex = CountryChallenge(meGetChallengeReqs(), static_cast<uint32_t>(data->detail));
    Inst* const owner = OwnerOf(context);
    context->world.met = 1;
    meCrateSentToWorldChallenge(owner);
  }
  SendOpenPartyMap();
}
DETIP_NATIVE(sub_823ACFC8, mePartyMapSkipChallengeCallback);

// meSendPinata(inst, pinata): a pinata sent away in a crate: event 19 remembered for it, stat 9271 set, its juice's
// property 4 cleared and 0x200 set (sent when hosting), and its strategy's party time a random time between the
// challenge's least and most minutes. Its base tag is counted as sent (auto stat 25, sent on); the first of a tag
// outside just for fun mode may complete the records: when every usable base tag that is no pest (3 to 168) has been
// sent (the player's message 653 answers it), the completed records theme is installed on a valid save device.
void meSendPinata(Inst* inst, avatar::avatarInst_s* pinata) {
  constexpr uint32_t kEventSent = 19;
  constexpr uint32_t kStatPinataSent = 9271;
  constexpr uint32_t kAutoStatSent = 25;
  constexpr uint32_t kMsgQueryAutoStat = 653;
  constexpr int32_t kFirstTag = 3;
  constexpr int32_t kTagEnd = 169;
  constexpr float kMinutes = 60.0f;  // 0x821611C0
  requirements::requirementsMemoryRememberEvent(kEventSent, pinata, pinata, 1);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPinataSent);
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(pinata->_teamData.get());
  const uint32_t flags = juice->props;
  if ((flags & ~4u) != flags) {
    juice->props = flags & ~4u;
  }
  const uint32_t current = juice->props;
  const uint32_t marked = current | 0x200u;
  if (marked != current) {
    juice->props = marked;
    if (live::liveSessionInstIsHosting(0) != 0) {
      avatar::avatarInst_s* const owner = juice->avatar;
      if (owner->scene.get() != nullptr) {
        pinatajuice::pinatajuiceNetSyncSendProperty(owner, marked);
      }
    }
  }
  actor::actorStrategyInst_s* const strategy = actor::ActorOf(pinata)->strategy;
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const float most = static_cast<float>(inst->runtime.settings.mostMinutes) * kMinutes;
  const float least = static_cast<float>(inst->runtime.settings.leastMinutes) * kMinutes;
  *entity::entityStrategyPinataAnimalGetPartyTime(strategy) = least + (most - least) * unit;
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(juice->tag);
  const uint32_t sentBefore = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatSent, baseTag, TutorialOrLocalPlayer());
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatSent, baseTag, 1);
  player::playerNetSyncSendIncDecPinataAutoScriptStat(kAutoStatSent, baseTag);
  if (player::playerInstGetJustForFunFlag() != 0 || sentBefore != 0) {
    return;
  }
  for (int32_t tag = kFirstTag; tag < kTagEnd; ++tag) {
    player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
    if (player != nullptr) {
      entitySceneControlPinataChallengesMsgQueryAutoStat_s msg;
      obj::objMsgInit(&msg.header, kMsgQueryAutoStat);
      msg.tag = tag;
      msg.stat = kAutoStatSent;
      msg.answer = 0;
      player::playerInstSendMessage(player, &msg);
      if (msg.answer != 0) {
        continue;
      }
    }
    if (support::supportPinataTagIsUsable(tag) != 0 && support::supportPinataTagIsPest(tag) == 0 && support::supportPinataAnimalGetBaseTag(tag) == tag) {
      return;
    }
  }
  if (fs::fsGameDeviceIsValidDeviceId(&fs::fsGameDeviceGetWorkspace()->deviceId) != 0) {
    meInstallCompletedRecordsTheme(inst);
  }
}
DETIP_NATIVE(sub_823ABE88, meSendPinata);

// meMakeFactoryCrate(inst): the factory crate (tag 173, of class 10) made when the garden's budget allows it, else the
// budget's refusal recorded for it. A client goes ahead without the check. The original inlines the space check for
// the crate here (budget::CheckTag runs its rules). The crate starts open, the factory's trapdoor opens and the crate
// goes onto the factory. 1 when the challenges have a crate.
int32_t meMakeFactoryCrate(Inst* inst) {
  constexpr int32_t kClassFactoryCrate = 10;
  constexpr float kCrateScale = 0.5f;   // 0x820CC70C
  Runtime& runtime = inst->runtime;
  if (live::liveSessionInstIsClient(0) != 0) {
    return 1;
  }
  if (budget::CheckTag(kTagFactoryCrate, kClassFactoryCrate, budget::CheckFrom::kSpaceCheck) == 0) {
    return runtime.crate.get() != nullptr ? 1 : 0;
  }
  // The origin (mlVecConstOrigin, 0x820EB760) and no rotation (0x8211A2EC).
  const ml::mlVec origin{0.0f, 0.0f, 0.0f};
  const ml::mlRot_s none{0.0f, 0.0f, 0.0f};
  avatar::avatarInst_s* const crate = spawn::spawn_supportPinataCreateGeneral(inst->base.scene, &origin, &none, 1.0f, kTagFactoryCrate, kCrateScale, 0u);
  if (crate != nullptr) {
    entity::entityAvatarPinataCrateSetOpen(crate, 1);
  }
  avatar::avatarInst_s* const factory = runtime.trapdoor;
  runtime.crate = crate;
  if (factory->_anim.table.get() != nullptr) {
    const anim::animTableEntry_s* const entry = avatar::avatarAnimTableGetAnimTableEntry(factory, "trapdoor_open", nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(factory, factory->_anim.table, entry);
    }
  }
  meAttachCrateToFactory(inst);
  return runtime.crate.get() != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_823ABAA0, meMakeFactoryCrate);

// The runtime's unnamed sub structures (node 19), their ends not checked.
int32_t FactorySerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesFactory_s* factory) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataChallengesFactory_s));
  RWIntLeaveSuccess(stream, &factory->mode, "mode");
  RWBool(stream, &factory->setup, "setup");
  RWBool(stream, &factory->showIntroPipOnCrateCreation, "showIntroPipOnCrateCreation");
  return 1;
}

int32_t WorldSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesWorld_s* world) {
  using namespace serialise;
  constexpr uint32_t kNodeChallengeDestination = static_cast<uint32_t>(-19533);  // 4294947763, challengeDestination_s
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataChallengesWorld_s));
  RWStructure(stream, &world->currentDestination, "currentDestination", kNodeChallengeDestination, 1, challengeDestination_Serialise);
  RWInt(stream, &world->latestCountryChallengeIndex, "latestCountryChallengeIndex");
  return 1;
}

int32_t TutorialSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesTutorial_s* tutorial) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataChallengesTutorial_s));
  RWIntLeaveSuccess(stream, &tutorial->mode, "mode");
  RWInt(stream, &tutorial->challengeIndex, "challengeIndex");
  return 1;
}

int32_t ThemeUnlockSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesThemeUnlock_s* theme) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataChallengesThemeUnlock_s));
  RWBool(stream, &theme->waiting, "waiting");
  return 1;
}

// The detail of a destination (a union, node 19, 4 bytes): the country for a destination of type 2.
struct DestinationDetail_s {
  int32_t country;
};

}  // namespace

// entitySceneControlPinataChallengesClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataChallengesClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823AB768, entitySceneControlPinataChallengesClassFuncGet);

// The challenges controller (0x83DBDBE4), null when there is none (native only, unmarked: the strategies read the
// global inline).
entitySceneControlPinataChallengesInst_s* entitySceneControlPinataChallengesGetController() {
  return ChallengesController();
}

// entitySceneControlPinataChallengesWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// runtime.
int32_t entitySceneControlPinataChallengesWorkspace_Serialise(serialise::serialiseStream_s* stream, Ptr<entitySceneControlPinataChallengesRuntime_s>* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Ptr<entitySceneControlPinataChallengesRuntime_s>));
  serialise::RWPointer(stream, workspace, "runtime");
  return 1;
}
DETIP_NATIVE(sub_823AE6B0, entitySceneControlPinataChallengesWorkspace_Serialise);

// entitySceneControlPinataChallengesInst_Serialise(stream, inst): the inst (792 bytes on the guest): runtime.
int32_t entitySceneControlPinataChallengesInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesInst_s* inst) {
  constexpr uint32_t kNodeRuntime = static_cast<uint32_t>(-25531);  // 4294941765
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  serialise::RWStructure(stream, &inst->runtime, "runtime", kNodeRuntime, 1, entitySceneControlPinataChallengesRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823AE708, entitySceneControlPinataChallengesInst_Serialise);

// sub_823ACBF0(context, pinata) (name proposed: entitySceneControlPinataChallengesPinataReturnedFromParty): a pinata
// back from a party: the factory's character says line 34 about it, its juice loses property 0x200 (sent when hosting)
// and the host player is paid its value times the challenge's reward (in hundredths). Returns the payment's result, 0
// without a host (the original leaves r3 to the strategy that calls it).
uint32_t entitySceneControlPinataChallengesPinataReturnedFromParty(entitySceneControlPinataChallengesRuntime_s* context, avatar::avatarInst_s* pinata) {
  SayFactoryLine(34, pinata, OwnerOf(context), nullptr);
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(pinata->_teamData.get());
  const uint32_t flags = juice->props;
  const uint32_t cleared = flags & ~0x200u;
  if (cleared != flags) {
    juice->props = cleared;
    if (live::liveSessionInstIsHosting(0) != 0) {
      pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, cleared);
    }
  }
  const Inst* const challenges = OwnerOf(context);
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return 0;
  }
  const uint32_t value = static_cast<uint32_t>(support::supportPinataMsg_Send_CalculateValue(pinata, 0, 0));
  const float worth = static_cast<float>(value);
  const float reward = challenges->runtime.settings.reward * 0.01f * worth;
  const uint32_t amount = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(reward)));
  // The original returns what the credit leaves in r3; the credit returns nothing.
  player::playerCreditsCredit(host, amount);
  return 0;
}
DETIP_NATIVE(sub_823ACBF0, entitySceneControlPinataChallengesPinataReturnedFromParty);

// entitySceneControlPinataChallengesShowMap(context, parent): the party map scene (31) created with its callbacks
// (finished, skip challenge, get abilities), the host's requirements, the challenge's goal and its chosen destination
// (when it is of kind 2), for the ui's user; navigated to from the parent scene, or as the first scene.
void entitySceneControlPinataChallengesShowMap(entitySceneControlPinataChallengesRuntime_s* context, void* parent) {
  constexpr uint32_t kScenePartyMap = 31;
  ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  if (xui == nullptr) {
    return;
  }
  uint32_t handle = 0;
  ui::uiXuiSceneCreateInit_s params{};
  entitySceneControlPinataChallengesMapData_s data;
  data.context = context;
  data.finished = mePartyMapFinishedCallback;
  data.skip = mePartyMapSkipChallengeCallback;
  data.abilities = mePartyMapGetAbilitiesCallback;
  data.reqs = HostReqs();
  data.destination = nullptr;
  data.goal = context->settings.goal;
  const int32_t kind = context->world.currentDestination.type;
  if (kind == 2) {
    const challengeDestination_s* const destination = &context->world.currentDestination;
    data.destination = destination;
  }
  context->world.chosen = 0;
  const uint32_t parentHandle = parent != nullptr ? ui::uiXuiSceneGetHandle(parent) : 0u;
  params.data = &data;
  params.parent = parentHandle;
  params.rendersToTexture = 0;
  params.owner = reinterpret_cast<obj::objInst_s*>(OwnerOf(context));
  params.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  const uint32_t scene = ui::uiXuiSystemCreateScene(xui, kScenePartyMap, &handle, &params, 0, 0);
  if (parent != nullptr) {
    ui::uiXuiSceneNavigateToScene(parent, scene);
    return;
  }
  const uint32_t firstUser = ui::uiSystemInstGetUserIndex();
  void* const object = ui::uiXuiSystemGetObject(xui, scene);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootPointer(xui), object, firstUser & 0xFFu);
}
DETIP_NATIVE(sub_823AC470, entitySceneControlPinataChallengesShowMap);

// sub_823ADE30(crate) (name proposed: entitySceneControlPinataChallengesCrateCreated): a factory crate made on this
// machine becomes the challenges' crate. One still below the ground (under -0.5) opens the factory's trapdoor; one in
// state 2 is put on the ground, opens the trapdoor at its end (stream cycle 1) and the factory's animation is updated.
// Nothing without a challenges controller.
void entitySceneControlPinataChallengesCrateCreated(avatar::avatarInst_s* crate) {
  constexpr float kBelowGround = -0.5f;  // 0x82161118
  Inst* const challenges = ChallengesController();
  if (challenges == nullptr) {
    return;
  }
  const auto openTrapdoor = [](avatar::avatarInst_s* factory) {
    if (factory->_anim.table.get() == nullptr) {
      return;
    }
    const anim::animTableEntry_s* const entry = avatar::avatarAnimTableGetAnimTableEntry(factory, "trapdoor_open", nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(factory, factory->_anim.table, entry);
    }
  };
  challenges->runtime.crate = crate;
  if (crate->position.y < kBelowGround) {
    openTrapdoor(challenges->runtime.trapdoor);
    return;
  }
  if (entity::entityAvatarPinataCrateGetState(crate) != 2) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(crate, &pos);
  pos.y = 0.0f;
  avatar::avatarPosSet(crate, &pos);
  avatar::avatarMtxBuild(crate);
  openTrapdoor(ChallengesController()->runtime.trapdoor);
  anim::animMixer_s* const mixer = ChallengesController()->runtime.trapdoor.get()->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycle(mixer, 0, 1.0f);
  }
  avatar::avatarAnimPostAttachUpdate(ChallengesController()->runtime.trapdoor);
}
DETIP_NATIVE(sub_823ADE30, entitySceneControlPinataChallengesCrateCreated);

namespace {

// The detail of a destination (the union saved as node 19): the country for a destination of type 2. The destination
// it belongs to holds it after its type.
int32_t DetailSerialise(serialise::serialiseStream_s* stream, DestinationDetail_s* detail) {
  const auto* const destination = reinterpret_cast<const challengeDestination_s*>(reinterpret_cast<const uint8_t*>(detail) - offsetof(challengeDestination_s, detail));
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(DestinationDetail_s));
  if (destination->type == 2) {
    serialise::RWIntLeaveSuccess(stream, &detail->country, "country");
  }
  return 1;
}

}  // namespace

// challengeDestination_Serialise(stream, destination): the destination (8 bytes): type, and its detail (4 bytes): the
// country for a destination of type 2.
int32_t challengeDestination_Serialise(serialise::serialiseStream_s* stream, challengeDestination_s* destination) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(challengeDestination_s));
  RWIntLeaveSuccess(stream, &destination->type, "type");
  RWSubStructure(stream, reinterpret_cast<DestinationDetail_s*>(&destination->detail), "detail", kNodeSubStructure, 0, DetailSerialise);
  return 1;
}
DETIP_NATIVE(sub_823ADF70, challengeDestination_Serialise);

// entitySceneControlPinataChallengesSendFactoryCrate(context): the factory crate sent: the player's history records it
// (event 7, the base tag of 1). The first of its pinatas that meets the current tutorial requirement (tutorial modes 4
// and 5) gives result 3 and moves the tutorial to mode 6; else the first that meets the chosen destination's
// requirement (kind 2) gives the destination as the result and marks it met; else the result is 1. The crate is then
// sent and the factory goes to mode 5.
void entitySceneControlPinataChallengesSendFactoryCrate(entitySceneControlPinataChallengesRuntime_s* context) {
  challengeDestination_s result{};
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(1);
  player::playerHistoryAddEventEx(player::playerInstGetHistory(player::playerMainGetHost()), 7, baseTag, 1);
  const auto meets = [](const requirements::reqAnimal_Structure_s* requirement, avatar::avatarInst_s* pinata) {
    return requirements::requirementsMet(SceneGarden(pinata->scene), requirement, pinata, 0, pinata, nullptr) != 0;
  };
  const uint32_t count = entity::entityAvatarPinataCrateGetPinataCount(context->crate);
  bool found = false;
  for (uint32_t i = 0; i < count && !found; ++i) {
    avatar::avatarInst_s* const pinata = entity::entityAvatarPinataCrateGetPinata(context->crate, i);
    const int32_t mode = context->tutorial.mode;
    if (mode == 4 || mode == 5) {
      const challenge::challengeRequirementTutorial_s* const entry = CurrentTutorialRequirement(meGetChallengeReqs());
      if (entry != nullptr) {
        const auto* const requirement = static_cast<const requirements::reqAnimal_Structure_s*>(entry->asset.get());
        if (requirement != nullptr && meets(requirement, pinata)) {
          result.type = 3;
          meSetTutorialMode(OwnerOf(context), 6);
          found = true;
          continue;
        }
      }
    }
    if (context->world.currentDestination.type == 2) {
      challenge::challengeRequirementInst_s* const reqs = meGetChallengeReqs();
      const uint32_t country = static_cast<uint32_t>(context->world.currentDestination.detail);
      if (reqs->countries[country].inUse != 0) {
        const auto* const requirement = static_cast<const requirements::reqAnimal_Structure_s*>(reqs->countries[country].openAsset.get());
        if (requirement != nullptr && meets(requirement, pinata)) {
          CopyDestination(&result, &context->world.currentDestination);
          context->world.met = 1;
          found = true;
        }
      }
    }
  }
  if (!found) {
    result.type = 1;
  }
  meSendCrate(OwnerOf(context), context->crate, &result);
  meSetFactoryMode(OwnerOf(context), 5);
}
DETIP_NATIVE(sub_823AC7E8, entitySceneControlPinataChallengesSendFactoryCrate);

// entitySceneControlPinataChallengesRuntime_Serialise(stream, runtime): the runtime (632 bytes on the guest): owner,
// gotSceneBegin, lastRandomAccessory (its result dropped), trapdoor, crate, then four unnamed structures: factory
// (mode, setup, showIntroPipOnCrateCreation), world (currentDestination, latestCountryChallengeIndex), tutorial (mode,
// challengeIndex) and themeUnlock (waiting). Their ends are not checked.
int32_t entitySceneControlPinataChallengesRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataChallengesRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Runtime));
  RWPointer(stream, &runtime->owner, "owner");
  RWBool(stream, &runtime->gotSceneBegin, "gotSceneBegin");
  RWIntLeaveSuccess(stream, &runtime->lastRandomAccessory, "lastRandomAccessory");
  RWPointer(stream, &runtime->trapdoor, "trapdoor");
  RWPointer(stream, &runtime->crate, "crate");
  RWSubStructure(stream, &runtime->factory, "factory", kNodeSubStructure, 0, FactorySerialise);
  RWSubStructure(stream, &runtime->world, "world", kNodeSubStructure, 0, WorldSerialise);
  RWSubStructure(stream, &runtime->tutorial, "tutorial", kNodeSubStructure, 0, TutorialSerialise);
  RWSubStructure(stream, &runtime->themeUnlock, "themeUnlock", kNodeSubStructure, 0, ThemeUnlockSerialise);
  return 1;
}
DETIP_NATIVE(sub_823AE0D8, entitySceneControlPinataChallengesRuntime_Serialise);

namespace {

// The tutorial's script released and one of the current requirement's scripts (+32 the first, +48 the second, an 8
// byte asset id) run when it has one.
void RunTutorialRequirementScript(Inst* inst, uint32_t offset) {
  void* const script = inst->runtime.tutorial.script;
  if (script != nullptr) {
    pinatascript::pinatascriptInstRelease(TutorialScript(script));
    inst->runtime.tutorial.script = nullptr;
  }
  const challenge::challengeRequirementTutorial_s* const requirement = CurrentTutorialRequirement(meGetChallengeReqs());
  if (requirement == nullptr) {
    return;
  }
  const uint8_t* const aid = TutorialScriptAid(requirement, offset);
  uint64_t value = 0;
  std::memcpy(&value, aid, sizeof(value));
  if (value == 0 || aid == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_RunScriptEx(aid, nullptr, nullptr);
}

// An award of the host tested by name (`length` bytes of it copied into a 128 byte buffer, the rest cleared): the
// host's award whose stats aid matches the name's aid is tested.
void TestHostAward(const char* name, uint32_t length) {
  char buffer[128];
  uint8_t aid[obj::kAidSize];
  std::memcpy(buffer, name, length);
  std::memset(buffer + length, 0, 128 - length);
  asset::statsCommonGetStatsAidFromTag(buffer, aid);
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host == nullptr) {
    return;
  }
  award::awardManager_s* const awards = player::playerInstGetAwards(host);
  if (awards == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = awards->awardListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    award::awardInst_s* const award = reinterpret_cast<award::awardInst_s*>(node);
    if (std::memcmp(award->id.aid, aid, obj::kAidSize) == 0) {
      award::meTestAward(awards, host, award);
      return;
    }
  }
}

// Leaving tutorial mode 6, the challenge done: the host gets the requirement's points (through meSetPlayerPoints when
// its points are synced, else added to its pending ones), the factory says the requirement's line and stats 9180 and
// 9249 are set.
void FinishTutorialChallenge() {
  constexpr uint32_t kStatTutorial = 9180;
  constexpr uint32_t kStatTutorialDone = 9249;
  player::playerInst_s* const host = player::playerMainGetHost();
  if (host != nullptr) {
    const challenge::challengeRequirementTutorial_s* const requirement = CurrentTutorialRequirement(meGetChallengeReqs());
    const uint32_t points = requirement != nullptr ? requirement->word38 : 0u;
    if (points != 0) {
      if (player::playerInstGetPointsSynced(host) != 0) {
        player::meSetPlayerPoints(host, player::playerInstGetTotalPoints(host) + points, 0);
      } else {
        uint32_t* const pending = player::playerInstGetPendingPoints(host);
        *pending += points;
      }
    }
  }
  uint32_t params[8];
  gl::glMemClear1(params, 0, sizeof(params));
  params[3] = 1;
  params[0] = 1;
  params[1] = 1;
  params[2] = 1;
  const challenge::challengeRequirementTutorial_s* const requirement = CurrentTutorialRequirement(meGetChallengeReqs());
  const uint8_t* const pip = requirement != nullptr ? requirement->aid40 : nullptr;
  game::gameEventSendCharacter(kCharacterFactory, pip, nullptr, reinterpret_cast<game::gameEventCharacterParams_s*>(params), nullptr, nullptr, 0, static_cast<int32_t>(kNone), 0, static_cast<int32_t>(kNone), 0);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTutorial);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTutorialDone);
}

// Entering tutorial mode 1: the latest tutorial requirement opened. For result 1 every animal of the scene has its
// body's flag at +2104 cleared; for 2 the host's post office award is tested.
void OpenLatestTutorial(Inst* inst) {
  const int32_t opened = challenge::challengeRequirementInstOpenLatestTutorial(meGetChallengeReqs());
  inst->runtime.tutorial.challengeIndex = opened;
  if (opened == 1) {
    app::appScene_s* const scene = inst->base.scene;
    if (scene != nullptr) {
      ds::dsList2_s found{};
      // The original also passes the origin, an animal filter and a zero radius, which the search never reads.
      scene::scenePinataSearchGroupFindAnimalsInRange(scene, 0, 0, 0, 0, 0, &found);
      for (uint8_t* entry = found.base, *end = found.top; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
        avatar::avatarInst_s* const animal = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
        *entity::entityBodyGetNamedAsNewborn(reinterpret_cast<entity::entityBodyPinataInst_s*>(actor::ActorOf(animal)->body.get())) = 0;
      }
      ds::dsList2Destruct(&found);
    }
  } else if (opened == 2) {
    TestHostAward("aid_reqspinata_pinata_awards_shop_unlock_postoffice", 52);
  }
  inst->runtime.world.chosen = 1;
}

}  // namespace

namespace {

// meSetTutorialMode(inst, mode): the tutorial's mode left (0 opens the guide text scene, 2 and 4 run the current
// requirement's first or second script, 6 pays out the finished challenge) and the new one entered (1 opens the
// latest tutorial, 2 and 4 open the tutorial script, 6 forgets the opened one, 7 tests the builder award, closes the
// guide text and clears the guide's state). Leaving 4 or 5, or entering 4, sends the party map in a multiplayer game.
void meSetTutorialMode(Inst* inst, int32_t mode) {
  bool sendPartyMap = false;
  switch (static_cast<uint32_t>(inst->runtime.tutorial.mode)) {
    case 0:
      ui::uiSystemPinataOpenGuideTextScene();
      break;
    case 2:
      RunTutorialRequirementScript(inst, 32);
      break;
    case 4:
      RunTutorialRequirementScript(inst, 48);
      sendPartyMap = true;
      break;
    case 5:
      sendPartyMap = true;
      break;
    case 6:
      FinishTutorialChallenge();
      break;
    default:
      break;
  }
  inst->runtime.tutorial.mode = mode;
  switch (static_cast<uint32_t>(mode)) {
    case 1:
      OpenLatestTutorial(inst);
      break;
    case 2:
      meOpenTutorialScript(inst, 1);
      break;
    case 4:
      meOpenTutorialScript(inst, 0);
      sendPartyMap = true;
      break;
    case 6:
      inst->runtime.tutorial.challengeIndex = kNoIndex;
      break;
    case 7: {
      TestHostAward("aid_reqspinata_pinata_awards_shop_unlock_builder", 49);
      void* const guide = ui::uiSystemPinataGetGuideTextScene();
      if (guide != nullptr) {
        ui::uiXuiSceneClose(guide);
      }
      ResetGuideTextState();
      break;
    }
    default:
      break;
  }
  if (sendPartyMap) {
    SendOpenPartyMap();
  }
}
DETIP_NATIVE(sub_823AD890, meSetTutorialMode);

}  // namespace

// The challenges' getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataChallengesInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataChallenges, entitySceneControlPinataChallengesClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataChallenges), serialise::SerialiseFuncOf<entitySceneControlPinataChallengesInst_s, entitySceneControlPinataChallengesInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
