// entity_scenecontrol_pinata_seedos, native: the pinata Seedos scene controller. Seedos lives outside the garden: the
// controller loads his bundles and makes him when his time comes, keeps him in his own strategies while he visits,
// counts his talks, taps and hits (the seeds he drops for them), and sends him home again.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/generator/generator.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/stats/stats.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

using SeedosInst = entitySceneControlPinataSeedosInst_s;

constexpr int32_t kHelperSeedos = 387;
constexpr uint32_t kStatSeedosSeen = 9081;  // the player has met Seedos

// The strategies of Seedos.
constexpr uint32_t kStrategyDefault = 1141;
constexpr uint32_t kStrategyGoHome = 1096;
constexpr uint32_t kStrategyWander = 1204;  // the random pick: this or the next
constexpr uint32_t kStrategyFlee = 1206;
constexpr uint32_t kStrategyThrowWeeds = 1207;
constexpr uint32_t kStrategyWatered = 1208;
constexpr uint32_t kStrategyComeOut = 1120;
constexpr uint32_t kSelectorTrapped = 1223;
constexpr uint32_t kStateTalk = 1201;
constexpr uint32_t kStateHit = 1185;
constexpr uint32_t kBodyStateWalkOut = 59;

constexpr uint32_t kMemoryStung = 8;
constexpr int32_t kHitTypeTap = 9;

// The pinata body's flag bytes Seedos' controller reads (their guest offsets less 0x410).
constexpr uint32_t kFlagResident = 13;     // +1053
constexpr uint32_t kFlagTrapped = 54;      // +1094
constexpr uint32_t kFlagTrappedOut1 = 58;  // +1098
constexpr uint32_t kFlagTrappedOut2 = 71;  // +1111
constexpr uint32_t kFlagTrappedOut3 = 87;  // +1127
constexpr uint32_t kFlagNearHome = 99;     // +1139 outside the garden, near his home
constexpr uint32_t kFlagInGarden = 100;    // +1140

// A zero rotation (0x8211A2EC).
constexpr ml::mlRot_s kZeroRot{};

// A path object one avoids, laid out as scene::scenePathObjectAvoidUnit_s (scene_region_types.h, which clashes with
// actor_pending.h in one translation unit): the path object, its hot spot nodes (none) and the distance kept.
struct SeedosAvoidUnit {
  Ptr<scene::scenePathObject_s> pathObject;
  Ptr<void> hotSpotNodeList;
  float distance;
};

// A message whose avatar sits at +16 (527: an animal stung by Seedos' weed).
struct SeedosMsgStung {
  obj::objMsg_s header;
  uint32_t unknown_04[3];
  Ptr<avatar::avatarInst_s> weed;
};

SeedosInst* SeedosOf(const garden::gardenMain_s* garden) {
  return reinterpret_cast<SeedosInst*>(garden::gardenMainGetSeedosController(garden));
}

entityStrategyPinataAnimalInst_s* StrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

pinataactor::pinataactorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
}

uint32_t SelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, uint32_t id) {
  return static_cast<uint32_t>(entity::entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(id), &strategy->_selector));
}

// Whether this box owns the controller.
bool IsLocalController(const SeedosInst* controller) {
  const obj::gameIdComplete_s& id = controller->base.objInstance._id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

// The strategy Seedos picks inside the garden: away (1206) once his banked weeds reach the banked trigger, throwing
// weeds (1207) while he has weeds to throw, 1208 while he waits for his first talk, else one of two by the enter
// garden chance.
uint32_t InsideGardenStrategy(const SeedosInst* seedos) {
  if (!(seedos->runtime.weedsBanked < seedos->bankedTrigger)) {
    return kStrategyFlee;
  }
  if (seedos->runtime.weedsToThrow > 0) {
    return kStrategyThrowWeeds;
  }
  if (seedos->runtime.waitingForFirstTalk != 0) {
    return kStrategyWatered;
  }
  const float chance = seedos->enterGardenChance;
  return kStrategyWander + (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance) == 0 ? 1u : 0u);
}

// A memory node taken out of the mind's memory list and freed.
void FreeMemory(actor::actorMindPinataMemory_s* memory) {
  UnlinkNode(&memory->_memory.link);
  gl::glMemFree(memory);
}

// meGetSize(sizeInfo): an instance and its parameters (5184 and 4672 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataSeedosInst_s, entitySceneControlPinataSeedosParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823FDD58, meGetSize);

// meInstDestruct(inst): the bundles freed.
void meInstDestruct(SeedosInst* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
}
DETIP_NATIVE(sub_823FDFC0, meInstDestruct);

}  // namespace

// entitySceneControlPinataSeedosInstRuntime_Serialise(stream, runtime): the runtime (64 bytes on the guest):
// wantedActivate, leaveHouseTime, desiredOutsideGardenStrategy, waitingForFirstTalk, waitingForSecondTalk,
// waitingForFirstHit, timesTapped, timesHit, timesTalked, weedsToThrow, weedsBanked, weedsInterrupted, lastHitType,
// beenWatered, wateredBonusTimer, isGoingHome.
int32_t entitySceneControlPinataSeedosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosInstRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataSeedosInstRuntime_s));
  RWBool(stream, &runtime->wantedActivate, "wantedActivate");
  RWFloat(stream, &runtime->leaveHouseTime, "leaveHouseTime");
  RWIntLeaveSuccess(stream, &runtime->desiredOutsideGardenStrategy, "desiredOutsideGardenStrategy");
  RWBool(stream, &runtime->waitingForFirstTalk, "waitingForFirstTalk");
  RWBool(stream, &runtime->waitingForSecondTalk, "waitingForSecondTalk");
  RWBool(stream, &runtime->waitingForFirstHit, "waitingForFirstHit");
  RWInt(stream, &runtime->timesTapped, "timesTapped");
  RWInt(stream, &runtime->timesHit, "timesHit");
  RWInt(stream, &runtime->timesTalked, "timesTalked");
  RWInt(stream, &runtime->weedsToThrow, "weedsToThrow");
  RWInt(stream, &runtime->weedsBanked, "weedsBanked");
  RWBool(stream, &runtime->weedsInterrupted, "weedsInterrupted");
  RWIntLeaveSuccess(stream, &runtime->lastHitType, "lastHitType");
  RWBool(stream, &runtime->beenWatered, "beenWatered");
  RWFloat(stream, &runtime->wateredBonusTimer, "wateredBonusTimer");
  RWBool(stream, &runtime->isGoingHome, "isGoingHome");
  return 1;
}
DETIP_NATIVE(sub_823FF8E8, entitySceneControlPinataSeedosInstRuntime_Serialise);

// entitySceneControlPinataSeedosWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// seedosControllerInst.
int32_t entitySceneControlPinataSeedosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataSeedosWorkspace_s));
  serialise::RWPointer(stream, &workspace->seedosControllerInst, "seedosControllerInst");
  return 1;
}
DETIP_NATIVE(sub_82400778, entitySceneControlPinataSeedosWorkspace_Serialise);

namespace {

// entitySceneControlPinataSeedos_meSetSubState(inst, state): on the owning box the sub state is kept: 0 loads Seedos'
// bundles (his stats tag's asset), 1 removes his avatar.
void meSetSubState(SeedosInst* inst, int32_t state) {
  if (!IsLocalController(inst)) {
    return;
  }
  inst->subState = state;
  if (state == 0) {
    char tag[128];
    uint8_t aid[obj::kAidSize];
    stats::statsCommonGetStatsAidFromTag(kHelperSeedos, tag);
    asset::statsCommonGetStatsAidFromTag(tag, aid);
    asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
    asset::assetDbPackageManagerLoadBundlesX(aid, &inst->bundles.unit, 0, 1);
    return;
  }
  if (state != 1) {
    return;
  }
  avatar::avatarInst_s* const avatar = inst->seedosActor;
  if (avatar == nullptr) {
    return;
  }
  scene::sceneAvatarRemoveInstX(avatar);
  inst->seedosActor = nullptr;
}
DETIP_NATIVE(sub_823FF830, meSetSubState);

}  // namespace

// entitySceneControlPinataSeedosGetInsideGardenStrategy(garden): the strategy for Seedos inside the garden.
uint32_t entitySceneControlPinataSeedosGetInsideGardenStrategy(const garden::gardenMain_s* garden) {
  return InsideGardenStrategy(SeedosOf(garden));
}
DETIP_NATIVE(sub_823FE938, entitySceneControlPinataSeedosGetInsideGardenStrategy);

namespace {

// entitySceneControlPinataSeedos_meRememberBeingStungByWeed(avatar, weed): an animal's memory of the weed (type 8) is
// replaced by a fresh one: the old memory freed, a new experience of 3 hours added.
void meRememberBeingStungByWeed(avatar::avatarInst_s* avatar, avatar::avatarInst_s* weed) {
  constexpr float kStungHours = 3.0f;  // 0x8212B3DC
  for (actor::actorMindPinataMemory_s* memory = support::supportPinataMemoryGetFirstMemory(actor::ActorOf(avatar)->mind, kMemoryStung); memory != nullptr; memory = support::supportPinataMemoryGetNextMemory(memory, kMemoryStung)) {
    if (memory->avatar.get() == weed) {
      FreeMemory(memory);
      break;
    }
  }
  support::supportPinataMemoryAddExperienceEx(avatar, kStungHours, kMemoryStung, weed, 0, 0, 10, 1);
}
DETIP_NATIVE(sub_823FE388, meRememberBeingStungByWeed);

// entitySceneControlPinataSeedos_meUpdateSeedosAbilities(avatar): on the host, Seedos may fly (ability 19) only while
// he is near his home outside the strategies that keep him down and while he has not been hit; a change is made here,
// sent and shown (message 661).
void meUpdateSeedosAbilities(avatar::avatarInst_s* avatar) {
  constexpr uint32_t kAbilityFly = 19;
  constexpr uint32_t kMsgAbilities = 661;
  if (IsClient()) {
    return;
  }
  const int32_t strategy = static_cast<int32_t>(actor::ActorOf(avatar)->strategy->strategyId);
  const int32_t timesHit = SeedosOf(SceneGarden(avatar->scene))->runtime.timesHit;
  const uint32_t can = static_cast<uint32_t>(support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityFly, 0, player::playerMainGetHost()));
  const bool grounded = strategy == 1209 || strategy == 1096 || strategy == 1201 || strategy == 1207 || strategy == 1185;
  const uint32_t fly = BodyOf(avatar)->flags[kFlagNearHome] != 0 && !grounded && timesHit == 0 ? 1u : 0u;
  if (fly == can) {
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityFly, fly);
  action::actionNetSyncSendAbility(avatar, kAbilityFly, fly);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgAbilities);
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_823FF248, meUpdateSeedosAbilities);

}  // namespace

// entitySceneControlPinataSeedos_meWarpSeedosToSpawnPoint(avatar) (sub_823FED30, called from outside the class):
// Seedos warps to an unused spawn point of the hubs his entry point allows and is home.
void entitySceneControlPinataSeedos_meWarpSeedosToSpawnPoint(avatar::avatarInst_s* avatar) {
  garden::gardenMain_s* const garden = SceneGarden(avatar->scene);
  uint8_t entryPoint[obj::kAidSize];
  int32_t hub = 0;
  // Retail quirk: the position is whatever the frame held when the entry point does not open; natively it is zero.
  ml::mlVec pos{};
  uint8_t hubs[256];
  garden::meFindEntryPointAsset(entryPoint, kHelperSeedos);
  if (AllowedSpawnHubs(entryPoint, hubs)) {
    garden::gardenWayPointsGetUnusedSpawnPoint(garden, hubs, &pos, &hub, 1, kHelperSeedos, 0);
  }
  support::supportPinataActorPosWarp(avatar, &pos);
  entitySceneControlPinataSeedosHasGotHome(avatar);
}
DETIP_NATIVE(sub_823FED30, entitySceneControlPinataSeedos_meWarpSeedosToSpawnPoint);

namespace {

// entitySceneControlPinataSeedos_meForceSeedosBackIntoValidStrategy(avatar): Seedos, when no controller holds him,
// is made to try the strategy of where he is: inside the garden or near home (home once he was hit, 1208 while he
// waits for his first talk, throwing weeds or wandering), else the default. The try's result.
uint32_t meForceSeedosBackIntoValidStrategy(avatar::avatarInst_s* avatar) {
  pinataactor::pinataactorBodyInst_s* const body = BodyOf(avatar);
  entityStrategyPinataAnimalInst_s* const strategy = StrategyOf(avatar);
  const uint32_t where = body->flags[kFlagNearHome] != 0 ? 3u : (body->flags[kFlagInGarden] != 0 ? 2u : 1u);
  const SeedosInst* const seedos = SeedosOf(JuiceGarden(avatar));
  if (strategy->_controller != nullptr) {
    return 1;
  }
  uint32_t pick = kStrategyDefault;
  if (where == 2) {
    pick = InsideGardenStrategy(seedos);
  } else if (where == 3) {
    if (seedos->runtime.timesHit != 0) {
      pick = kStrategyGoHome;
    } else if (seedos->runtime.waitingForFirstTalk != 0) {
      pick = kStrategyWatered;
    } else if (seedos->runtime.weedsToThrow > 0) {
      pick = kStrategyThrowWeeds;
    } else {
      pick = kStrategyWander;
    }
  }
  return SelectorTryToDo(strategy, pick);
}
DETIP_NATIVE(sub_823FF6F0, meForceSeedosBackIntoValidStrategy);
}  // namespace

// entitySceneControlPinataSeedosHasGotHome(avatar): Seedos is home. His next visit is set (leaveHouseTime, a time of
// day: 10:00 while he still waits for his first talk, else a random time between his stay home minimum and maximum
// plus his damage home time per hit, wrapped into one day), his visit state reset, and the owning box removes his
// avatar (sub state 1).
void entitySceneControlPinataSeedosHasGotHome(avatar::avatarInst_s* avatar) {
  const float kPerHour = std::bit_cast<float>(0x3D2AAAABu);        // 0x821612BC: 1 / 24
  garden::gardenMain_s* const garden = JuiceGarden(avatar);
  SeedosInst* const seedos = SeedosOf(garden);
  if (seedos == nullptr || seedos->seedosActor.get() != avatar) {
    return;
  }
  entitySceneControlPinataSeedosInstRuntime_s& runtime = seedos->runtime;
  if (runtime.waitingForFirstTalk != 0) {
    const float kWateredReturn = std::bit_cast<float>(0x3ED55555u);  // 0x82161D60: 10:00 as a share of the day
    runtime.leaveHouseTime = kWateredReturn;
  } else {
    const pinata::pinataClockState_s* const clock = garden::gardenMainGetClockState(garden);
    const uint32_t seed = NextRandomSeed();
    const float earliest = seedos->stayHomeTimeMin;
    const float window = seedos->stayHomeTimeMax - earliest;
    const float unit = RandomUnitOf(seed, 1.0f);
    const float kPerSecond = std::bit_cast<float>(0x37422E45u);      // 0x82161198: 1 / 86400
    const float now = pinata::pinataClockStateGetSecondsOfDay(clock) * kPerSecond;
    const float periods = static_cast<float>(runtime.timesHit);
    const float hours = periods * seedos->damageHomeTime + earliest + window * unit;
    float next = now + hours * kPerHour;
    runtime.leaveHouseTime = next;
    if (!(next < 1.0f)) {
      do {
        next = runtime.leaveHouseTime - 1.0f;
        runtime.leaveHouseTime = next;
      } while (next >= 1.0f);
    }
  }
  runtime.timesHit = 0;
  runtime.desiredOutsideGardenStrategy = kStrategyDefault;
  runtime.timesTapped = 0;
  runtime.timesTalked = 0;
  SeedosInst* const controller = SeedosOf(garden);
  if (!IsLocalController(controller)) {
    return;
  }
  avatar::avatarInst_s* const seedosAvatar = controller->seedosActor;
  controller->subState = 1;
  if (seedosAvatar == nullptr) {
    return;
  }
  scene::sceneAvatarRemoveInstX(seedosAvatar);
  controller->seedosActor = nullptr;
}
DETIP_NATIVE(sub_823FEBD0, entitySceneControlPinataSeedosHasGotHome);

namespace {

// The strategies a controller free Seedos may be in: the rest are not his.
bool IsSeedosStrategy(int32_t state) {
  switch (state) {
    case 1000:
    case 1096:
    case 1120:
    case 1132:
    case 1139:
    case 1141:
    case 1185:
    case 1186:
    case 1189:
    case 1201:
    case 1203:
    case 1204:
    case 1205:
    case 1206:
    case 1207:
    case 1208:
    case 1209:
    case 1215:
    case 1219:
    case 1223:
    case 1225:
      return true;
    default:
      return false;
  }
}

// The strategies the trap selector does not interrupt.
bool KeepsTrappedSeedos(int32_t state) {
  switch (state) {
    case 1120:
    case 1132:
    case 1185:
    case 1186:
    case 1209:
    case 1219:
    case 1223:
      return true;
    default:
      return false;
  }
}

// entitySceneControlPinataSeedos_meCreateSeedos(inst): Seedos made at an unused spawn point of the hubs his entry
// point allows, inside a garden budget exception ((387, 2) before, (1, 46) after); his hub marked in use, his juice
// told the controller is to hear of his insert, not a resident, coming out (1120) with his body's initial state 59. 0
// when he could not be made, else 1.
int32_t meCreateSeedos(SeedosInst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  int32_t hub = 0;
  uint8_t entryPoint[obj::kAidSize];
  // Retail quirk: the position is whatever the frame held when the entry point does not open; natively it is zero.
  ml::mlVec pos{};
  uint8_t allowed[256];
  garden::meFindEntryPointAsset(entryPoint, kHelperSeedos);
  if (AllowedSpawnHubs(entryPoint, allowed)) {
    garden::gardenWayPointsGetUnusedSpawnPoint(garden, allowed, &pos, &hub, 1, kHelperSeedos, 0);
  }
  garden::gardenBudgetSetException(kHelperSeedos, 2);
  inst->seedosActor = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &kZeroRot, kHelperSeedos, 0u, 0, 1.0f, 1.0f);
  garden::gardenBudgetSetException(1, 46);
  avatar::avatarInst_s* const avatar = inst->seedosActor;
  if (avatar == nullptr) {
    return 0;
  }
  JuiceOf(avatar)->objToNotifyOnSceneInsert = reinterpret_cast<avatar::avatarInst_s*>(inst);
  garden::gardenWayPointsSetHubInUse(garden, hub, inst->seedosActor->objectInstance._id.complete.id, 1);
  support::supportPinataMsg_Send_SetResident(inst->seedosActor, 0, 1);
  actor::ActorOf(inst->seedosActor)->strategy->initialStrategyId = kStrategyComeOut;
  BodyOf(inst->seedosActor)->actorBody._state.initialStateId = kBodyStateWalkOut;
  return 1;
}
DETIP_NATIVE(sub_823FEE70, meCreateSeedos);

// entitySceneControlPinataSeedos_meIsSeedosInValidStrategy(avatar): whether Seedos is in one of his own strategies.
int32_t meIsSeedosInValidStrategy(avatar::avatarInst_s* avatar) {
  return IsSeedosStrategy(static_cast<int32_t>(actor::ActorOf(avatar)->strategy->strategyId)) ? 1 : 0;
}
DETIP_NATIVE(sub_823FF328, meIsSeedosInValidStrategy);

// The loading sub state: once his bundles are in and Seedos is made, the bundles are let go, his journal entry
// unlocked and the player marked as having met him; the owning box moves to sub state 2.
void TickLoading(SeedosInst* inst) {
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) == 0 || meCreateSeedos(inst) == 0) {
    return;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  support::supportPinataMsg_Send_JournalEntryUnlock(kHelperSeedos);
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatSeedosSeen, 1);
  if (IsLocalController(inst)) {
    inst->subState = 2;
  }
}

// The waiting sub state: he comes out (1120) when he wanted to and the player never met him, or when his leave house
// time just passed and the player has; any strategy but the default loads him (sub state 0).
void TickWaiting(SeedosInst* inst, const garden::gardenMain_s* garden, const pinata::pinataClockState_s* clock) {
  const uint32_t seen = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatSeedosSeen, TutorialOrLocalPlayer());
  if (inst->runtime.wantedActivate != 0 && seen == 0) {
    inst->runtime.desiredOutsideGardenStrategy = kStrategyComeOut;
    inst->runtime.wantedActivate = 0;
  }
  if (support::supportPinataTimeGetJustPassedTime(clock, inst->runtime.leaveHouseTime) != 0 && seen != 0) {
    inst->runtime.desiredOutsideGardenStrategy = kStrategyComeOut;
  }
  if (SeedosOf(garden)->runtime.desiredOutsideGardenStrategy != kStrategyDefault) {
    meSetSubState(inst, 0);
  }
}

// The active sub state: Seedos back in one of his strategies, his resident flag matching where he is (near home he
// is one), a trapped Seedos (and none of the flags that free him, no controller) made to struggle (selector 1223)
// unless his strategy keeps him; his abilities updated, every animal remembering his sting put on his path object's
// avoid list (kept off by its safe approach distance plus his reach), and the watered bonus timer counted down.
void TickActive(SeedosInst* inst) {
  avatar::avatarInst_s* const avatar = inst->seedosActor;
  actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
  pinataactor::pinataactorBodyInst_s* const body = BodyOf(avatar);
  if (meIsSeedosInValidStrategy(avatar) == 0) {
    meForceSeedosBackIntoValidStrategy(avatar);
  }
  avatar::avatarInst_s* const current = inst->seedosActor;
  const uint8_t nearHome = BodyOf(current)->flags[kFlagNearHome];
  const uint8_t resident = body->flags[kFlagResident];
  if (nearHome == 0) {
    if (resident != 0) {
      support::supportPinataMsg_Send_SetResident(current, 0, 1);
    }
  } else {
    if (resident == 0) {
      support::supportPinataMsg_Send_SetResident(current, 1, 1);
    }
    avatar::avatarInst_s* const seedos = inst->seedosActor;
    entityStrategyPinataAnimalInst_s* const strategy = StrategyOf(seedos);
    const pinataactor::pinataactorBodyInst_s* const flags = BodyOf(seedos);
    const bool trapped = flags->flags[kFlagTrapped] != 0 && flags->flags[kFlagTrappedOut3] == 0 && flags->flags[kFlagTrappedOut1] == 0 && flags->flags[kFlagTrappedOut2] == 0;
    if (strategy->_controller == nullptr && trapped && !KeepsTrappedSeedos(static_cast<int32_t>(strategy->_strategy.strategyId))) {
      SelectorTryToDo(strategy, kSelectorTrapped);
    }
  }
  meUpdateSeedosAbilities(inst->seedosActor);
  for (actor::actorMindPinataMemory_s* memory = support::supportPinataMemoryGetFirstMemory(mind, kMemoryStung); memory != nullptr; memory = support::supportPinataMemoryGetNextMemory(memory, kMemoryStung)) {
    avatar::avatarInst_s* const seedos = inst->seedosActor;
    avatar::avatarInst_s* const other = memory->avatar;
    scene::scenePathObject_s* const otherData = other->_pathObject.pathObject;
    scene::scenePathObject_s* const seedosData = seedos->_pathObject.pathObject;
    actor::actorBodyInst_s* const seedosBody = actor::ActorOf(seedos)->body;
    const float reach = seedosBody->actor->scale.z * seedosBody->radius;
    const float approach = support::supportPinataMsg_Send_BifGetSafeApproachDistance(other);
    auto* const block = static_cast<SeedosAvoidUnit*>(ds::dsList2Insert(scene::scenePathObjectGetAvoidList(seedosData)));
    block->distance = approach + reach;
    block->pathObject = otherData;
    block->hotSpotNodeList = nullptr;
  }
  if (!(inst->runtime.wateredBonusTimer <= 0.0f)) {
    scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->runtime.wateredBonusTimer);
  }
}

// meInstConstruct(inst, params): the Seedos controller from its parameters: his chances, the five values per hit, his
// home times and triggers, the names of his phrases; no avatar or house, no leave house time; outside a running live
// session (or one this box hosts) he waits for his first talk, second talk and first hit; no weeds, the default
// strategy, and his seed generator constructed. 1.
int32_t meInstConstruct(SeedosInst* inst, const entitySceneControlPinataSeedosParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->enterGardenChance = params->enterGardenChance;
  inst->talkGiveSeedChance = params->talkGiveSeedChance;
  inst->stayHomeTimeMin = params->stayHomeTimeMin;
  inst->stayHomeTimeMax = params->stayHomeTimeMax;
  inst->damageHomeTime = params->damageHomeTime;
  inst->bankedTrigger = params->bankedTrigger;
  inst->numTalksBeforeLeave = params->numTalksBeforeLeave;
  for (uint32_t i = 0; i < kSeedosPerHit; ++i) {
    inst->seedsWhenHit[i] = params->seedsWhenHit[i];
    inst->avoidSpadeChances[i] = params->avoidSpadeChances[i];
    inst->seedAfterTalkChances[i] = params->seedAfterTalkChances[i];
    inst->runSpeeds[i] = params->runSpeeds[i];
  }
  CopyName(inst->phrases.firstTalkPhrase, params->phrases.firstTalkPhrase);
  for (uint32_t i = 0; i < kSeedosTalkPhrases; ++i) {
    CopyName(inst->phrases.talkPhrases[i], params->phrases.talkPhrases[i]);
  }
  CopyName(inst->phrases.firstHitPhrase, params->phrases.firstHitPhrase);
  for (uint32_t i = 0; i < kSeedosHitPhrases; ++i) {
    CopyName(inst->phrases.hitPhrases[i], params->phrases.hitPhrases[i]);
  }
  CopyName(inst->phrases.otherPhrase, params->phrases.otherPhrase);
  inst->seedosActor = nullptr;
  inst->seedosHouse = nullptr;
  inst->runtime.leaveHouseTime = 0.0f;
  const live::liveSessionInst_s* const session = live::liveSessionsGetGroupZero();
  const bool online = session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetWord492(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
  const uint32_t waiting = online ? 0u : 1u;
  inst->runtime.waitingForFirstTalk = waiting;
  inst->runtime.waitingForSecondTalk = waiting;
  inst->runtime.waitingForFirstHit = waiting;
  inst->runtime.wateredBonusTimer = 0.0f;
  inst->runtime.weedsToThrow = 0;
  inst->runtime.weedsBanked = 0;
  inst->runtime.weedsInterrupted = 0;
  inst->runtime.beenWatered = 0;
  inst->runtime.desiredOutsideGardenStrategy = kStrategyDefault;
  inst->seedGenerator = generator::generatorSeedGeneratorConstruct();
  return 1;
}
DETIP_NATIVE(sub_823FDDF8, meInstConstruct);

// entitySceneControlPinataSeedos_meInitSeedosSpeechBanks(inst): Seedos' phrases whose names are aids of existing
// assets go into his speech bank: his talk phrases for 1201 (its third list), the first talk phrase while he waits for
// his first talk and the last talk phrase again while he waits for his second, his hit phrases for 1185 (kind 1) and
// the first hit phrase (kind 1) while he waits for his first hit.
void meInitSeedosSpeechBanks(SeedosInst* inst) {
  constexpr uint32_t kTalkList = 2;
  pinataactor::pinataactorSpeechbankInst_s* const bank = PinataActorPartOf(inst->seedosActor)->speechbank;
  if (bank == nullptr) {
    return;
  }
  const auto exists = [](const char* name) {
    if (!IsAid(name)) {
      return false;
    }
    uint8_t aid[obj::kAidSize];
    asset::statsCommonGetStatsAidFromTag(name, aid);
    return asset::assetDbExists(aid) != 0;
  };
  const auto addLine = [bank](const char* name, uint32_t state, int32_t kind) {
    pinataactor::speechbankEntry_s block;
    CopyName(block.phrase, name);
    block.repetitions = -1;
    block.nextStrategy = state;
    block.type = kind;
    ds::dsListInsertAndSetBlock(&bank->list[kTalkList], &block);
  };
  const char* const firstTalk = inst->phrases.firstTalkPhrase;
  if (exists(firstTalk) && inst->runtime.waitingForFirstTalk != 0) {
    pinataactor::pinataactorSpeechbankInstAddPhrase(bank, firstTalk, 1, 0, kStateTalk, 0);
  }
  for (uint32_t i = 0; i < kSeedosTalkPhrases; ++i) {
    const char* const name = inst->phrases.talkPhrases[i];
    if (!exists(name)) {
      continue;
    }
    addLine(name, kStateTalk, 0);
    if (i == kSeedosTalkPhrases - 1 && inst->runtime.waitingForSecondTalk != 0) {
      pinataactor::pinataactorSpeechbankInstAddPhrase(bank, inst->phrases.talkPhrases[kSeedosTalkPhrases - 1], -1, 1, kStateTalk, 0);
    }
  }
  const char* const firstHit = inst->phrases.firstHitPhrase;
  if (exists(firstHit) && inst->runtime.waitingForFirstHit != 0) {
    pinataactor::pinataactorSpeechbankInstAddPhrase(bank, firstHit, 1, 0, kStateHit, 1);
  }
  for (uint32_t i = 0; i < kSeedosHitPhrases; ++i) {
    const char* const name = inst->phrases.hitPhrases[i];
    if (exists(name)) {
      addLine(name, kStateHit, 1);
    }
  }
}
DETIP_NATIVE(sub_823FF050, meInitSeedosSpeechBanks);

// entitySceneControlPinataSeedos_meInstMessage(inst, msg): the Seedos controller's messages: 160 an avatar gone
// (Seedos himself: home on the host; his house; else the memories of him stinging it), 163 the scene begins (he is the
// garden's Seedos; the owning box waits, sub state 1, and removes his avatar), 167 the scene ends (no Seedos; his
// avatar removed on the host, his seed generator freed), 173 the service freed (while loading he loads again), 253 he
// arrived (his journal entry; the owning box makes him active; a client takes the avatar and sets his abilities, the
// host lets the player talk to him; then his speech banks), 316 and 317 his avatar gone, 527 an animal stung by his
// weed. Then the scene controller's own handler.
void meInstMessage(SeedosInst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgAvatarRemoved = 160;
  constexpr uint32_t kMsgSceneBegin = 163;
  constexpr uint32_t kMsgSceneEnd = 167;
  constexpr uint32_t kMsgServiceFree = 173;
  constexpr uint32_t kMsgArrived = 253;
  constexpr uint32_t kMsgAvatarGone = 316;
  constexpr uint32_t kMsgAvatarGoneToo = 317;
  constexpr uint32_t kMsgStungByWeed = 527;
  avatar::avatarInst_s* const msgAvatar = AsMsg<entityScenePinataMsgAvatar_s>(msg)->avatar;
  switch (msg->id) {
    case kMsgAvatarRemoved: {
      avatar::avatarInst_s* const seedos = inst->seedosActor;
      if (seedos == msgAvatar) {
        if (!IsClient()) {
          entitySceneControlPinataSeedosHasGotHome(seedos);
        }
        inst->seedosActor = nullptr;
        break;
      }
      if (inst->seedosHouse.get() == msgAvatar) {
        inst->seedosHouse = nullptr;
        break;
      }
      if (seedos == nullptr) {
        break;
      }
      actor::actorMindPinataMemory_s* memory = support::supportPinataMemoryGetFirstMemory(actor::ActorOf(seedos)->mind, kMemoryStung);
      while (memory != nullptr) {
        if (memory->avatar.get() != msgAvatar) {
          memory = support::supportPinataMemoryGetNextMemory(memory, kMemoryStung);
          continue;
        }
        actor::actorMindPinataMemory_s* const next = support::supportPinataMemoryGetNextMemory(memory, kMemoryStung);
        FreeMemory(memory);
        memory = next;
      }
      break;
    }
    case kMsgSceneBegin: {
      garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
      if (SeedosOf(garden) == inst) {
        break;
      }
      garden::gardenMainSetSeedosController(garden, &inst->base);
      if (!IsLocalController(inst)) {
        break;
      }
      avatar::avatarInst_s* const avatar = inst->seedosActor;
      inst->subState = 1;
      if (avatar != nullptr) {
        scene::sceneAvatarRemoveInstX(avatar);
        inst->seedosActor = nullptr;
      }
      break;
    }
    case kMsgSceneEnd: {
      garden::gardenMainSetSeedosController(ControllerGarden(&inst->base), nullptr);
      avatar::avatarInst_s* const avatar = inst->seedosActor;
      if (avatar != nullptr && !IsClient()) {
        scene::sceneAvatarRemoveInstX(avatar);
        inst->seedosActor = nullptr;
      }
      generator::generatorSeedGeneratorInst_s* const generator = inst->seedGenerator;
      if (generator != nullptr) {
        gl::glMemFree(generator);
        inst->seedGenerator = nullptr;
      }
      break;
    }
    case kMsgServiceFree:
      if (inst->subState == 0) {
        meSetSubState(inst, 0);
      }
      break;
    case kMsgArrived:
      if (inst->seedosActor.get() == msgAvatar) {
        support::supportPinataMsg_Send_JournalEntryUnlock(kHelperSeedos);
        if (IsLocalController(inst)) {
          inst->subState = 3;
        }
      }
      if (IsClient()) {
        static constexpr struct {
          uint32_t ability;
          uint32_t enabled;
        } kAbilities[] = {{3, 0}, {4, 1}, {17, 1}, {2, 1}, {1, 1}, {9, 0}};
        inst->seedosActor = msgAvatar;
        for (const auto& ability : kAbilities) {
          support::supportPinataMsg_Send_AbilityModify(msgAvatar, ability.ability, ability.enabled);
        }
      } else if (inst->seedosActor != nullptr) {
        support::supportPinataHelperSetAButtonToTalk(inst->seedosActor);
      }
      meInitSeedosSpeechBanks(inst);
      break;
    case kMsgAvatarGone:
    case kMsgAvatarGoneToo:
      if (inst->seedosActor.get() == msgAvatar) {
        inst->seedosActor = nullptr;
      }
      break;
    case kMsgStungByWeed:
      meRememberBeingStungByWeed(inst->seedosActor, AsMsg<SeedosMsgStung>(msg)->weed);
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823FDFC8, meInstMessage);

// entitySceneControlPinataSeedos_meInstTick(inst): the clock and the net sync first; then, on the host, the sub state
// ticks: 0 loads and makes Seedos, 1 waits for his time to come out, 3 keeps him active.
void meInstTick(SeedosInst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  const pinata::pinataClockState_s* const clock = garden::gardenMainGetClockState(garden);
  SceneControlTick(&inst->base, SceneStep(scene));
  if (IsClient()) {
    return;
  }
  switch (inst->subState) {
    case 0:
      TickLoading(inst);
      break;
    case 1:
      TickWaiting(inst, garden, clock);
      break;
    case 3:
      TickActive(inst);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823FE458, meInstTick);

}  // namespace

// entitySceneControlPinataSeedosGetSeedsThisHit(garden, hitType): the seeds Seedos drops for a hit. None while he
// waits for his first hit (counted as a hit). A tap counts up to four taps and gives one seed unless his weeds were
// interrupted; any other hit marks the hit's seed type as found in his model's switches when it is one he has, and
// gives the hit's seeds unless his weeds were interrupted (the flag cleared instead). Every hit gives him a weed to
// throw. Of `seeds` a random count below it.
int32_t entitySceneControlPinataSeedosGetSeedsThisHit(const garden::gardenMain_s* garden, int32_t hitType) {
  // The seed type of each hit (0x82BD449C): five, then the word after them. Retail reads guest data past them for a
  // seventh hit on; natively those read the last word.
  static constexpr uint32_t kHitSeedTypes[] = {2, 1, 3, 0, 4, 0x3F000000u};
  constexpr int32_t kMaxTaps = 4;
  SeedosInst* const seedos = SeedosOf(garden);
  if (seedos != nullptr && seedos->runtime.waitingForFirstHit != 0) {
    ++seedos->runtime.timesHit;
    return 0;
  }
  // Retail quirk: a garden without Seedos reads and writes his fields at guest address 0 on; natively it drops none.
  if (seedos == nullptr) {
    return 0;
  }
  uint32_t seeds = 0;
  if (hitType == kHitTypeTap) {
    int32_t taps = seedos->runtime.timesTapped + 1;
    seedos->runtime.timesTapped = taps;
    taps = std::min(kMaxTaps, taps);
    seedos->runtime.timesTapped = taps;
    if (seedos->runtime.weedsInterrupted == 0) {
      seeds = 1;
    } else {
      seedos->runtime.weedsInterrupted = 0;
    }
  } else {
    const uint32_t hit = static_cast<uint32_t>(seedos->runtime.timesHit);
    model::modelInst_s* const found = seedos->seedosActor->_model.draw;
    const uint32_t seedType = kHitSeedTypes[hit < 6 ? hit : 5];
    if (avatar::avatarModelIsSwitchPresent(found, seedType) != 0) {
      const uint32_t bit = (seedType << 1) & 0x1FEu;
      uint8_t* const byte = model::modelInstGetSwitchStates(found) + (bit >> 3);
      const uint32_t shift = bit & 7u;
      *byte = static_cast<uint8_t>((*byte & ~(3u << shift)) | (1u << shift));
    }
    if (seedos->runtime.weedsInterrupted == 0) {
      // Retail quirk: the hit's seeds are read past the five per hit into the following fields for a sixth hit on.
      uint32_t word = 0;
      std::memcpy(&word, reinterpret_cast<const uint8_t*>(seedos->seedsWhenHit) + static_cast<uint32_t>(seedos->runtime.timesHit) * 4u, sizeof(word));
      seeds = word;
    } else {
      seedos->runtime.weedsInterrupted = 0;
    }
    ++seedos->runtime.timesHit;
  }
  ++seedos->runtime.weedsToThrow;
  if (seeds == 0) {
    return 0;
  }
  const uint32_t seed = NextRandomSeed();
  const float count = static_cast<float>(static_cast<int32_t>(seeds));
  const float unit = RandomUnitOf(seed, 1.0f);
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * count));
}
DETIP_NATIVE(sub_823FEA00, entitySceneControlPinataSeedosGetSeedsThisHit);

// entitySceneControlPinataSeedosInst_Serialise(stream, inst): the instance (5184 bytes on the guest): his chances, the
// five values per hit (as loops), his home times and triggers, forceLeaveHome, the runtime, the Seedos actor, his seed
// generator (a pointed to structure, cleared on a failed read), his house and the sub state (its result not kept).
int32_t entitySceneControlPinataSeedosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataSeedosInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeRuntime = static_cast<uint32_t>(-25506);
  constexpr uint32_t kNodeSeedGenerator = static_cast<uint32_t>(-18522);
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataSeedosInst_s));
  RWFloat(stream, &inst->enterGardenChance, "enterGardenChance");
  RWFloat(stream, &inst->talkGiveSeedChance, "talkGiveSeedChance");
  stream->isSerialisingLoop = 1;
  for (int32_t& seeds : inst->seedsWhenHit) {
    RWInt(stream, &seeds, "seedsWhenHit");
  }
  stream->isSerialisingLoop = 1;
  for (float& chance : inst->avoidSpadeChances) {
    RWFloat(stream, &chance, "avoidSpadeChances");
  }
  stream->isSerialisingLoop = 1;
  for (float& speed : inst->runSpeeds) {
    RWFloat(stream, &speed, "runSpeeds");
  }
  stream->isSerialisingLoop = 1;
  for (float& chance : inst->seedAfterTalkChances) {
    RWFloat(stream, &chance, "seedAfterTalkChances");
  }
  stream->isSerialisingLoop = 0;
  RWFloat(stream, &inst->stayHomeTimeMin, "stayHomeTimeMin");
  RWFloat(stream, &inst->stayHomeTimeMax, "stayHomeTimeMax");
  RWFloat(stream, &inst->damageHomeTime, "damageHomeTime");
  RWInt(stream, &inst->bankedTrigger, "bankedTrigger");
  RWInt(stream, &inst->numTalksBeforeLeave, "numTalksBeforeLeave");
  RWBool(stream, &inst->forceLeaveHome, "forceLeaveHome");
  RWStructure(stream, &inst->runtime, "runtime", kNodeRuntime, 1, entitySceneControlPinataSeedosInstRuntime_Serialise);
  RWPointer(stream, &inst->seedosActor, "seedosActor");
  if (serialiseStreamRW_BeginStructureX(stream, inst->seedGenerator, "seedGenerator", kNodeSeedGenerator, 1) != 0) {
    generator::generatorSeedGeneratorInst_Serialise(stream, inst->seedGenerator);
    serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == kStreamRead) {
    inst->seedGenerator = nullptr;
  }
  RWPointer(stream, &inst->seedosHouse, "seedosHouse");
  RWIntLeaveSuccess(stream, &inst->subState, "subState");
  return 1;
}
DETIP_NATIVE(sub_823FFDE8, entitySceneControlPinataSeedosInst_Serialise);

// entitySceneControlPinataSeedosClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataSeedosClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823FDD70, entitySceneControlPinataSeedosClassFuncGet);

// The Seedos getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataSeedosInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataSeedos, entitySceneControlPinataSeedosClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataSeedos), serialise::SerialiseFuncOf<entitySceneControlPinataSeedosInst_s, entitySceneControlPinataSeedosInst_Serialise>);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(avatar::avatarInst_s, scale) + 8 == 184 && offsetof(avatar::avatarInst_s, _model) + offsetof(avatar::avatarModel_s, draw) == 596);
static_assert(offsetof(actor::actorBodyInst_s, radius) == 1012 && offsetof(pinatajuice::pinatajuiceInst_s, objToNotifyOnSceneInsert) == 828);
static_assert(sizeof(SeedosAvoidUnit) == 12 && sizeof(SeedosMsgStung) == 20);
#endif

}  // namespace detip::native::entity::scenecontrol
