// entity_scenecontrol_pinata_doctor, native: the pinata doctor scene controller. Doctor Pretztail is called from the
// shop when an animal is sick, shows herself by a spawn hub, heals the animals of her heal list one after another and
// goes home when there are none left; a fail safe removes her when she gets stuck on the way.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"
#include "game/game/game_digitalobjects.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

constexpr int32_t kTagDoctor = 394;  // Doctor Pretztail: her tag, character and journal entry

// The strategy states and selector entries.
constexpr int32_t kStateGoHome = 1096;
constexpr int32_t kStateHeal = 1087;
constexpr int32_t kStateStuckA = 1215;
constexpr int32_t kStateStuckB = 1189;
constexpr uint32_t kStrategyShow = 1120;
constexpr int32_t kSelectorTrapped = 1223;

constexpr InterruptMask kInterruptsOwn = {0x1FFFFFFFu, 0x200007FFu};       // 0x820E73A0: the interrupts she takes while she is the controller's
constexpr InterruptMask kInterruptsDirected = {0x10000040u, 0x20000000u};  // 0x820E7390: the interrupts that hand her a patient
constexpr InterruptMask kInterruptsLeave = {0x10000408u, 0x20000000u};     // 0x820E7398: an interrupt of these makes her leave
constexpr float kReturnSeconds = 2.0f;    // 0x820E6F80
constexpr float kStuckSeconds = 5.0f;     // 0x820E6E90
constexpr float kGoHomeSeconds = 120.0f;  // 0x821613FC
constexpr uint32_t kCalloutHeal = 16;
constexpr uint32_t kServiceDoctor = 2;
constexpr uint32_t kHelperDoctor = 2;
constexpr uint32_t kLineBusy = 56;
constexpr uint32_t kLineSickAnimal = 57;
constexpr uint32_t kStatToldAboutSick = 9083;
constexpr uint32_t kStatDoctorCalled = 9032;
constexpr uint32_t kStatDoctorSeen = 4634;
constexpr uint32_t kMsgNeedsHealing = 452;
constexpr uint32_t kMsgNewPatient = 602;
constexpr uint32_t kMsgPatientGone = 604;
constexpr uint32_t kMsgHealed = 600;
constexpr uint32_t kMsgSick = 601;
constexpr uint32_t kMsgHealFirst = 678;
constexpr uint32_t kBodyStateAtSurgery = 59;  // the body's initial state when she is made

// The garden's doctor controller.
entitySceneControlPinataDoctorInst_s* GardenDoctor(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetDoctorController(garden);
}

// A list of animals' block as the animal it holds.
Ptr<avatar::avatarInst_s>* AvatarBlock(void* block) {
  return static_cast<Ptr<avatar::avatarInst_s>*>(block);
}

// Whether a list of animals is empty (its top at its base).
bool IsEmpty(const ds::dsList2_s& list) {
  return list.top.get() == list.base.get();
}

// Whether the doctor's body is busy with a patient (either of its two working flags).
bool IsBusy(avatar::avatarInst_s* avatar) {
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  return BodyFlag(body, kBodyWorkingA) != 0 || BodyFlag(body, kBodyWorkingB) != 0;
}

// Whether the doctor has someone to heal: a patient, or an animal in her heal list.
bool HasWork(const entitySceneControlPinataDoctorInst_s* inst) {
  return inst->emergencyHeal.get() != nullptr || !IsEmpty(inst->healList);
}

void meRemoveFromHealList(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* avatar);
void meRemoveFromSickList(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* avatar);
void meShowDoctor(entitySceneControlPinataDoctorInst_s* inst);
void meDoctorFailSafeTick(entitySceneControlPinataDoctorInst_s* inst);
void meInitDoctorSpeechbank(avatar::avatarInst_s* avatar);

// meGetSize(sizeInfo): an instance is 1488 bytes on the guest, its parameters 984.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataDoctorInst_s, entitySceneControlPinataDoctorParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823C67A0, meGetSize);

// meInstConstruct(inst, params, isSerialising): nothing (0) when the doctor's tag cannot be used. A new instance has no
// avatar, empty heal and sick lists, no patient, the patients' cut off from the params and the six names of her lines;
// every instance has its timers and its load unit reset and starts in sub state 2. 1.
int32_t meInstConstruct(entitySceneControlPinataDoctorInst_s* inst, const entitySceneControlPinataDoctorParams_s* params, int32_t isSerialising) {
  if (support::supportPinataTagIsUsable(kTagDoctor) == 0) {
    return 0;
  }
  if (isSerialising == 0) {
    inst->doctorActor = nullptr;
    ds::dsList2ConstructX(&inst->healList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 10, 0);
    ds::dsList2ConstructX(&inst->sickList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 10, 0);
    inst->hasToldPlayerHowToDirectToIllPinata = 0;
    inst->doctorDrivingToFirstPatient = 0;
    inst->emergencyHeal = nullptr;
    inst->giveUpOnPatientTime = params->giveUpOnPatientTime;
    for (uint32_t i = 0; i < 3; ++i) {
      CopyName(inst->hitPhrases[i].text, params->hitPhrases[i].text);
    }
    for (uint32_t i = 0; i < 3; ++i) {
      CopyName(inst->waterPhrases[i].text, params->waterPhrases[i].text);
    }
  }
  inst->returned = 0;
  inst->stuckCount = 0;
  inst->returnTimer = kReturnSeconds;
  inst->stuckTimer = kStuckSeconds;
  inst->goHomeTimer = kGoHomeSeconds;
  asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
  entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLeave);
  return 1;
}
DETIP_NATIVE(sub_823C6A50, meInstConstruct);

// meInstDestruct(inst): the doctor's bundles freed and her two lists destructed.
void meInstDestruct(entitySceneControlPinataDoctorInst_s* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  ds::dsList2Destruct(&inst->healList);
  ds::dsList2Destruct(&inst->sickList);
}
DETIP_NATIVE(sub_823C6BA8, meInstDestruct);

// The loading sub state: once her bundles are in she is spawned by her surgery (when she has no avatar), her journal
// entry unlocked, made the controller's own and not a resident, with her body's initial state 59; the bundles are
// let go around the switch to the spawned sub state (twice, as the original does).
void TickLoading(entitySceneControlPinataDoctorInst_s* inst) {
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) == 0) {
    return;
  }
  if (inst->doctorActor.get() == nullptr) {
    const ml::mlVec pos{kHelperSpawnX, kHelperSpawnY, kHelperSpawnZ};
    inst->doctorActor = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &pos, &kZeroRot, kTagDoctor, 0u, 0, 1.0f, 1.0f);
    support::supportPinataMsg_Send_JournalEntryUnlock(kTagDoctor);
    SetJuiceController(inst->doctorActor, &inst->base);
    support::supportPinataMsg_Send_SetResident(inst->doctorActor, 0, 1);
    BodyOf(inst->doctorActor)->_state.initialStateId = kBodyStateAtSurgery;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorSpawned);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
}

// meInstTick(inst): an interrupt of the leave set makes the doctor leave, then her interrupts are handled. The sub
// state ticks: she loads and spawns, comes when there is work (2, and 9 after the return timer), shows herself and
// heals until there is none, then goes home. Then her fail safe, the clock and the net sync.
void meInstTick(entitySceneControlPinataDoctorInst_s* inst) {
  avatar::avatarInst_s* const doctorAvatar = GardenDoctor(ControllerGarden(&inst->base))->doctorActor;
  if (doctorAvatar != nullptr) {
    if (HasInterruptOf(AnimalStrategy(doctorAvatar), kInterruptsLeave)) {
      entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorInterrupted);
    }
    entitySceneControlPinataDoctor_meHandleInterrupts(inst);
  }
  switch (inst->state) {
    case kDoctorLoading:
      TickLoading(inst);
      break;
    case kDoctorLeave:
      if (HasWork(inst)) {
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLoading);
      }
      break;
    case kDoctorShow:
      if (!HasWork(inst)) {
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorGoHome);
      }
      break;
    case kDoctorHeal: {
      entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->doctorActor);
      if (!HasWork(inst) && StrategyId(strategy) != kStateHeal) {
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorGoHome);
      }
      break;
    }
    case kDoctorGoHome:
      if (HasWork(inst)) {
        entitySceneControlPinataDoctor_meSetSubState(inst, IsBusy(inst->doctorActor) ? kDoctorHeal : kDoctorShow);
      }
      break;
    case kDoctorAway:
      if (CountDown(&inst->base, &inst->returnTimer) != 0) {
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLoading);
        inst->returned = 1;
      }
      break;
    default:
      break;
  }
  meDoctorFailSafeTick(inst);
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823C7310, meInstTick);

// meDoctorFailSafeTick(doctor): while she goes home, a doctor stuck in states 1215 or 1189 gets five tries of the
// stuck timer, each sending her home again while she is busy; then, or when she is not busy, she is removed. One that
// takes longer than the go home timer to get home is removed too, unless view 0 sees her (+432 bit 0).
void meDoctorFailSafeTick(entitySceneControlPinataDoctorInst_s* inst) {
  avatar::avatarInst_s* const avatar = inst->doctorActor;
  if (avatar == nullptr || inst->state != kDoctorGoHome) {
    return;
  }
  const int32_t state = StrategyId(AnimalStrategy(avatar));
  if (state == kStateStuckA || state == kStateStuckB) {
    if (CountDown(&inst->base, &inst->stuckTimer) != 0) {
      const int32_t count = inst->stuckCount + 1;
      inst->stuckCount = count;
      if (count <= 5 && IsBusy(inst->doctorActor)) {
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorGoHome);
      } else {
        scene::sceneAvatarRemoveInstX(avatar);
      }
    }
  }
  if (state != kStateGoHome) {
    return;
  }
  CountDown(&inst->base, &inst->goHomeTimer);
  if (inst->goHomeTimer > 0.0f) {
    return;
  }
  if ((avatar->_draw.visibilityFlags & 1u) == 0) {
    scene::sceneAvatarRemoveInstX(avatar);
  }
}
DETIP_NATIVE(sub_823C7640, meDoctorFailSafeTick);

// meRemoveFromHealList(doctor, avatar): the avatar is no longer her patient nor in her heal list; each time it lets
// go of its heal callout.
void meRemoveFromHealList(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* avatar) {
  if (inst->emergencyHeal.get() == avatar) {
    inst->emergencyHeal = nullptr;
    support::supportPinataShopUnmarkAvatarForCallout(avatar, kCalloutHeal);
  }
  RemoveFromAvatarList(&inst->healList, avatar, [avatar] { support::supportPinataShopUnmarkAvatarForCallout(avatar, kCalloutHeal); });
}
DETIP_NATIVE(sub_823C7A58, meRemoveFromHealList);

// meRemoveFromSickList(doctor, avatar): the avatar out of the sick animals she has heard of.
void meRemoveFromSickList(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* avatar) {
  RemoveFromAvatarList(&inst->sickList, avatar, [] {});
}
DETIP_NATIVE(sub_823C7B18, meRemoveFromSickList);

// meShowDoctor(doctor): the doctor is warped to an unused spawn point of the garden among the hubs her entry point
// asset allows, and that hub is marked in use by her.
void meShowDoctor(entitySceneControlPinataDoctorInst_s* inst) {
  ShowAtSpawnHub(inst->doctorActor, ControllerGarden(&inst->base), kTagDoctor);
}
DETIP_NATIVE(sub_823C7BB0, meShowDoctor);

// meInitDoctorSpeechbank(avatar): the doctor's lines (the garden doctor controller's) whose names are aids of existing
// assets go into her speech bank: the sick animal lines for state 1185 (kind 1), the healing lines for 1186 (kind 2).
void meInitDoctorSpeechbank(avatar::avatarInst_s* avatar) {
  entitySceneControlPinataDoctorInst_s* const doctor = GardenDoctor(garden::gardenMainGetGarden());
  InitHelperSpeechbank(avatar, doctor->hitPhrases, doctor->waterPhrases);
}
DETIP_NATIVE(sub_823C7E90, meInitDoctorSpeechbank);

// A sick animal she has heard of: on her sick list unless she is to heal it already; the first time (and while she
// was never called) the player is told, she is sent from the shop and the animal is marked for her.
void HearOfSickAnimal(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* animal) {
  if (CanBecomeResident(animal)) {
    return;
  }
  bool waiting = false;
  for (uint8_t* entry = inst->healList.base; entry < inst->healList.top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (AvatarBlock(entry)->get() == animal) {
      waiting = true;
      break;
    }
  }
  if (!waiting) {
    *AvatarBlock(List2AddBlock(&inst->sickList)) = animal;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatToldAboutSick, TutorialOrLocalPlayer()) != 0) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctorCalled, TutorialOrLocalPlayer()) != 0) {
    return;
  }
  game::gameEventSendCharacterFromTable(kTagDoctor, kLineSickAnimal, animal, nullptr, nullptr, 0);
  inst->doctorDrivingToFirstPatient = 1;
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatToldAboutSick, 1);
  support::supportPinataMsg_Send_ActorMarkedForHeal(animal);
  support::supportPinataMsg_Send_SendHelperFromShopToGarden(kHelperDoctor, LocalSessionKey());
  support::supportPinataMsg_Send_JournalEntryUnlock(kTagDoctor);
  support::supportPinataShopMarkAvatarForCallout(animal, kCalloutHeal);
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatDoctorSeen, 1);
}

// The doctor out of the garden: the garden's doctor controller forgets its sick animal news; then she goes (leaving 2
// stays, going home becomes leaving, else away).
void DoctorRemoved(entitySceneControlPinataDoctorInst_s* inst, avatar::avatarInst_s* doctor) {
  GardenDoctor(AvatarSceneGarden(doctor))->doctorDrivingToFirstPatient = 0;
  const int32_t sub = inst->state;
  if (sub == kDoctorLeave) {
    return;
  }
  entitySceneControlPinataDoctor_meSetSubState(inst, sub == kDoctorGoHome ? kDoctorLeave : kDoctorAway);
}

// entitySceneControlPinataDoctor_meInstMessage(inst, msg): 128 a user's call cancelled (its key, when it was hers),
// 160 an avatar gone (the doctor herself, or one of her lists' animals), 163 the scene begins (she is the garden's
// doctor and leaves), 173 the doctor's service freed, 253 she arrived (her lines and abilities; a spawned doctor hides
// and shows), 316, 317 and 600 an animal off her lists, 601 a sick animal, 678 an animal to heal first, 681 a call
// from the shop (while she is away with work to do she loads, for the caller's key). Then the scene controller's own
// handler.
void entitySceneControlPinataDoctor_meInstMessage(entitySceneControlPinataDoctorInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgCallCancelled: {
      const auto* cancelled = AsMsg<entityScenePinataHelperMsgCallCancelled_s>(msg);
      if (cancelled->key == inst->user && cancelled->stays == 0) {
        inst->user = 0xFE;
      }
      break;
    }
    case kHelperMsgAvatarRemoved: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->doctorActor.get() == avatar) {
        DoctorRemoved(inst, avatar);
        break;
      }
      meRemoveFromHealList(inst, avatar);
      meRemoveFromSickList(inst, avatar);
      break;
    }
    case kHelperMsgSceneBegin:
      *garden::gardenMainGetDoctorController(ControllerGarden(&inst->base)) = inst;
      entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLeave);
      break;
    case kHelperMsgServiceToggle:
      support::supportPinataServiceSetServiceInUse(0, kServiceDoctor, 0xFFFFFFFEu);
      break;
    case kHelperMsgArrived: {
      static constexpr struct {
        uint32_t ability;
        uint32_t enabled;
      } kAbilities[] = {{3, 1}, {4, 0}, {17, 1}, {19, 0}, {2, 1}, {1, 1}};
      avatar::avatarInst_s* const doctor = inst->doctorActor;
      meInitDoctorSpeechbank(doctor);
      for (const auto& ability : kAbilities) {
        support::supportPinataMsg_Send_AbilityModify(doctor, ability.ability, ability.enabled);
      }
      if (inst->state == kDoctorSpawned) {
        AddTransitionGoal(MindOf(inst->doctorActor), "supportPinataActorStateTransition_Hidden");
        entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorShow);
      }
      break;
    }
    case kHelperMsgAvatarGone:
    case kHelperMsgAvatarGoneToo:
    case kMsgHealed: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      meRemoveFromHealList(inst, avatar);
      meRemoveFromSickList(inst, avatar);
      break;
    }
    case kMsgSick:
      HearOfSickAnimal(inst, AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgHealFirst:
      *AvatarBlock(ds::dsList2InsertAt(&inst->healList, 0)) = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      meRemoveFromSickList(inst, AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar);
      break;
    case kHelperMsgShopCall: {
      auto* const call = AsMsg<entityScenePinataHelperMsgShopCall_s>(msg);
      if (call->service != static_cast<int32_t>(kServiceDoctor) || inst->state != kDoctorLeave) {
        break;
      }
      if (inst->emergencyHeal.get() == nullptr && IsEmpty(inst->healList)) {
        break;
      }
      entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLoading);
      inst->user = call->key;
      if (inst->state == kDoctorLoading) {
        call->coming = 1;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823C6BE8, entitySceneControlPinataDoctor_meInstMessage);

}  // namespace

// entitySceneControlPinataDigitalObjectsRequestRetrieve(): the digital objects flagged to be retrieved (the running
// word at 0x83A58970, which the digital objects controller reads as a check pending).
void entitySceneControlPinataDigitalObjectsRequestRetrieve() {
  *game::gameDigitalObjectsGetRunning() = 1;
}
DETIP_NATIVE(sub_823C6790, entitySceneControlPinataDigitalObjectsRequestRetrieve);

// entitySceneControlPinataDoctorClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataDoctorClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataDoctor_meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823C67B8, entitySceneControlPinataDoctorClassFuncGet);

// entitySceneControlPinataDoctorGetNextAnimalToHeal(garden, wasCurrent): the doctor's current patient (taken, and
// *wasCurrent = 1), else the first of her heal list (taken out, *wasCurrent = 0); null when there is none.
avatar::avatarInst_s* entitySceneControlPinataDoctorGetNextAnimalToHeal(garden::gardenMain_s* garden, uint32_t* wasCurrent) {
  entitySceneControlPinataDoctorInst_s* const doctor = GardenDoctor(garden);
  avatar::avatarInst_s* const current = doctor->emergencyHeal;
  if (current != nullptr) {
    doctor->emergencyHeal = nullptr;
    *wasCurrent = 1;
    return current;
  }
  if (IsEmpty(doctor->healList)) {
    return nullptr;
  }
  uint8_t* const first = doctor->healList.base;
  avatar::avatarInst_s* const animal = *AvatarBlock(first);
  ds::dsList2RemoveBlock(&doctor->healList, first);
  *wasCurrent = 0;
  return animal;
}
DETIP_NATIVE(sub_823C6840, entitySceneControlPinataDoctorGetNextAnimalToHeal);

// entitySceneControlDoctorAddToHeadOfHealList(avatar, current): the avatar becomes the patient of the doctor of its
// scene's garden, or is put first in her heal list.
void entitySceneControlDoctorAddToHeadOfHealList(avatar::avatarInst_s* avatar, uint32_t current) {
  entitySceneControlPinataDoctorInst_s* const doctor = GardenDoctor(AvatarSceneGarden(avatar));
  if (current != 0) {
    doctor->emergencyHeal = avatar;
    return;
  }
  *AvatarBlock(ds::dsList2InsertAt(&doctor->healList, 0)) = avatar;
}
DETIP_NATIVE(sub_823C68C8, entitySceneControlDoctorAddToHeadOfHealList);

// entitySceneControlDoctorRemoveFromHealList(avatar): the avatar out of the garden's doctor's heal list; a doctor
// avatar in state 1087 is also told (message 604 with the avatar) through its class's message handler. The original
// tests the controller slot's address against 0, which it never is.
void entitySceneControlDoctorRemoveFromHealList(avatar::avatarInst_s* avatar) {
  entitySceneControlPinataDoctorInst_s* const doctor = GardenDoctor(AvatarSceneGarden(avatar));
  if (doctor == nullptr) {
    return;
  }
  meRemoveFromHealList(doctor, avatar);
  avatar::avatarInst_s* const doctorAvatar = doctor->doctorActor;
  if (doctorAvatar == nullptr || StrategyId(AnimalStrategy(doctorAvatar)) != kStateHeal) {
    return;
  }
  entityScenePinataHelperMsgAvatar_s msg{};
  obj::objMsgInit(&msg.header, kMsgPatientGone);
  msg.avatar = avatar;
  SendMsg(&doctorAvatar->objectInstance, &msg.header);
}
DETIP_NATIVE(sub_823C6930, entitySceneControlDoctorRemoveFromHealList);

// entitySceneControlDoctorTrappedHandler(garden): a trapped doctor avatar goes to sub state 8 (1), unless she is there
// already, or in states 1185 and 1186 outside sub state 5 (0).
int32_t entitySceneControlDoctorTrappedHandler(garden::gardenMain_s* garden) {
  entitySceneControlPinataDoctorInst_s* const doctor = GardenDoctor(garden);
  avatar::avatarInst_s* const avatar = doctor->doctorActor;
  if (avatar == nullptr || BodyFlag(BodyOf(avatar), kBodyTrapped) == 0) {
    return 0;
  }
  const int32_t subState = doctor->state;
  if (subState == kDoctorTrapped) {
    return 0;
  }
  const int32_t state = StrategyId(AnimalStrategy(avatar));
  if (state >= 1185 && state <= 1186 && subState != kDoctorGoHome) {
    return 0;
  }
  entitySceneControlPinataDoctor_meSetSubState(doctor, kDoctorTrapped);
  return 1;
}
DETIP_NATIVE(sub_823C69D0, entitySceneControlDoctorTrappedHandler);

// entitySceneControlPinataDoctor_meSetSubState(doctor, subState): sub state 4 (heal) only while she is busy with a
// patient. Then the sub state is set and entered: 1 loads her bundles, 2 lets her avatar go, 3 shows her by a spawn
// hub, 4 sends her to heal (saying her busy line once when sick animals wait and the user is local), 5 sends her home
// (or trapped) and lets the waiting animals' callouts go, 6 and 8 put her interrupted patient back first in line (8
// traps her too), 9 sends her away for two seconds.
void entitySceneControlPinataDoctor_meSetSubState(entitySceneControlPinataDoctorInst_s* inst, int32_t subState) {
  avatar::avatarInst_s* const avatar = inst->doctorActor;
  entityStrategyPinataAnimalInst_s* const strategy = avatar != nullptr ? AnimalStrategy(avatar) : nullptr;
  if (subState == kDoctorHeal) {
    // Retail quirk: the busy test reads the avatar's body without a null test.
    if (!IsBusy(avatar)) {
      return;
    }
  }
  inst->state = subState;
  switch (subState) {
    case kDoctorLoading:
      LoadHelperBundles(kTagDoctor, &inst->bundles.unit, 1);
      inst->returned = 0;
      break;
    case kDoctorLeave:
      if (avatar != nullptr) {
        entitySceneControlPinataDoctor_meHandleInterrupts(inst);
        avatar::avatarInst_s* const current = inst->doctorActor;
        if (current != nullptr) {
          RemoveAvatar(current);
          inst->doctorActor = nullptr;
        }
      }
      inst->stuckCount = 0;
      break;
    case kDoctorShow: {
      // Retail quirk: the avatar is read without a null test.
      entityStrategyPinataAnimalInst_s* const showStrategy = AnimalStrategy(avatar);
      entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
      entity::entityStrategyPinataAnimalSetApproachGardenMode(showStrategy, 3);
      meShowDoctor(inst);
      PinataBodyOf(inst->doctorActor)->urgency = kReturnSeconds;
      AsActorStrategy(strategy)->initialStrategyId = kStrategyShow;
      break;
    }
    case kDoctorHeal: {
      if (inst->hasToldPlayerHowToDirectToIllPinata == 0 && !IsEmpty(inst->sickList) && live::liveSessionInstIsUserLocal(0, inst->user) != 0) {
        game::gameEventSendCharacterFromTable(kTagDoctor, kLineBusy, nullptr, nullptr, nullptr, 1);
        inst->hasToldPlayerHowToDirectToIllPinata = 1;
      }
      const bool hasPatient = inst->emergencyHeal.get() != nullptr;
      SelectorTryToDo(strategy, kStateHeal);
      if (hasPatient) {
        *entity::entityStrategyPinataAnimalHealIsCurrent(strategy) = 1;
      }
      break;
    }
    case kDoctorGoHome: {
      const int32_t state = StrategyId(strategy);
      garden::gardenMain_s* const garden = AvatarSceneGarden(avatar);
      if (state != kStateGoHome) {
        BodyFlag(BodyOf(avatar), kBodyGoingHome) = 1;
        if (SelectorTryToDo(AnimalStrategy(inst->doctorActor), kStateGoHome) == 0 && entitySceneControlDoctorTrappedHandler(garden) == 0) {
          SelectorTryToDo(AnimalStrategy(inst->doctorActor), kStateStuckA);
        }
      }
      app::appScene_s* const scene = inst->base.scene;
      if (scene != nullptr) {
        garden::gardenMain_s* const sceneGarden = SceneGarden(scene);
        uint32_t wasCurrent = 0;
        for (avatar::avatarInst_s* waiting = entitySceneControlPinataDoctorGetNextAnimalToHeal(sceneGarden, &wasCurrent); waiting != nullptr; waiting = entitySceneControlPinataDoctorGetNextAnimalToHeal(sceneGarden, &wasCurrent)) {
          support::supportPinataShopUnmarkAvatarForCallout(waiting, kCalloutHeal);
        }
      }
      inst->stuckTimer = kStuckSeconds;
      inst->goHomeTimer = kGoHomeSeconds;
      break;
    }
    case kDoctorInterrupted:
    case kDoctorTrapped: {
      avatar::avatarInst_s* const interrupted = entity::entityStrategyPinataAnimalGetNowTarget(strategy);
      if (interrupted != nullptr) {
        entitySceneControlDoctorAddToHeadOfHealList(interrupted, *entity::entityStrategyPinataAnimalHealIsCurrent(strategy));
        entity::entityStrategyPinataAnimalSetNowTarget(strategy, nullptr);
      }
      if (subState == kDoctorTrapped) {
        SelectorTryToDo(strategy, kSelectorTrapped);
      }
      break;
    }
    case kDoctorAway:
      inst->doctorActor = nullptr;
      inst->returnTimer = kReturnSeconds;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823C7730, entitySceneControlPinataDoctor_meSetSubState);

// entitySceneControlPinataDoctor_meHandleInterrupts(doctor): while she is the controller's, her strategy takes the
// controller's interrupts. Else an interrupt that hands her a patient is accepted: the old patient leaves her lists,
// the directed animal becomes the patient, and when it still needs healing (its answer to message 452 above 0) and
// may be called out, a doctor going home marks it and turns back (to heal when busy, else to show herself), any other
// doctor is told of it (message 602); one that needs no healing is let go. A trapped doctor goes to heal.
void entitySceneControlPinataDoctor_meHandleInterrupts(entitySceneControlPinataDoctorInst_s* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->doctorActor);
  if (IsController(strategy, &inst->base)) {
    HandleInterrupts(strategy, kInterruptsOwn);
    return;
  }
  if (HandleInterrupts(strategy, kInterruptsDirected) == 0) {
    return;
  }
  entity::entityStrategyPinataAnimalDirectedAccept(strategy);
  if (inst->emergencyHeal.get() != nullptr) {
    meRemoveFromHealList(inst, inst->emergencyHeal);
  }
  avatar::avatarInst_s* const patient = entity::entityStrategyPinataAnimalGetDirectedCurrentType(strategy) != 0 ? entity::entityStrategyPinataAnimalGetDirectedCurrentTarget(strategy) : nullptr;
  inst->emergencyHeal = patient;
  if (patient != nullptr) {
    entitySceneControlPinataDoctorMsgNeedsHealing_s query{};
    obj::objMsgInit(&query.header, kMsgNeedsHealing);
    SendMsg(&patient->objectInstance, &query.header);
    if (query.amount > 0.0f && support::supportPinataShopCanItemReallyBeMarkedForCallout(inst->emergencyHeal, 2) != 0) {
      avatar::avatarInst_s* const doctorAvatar = inst->doctorActor;
      if (StrategyId(AnimalStrategy(doctorAvatar)) == kStateGoHome) {
        support::supportPinataShopMarkAvatarForCallout(inst->emergencyHeal, kCalloutHeal);
        const bool busy = BodyFlag(BodyOf(inst->doctorActor), kBodyWorkingA) != 0;
        entitySceneControlPinataDoctor_meSetSubState(inst, busy ? kDoctorHeal : kDoctorShow);
      } else {
        entityScenePinataHelperMsgAvatar_s msg{};
        obj::objMsgInit(&msg.header, kMsgNewPatient);
        msg.avatar = inst->emergencyHeal;
        SendMsg(&doctorAvatar->objectInstance, &msg.header);
      }
    } else {
      inst->emergencyHeal = nullptr;
    }
  }
  if (inst->state == kDoctorTrapped) {
    entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorHeal);
  }
}
DETIP_NATIVE(sub_823C7D08, entitySceneControlPinataDoctor_meHandleInterrupts);

// entitySceneControlPinataDoctorInst_Serialise(stream, inst): the instance (1488 bytes on the guest): the sub state
// (dropped), the doctor actor, the heal and sick lists (an actor each), the emergency patient, the two flags and the
// give up time, her hit and water phrases (as a loop). A doctor read back while loading (sub state 1) starts loading
// again. 1.
int32_t entitySceneControlPinataDoctorInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDoctorInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDoctorInst_s));
  RWIntLeaveSuccess(stream, &inst->state, "state");
  RWPointer(stream, &inst->doctorActor, "doctorActor");
  for (ds::dsList2_s* list : {&inst->healList, &inst->sickList}) {
    const char* const name = list == &inst->healList ? "healList" : "sickList";
    for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), name); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, list, entry)) {
      RWPointer(stream, AvatarBlock(entry), "actorPtr");
    }
  }
  RWPointer(stream, &inst->emergencyHeal, "emergencyHeal");
  RWBool(stream, &inst->hasToldPlayerHowToDirectToIllPinata, "hasToldPlayerHowToDirectToIllPinata");
  RWBool(stream, &inst->doctorDrivingToFirstPatient, "doctorDrivingToFirstPatient");
  RWFloat(stream, &inst->giveUpOnPatientTime, "giveUpOnPatientTime");
  stream->isSerialisingLoop = 1;
  SerialisePhrases(stream, inst->hitPhrases, "hitPhrases");
  stream->isSerialisingLoop = 1;
  SerialisePhrases(stream, inst->waterPhrases, "waterPhrases");
  stream->isSerialisingLoop = 0;
  if (stream->streamType == kStreamRead && inst->state == kDoctorLoading) {
    entitySceneControlPinataDoctor_meSetSubState(inst, kDoctorLoading);
  }
  return 1;
}
DETIP_NATIVE(sub_823C7FE8, entitySceneControlPinataDoctorInst_Serialise);

// entitySceneControlPinataDoctorWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// doctorControllerInst.
int32_t entitySceneControlPinataDoctorWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDoctorWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDoctorWorkspace_s));
  RWPointer(stream, &workspace->doctorControllerInst, "doctorControllerInst");
  return 1;
}
DETIP_NATIVE(sub_823C84E8, entitySceneControlPinataDoctorWorkspace_Serialise);

// The doctor's getter handed to the class table and her serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataDoctorInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataDoctor, entitySceneControlPinataDoctorClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataDoctor), serialise::SerialiseFuncOf<entitySceneControlPinataDoctorInst_s, entitySceneControlPinataDoctorInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity::scenecontrol {

namespace {

entitySceneControlPinataDoctorInst_s* DoctorOf(scene::sceneControlObjInst_s* doctor) {
  return reinterpret_cast<entitySceneControlPinataDoctorInst_s*>(doctor);
}

}  // namespace

avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(const entitySceneControlPinataDoctorInst_s* inst) {  // +0xA4
  return inst->doctorActor;
}

avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(scene::sceneControlObjInst_s* doctor) {
  return DoctorOf(doctor)->doctorActor;
}

avatar::avatarInst_s* entitySceneControlPinataDoctorGetPatient(scene::sceneControlObjInst_s* doctor) {  // +0xD0
  return DoctorOf(doctor)->emergencyHeal;
}

int32_t entitySceneControlPinataDoctorGetQueueIsEmpty(scene::sceneControlObjInst_s* doctor) {  // +0xAC equal to +0xA8
  const ds::dsList2_s& heal = DoctorOf(doctor)->healList;
  return heal.top == heal.base ? 1 : 0;
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

avatar::avatarInst_s* entitySceneControlPinataDoctorGetHelper(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor) {
  return doctor->doctorActor;
}

ds::dsList2_s* entitySceneControlPinataDoctorGetPatientList(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor) {
  return &doctor->healList;
}

// The guest reads the patient's word; its callers only test it against 0.
uint32_t entitySceneControlPinataDoctorGetPatient(scenecontrol::entitySceneControlPinataDoctorInst_s* doctor) {
  return doctor->emergencyHeal != nullptr ? 1u : 0u;
}

}  // namespace detip::native::entity
