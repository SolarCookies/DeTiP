// entity_scenecontrol_pinata_titlegarden, native: the title screen's garden. A main pinata stands in it, and four
// slots bring random unlocked pinatas in and out. A slot loads its pinata's bundles, makes it (hidden), shows it when
// told (message 253), and then picks a pastime on random timers drawn from the tuning: wander, wave at the camera,
// climb onto a target, perch, or go to and cheer at the avatar the title cursor rests on, until its leave time comes.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_support.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_titlegarden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/tags/tags.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataTitleGardenInst_s;
using Slot = entitySceneControlPinataTitleGardenSlot_s;
using MoveContext = entity::entityStrategyPinataAnimalMoveContext_s;
using ml::fpu::ConvertToInt32TowardZero;

constexpr uint32_t kStrategyIdle = 1141;
constexpr uint32_t kStrategyGoHome = 1096;
constexpr uint32_t kParamsWander = 1235;

// The pinata body's flag bytes the title garden sets (their guest offsets less 0x410): it wants to be a resident
// (+0x460), it is sent home (+0x46D), and it walks rather than wanders by the safe point search (+0x473).
constexpr uint32_t kFlagWantResident = pinataactor::kFlagWantResident;
constexpr uint32_t kFlagSentHome = 93;
constexpr uint32_t kFlagWalker = 99;

constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgShowAnimal = 253;

constexpr float kSpawnChance = 0.01f;   // 0x820E62A4: a slot's chance a frame to fill
constexpr float kWarpX = 200.0f;        // 0x8212D02C
constexpr float kWarpZ = -200.0f;       // 0x821619E0
constexpr float kStartDelay = 6.0f;     // 0x821319B0
constexpr float kMaxX = 125.0f;         // 0x82161C9C
constexpr float kMinZ = -140.0f;        // 0x82161D5C
constexpr float kFlyChance = 0.75f;     // 0x8212BF74
constexpr float kLandMin = 60.0f;       // 0x821611C0
constexpr float kLandMax = 120.0f;      // 0x821613FC
constexpr float kCheerPick = -5.0f;     // 0x821611B4

constexpr char kTransitionPopState[] = "supportPinataActorStateTransition_PopState";  // 0x820D85C8
constexpr char kTransitionCheer[] = "supportPinataActorStateTransition_Cheer";        // 0x820D62C8
constexpr char kTransitionPath[] = "supportPinataActorStateTransition_Path";          // 0x820D7FC8
constexpr char kFlagIsStanding[] = "actorBodyFlagId_IsStanding";                      // the body flag names (0x82BF6FD0) +200

// The five reactions a cheer picks from (the transition indices 5, 22, 31, 106 and 86 at 0x820E7024 on, their names
// in the 128 byte table at 0x820D6048).
constexpr const char* kCheerTransitions[] = {
    "supportPinataActorStateTransition_Cheer",
    "supportPinataActorStateTransition_Disappoint",
    "supportPinataActorStateTransition_Flirt",
    "supportPinataActorStateTransition_Taunt",
    "supportPinataActorStateTransition_Scared",
};

// The pinatas always shown in the title garden (the five tags at 0x820E7010).
constexpr int32_t kAlwaysShown[] = {11, 54, 80, 112, 135};

// The interrupts the animals take (the 64 bit mask at 0x820E7008).
constexpr entity::interruptMask_s kInterruptMask = {{0x1FFFFFFFu, 0x200007FFu}};

// The parts of an animal.
actor::actorInst_s* ActorPart(avatar::avatarInst_s* animal) {
  return actor::ActorOf(animal);
}

entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* animal) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(ActorPart(animal)->strategy.get());
}

actor::actorMindInst_s* AnimalMind(avatar::avatarInst_s* animal) {
  return ActorPart(animal)->mind;
}

pinataactor::pinataactorBodyInst_s* AnimalBody(avatar::avatarInst_s* animal) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorPart(animal)->body.get());
}

pinatajuice::pinatajuiceInst_s* AnimalJuice(avatar::avatarInst_s* animal) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(animal->_teamData.get());
}

// The animal's pinata stats (its own juice's stats unit, guest actor +0xAD0; the avatar's juice pointer points at that
// juice), null without a unit.
const stats::statsCommon_s* AnimalStats(avatar::avatarInst_s* animal) {
  return ActorStats(animal);
}

// The title garden as the avatar a strategy's controller word holds (the original stores the controller's address).
avatar::avatarInst_s* AsController(Inst* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

// mlRndInstFloat on the calling thread's seed: true with the given chance.
bool RandomChance(float chance) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance);
}

// The next time of a tuning range: the clock plus a random whole number of seconds from low to high (each end
// truncated to whole seconds first), as the inlined random range does it.
float RandomTime(const Inst* inst, const entitySceneControlPinataTitleGardenRange_s& range) {
  const float clock = inst->base.clock;
  const uint32_t seed = ml::NextRandomSeed();
  const int32_t high = ConvertToInt32TowardZero(range.high);
  const int32_t low = ConvertToInt32TowardZero(range.low);
  const float span = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(high) - static_cast<uint32_t>(low)));
  const float unit = ml::RandomUnit(seed);
  const int32_t seconds = static_cast<int32_t>(span * unit + static_cast<float>(low));
  return static_cast<float>(seconds) + clock;
}

// The animal's strategy back to idle (1141): through actorStrategyInstSetStrategyId when its actor is in a scene, else
// written as its initial strategy.
void SetStrategyIdle(actor::actorStrategyInst_s* strategy) {
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyIdle);
  } else {
    strategy->initialStrategyId = kStrategyIdle;
  }
}

void SetStrategyIdle(avatar::avatarInst_s* animal) {
  SetStrategyIdle(ActorPart(animal)->strategy.get());
}

// The slot's animal stops what it does: its goals cleared, its strategy idle.
void StopAnimal(Slot* slot) {
  actor::actorMindGoalListClear(AnimalMind(slot->animal));
  SetStrategyIdle(slot->animal);
}

// Whether the animal's mind has no goal left.
bool MindIdle(avatar::avatarInst_s* animal) {
  const actor::actorMindInst_s* mind = AnimalMind(animal);
  return mind != nullptr && mind->_goal.sentinel.nextPtr.get() == nullptr;
}

// The move flag of an animal that flies (its juice's runtime flags, bit 2), as a move mask: 2 to fly, else 1 to walk.
uint32_t MoveMaskOf(avatar::avatarInst_s* animal) {
  return (AnimalJuice(animal)->runtime.hasFlagsTo & 2) != 0 ? 2u : 1u;
}

// An animal's size: its actor's scale (z) times its body's radius.
float AnimalSize(const pinataactor::pinataactorBodyInst_s* body) {
  return body->actorBody.actor->scale.z * body->actorBody.radius;
}

// A goal added to the mind.
actor::actorMindGoal_s* AddGoal(actor::actorMindInst_s* mind, uint32_t type) {
  return actor::actorMindGoalAdd(mind, type);
}

// A transition goal (38) of a transition's name.
void AddTransition(actor::actorMindInst_s* mind, const char* name) {
  auto* goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(AddGoal(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  libcmt::strncpy_s(goal->extra.transitionDb, sizeof(goal->extra.transitionDb), name, sizeof(goal->extra.transitionDb) - 1);
}

// A wait for the body to stand (86), then a wait of `low` to `high` seconds (85), as the wave and the cheer end.
void AddStandAndWait(actor::actorMindInst_s* mind, float low, float high) {
  auto* standing = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(AddGoal(mind, actor::actorMindGoalId_WaitForFlag));
  libcmt::strncpy_s(standing->extra.flag, sizeof(standing->extra.flag), kFlagIsStanding, sizeof(standing->extra.flag) - 1);
  standing->extra.value = 1;
  auto* wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(AddGoal(mind, actor::actorMindGoalId_Wait));
  wait->extra.timeMax = high;
  wait->extra.timeMin = low;
}

// A wait of 5 to 20 seconds (85), then standing (35), as the climb and the perch end.
void AddRestAndStand(actor::actorMindInst_s* mind) {
  auto* wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(AddGoal(mind, actor::actorMindGoalId_Wait));
  wait->extra.timeMin = 5.0f;
  wait->extra.timeMax = 20.0f;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
}

// meGetSize(sizeInfo): an instance and its parameters (2304 and 280 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataTitleGardenParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_824100E0, meGetSize);

// entitySceneControlPinataTitleGarden_meInstConstruct(inst, params, isSerialising): the slots cleared, the tuning
// copied from the parameters (the three angles from degrees to radians), and the cursor timer set to its delay.
int32_t meInstConstruct(Inst* inst, const entitySceneControlPinataTitleGardenParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  uint8_t* const fields = reinterpret_cast<uint8_t*>(&inst->mainAvatar);
  std::memset(fields, 0, offsetof(Inst, tuning) - offsetof(Inst, mainAvatar));
  std::memset(&inst->tuning, 0, sizeof(Inst) - offsetof(Inst, tuning));
  inst->tuning = params->tuning;
  inst->spawnScale = params->spawnScale;
  const float radians = ml::kDegreesToRadians;
  inst->spawnAngles[1] = params->spawnAnglesDegrees[0] * radians;
  inst->spawnAngles[0] = params->spawnAnglesDegrees[1] * radians;
  const float angle = params->spawnAnglesDegrees[2] * radians;
  const float delay = inst->tuning.cursorDelay;
  inst->cursorHold = 0;
  inst->spawnAngles[2] = angle;
  inst->cursorTimer = delay;
  return 1;
}
DETIP_NATIVE(sub_82410180, meInstConstruct);

// entitySceneControlPinataTitleGarden_meTitleGardenIsValidPinataType(tag): whether a pinata may show in the title
// garden: one of the five always shown, else a usable pinata (class 0, no pest) the player has unlocked (stat 3).
uint32_t meTitleGardenIsValidPinataType(int32_t tag) {
  constexpr int32_t kTagNone = 29;
  constexpr uint32_t kStatUnlocked = 3;
  if (tag == kTagNone) {
    return 0;
  }
  for (const int32_t shown : kAlwaysShown) {
    if (tag == shown) {
      return 1;
    }
  }
  if (support::supportPinataTagClassify(tag) != 0) {
    return 0;
  }
  if (tags::IsSour(tag)) {
    return 0;
  }
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocked, tag, player) == 0) {
    return 0;
  }
  return support::supportPinataTagIsUsable(tag) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82410BB0, meTitleGardenIsValidPinataType);

// entitySceneControlPinataTitleGarden_meTitleGardenMakeRandomTag(): a random tag of the pinatas valid for the title
// garden (tags 3 to 167, not 32). Retail quirk: with no valid tag it reads the first block of an empty list.
int32_t meTitleGardenMakeRandomTag() {
  constexpr int32_t kTagSkipped = 32;
  constexpr uint32_t kTagEnd = 168;
  ds::dsList2_s tags;
  ds::dsList2ConstructX(&tags, static_cast<int32_t>(sizeof(int32_t)), 165, 0);
  int32_t tag = 3;
  do {
    const uint32_t valid = tag == kTagSkipped ? 0u : meTitleGardenIsValidPinataType(tag);
    if ((valid & 0xFF) != 0) {
      ds::dsList2InsertAndSetBlock(&tags, &tag);
    }
    ++tag;
  } while (static_cast<uint32_t>(tag) < kTagEnd);
  const uint32_t seed = ml::NextRandomSeed();
  const uint32_t block = tags.blockSize;
  const uint32_t count = tags.listSize;
  uint8_t* const base = tags.base;
  const float unit = ml::RandomUnit(seed);
  const int32_t pick = ConvertToInt32TowardZero(unit * static_cast<float>(count));
  int32_t chosen = 0;
  std::memcpy(&chosen, base + static_cast<uint32_t>(pick) * block, sizeof(chosen));
  if (base != nullptr && reinterpret_cast<intptr_t>(base) != -1 && ds::meKeepSpareList(&tags) == 0) {
    gl::glMemFree(base);
  }
  return chosen;
}
DETIP_NATIVE(sub_82410CE8, meTitleGardenMakeRandomTag);

// entitySceneControlPinataTitleGarden_meTitleGardenLeaveAnimal(inst, index): an animal of a slot sent home (1096) out
// of this controller's hands: not a resident and not trapped while it tries; if it will not go it stays (a resident
// again when it was one) under this controller with its timer at 1 second.
void meTitleGardenLeaveAnimal(Inst* inst, uint32_t index) {
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  pinataactor::pinataactorBodyInst_s* const body = AnimalBody(animal);
  actor::actorMindInst_s* const mind = AnimalMind(animal);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(animal);
  const uint8_t resident = body->flags[kFlagWantResident];
  body->flags[kFlagWantResident] = 0;
  body->flags[kFlagSentHome] = 1;
  int32_t* const trapped = entity::entityMindPinataAnimalGetTrappedEnabledCount(mind);
  ++*trapped;
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(animal), nullptr);
  if (entity::entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(kStrategyGoHome), &strategy->_selector) != 0) {
    slot->state = kTitleSlotLeaving;
    return;
  }
  --*trapped;
  if (resident != 0) {
    body->flags[kFlagWantResident] = 1;
  }
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(animal), AsController(inst));
  slot->leaveTime = 1.0f;
}
DETIP_NATIVE(sub_82411510, meTitleGardenLeaveAnimal);

// entitySceneControlPinataTitleGarden_meTitleGardenMakeAnimal(inst, index): outside a multiplayer game the slot's
// pinata is made (hidden) at a random spot of the garden's region of kind 3, a resident held by this controller with
// an idle strategy, with its leave, wave, climb, perch and cursor times drawn; either way its bundles are let go and
// the slot waits to show it.
void meTitleGardenMakeAnimal(Inst* inst, uint32_t index) {
  constexpr uint32_t kSessionMultiplayer = 101;
  constexpr uint32_t kRegionTitle = 3;
  Slot* const slot = &inst->slots[index];
  if (live::liveSessionInstIsMultiplayerGame(kSessionMultiplayer) == 0) {
    avatar::avatarInst_s* const animal = support::supportPinataCreateSpecificPinata(inst->base.scene, slot->tag, 1, 3, 1, 4, 6);
    slot->animal = animal;
    AnimalJuice(animal)->objToNotifyOnSceneInsert = AsController(inst);
    scene::sceneRegionWorkspace_s* const regions = app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden::gardenMainGetGarden()));
    scene::sceneRegion_s* const region = scene::sceneRegionWorkspaceFindFirstOfKind(regions, kRegionTitle);
    ml::mlVec pos;
    scene::sceneRegionGetRandomPosInRegion(regions, region, nullptr, &pos);
    actor::actorPosSet(animal, &pos);
    AnimalBody(animal)->flags[kFlagWantResident] = 1;
    int32_t* const trapped = entity::entityMindPinataAnimalGetTrappedEnabledCount(AnimalMind(animal));
    --*trapped;
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(animal), AsController(inst));
    SetStrategyIdle(animal);
    support::supportPinataAvatarHideRemove(slot->animal, 0xFFFFFFFFu);
    slot->leaveTime = RandomTime(inst, inst->tuning.leave);
    slot->waveTime = RandomTime(inst, inst->tuning.wave);
    slot->climbTime = RandomTime(inst, inst->tuning.climb);
    slot->perchTime = RandomTime(inst, inst->tuning.perch);
    slot->leaveNow = 0;
    slot->cursorTime = RandomTime(inst, inst->tuning.cursor);
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&slot->loadUnit.unit);
  slot->state = kTitleSlotMade;
}
DETIP_NATIVE(sub_82410E30, meTitleGardenMakeAnimal);

// entitySceneControlPinataTitleGarden_meTitleGardenWaveToCamera(inst, index): the animal turns to the camera for 5
// seconds, cheers, waits until it stands and then 1 to 2 seconds; its next wave time is drawn.
void meTitleGardenWaveToCamera(Inst* inst, uint32_t index) {
  Slot* const slot = &inst->slots[index];
  actor::actorMindInst_s* const mind = AnimalMind(slot->animal);
  actor::actorMindGoalListClear(mind);
  SetStrategyIdle(slot->animal);
  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransition(mind, kTransitionPopState);
  turn->extra.tolerance = 5.0f;
  turn->extra.targetPosition = camera;
  AddTransition(mind, kTransitionCheer);
  AddStandAndWait(mind, 1.0f, 2.0f);
  slot->state = kTitleSlotWaving;
  slot->waveTime = RandomTime(inst, inst->tuning.wave);
}
DETIP_NATIVE(sub_824112F8, meTitleGardenWaveToCamera);

// entitySceneControlPinataTitleGarden_meTitleGardenWanderAnimal(inst, index): a walker walks to a safe point near it;
// an animal of the body flag +0x473 picks a point near it inside the title garden's bounds (x up to 125, z from -140)
// and flies there with a chance of 0.75 when it can fly, else meanders there at a random urgency of its wander
// parameters (1235). 0 when the point is not safe.
uint32_t meTitleGardenWanderAnimal(Inst* inst, uint32_t index) {
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(animal);
  actor::actorMindInst_s* const mind = AnimalMind(animal);
  const stats::statsCommon_s* const stats = AnimalStats(animal);
  // The wander strategy's parameters (entity::WanderParams_s): its first two, the walk speed range, are the urgency range here.
  const auto* const params = reinterpret_cast<const entity::WanderParams_s*>(entity::entityStrategyPinataAnimalIdParamsGet(strategy, kParamsWander));
  actor::actorMindGoalListClear(AnimalMind(animal));
  SetStrategyIdle(slot->animal);
  ml::mlVec destination;
  if (AnimalBody(animal)->flags[kFlagWalker] == 0) {
    if (entity::entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, &destination) == 0) {
      return 1;
    }
    MoveContext move;
    move.animalStrategy = strategy;
    move.isPlayerDirected = 0;
    move.ignoreActorOccupancy = 0;
    move.ignoreObstructions = 0;
    move.useFrontPosition = 0;
    move.decel = 1;
    move.startMovingQuickly = 1;
    move.finishWhenStationary = 1;
    move.makeDestinationSafe = 1;
    move.radiusThreshold = -1.0f;
    move.selectPointGrabFlags = 1;
    move.urgency = 1.0f;
    move.startFromRun = 1;
    move.isWillingToCrossBoundaries = 1;
    move.moveMask = 3;
    move.moveCloseWhenFail = 0;
    move.failIfCantMatchTargetMoveMode = 0;
    move.ignoreCloseEnoughCheck = 0;
    move.forceGardenRegion = 0;
    move.allowClipping = 0;
    move.obeyNoFlyPeriod = 0;
    move.moveMask = MoveMaskOf(animal);
    entity::meMoveToPosition(&move, &destination);
    return 1;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(animal, &pos);
  const float nearRadius = stats::statsPinataGetWanderNear(stats);
  const float farRadius = stats::statsPinataGetWanderFar(stats);
  const uint32_t seed = ml::NextRandomSeed();
  const float low = params->walkSpeedMin;
  const float span = params->walkSpeedMax - low;
  const float unit = ml::RandomUnit(seed);
  const float size = AnimalSize(AnimalBody(animal));
  const float urgency = low + span * unit;
  avatar::avatarPosGet(animal, &pos);
  pinataobj::pinataobjAffectAStar(animal, 0);
  // IDA: exclusive 1, region 0 and enabled 0 in r8 to r10, source 0 on the stack (r6 and r7 are left over).
  support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &destination, &pos, 1, 0, 0, 0, size + nearRadius, size + farRadius);
  pinataobj::pinataobjAffectAStar(animal, 1);
  destination.x = std::min(destination.x, kMaxX);
  destination.z = std::max(kMinZ, destination.z);
  if (support::supportPinataAStarIsWpSafeForActorX(animal, &destination, 0) == 0) {
    return 0;
  }
  if ((AnimalJuice(animal)->runtime.hasFlagsTo & 2) != 0 && RandomChance(kFlyChance)) {
    MoveContext move;
    move.urgency = urgency;
    move.radiusThreshold = nearRadius;
    move.animalStrategy = strategy;
    move.isPlayerDirected = 0;
    move.allowClipping = 1;
    move.ignoreActorOccupancy = 0;
    move.startMovingQuickly = 1;
    move.finishWhenStationary = 1;
    move.ignoreObstructions = 0;
    move.useFrontPosition = 0;
    move.selectPointGrabFlags = 1;
    move.moveCloseWhenFail = 0;
    move.failIfCantMatchTargetMoveMode = 0;
    move.ignoreCloseEnoughCheck = 0;
    move.startFromRun = 1;
    move.forceGardenRegion = 0;
    move.decel = 0;
    move.makeDestinationSafe = 1;
    move.isWillingToCrossBoundaries = 1;
    move.moveMask = 2;
    move.obeyNoFlyPeriod = 0;
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    entity::meMoveToPosition(&move, &destination);
  } else {
    entity::entityStrategyPinataAnimalMoveMeanderToDestination(strategy, &destination, urgency, 0.0f, 0, 1, 0);
  }
  slot->state = kTitleSlotWandering;
  return 1;
}
DETIP_NATIVE(sub_824115C8, meTitleGardenWanderAnimal);

// entitySceneControlPinataTitleGarden_meTitleGardenClimbAnimal(inst, index): its next climb time drawn; an animal
// that climbs (its stats' climb kind is not 3) walks to the nearest target of the main pinata's target group, takes
// the path there, climbs around for 10 to 30 seconds and waits 5 to 20.
void meTitleGardenClimbAnimal(Inst* inst, uint32_t index) {
  constexpr int32_t kCannotClimb = 3;
  constexpr uint32_t kTargetMask = 8;
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  const stats::statsCommon_s* const stats = AnimalStats(animal);
  actor::actorMindInst_s* const mind = AnimalMind(animal);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(animal);
  slot->climbTime = RandomTime(inst, inst->tuning.climb);
  const int32_t kind = stats::statsPinataGetClimbKind(stats);
  if (kind == kCannotClimb) {
    return;
  }
  ds::dsHandleUnit_s* const group = support::supportPinataMsg_Send_GetTargetGroup(inst->mainAvatar);
  if (group == nullptr) {
    return;
  }
  const support::supportPinataTargetHandle_s groupHandle = group;
  support::supportPinataTargetHandle_s nearest = nullptr;
  ds::dsHandleUnit_s* const target = *support::supportPinataTargetFindNearestInGroup(&nearest, &groupHandle, animal, nullptr, kind, kTargetMask, 0, 1);
  if (target == nullptr) {
    return;
  }
  StopAnimal(slot);
  MoveContext move;
  move.urgency = 1.0f;
  move.obeyNoFlyPeriod = 0;
  move.animalStrategy = strategy;
  move.allowClipping = 1;
  move.moveCloseWhenFail = 0;
  move.moveMask = 3;
  move.isPlayerDirected = 0;
  move.ignoreActorOccupancy = 0;
  move.radiusThreshold = -1.0f;
  move.isWillingToCrossBoundaries = 0;
  move.startMovingQuickly = 1;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.failIfCantMatchTargetMoveMode = 0;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  move.forceGardenRegion = 0;
  move.decel = 0;
  move.makeDestinationSafe = 0;
  entity::meMoveToPosition(&move, &static_cast<const scene::scenePinataTarget_s*>(target->object.get())->pos);
  const Ptr<ds::dsHandleUnit_s> pathTarget = target;
  support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &pathTarget);
  AddTransition(mind, kTransitionPath);
  auto* const climb = reinterpret_cast<actor::actorMindGoal_ClimbAround_s*>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  climb->extra.stopMinTime = 10.0f;
  climb->extra.direction = 0;
  climb->extra.stopMaxTime = 30.0f;
  climb->extra.postEscapeDirection = 0;
  AddRestAndStand(mind);
  slot->state = kTitleSlotClimbing;
}
DETIP_NATIVE(sub_82411940, meTitleGardenClimbAnimal);

// entitySceneControlPinataTitleGarden_meTitleGardenPerchAnimal(inst, index): its next perch time drawn; a flyer that
// perches (its stats say it can, and its perch kind is not 3) lands on a target of the main pinata's target group, 60
// to 120 high, and waits 5 to 20 seconds.
void meTitleGardenPerchAnimal(Inst* inst, uint32_t index) {
  constexpr int32_t kCannotPerch = 3;
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  const stats::statsCommon_s* const stats = AnimalStats(animal);
  actor::actorMindInst_s* const mind = AnimalMind(animal);
  slot->perchTime = RandomTime(inst, inst->tuning.perch);
  if ((AnimalJuice(animal)->runtime.hasFlagsTo & 2) == 0) {
    return;
  }
  if (stats::statsPinataGetCanPerch(AnimalStats(animal)) == 0 || stats::statsPinataGetPerchKind(stats) == kCannotPerch) {
    return;
  }
  ds::dsHandleUnit_s* const group = support::supportPinataMsg_Send_GetTargetGroup(inst->mainAvatar);
  if (group == nullptr) {
    return;
  }
  Ptr<ds::dsHandleUnit_s> target = nullptr;
  // IDA (0x82411D7C): region 4 (r5), the target (r6), atHead 0 (r7) and the radius -1 (f1).
  support::supportPinataActorMindGoalAdd_GenerateLandTarget(mind, 4, &target, 0, -1.0f);
  support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
  reinterpret_cast<actor::actorMindGoal_GetFlying_s*>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
  target = group;
  // IDA (0x82411DC0): mode 4 (r4), the target (r7), hover 0 (r9), region 3 (r10) and the times and approach in f1 to f3.
  support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, 4, &target, 0, 3, kLandMin, kLandMax, 0.0f);
  AddRestAndStand(mind);
  slot->state = kTitleSlotPerching;
}
DETIP_NATIVE(sub_82411C10, meTitleGardenPerchAnimal);

// entitySceneControlPinataTitleGarden_meTitleGardenGoToCursorTarget(inst, index): with a cursor target the animal
// moves to it at urgency 2 (flying when it can), to within twice its size; its next cursor time is drawn. 0 without a
// target.
uint32_t meTitleGardenGoToCursorTarget(Inst* inst, uint32_t index) {
  if (inst->cursorTarget.get() == nullptr) {
    return 0;
  }
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  pinataactor::pinataactorBodyInst_s* const body = AnimalBody(animal);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(animal);
  actor::actorMindGoalListClear(AnimalMind(animal));
  SetStrategyIdle(animal);
  const float size = AnimalSize(body);
  MoveContext move;
  move.isPlayerDirected = 0;
  move.ignoreObstructions = 0;
  move.useFrontPosition = 0;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.ignoreCloseEnoughCheck = 0;
  move.forceGardenRegion = 0;
  move.allowClipping = 0;
  move.obeyNoFlyPeriod = 0;
  move.moveMask = 3;
  move.urgency = 2.0f;
  move.decel = 1;
  move.startMovingQuickly = 1;
  move.radiusThreshold = size * 2.0f;
  move.finishWhenStationary = 1;
  move.makeDestinationSafe = 1;
  move.selectPointGrabFlags = 1;
  move.startFromRun = 1;
  move.ignoreActorOccupancy = 1;
  move.isWillingToCrossBoundaries = 1;
  move.animalStrategy = strategy;
  move.moveMask = MoveMaskOf(animal);
  entity::entityStrategyPinataAnimalMoveToAvatarX(&move, inst->cursorTarget);
  slot->state = kTitleSlotGoingToCursor;
  slot->cursorTime = RandomTime(inst, inst->tuning.cursor);
  return 1;
}
DETIP_NATIVE(sub_82411E30, meTitleGardenGoToCursorTarget);

// entitySceneControlPinataTitleGarden_meTitleGardenCheerAtCursorTarget(inst, index): with a cursor target (and the
// animals not held back) the animal turns to it, plays one of five reactions at random (cheer, disappoint, flirt,
// taunt, scared), waits until it stands and then 1 to 2 seconds. 0 when it does not.
uint32_t meTitleGardenCheerAtCursorTarget(Inst* inst, uint32_t index) {
  avatar::avatarInst_s* const target = inst->cursorTarget;
  if (target == nullptr || inst->cursorHold != 0) {
    return 0;
  }
  Slot* const slot = &inst->slots[index];
  avatar::avatarInst_s* const animal = slot->animal;
  actor::actorMindInst_s* const mind = AnimalMind(animal);
  ml::mlVec pos;
  avatar::avatarPosGet(target, &pos);
  const uint32_t seed = ml::NextRandomSeed();
  const float unit = ml::RandomUnit(seed);
  const int32_t pick = static_cast<int32_t>(unit * kCheerPick);  // 0 to -4
  const char* const transition = kCheerTransitions[-pick];
  actor::actorMindGoalListClear(AnimalMind(animal));
  SetStrategyIdle(animal);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
  AddTransition(mind, transition);
  AddStandAndWait(mind, 1.0f, 2.0f);
  slot->state = kTitleSlotCheering;
  return 1;
}
DETIP_NATIVE(sub_82412030, meTitleGardenCheerAtCursorTarget);

// An empty slot fills with a chance of 0.01 a frame: a random valid tag, its bundles loading.
// Frame rate fix: the original draws the chance every frame, so above 30 fps the garden filled sooner. Drawn once per
// console frame instead.
void meStartLoadingAnimal(Slot* slot, float chance) {
  if (!frame_rate::ConsoleFrameDue() || !RandomChance(chance)) {
    return;
  }
  slot->state = kTitleSlotLoading;
  const int32_t tag = meTitleGardenMakeRandomTag();
  slot->tag = tag;
  char name[stats::kAidTextSize];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &slot->loadUnit.unit, 0, 0);
}

// An idle animal picks what to do by which of its times passed first: leave (also when told to), wave, climb, perch,
// go to the cursor target (unless held back or it cannot), else wander.
void meChooseAnimalPastime(Slot* slot, Inst* inst, uint32_t index) {
  const float clock = inst->base.clock;
  if (clock > slot->leaveTime || slot->leaveNow != 0) {
    meTitleGardenLeaveAnimal(inst, index);
  } else if (clock > slot->waveTime) {
    meTitleGardenWaveToCamera(inst, index);
  } else if (clock > slot->climbTime) {
    meTitleGardenClimbAnimal(inst, index);
  } else if (clock > slot->perchTime) {
    meTitleGardenPerchAnimal(inst, index);
  } else if (!(clock > slot->cursorTime) || inst->cursorHold != 0 || meTitleGardenGoToCursorTarget(inst, index) == 0) {
    meTitleGardenWanderAnimal(inst, index);
  }
}

// entitySceneControlPinataTitleGarden_meTickAnimals(inst): after the start delay, each slot's animal takes the title
// garden's interrupts and its slot steps on: an empty slot may fill, a loaded one makes its animal, a shown one is
// warped in (after the first half second) and becomes idle, an idle one picks a pastime, and a pastime ends back in
// idle once its move or its goals are done; a leaving animal is removed once it has no goals left.
void meTickAnimals(Inst* inst) {
  const float delay = inst->startDelay;
  if (!(delay <= 0.0f)) {
    inst->startDelay = delay - app::appGetDeltaTick();
    return;
  }
  for (uint32_t index = 0; index < kTitleGardenSlots; ++index) {
    Slot* const slot = &inst->slots[index];
    if (slot->animal.get() != nullptr) {
      const entity::interruptMask_s mask = kInterruptMask;
      entity::entityStrategyPinataAnimalInterruptHandleMask(AnimalStrategy(slot->animal), &mask);
    }
    switch (slot->state) {
      case kTitleSlotEmpty:
        meStartLoadingAnimal(slot, kSpawnChance);
        break;
      case kTitleSlotLoading:
        if (asset::assetDbPackageManagerIsUnitLoaded(&slot->loadUnit.unit) != 0) {
          meTitleGardenMakeAnimal(inst, index);
        }
        break;
      case kTitleSlotShowing:
        if (!(inst->base.clock < 0.5f)) {
          const ml::mlVec pos = {kWarpX, 0.0f, kWarpZ};
          support::supportPinataActorPosWarp(slot->animal, &pos);
        }
        support::supportPinataAvatarHideReturn(slot->animal, 0xFFFFFFFFu);
        slot->state = kTitleSlotIdle;
        break;
      case kTitleSlotIdle:
        meChooseAnimalPastime(slot, inst, index);
        break;
      case kTitleSlotWandering: {
        uint32_t reached = 0;
        if (entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategy(slot->animal), &reached) != 0) {
          StopAnimal(slot);
          slot->state = kTitleSlotIdle;
        }
        break;
      }
      case kTitleSlotGoingToCursor: {
        avatar::avatarInst_s* const animal = slot->animal;
        uint32_t reached = 0;
        if (inst->cursorTarget.get() != nullptr && entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategy(animal), &reached) == 0) {
          break;
        }
        actor::actorMindGoalListClear(AnimalMind(slot->animal));
        SetStrategyIdle(animal);
        if (meTitleGardenCheerAtCursorTarget(inst, index) == 0) {
          slot->state = kTitleSlotIdle;
        }
        break;
      }
      case kTitleSlotCheering:
        if (inst->cursorHold != 0) {
          actor::actorMindGoalListClear(AnimalMind(slot->animal));
          slot->state = kTitleSlotIdle;
        } else if (MindIdle(slot->animal)) {
          slot->state = kTitleSlotIdle;
        }
        break;
      case kTitleSlotPerching:
      case kTitleSlotWaving:
      case kTitleSlotClimbing:
        if (MindIdle(slot->animal)) {
          slot->state = kTitleSlotIdle;
        }
        break;
      case kTitleSlotLeaving: {
        avatar::avatarInst_s* const animal = slot->animal;
        if (MindIdle(animal)) {
          RemoveAvatar(animal);
          slot->animal = nullptr;
          slot->state = kTitleSlotEmpty;
        }
        break;
      }
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_82410778, meTickAnimals);

// entitySceneControlPinataTitleGarden_meInstTick(inst): the avatar the title garden's cursor rests on (when its ui is
// not taken) becomes the animals' target once it rested there for the delay; no avatar resets it. The animals tick
// and the controller's clock steps on.
void meInstTick(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  cursor::cursorInst_s* const cursor = scene != nullptr ? scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0) : nullptr;
  if (cursor != nullptr) {
    avatar::avatarInst_s* const target = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(cursor));
    bool reset = true;
    if (target != nullptr && *cursor::cursorUiGetTaken(cursor::cursorInstGetUi(cursor)) == 0) {
      if (target == inst->cursorTarget.get()) {
        reset = false;
      } else {
        const float left = inst->cursorTimer - app::appGetDeltaTick();
        inst->cursorTimer = left;
        if (left > 0.0f) {
          reset = false;
        } else {
          inst->cursorTarget = target;
        }
      }
      if (reset) {
        inst->cursorTimer = inst->tuning.cursorDelay;
      }
    } else {
      inst->cursorTarget = nullptr;
      inst->cursorTimer = inst->tuning.cursorDelay;
    }
  }
  meTickAnimals(inst);
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_82410670, meInstTick);

// The avatar gone (message 160): the main pinata and the cursor target forget it, and a slot holding it lets the
// animal go from this controller and empties.
void meForgetAvatar(Inst* inst, avatar::avatarInst_s* avatar) {
  if (avatar != nullptr) {
    if (avatar == inst->mainAvatar.get()) {
      inst->mainAvatar = nullptr;
    }
    if (avatar == inst->cursorTarget.get()) {
      inst->cursorTarget = nullptr;
    }
  }
  for (Slot& slot : inst->slots) {
    if (avatar != nullptr && avatar == slot.animal.get()) {
      entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(avatar), nullptr);
      slot.animal = nullptr;
      slot.state = kTitleSlotEmpty;
    }
  }
}

// The scene begins (message 163): the main pinata made at the tuning's spot, angles and scale (tag 858 in game mode
// 11, else 868, its budget asked first), the slots held back 6 seconds, and the title garden marked running.
void meBeginTitleGarden(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  const int32_t tag = loc::locGetLanguage() == 11 ? 858 : 868;
  const ml::mlVec pos = inst->tuning.spawnPos;
  const ml::mlRot_s angles = {inst->spawnAngles[0], inst->spawnAngles[1], inst->spawnAngles[2]};
  garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag));
  inst->mainAvatar = spawn::spawn_supportPinataCreateGeneral(scene, &pos, &angles, inst->spawnScale, tag, 0.0f, nullptr);
  inst->startDelay = kStartDelay;
  support::supportCutsceneCameraSetTitleGardenActive(1);
}

// The scene ends (message 167): every slot's animal removed and its bundles freed, then the main pinata removed and
// the title garden marked stopped. The original removes the main pinata with no test for one that is gone already
// (its fields then read from guest address 0); natively that would stop the program, so it is tested.
void meEndTitleGarden(Inst* inst) {
  for (Slot& slot : inst->slots) {
    avatar::avatarInst_s* const animal = slot.animal;
    if (animal != nullptr) {
      RemoveAvatar(animal);
      slot.animal = nullptr;
    }
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&slot.loadUnit.unit);
  }
  if (inst->mainAvatar.get() != nullptr) {
    RemoveAvatar(inst->mainAvatar);
  }
  inst->mainAvatar = nullptr;
  support::supportCutsceneCameraSetTitleGardenActive(0);
}

// entitySceneControlPinataTitleGarden_meInstMessage(inst, msg): an avatar removed (160), the scene's begin (163) and
// end (167), and an animal to show (253, its slot then shows it); every message then goes on to the scene
// controller's handler.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAvatarRemoved:
      meForgetAvatar(inst, AsMsg<entitySceneControlPinataTitleGardenMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgSceneBegin:
      meBeginTitleGarden(inst);
      break;
    case kMsgSceneEnd:
      meEndTitleGarden(inst);
      break;
    case kMsgShowAnimal:
      for (Slot& slot : inst->slots) {
        avatar::avatarInst_s* const animal = slot.animal;
        if (AsMsg<entitySceneControlPinataTitleGardenMsgAvatar_s>(msg)->avatar.get() == animal) {
          slot.state = kTitleSlotShowing;
          support::supportPinataAvatarHideRemove(animal, 0xFFFFFFFFu);
        }
      }
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_82410298, meInstMessage);

}  // namespace

// entitySceneControlPinataTitleGardenClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataTitleGardenClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_824100F8, entitySceneControlPinataTitleGardenClassFuncGet);

void entitySceneControlPinataTitleGardenInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataTitleGarden, entitySceneControlPinataTitleGardenClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
