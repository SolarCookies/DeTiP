// entity_scenecontrol_pinata_hunt, native: the pinata hunt scene controller: a hunter stalks a prey, on the ground, in
// the air or sneaking up on it, catches it sick and fights it, kills it and eats the life sweet it leaves. The
// approaches, chases and the sneak are in entity_scenecontrol_pinata_hunt/.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_eat.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id07.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/ml/ml_serialise.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_dormant.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using namespace hunt;
using Inst = entitySceneControlPinataHuntInst_s;
using Params = entitySceneControlPinataHuntParams_s;
using MoveContext = entityStrategyPinataAnimalMoveContext_s;

// The hunt's modes (the beta's names where known).
constexpr uint32_t kModeGroundApproach = 0;
constexpr uint32_t kModeAirApproach = 1;
constexpr uint32_t kModeSneak = 2;
constexpr uint32_t kModeBothFly = 3;
constexpr uint32_t kModeAirChase = 4;
constexpr uint32_t kModeAirChaseFinal = 5;
constexpr uint32_t kModeSick = 6;
constexpr uint32_t kModeEscape = 7;
constexpr uint32_t kModeFight = 8;
constexpr uint32_t kModeFightPrey = 9;
constexpr uint32_t kModeFightHunter = 10;
constexpr uint32_t kModeInterrupted = 11;
constexpr uint32_t kModeKilled = 12;
constexpr uint32_t kModeEatSweet = 13;
constexpr uint32_t kModeDone = 14;
constexpr uint32_t kModeRemoved = 15;
constexpr uint32_t kModeDisappointed = 16;
constexpr uint32_t kModeWaitForSweet = 17;

constexpr int32_t kFightStateOver = 8;
constexpr int32_t kRegionGarden = 3;
constexpr int32_t kTagLifeSweet = 1353;
constexpr int32_t kTagClassSweet = 21;
constexpr int32_t kTagFlyingHunter = 21;
constexpr int32_t kStrategyHunt = 1105;
constexpr uint32_t kIdParamsHunt = 1125;
constexpr int32_t kStrategyHuntBlocked = 1125;
constexpr int32_t kStrategyIdAnimalAi = 1141;
constexpr int32_t kStrategyIdEscape = 1147;
constexpr uint32_t kAbilityFight = 3;
constexpr uint32_t kAbilityFlee = 4;
constexpr uint32_t kSwitchHunting = 38;
constexpr uint32_t kEventHuntAlert = 383;
constexpr uint32_t kSearchTypeSweets = 10;

constexpr float kFaceSeconds = 5.0f;        // 0x820E6E90: the block of the hunt strategy
constexpr float kTurnSeconds = 2.0f;        // 0x820E6F80
constexpr float kEatSweetSeconds = 20.0f;   // 0x8215C718
constexpr float kHuntBlockSeconds = 10.0f;  // 0x8210A9F4
constexpr float kWaitForSweetSeconds = 40.0f;  // 0x820E6E9C
constexpr float kInitialEatSeconds = 5.0f;     // 0x820E6E90

constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";
constexpr const char* kTransitionEat = "supportPinataActorStateTransition_Eat";
constexpr const char* kTransitionFight = "supportPinataActorStateTransition_Fight";
constexpr const char* kTransitionGroom = "supportPinataActorStateTransition_Groom";
constexpr const char* kTransitionRest = "supportPinataActorStateTransition_Rest";
constexpr const char* kTransitionStandQuick = "supportPinataActorStateTransition_StandQuick";
constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";

// The hunt's interrupt masks (0x820E71F0 to 0x820E722F): the hunter's and the prey's, handled, then tested, while
// stalking (modes 8 to 10 and 12) and otherwise.
constexpr interruptMask_s kHunterTest = {{0x1439F75Fu, 0x20000400u}};           // 0x820E71F0
constexpr interruptMask_s kHunterHandle = {{0x1BC608A0u, 0x200003FFu}};         // 0x820E71F8
constexpr interruptMask_s kPreyTest = {{0x1411D54Bu, 0x20000400u}};             // 0x820E7200
constexpr interruptMask_s kPreyHandle = {{0x1BEE2AB4u, 0x200003FFu}};           // 0x820E7208
constexpr interruptMask_s kHunterStalkingTest = {{0x14000509u, 0x20000000u}};   // 0x820E7210
constexpr interruptMask_s kHunterStalkingHandle = {{0x1BFFFAF6u, 0x200007FFu}}; // 0x820E7218
constexpr interruptMask_s kPreyStalkingTest = {{0x14000509u, 0x20000000u}};     // 0x820E7220
constexpr interruptMask_s kPreyStalkingHandle = {{0x1BFFFAF6u, 0x200007FFu}};   // 0x820E7228

// The messages, by their payloads.
struct AvatarMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

struct ReplaceMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;       // +4 the avatar replaced
  Ptr<avatar::avatarInst_s> replacement;  // +8
};

struct InterruptMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t interrupted;              // +8 answered
};

struct AlertMsg {
  obj::objMsg_s header;
  uint32_t alert;  // +4
};

void meSetMode(Inst* inst, uint32_t mode);
void meCleanUp(Inst* inst, uint32_t remove);
void meSetupApproachMode(Inst* inst, uint32_t mode);
void meSendHuntAlert(Inst* inst);
void meFailedToEatLifeSweet(Inst* inst);

void SetMode(Inst* inst, uint32_t mode) {
  meSetMode(inst, mode);
}

// Whether a word the original tests as a word is set: the bits of a float, so a negative zero counts as set.
bool IsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// A hunt timer counted down by an avatar's step, never below zero. The new value.
float CountDownBy(float& timer, avatar::avatarInst_s* avatar) {
  return CountDown(timer, avatar->_timer.secs);
}

// The mode an update returned taken when it differs.
void TakeMode(Inst* inst, int32_t mode) {
  if (mode != static_cast<int32_t>(inst->mode)) {
    SetMode(inst, static_cast<uint32_t>(mode));
  }
}

// The food source made the hunter's meal: its eater count (bits 23 to 27 of its flags) up by one, the strategy's food
// set and its reference held, and eating begun (mode 2). Whether it began.
bool BeginEating(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags;
  source->flags = (flags & 0xF07FFFFFu) | (((flags & 0xFF800000u) + 0x800000u) & 0x0F800000u);
  strategy->_eat.foodSource = source;
  strategy->_eat.hasOpenedFoodSourceRef = 1;
  strategy->_now.when = 1;
  return entityStrategyPinataAnimalEatBegin(strategy, 2) != 0;
}

// The hunter's view of the prey through the hunter's A* surfaces.
bool HunterSeesPrey(Inst* inst) {
  return scene::sceneVisibilityAStarCheckFromAvatarToAvatar(inst->hunterAvatar, inst->preyAvatar, 1, nullptr, SurfaceTable(inst->hunter)) != 0;
}

// The fight and flee abilities of an avatar switched on or off.
void SetFightAbilities(avatar::avatarInst_s* avatar, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityFight, on);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityFlee, on);
}

// The exclusion zone around the hunt taken down from the A* when it is up (the scene not tested, as in the message
// handler).
void RemoveExclusionZone(Inst* inst) {
  if (inst->addedExclusionZoneAroundPrey == 0) {
    return;
  }
  const entityScenePinataHuntHunterStats_s* const stats = inst->hunterStats;
  if (stats == nullptr) {
    return;
  }
  // IDA (0x823E1040, 0x823E1D60): solid 1 (r6), near 0 (r7) and the data 29 (r8); r5 is left over and unread.
  support::supportPinataAStarDoExclusionZoneCircle(inst->base.scene, &inst->exclusionZoneCentrePos, 0, 1, 0, 29, stats->sneak.tiptoeDist);
  inst->addedExclusionZoneAroundPrey = 0;
}

// An animal's strategy given back by the hunt: no controller, and the animal AI picks something to do.
void ReleaseStrategy(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdAnimalAi) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}

// A random chase length between the hunter's chase seconds.
float RandomChaseSeconds(Inst* inst) {
  const uint32_t seed = NextRandomSeed();
  const entityScenePinataHuntHunterStats_s* const stats = inst->hunterStats;
  const float low = stats->chase.minTime;
  const float range = stats->chase.maxTime - low;
  const float unit = RandomUnit(seed);
  return low + range * unit;
}

// The hunt's avatar slots dropped for an avatar that went away.
void ForgetPrey(Inst* inst) {
  inst->prey = nullptr;
  inst->preyAvatar = nullptr;
}

void ForgetHunter(Inst* inst) {
  inst->hunter = nullptr;
  inst->hunterAvatar = nullptr;
}

// meGetSize(sizeInfo): an instance's and its parameters' sizes (328 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823E0C30, meGetSize);

// entitySceneControlPinataHunt_meInstConstruct(inst, params, isSerialising): a fresh hunt (not when loaded) of the
// hunter after the prey, unless the script says nothing happens or the tutorial keeps the prey from falling sick (0):
// the prey's sickness, its poisoned flag, both avatars out of their fight flags, whether each flies (its juice's
// runtime flag bit 1), both hunt settings, the hunter's eat mode cleared, and each set as the other's opponent. No
// alert sent yet. 1.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  if (isSerialising == 0) {
    avatar::avatarInst_s* const hunter = params->hunter;
    const entityScenePinataHuntHunterStats_s* const hunterStats = HunterStats(hunter);
    avatar::avatarInst_s* const prey = params->prey;
    const entityScenePinataHuntPreyStats_s* const preyStats = PreyStats(prey);
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(hunter);
    avatar::avatarInst_s* const preyActor = prey;
    if (support::supportPinataScriptGetNothingHappens() != 0) {
      return 0;
    }
    avatar::avatarInst_s* const sick = params->prey;
    if (support::supportPinataScriptTutorialPreventsSickness(sick->_pinata.tag, sick->scene) != 0) {
      return 0;
    }
    inst->huntAlert = 0xFFFFFFFFu;
    float sickness = 0.0f;
    inst->preyWasSick = static_cast<uint32_t>(support::supportPinataMsg_Send_GetSick(params->prey, &sickness));
    inst->preyPoisonedFlagSet = BodyFlag(preyActor, kFlagPoisoned);
    avatar::avatarInst_s* const first = params->hunter;
    inst->hunter = first;
    avatar::avatarInst_s* const second = params->prey;
    inst->prey = second;
    inst->hunterAvatar = first;
    inst->preyAvatar = second;
    BodyFlag(first, kFlagFighting) = 0;
    BodyFlag(inst->prey, kFlagFighting) = 0;
    inst->hunterCanFly = (pinatajuice::JuiceOf(inst->hunter)->runtime.hasFlagsTo >> 1) & 1;
    inst->preyCanFly = (pinatajuice::JuiceOf(inst->prey)->runtime.hasFlagsTo >> 1) & 1;
    inst->hunterStats = hunterStats;
    inst->preyStats = preyStats;
    strategy->_eat.mode = 0;
    support::supportPinataMsg_Send_SetOpponent(inst->hunterAvatar, inst->preyAvatar);
    support::supportPinataMsg_Send_SetOpponent(inst->preyAvatar, inst->hunterAvatar);
  }
  inst->lastNode = -1;
  return 1;
}
DETIP_NATIVE(sub_823E0CD0, meInstConstruct);

// entitySceneControlPinataHunt_meInterrupted(inst): whether the hunt was interrupted: the prey's interrupts (unless it
// is already caught) and the hunter's handled with the masks of the hunt's phase (stalking: modes 8 to 10 and 12).
// The hunt is marked interrupted while it is; nonzero when the hunter or the prey was.
int32_t meInterrupted(Inst* inst) {
  const int32_t mode = static_cast<int32_t>(inst->mode);
  const bool stalking = (mode >= 8 && mode <= 10) || mode == 12;
  inst->disappointHunter = 1;
  int32_t preyInterrupted = 0;
  avatar::avatarInst_s* const prey = inst->prey;
  if (prey != nullptr && inst->preyKilled == 0) {
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(prey);
    entityStrategyPinataAnimalInterruptHandleMask(strategy, stalking ? &kPreyStalkingHandle : &kPreyHandle);
    if (entityStrategyPinataAnimalInterruptHandleMask(strategy, stalking ? &kPreyStalkingTest : &kPreyTest) != 0) {
      preyInterrupted = 1;
    }
  }
  avatar::avatarInst_s* const hunter = inst->hunter;
  if (hunter != nullptr) {
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(hunter);
    entityStrategyPinataAnimalInterruptHandleMask(strategy, stalking ? &kHunterStalkingHandle : &kHunterHandle);
    if (entityStrategyPinataAnimalInterruptHandleMask(strategy, stalking ? &kHunterStalkingTest : &kHunterTest) != 0) {
      inst->disappointHunter = 0;
      return 1;
    }
  }
  if (preyInterrupted == 0) {
    inst->disappointHunter = 0;
  }
  return preyInterrupted;
}
DETIP_NATIVE(sub_823E1C20, meInterrupted);

// meInstDestruct(inst): the hunt cleaned up, unless it is in mode 11, 14 or 15.
void meInstDestruct(Inst* inst) {
  const uint32_t mode = inst->mode;
  if (mode == kModeInterrupted || mode == kModeDone || mode == kModeRemoved) {
    return;
  }
  meCleanUp(inst, 0);
}
DETIP_NATIVE(sub_823E0E20, meInstDestruct);

// meSendHuntAlert(inst): once (the handle -1 before), the hunt alert event (383) for the hunted avatar, sent here and
// to the other boxes.
void meSendHuntAlert(Inst* inst) {
  if (static_cast<int32_t>(inst->huntAlert) != -1) {
    return;
  }
  inst->huntAlert = game::gameEventSendCharacterFromTable(kEventHuntAlert, 2, inst->prey, nullptr, nullptr, 1);
  game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, kEventHuntAlert, 2, inst->prey.get(), nullptr, 0);
}
DETIP_NATIVE(sub_823E29B8, meSendHuntAlert);

// meFailedToEatLifeSweet(inst): the hunter remembers failing to eat the life sweet (event 9), and the sweet is removed.
void meFailedToEatLifeSweet(Inst* inst) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  if (hunter == nullptr) {
    return;
  }
  avatar::avatarInst_s* const sweet = inst->lifeSweet;
  if (sweet == nullptr) {
    return;
  }
  requirements::requirementsMemoryRememberEvent(9, hunter, sweet, 1);
  scene::sceneAvatarRemoveInstX(inst->lifeSweet);
}
DETIP_NATIVE(sub_823E2A28, meFailedToEatLifeSweet);

// meCanHunterSeePrey(source, inst): the food source search's test: whether the hunter sees the source's avatar,
// through the hunter's A* surfaces.
int32_t meCanHunterSeePrey(scene::scenePinataFoodSource_s* source, void* data) {
  Inst* const inst = static_cast<Inst*>(data);
  return scene::sceneVisibilityAStarCheckFromAvatarToAvatar(inst->hunterAvatar, source->avatar, 1, nullptr, SurfaceTable(inst->hunter)) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823E2A80, meCanHunterSeePrey);

// Mode 3, both fly: once the hunter has no goals left, a chase follows when a random draw is within the prey's chance
// (less the hunt strategy's drop while the prey's body flag +1060 is set), else the prey is caught sick.
void TickBothFly(Inst* inst) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  if (HasGoal(Mind(hunter))) {
    return;
  }
  float chance = inst->preyStats->chaseProbability;
  if (BodyFlag(inst->prey, kFlagForcedAttack) != 0) {
    const entityStrategyPinataAnimalIdParams_s* const params = entityStrategyPinataAnimalIdParamsGet(AnimalStrategy(hunter), kIdParamsHunt);
    chance -= reinterpret_cast<const HuntParams_s*>(params)->chanceDrop;
  }
  const float draw = RandomUnit(NextRandomSeed());
  SetMode(inst, draw > chance ? kModeSick : kModeAirChase);
}

// Mode 4, the air chase: the pursue delay counts down by the hunter's step, then the chase timer by the prey's.
void TickAirChase(Inst* inst) {
  if (IsSet(inst->chasePursueDelayTimer)) {
    CountDownBy(inst->chasePursueDelayTimer, inst->hunterAvatar);
  }
  if (!(inst->chasePursueDelayTimer > 0.0f) && IsSet(inst->chaseTimer)) {
    CountDownBy(inst->chaseTimer, inst->preyAvatar);
  }
  TakeMode(inst, entityScenecontrolPinataHuntAirUpdateChase(inst));
}

// Mode 6, the prey caught sick: once it has no goals left the hunter turns to face it (no time limit) and it turns to
// face the hunter (2 seconds); then the fight begins.
void TickSick(Inst* inst) {
  avatar::avatarInst_s* const prey = inst->prey;
  actor::actorMindInst_s* const preyMind = Mind(prey);
  if (HasGoal(preyMind)) {
    return;
  }
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  ml::mlVec pos;
  avatar::avatarPosGet(prey, &pos);
  auto* const turn = AsGoal<actor::actorMindGoal_TurnToFacePoint_s>(support::supportPinataActorMindGoalAdd_TurnToFacePointX(hunterMind, &pos, 0));
  turn->extra.tolerance = 0.0f;
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(preyMind, inst->hunterAvatar, kTurnSeconds);
  SetMode(inst, kModeFight);
}

// Mode 17, waiting for the life sweet: while sweets exist and there is a life sweet in the garden, a sweet the hunter
// may eat (its food source exists, is valid and enabled) becomes his meal (the eat sweet timer at 20 seconds, then
// mode 13; failing that, he failed to eat it and the hunt is done). Otherwise the initial eat timer counts down and
// mode 13 follows when it runs out.
void TickWaitForSweet(Inst* inst) {
  if (inst->sweetsCreated != 0) {
    if (inst->lifeSweet == nullptr) {
      SetMode(inst, kModeEatSweet);
      return;
    }
    avatar::avatarInst_s* const hunter = inst->hunter;
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(hunter);
    if (support::supportPinataAvatarGetGardenRegionAtPosition(hunter) != kRegionGarden) {
      meFailedToEatLifeSweet(inst);
      SetMode(inst, kModeDone);
      return;
    }
    scene::scenePinataFoodSource_s* const source = support::supportPinataMsg_Send_GetFoodSource(inst->lifeSweet);
    const uint32_t flags = source->flags;
    if ((flags & scene::kFoodSourceExists) != 0 && (flags & scene::kFoodSourceValid) != 0 && (flags & scene::kFoodSourceEnabled) != 0) {
      if (BodyFlag(inst->hunter, kFlagAirborne) != 0) {
        return;
      }
      if (!BeginEating(strategy, source)) {
        meFailedToEatLifeSweet(inst);
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        strategy->_eat.intendedFoodSource = nullptr;
        SetMode(inst, kModeDone);
        return;
      }
      inst->eatSweetTimer = kEatSweetSeconds;
      SetMode(inst, kModeEatSweet);
      return;
    }
  }
  if (IsSet(inst->initialEatTimer)) {
    CountDownBy(inst->initialEatTimer, inst->hunterAvatar);
  }
  if (!(inst->initialEatTimer > 0.0f)) {
    SetMode(inst, kModeEatSweet);
  }
}

// The meal search of mode 13 once the hunter has finished eating: the closest food source to the kill position he can
// see (by his food requirement: his requirements unit's while he is grown or the unit's tag is 32 or 29, else the
// default requirement), within his stats' food search radius. A life sweet (tag 1353) or a sweet of class 21 becomes
// his meal (the eat sweet timer at 20 seconds); any other source ends the hunt. True when the hunt ends here, false to
// go on to the eat sweet timer.
bool FindSweet(Inst* inst, entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  pinatajuice::pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(hunter);
  const requirements::requirementsManagerUnit_s* const search = juice->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement;
  if (juice->avatar->_pinata.isMature != 0 || (search != nullptr && (search->tag == 32 || search->tag == 29))) {
    requirement = search != nullptr ? search->requirements[2].get() : nullptr;
  } else {
    requirement = requirements::requirementsGetWorkspace()->defaultRequirement;
  }
  inst->eatSweetTimer = 0.0f;
  if (requirement != nullptr) {
    const float radius = stats::statsCommonGetFoodSearchRadius(ActorStats(hunter));
    scene::scenePinataFoodSource_s* const source = scene::scenePinataFoodSourceSearchFindClosestCustom(hunter, &inst->killPosition, nullptr, radius, requirement, 1, kSearchTypeSweets, nullptr, 1, meCanHunterSeePrey, inst);
    if (source != nullptr) {
      avatar::avatarInst_s* const avatar = (source->flags & scene::kFoodSourceTagIsOnAvatar) != 0 ? source->avatar.get() : nullptr;
      const int32_t tag = avatar != nullptr ? avatar->_pinata.tag : 1;
      if (tag != kTagLifeSweet && support::supportPinataTagClassify(tag) != kTagClassSweet) {
        SetMode(inst, kModeDone);
        return true;
      }
      if (!BeginEating(strategy, source)) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
        SetMode(inst, kModeDone);
        return true;
      }
      inst->eatSweetTimer = kEatSweetSeconds;
      return false;
    }
  }
  if (inst->sweetsCreated != 0) {
    SetMode(inst, kModeDone);
    return true;
  }
  return false;
}

// Mode 13, eating the sweets: the total eat timer counts down; outside the garden he failed to eat the life sweet.
// Once he is not eating (or done with it) and is on the ground, an auto trick for the life sweet ends the hunt, as do
// a spent total timer and a met requirement of his food search (the hunt strategy blocked for 5 seconds); else he
// looks for the next sweet. While the eat sweet timer runs it counts down, and the food source is cleaned up when it
// runs out.
void TickEatSweet(Inst* inst) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(hunter);
  bool done = false;
  if (IsSet(inst->totalEatSweetTimer)) {
    CountDownBy(inst->totalEatSweetTimer, inst->hunterAvatar);
  }
  if (support::supportPinataAvatarGetGardenRegionAtPosition(hunter) != kRegionGarden) {
    meFailedToEatLifeSweet(inst);
    SetMode(inst, kModeDone);
    return;
  }
  if (strategy->_eat.foodSource == nullptr) {
    done = true;
  } else {
    uint32_t reached = 0;
    uint32_t abandoned = 0;
    done = entityStrategyPinataAnimalEatTick(strategy, &reached, &abandoned) != 0;
  }
  if (inst->sweetsCreated != 0 && inst->prey != nullptr) {
    inst->prey = nullptr;
    inst->preyAvatar = nullptr;
  }
  if (done && BodyFlag(inst->hunter, kFlagAirborne) == 0) {
    avatar::avatarInst_s* const sweet = inst->lifeSweet;
    if (sweet != nullptr) {
      const uint32_t trick = support::supportPinataAnimalTricksShouldDoAutoTrick(inst->hunter, sweet);
      if (trick != 0) {
        entityBodyPinataAnimalTricksRequestTrick(AnimalBody(inst->hunter), static_cast<int32_t>(trick));  // r5 (1) is left over
        SetMode(inst, kModeDone);
        return;
      }
    }
    if (inst->totalEatSweetTimer == 0.0f) {
      SetMode(inst, kModeDone);
      return;
    }
    avatar::avatarInst_s* const lifeSweet = inst->lifeSweet;
    if (lifeSweet != nullptr) {
      avatar::avatarInst_s* const eater = inst->hunter;
      pinatajuice::pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(eater);
      const requirements::requirementsManagerUnit_s* const search = juice->requirementsUnit;
      garden::gardenMain_s* const garden = juice->garden;
      const requirements::reqAnimal_Structure_s* const first = search != nullptr ? search->requirements[22].get() : nullptr;
      const requirements::reqAnimal_Structure_s* const second = search != nullptr ? search->requirements[23].get() : nullptr;
      if (requirements::requirementsMet(garden, first, lifeSweet, 1, eater, nullptr) != 0 || requirements::requirementsMet(garden, second, inst->lifeSweet, 1, inst->hunter, nullptr) != 0) {
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyHunt, kFaceSeconds);
        SetMode(inst, kModeDone);
        return;
      }
    }
    if (FindSweet(inst, strategy)) {
      return;
    }
  }
  if (!IsSet(inst->eatSweetTimer)) {
    return;
  }
  if (CountDownBy(inst->eatSweetTimer, inst->hunterAvatar) != 0.0f) {
    return;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  SetMode(inst, kModeDone);
}

// Whether a hunt that was saved with a hunter or a prey has lost it to a missing mod (game/tags/tags_dormant.h). A hunter
// who eats needs no prey any more. Native only.
bool SomeoneIsMissing(const Inst* inst) {
  if (!tags::GardenDormant().Any() || inst->mode == kModeDone || inst->mode == kModeRemoved) {
    return false;
  }
  return inst->hunter == nullptr || (inst->prey == nullptr && inst->mode != kModeEatSweet && inst->mode != kModeWaitForSweet);
}

// entitySceneControlPinataHunt_meInstTick(inst): the clock and the net sync, then the prey's state (the tutorial
// keeping it from falling sick ends the hunt; a scare flag on its body scares it away, interrupting the hunt) and the
// interrupts. Then the mode: the approaches, the sneak and the air chases take the mode their update returns, both
// flying draws chase or sickness, a sick prey turns to fight, the fight's modes move on as each fighter's fight ends,
// and the life sweet's modes feed the hunter.
void entitySceneControlPinataHunt_meInstTick(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  SceneControlTick(&inst->base, SceneStep(scene));
  if (SomeoneIsMissing(inst)) {
    SetMode(inst, kModeRemoved);
    return;
  }
  avatar::avatarInst_s* const prey = inst->prey;
  if (prey != nullptr) {
    if (support::supportPinataScriptTutorialPreventsSickness(prey->_pinata.tag, prey->scene) != 0) {
      SetMode(inst, kModeDone);
    } else if (BodyFlag(inst->prey, kFlagScared) != 0) {
      entitySceneControlPinataHuntGroundScarePrey(inst);
      SetMode(inst, kModeInterrupted);
    }
  }
  if (meInterrupted(inst) != 0) {
    SetMode(inst, kModeInterrupted);
  }
  switch (inst->mode) {
    case kModeGroundApproach:
      TakeMode(inst, entityScenecontrolPinataHuntGroundUpdateApproach(inst));
      break;
    case kModeAirApproach:
      TakeMode(inst, entityScenecontrolPinataHuntAirUpdateApproach(inst));
      break;
    case kModeSneak:
      TakeMode(inst, entityScenecontrolPinataHuntUpdateSneak(inst));
      break;
    case kModeBothFly:
      TickBothFly(inst);
      break;
    case kModeAirChase:
      TickAirChase(inst);
      break;
    case kModeAirChaseFinal:
      TakeMode(inst, entityScenecontrolPinataHuntAirUpdateChaseFinal(inst));
      break;
    case kModeSick:
      TickSick(inst);
      break;
    case kModeFight:
      if (support::supportPinataMsg_Send_GetFightState(inst->hunter) == kFightStateOver && (inst->preyWasSick != 0 || support::supportPinataMsg_Send_GetFightState(inst->prey) == kFightStateOver)) {
        SetMode(inst, kModeFightPrey);
      }
      break;
    case kModeFightPrey:
      if (support::supportPinataMsg_Send_GetFightState(inst->hunter) == kFightStateOver) {
        SetMode(inst, kModeFightHunter);
      }
      break;
    case kModeFightHunter:
      if (support::supportPinataMsg_Send_GetFightState(inst->hunter) == kFightStateOver) {
        SetMode(inst, kModeKilled);
      }
      break;
    case kModeEatSweet:
      TickEatSweet(inst);
      break;
    case kModeWaitForSweet:
      TickWaitForSweet(inst);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823E13B0, entitySceneControlPinataHunt_meInstTick);

// entitySceneControlPinataHunt_meInstMessage(inst, msg): the hunt follows its avatars: 159 swaps a replaced one, 160
// drops a removed one (the prey gone ends the hunt unless the hunter eats, the hunter gone always), 163 picks the
// first mode from the prey's sickness and who flies, 167 removes the look at, 173 takes the avatars and their hunt
// settings after a load, 253 takes the life sweet dropped for the prey, 316 and 317 interrupt the hunt for either
// avatar (only the hunter's once the prey is killed), 538 interrupts a hunt before its fight (+8 of the message
// answered). Then the scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 159: {
      ReplaceMsg* const replace = AsMsg<ReplaceMsg>(msg);
      avatar::avatarInst_s* const avatar = replace->avatar;
      if (inst->preyAvatar.get() == avatar) {
        inst->prey = replace->replacement;
        inst->preyAvatar = replace->replacement;
      } else if (inst->hunterAvatar.get() == avatar) {
        inst->hunter = replace->replacement;
        inst->hunterAvatar = replace->replacement;
      }
      break;
    }
    case 160: {
      avatar::avatarInst_s* const gone = AsMsg<AvatarMsg>(msg)->avatar;
      bool over = false;
      if (inst->preyAvatar.get() == gone) {
        if (!IsClient()) {
          entityStrategyPinataAnimalControllerSet(AnimalStrategy(inst->prey), nullptr);
        }
        const uint32_t mode = inst->mode;
        ForgetPrey(inst);
        over = mode != kModeEatSweet && mode != kModeWaitForSweet;
      }
      if (inst->lifeSweet.get() == AsMsg<AvatarMsg>(msg)->avatar.get()) {
        inst->lifeSweet = nullptr;
      }
      if (inst->hunterAvatar.get() == AsMsg<AvatarMsg>(msg)->avatar.get()) {
        RemoveExclusionZone(inst);
        if (!IsClient()) {
          entityStrategyPinataAnimalControllerSet(AnimalStrategy(inst->hunter), nullptr);
        }
        ForgetHunter(inst);
        SetMode(inst, kModeRemoved);
      } else if (over) {
        SetMode(inst, kModeRemoved);
      }
      break;
    }
    case 163: {
      avatar::avatarInst_s* const prey = inst->prey;
      if (inst->preyWasSick != 0) {
        if (inst->preyPoisonedFlagSet != 0) {
          BodyFlag(prey, kFlagPoisoned) = 1;
        }
        BodyFlag(prey, kFlagHuntedSick) = 1;
        SetMode(inst, inst->preyCanFly != 0 ? kModeAirApproach : kModeGroundApproach);
      } else if (inst->hunterCanFly == 0 || inst->preyCanFly == 0) {
        SetMode(inst, kModeSneak);
      } else {
        SetMode(inst, BodyFlag(prey, kFlagAirborne) != 0 ? kModeAirChase : kModeGroundApproach);
      }
      break;
    }
    case 167: {
      scene::sceneLookAt_s* const lookAt = inst->lookat;
      if (lookAt != nullptr) {
        scene::sceneLookAtRemove(lookAt, inst->base.scene);
        inst->lookat = nullptr;
      }
      break;
    }
    case 173: {
      avatar::avatarInst_s* const hunter = inst->hunter;
      if (hunter != nullptr) {
        inst->hunterAvatar = hunter;
        inst->hunterStats = HunterStats(hunter);
      }
      avatar::avatarInst_s* const prey = inst->prey;
      if (prey != nullptr) {
        inst->preyAvatar = prey;
        inst->preyStats = PreyStats(prey);
      }
      break;
    }
    case 253: {
      avatar::avatarInst_s* const prey = inst->preyAvatar;
      if (prey == nullptr || inst->mode != kModeWaitForSweet || inst->sweetsCreated != 0) {
        break;
      }
      avatar::avatarInst_s* const sweet = AsMsg<AvatarMsg>(msg)->avatar;
      if (static_cast<int32_t>(sweet->_pinata.tagClass) != kTagClassSweet || pinatajuice::JuiceOf(sweet)->creator.get() != prey) {
        break;
      }
      inst->lifeSweet = sweet;
      inst->sweetsCreated = 1;
      break;
    }
    case 316:
    case 317: {
      avatar::avatarInst_s* const avatar = AsMsg<AvatarMsg>(msg)->avatar;
      if ((inst->mode != kModeKilled && inst->preyAvatar.get() == avatar) || inst->hunterAvatar.get() == avatar) {
        SetMode(inst, kModeInterrupted);
      }
      break;
    }
    case 538: {
      if (static_cast<int32_t>(inst->mode) >= static_cast<int32_t>(kModeFightPrey)) {
        break;
      }
      InterruptMsg* const question = AsMsg<InterruptMsg>(msg);
      avatar::avatarInst_s* const avatar = question->avatar;
      if (inst->preyAvatar.get() == avatar) {
        if (inst->preyKilled == 0) {
          SetFightAbilities(inst->preyAvatar, 1);
        }
        SetMode(inst, kModeInterrupted);
        ForgetPrey(inst);
      } else if (inst->hunterAvatar.get() == avatar) {
        SetFightAbilities(inst->hunterAvatar, 1);
        SetMode(inst, kModeInterrupted);
        ForgetHunter(inst);
      } else {
        break;
      }
      question->interrupted = 1;
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823E0E48, meInstMessage);

// entitySceneControlPinataHunt_meCleanUp(inst, remove): the hunt's traces undone: the exclusion zone, the hunt alert
// (its ui told, 667), the prey's hunted flag, abilities and controller (unless caught), the hunter's hunting switch,
// abilities and look at, his hunt blocked for 10 seconds, his food let go and controller dropped. The controller
// removes itself when asked.
void meCleanUp(Inst* inst, uint32_t remove) {
  constexpr uint32_t kMsgHuntAlertDone = 667;
  if (inst->addedExclusionZoneAroundPrey != 0 && inst->base.scene != nullptr) {
    RemoveExclusionZone(inst);
  }
  const uint32_t alert = inst->huntAlert;
  if (static_cast<int32_t>(alert) != -1) {
    AlertMsg msg;
    obj::objMsgInit(&msg.header, kMsgHuntAlertDone);
    msg.alert = alert;
    ui::uiSystemMessageHandler(&msg);
    inst->huntAlert = 0xFFFFFFFFu;
  }
  avatar::avatarInst_s* const prey = inst->prey;
  if (prey != nullptr) {
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(prey);
    BodyFlag(prey, kFlagHunted) = 0;
    if (inst->preyKilled == 0) {
      if (inst->preyAvatar != nullptr) {
        SetFightAbilities(inst->preyAvatar, 1);
      }
      ReleaseStrategy(strategy);
    }
    ForgetPrey(inst);
  }
  avatar::avatarInst_s* const hunter = inst->hunter;
  if (hunter != nullptr) {
    if (hunter->_pinata.tag == kTagFlyingHunter) {
      avatar::avatarModelSetSwitchState(hunter, kSwitchHunting, 0);
      support::meSendSwitchState(inst->hunter, kSwitchHunting, 0);
    }
    if (inst->hunterAvatar != nullptr) {
      SetFightAbilities(inst->hunterAvatar, 1);
    }
    avatar::avatarInst_s* const current = inst->hunter;
    scene::sceneLookAt_s* const lookAt = inst->lookat;
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(current);
    if (lookAt != nullptr) {
      scene::sceneLookAtRemove(lookAt, current->scene);
      inst->lookat = nullptr;
    }
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyHuntBlocked, kHuntBlockSeconds);
    entityStrategyPinataAnimalEatReleaseForStrategyId(strategy);
    ReleaseStrategy(strategy);
    ForgetHunter(inst);
  }
  if (remove != 0) {
    scene::sceneControlRemoveInst(&inst->base);
  }
}
DETIP_NATIVE(sub_823E1D38, meCleanUp);

// entitySceneControlPinataHunt_meSetMode(inst, mode): the hunt goes to `mode`, and on to the modes that follow at once:
// the flying hunter's hunting switch off (but for the sneak), both fight abilities off for the fight (8 to 10 and
// killed) and back on otherwise, then the mode's start: the approaches, the sneak, a taunt when the hunter sees the
// prey (else he is disappointed, 16), the air chase, both caught sitting, the prey's escape, the fight, the kill (the
// prey explodes, the hunter waits for the life sweet), the interruption (the prey flees, the hunter is disappointed),
// eating and the end.
void meSetMode(Inst* inst, uint32_t mode) {
  for (;;) {
    if (mode != kModeSneak) {
      avatar::avatarInst_s* const hunter = inst->hunter;
      if (hunter != nullptr && hunter->_pinata.tag == kTagFlyingHunter) {
        avatar::avatarModelSetSwitchState(hunter, kSwitchHunting, 0);
        support::meSendSwitchState(inst->hunter, kSwitchHunting, 0);
      }
    }
    inst->mode = mode;
    const int32_t signedMode = static_cast<int32_t>(mode);
    const uint32_t on = signedMode >= static_cast<int32_t>(kModeFight) && (signedMode <= static_cast<int32_t>(kModeFightHunter) || signedMode == static_cast<int32_t>(kModeKilled)) ? 0u : 1u;
    if (inst->preyAvatar != nullptr && inst->preyKilled == 0) {
      SetFightAbilities(inst->preyAvatar, on);
    }
    if (inst->hunterAvatar != nullptr) {
      SetFightAbilities(inst->hunterAvatar, on);
    }
    switch (inst->mode) {
      case kModeGroundApproach:
      case kModeAirApproach:
        meSetupApproachMode(inst, mode);
        return;
      case kModeSneak:
        if (entityScenecontrolPinataHuntInitSneak(inst) != 0) {
          meSendHuntAlert(inst);
          return;
        }
        mode = kModeDone;
        continue;
      case kModeBothFly: {
        actor::actorMindInst_s* const mind = Mind(inst->hunter);
        if (!HunterSeesPrey(inst)) {
          mode = kModeDisappointed;
          continue;
        }
        actor::actorMindGoalAdd(mind, kGoalGetStanding);
        AddTransitionThenStand(mind, kTransitionTaunt);
        return;
      }
      case kModeAirChase: {
        actor::actorMindInst_s* const mind = Mind(inst->prey);
        actor::actorMindGoalListClear(mind);
        support::supportPinataActorMindGoalAdd_FlyAroundEvadeX(mind, inst->hunter, inst->chaseTimer);
        const float seconds = RandomChaseSeconds(inst);
        inst->chaseTimerStartTime = seconds;
        inst->chaseTimer = seconds;
        inst->chasePursueDelayTimer = inst->hunterStats->chase.pursueDelayTime;
        support::supportPinataActorMindGoalAdd_FlyAroundEvadeX(mind, inst->hunter, seconds);
        return;
      }
      case kModeSick: {
        avatar::avatarInst_s* const hunter = inst->hunter;
        avatar::avatarInst_s* const prey = inst->prey;
        actor::actorMindInst_s* const hunterMind = Mind(hunter);
        actor::actorMindInst_s* const preyMind = Mind(prey);
        actor::actorMindGoalListClear(hunterMind);
        actor::actorMindGoalListClear(preyMind);
        if (BodyFlag(prey, kFlagAirborne) != 0) {
          actor::actorMindGoalAdd(preyMind, kGoalLandImmediately);
        }
        if (BodyFlag(hunter, kFlagAirborne) != 0) {
          actor::actorMindGoalAdd(hunterMind, kGoalLandImmediately);
        }
        return;
      }
      case kModeEscape: {
        entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->prey);
        if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdEscape, &strategy->_selector) != 0) {
          return;
        }
        mode = kModeDone;
        continue;
      }
      case kModeFight:
        if (!HunterSeesPrey(inst)) {
          mode = kModeDisappointed;
          continue;
        }
        AddTransition(Mind(inst->hunter), kTransitionFight);
        if (inst->preyWasSick == 0) {
          AddTransition(Mind(inst->prey), kTransitionFight);
        }
        return;
      case kModeFightPrey:
      case kModeFightHunter:
        support::supportPinataMsg_Send_SetFightState(inst->hunterAvatar, 1);
        if (inst->preyWasSick == 0) {
          support::supportPinataMsg_Send_SetFightState(inst->preyAvatar, inst->mode == kModeFightPrey ? 15u : 11u);
        }
        return;
      case kModeInterrupted: {
        actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
        entityStrategyPinataAnimalEatExitInterrupted(AnimalStrategy(inst->hunter));
        avatar::avatarInst_s* const prey = inst->prey;
        if (prey != nullptr && inst->preyKilled == 0) {
          actor::actorMindInst_s* const preyMind = Mind(prey);
          actor::actorMindGoalListClear(preyMind);
          actor::actorMindGoalAdd(preyMind, kGoalGetStandingQuick);
        }
        if (inst->hunter != nullptr && inst->disappointHunter != 0) {
          actor::actorMindGoalListClear(hunterMind);
          AddTransitionThenStand(hunterMind, kTransitionDisappoint);
          inst->disappointHunter = 0;
        }
        mode = kModeDone;
        continue;
      }
      case kModeKilled: {
        entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->prey);
        avatar::avatarPosGet(inst->preyAvatar, &inst->killPosition);
        inst->preyKilled = 1;
        entityStrategyPinataAnimalControllerSet(strategy, nullptr);
        support::supportPinataActorExplodeAndReconstruct(inst->prey);
        inst->preyAvatar->_fx.didExplosionLeadToItsRemoval = 1;
        meSendHuntAlert(inst);
        mode = kModeWaitForSweet;
        continue;
      }
      case kModeEatSweet: {
        avatar::avatarInst_s* const hunter = inst->hunter;
        if (hunter != nullptr) {
          actor::actorMindInst_s* const mind = Mind(hunter);
          actor::actorMindGoalListClear(mind);
          actor::actorMindGoalAdd(mind, kGoalGetStanding);
        }
        return;
      }
      case kModeDone:
      case kModeRemoved:
        meCleanUp(inst, 1);
        return;
      case kModeDisappointed: {
        avatar::avatarInst_s* const hunter = inst->hunter;
        if (hunter != nullptr && BodyFlag(hunter, kFlagAirborne) == 0) {
          actor::actorMindInst_s* const mind = Mind(hunter);
          actor::actorMindGoalListClear(mind);
          AddTransitionThenStand(mind, kTransitionDisappoint);
        }
        mode = kModeDone;
        continue;
      }
      case kModeWaitForSweet: {
        avatar::avatarInst_s* const hunter = inst->hunter;
        if (hunter != nullptr) {
          actor::actorMindInst_s* const mind = Mind(hunter);
          actor::actorMindGoalListClear(mind);
          actor::actorMindGoalAdd(mind, kGoalGetStanding);
        }
        inst->totalEatSweetTimer = kWaitForSweetSeconds;
        inst->initialEatTimer = kInitialEatSeconds;
        return;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_823E1F10, meSetMode);

// entitySceneControlPinataHunt_meSetupApproachMode(inst, mode): the hunter readies (standing up quickly unless he is
// off the ground) and the prey is marked hunted; on the ground (0) the hunter walks to a point the approach distance
// short of the prey (kept inside the garden's boundary) and faces it, while the prey idles in a random way (eat, rest
// or groom) unless it is sick or its body flag +1060 is set; in the air (1) the hunter pursues the prey for a random
// time. The hunt alert follows. When no point can be found the hunt is done (14).
void meSetupApproachMode(Inst* inst, uint32_t mode) {
  constexpr uint32_t kRegionBoundary = 3;
  avatar::avatarInst_s* const hunter = inst->hunter;
  avatar::avatarInst_s* const prey = inst->prey;
  actor::actorMindInst_s* const hunterMind = Mind(hunter);
  entityStrategyPinataAnimalInst_s* const hunterStrategy = AnimalStrategy(hunter);
  actor::actorMindInst_s* const preyMind = Mind(prey);
  actor::actorMindGoalListClear(hunterMind);
  if (BodyFlag(hunter, kFlagAirborne) == 0) {
    AddTransition(hunterMind, kTransitionStandQuick);
  }
  BodyFlag(prey, kFlagHunted) = 1;
  if (mode == kModeAirApproach) {
    const float seconds = RandomChaseSeconds(inst);
    support::supportPinataActorMindGoalAdd_FlyAroundPursueX(hunterMind, inst->prey, seconds);
  } else if (mode == kModeGroundApproach) {
    ml::mlVec hunterPos;
    ml::mlVec preyPos;
    actor::actorMindGoalListClear(hunterMind);
    if (BodyFlag(hunter, kFlagAirborne) == 0) {
      AddTransition(hunterMind, kTransitionStandQuick);
    }
    avatar::avatarPosGet(inst->prey, &preyPos);
    avatar::avatarPosGet(inst->hunter, &hunterPos);
    const ml::mlVec delta = hunterPos - preyPos;
    const float lengthSquared = LengthSq(delta);
    const float inverse = ml::mlFastInvSqrt(lengthSquared);
    const float distance = inst->hunterStats->chase.tauntDistance;
    ml::mlVec target = preyPos + delta * inverse * distance;
    actor::actorBodyInst_s* const hunterBody = Body(hunter);
    const float size = hunterBody->actor->scale.z * hunterBody->radius * 2.0f;
    // The original passes exclusive 1, region 0 and enabled 0 in r8 to r10 and source 0 on the stack.
    if (support::supportPinataActorStrategyDestinationSelectNearPoint(hunterStrategy, &target, &target, 1, 0, 0, 0, 0.0f, size) == 0) {
      SetMode(inst, kModeDone);
      return;
    }
    hunterPos = {};
    scene::sceneRegionWorkspace_s* const regions = app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(SceneGarden(inst->hunter->scene)));
    if (garden::gardenRegionGetClosestBoundaryPoint(regions, kRegionBoundary, &target, &hunterPos, 0) == 0) {
      target = hunterPos;
    }
    MoveContext move{};
    move.animalStrategy = hunterStrategy;
    move.moveMask = 1;
    move.decel = 1;
    move.isPlayerDirected = 0;
    move.allowClipping = 0;
    move.ignoreActorOccupancy = 0;
    move.isWillingToCrossBoundaries = 0;
    move.startMovingQuickly = 1;
    move.forceGardenRegion = 0;
    move.finishWhenStationary = 1;
    move.ignoreObstructions = 0;
    move.makeDestinationSafe = 0;
    move.useFrontPosition = 0;
    move.selectPointGrabFlags = 1;
    move.moveCloseWhenFail = 0;
    move.failIfCantMatchTargetMoveMode = 0;
    move.obeyNoFlyPeriod = 0;
    move.ignoreCloseEnoughCheck = 0;
    move.startFromRun = 1;
    move.radiusThreshold = -1.0f;
    move.urgency = inst->preyWasSick != 0 ? 2.0f : inst->hunterStats->chase.approachUrgency;
    meMoveToPosition(&move, &target);
    auto* const face = AsGoal<actor::actorMindGoal_TurnToFacePoint_s>(support::supportPinataActorMindGoalAdd_TurnToFacePointX(hunterMind, &preyPos, 0));
    face->extra.tolerance = 0.0f;
    if (inst->preyWasSick == 0 && BodyFlag(inst->prey, kFlagForcedAttack) == 0) {
      const float unit = RandomUnit(NextRandomSeed());
      const uint32_t pick = static_cast<uint32_t>(static_cast<int32_t>(unit * 3.0f));
      if (pick == 0) {
        PinataBody(MindActor(preyMind))->targetAvatar = nullptr;
        AddTransition(preyMind, kTransitionEat);
      } else if (pick == 1) {
        AddTransition(preyMind, kTransitionRest);
      } else if (pick < 3) {
        AddTransition(preyMind, kTransitionGroom);
      }
    }
  }
  meSendHuntAlert(inst);
}
DETIP_NATIVE(sub_823E2590, meSetupApproachMode);

// Makes the look at a read stream finds again: a blank one in the scene's look at points.
template <typename Make>
void SerialiseLookAt(serialise::serialiseStream_s* stream, Ptr<scene::sceneLookAt_s>* field, Make make) {
  constexpr uint32_t kNodeSceneLookAt = 11008;
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeSceneLookAt, "lookat", 1);
    if (node == nullptr) {
      return;
    }
    scene::sceneLookAt_s* const lookAt = make();
    serialise::serialiseStreamReadBeginStructureX2(stream, node, lookAt, "lookat", kNodeSceneLookAt);
    *field = lookAt;
    scene::sceneLookAt_Serialise(stream, lookAt);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  scene::sceneLookAt_s* const lookAt = *field;
  if (lookAt == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, lookAt, "lookat", kNodeSceneLookAt, 1);
  scene::sceneLookAt_Serialise(stream, lookAt);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// entitySceneControlPinataHuntClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataHuntClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataHunt_meInstTick>;
  });
}
DETIP_NATIVE(sub_823E0C48, entitySceneControlPinataHuntClassFuncGet);

// entitySceneControlPinataHuntInst_Serialise(stream, inst): the inst (328 bytes on the guest): hunter, prey, their
// flying, the chase (its timers, position, delay and whether the hunter chases), the sweet eating timers,
// killPosition, preyWasSick, huntWillFail, landTimer, the modes, the sneak's timer, angle and range, the lookat (a read
// stream makes it again in the scene's look ats), disappointHunter, the exclusion zone, preyPoisonedFlagSet,
// sweetsCreated, initialEatTimer, lifeSweet, preyKilled and the huntAlert handle.
int32_t entitySceneControlPinataHuntInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHuntInst_s* inst) {
  using namespace serialise;
  app::appScene_s* const scene = inst->base.scene;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHuntInst_s));
  RWPointer(stream, &inst->hunter, "hunter");
  RWPointer(stream, &inst->prey, "prey");
  RWBool(stream, &inst->hunterCanFly, "hunterCanFly");
  RWBool(stream, &inst->preyCanFly, "preyCanFly");
  RWFloat(stream, &inst->chaseTimerStartTime, "chaseTimerStartTime");
  RWFloat(stream, &inst->chaseTimer, "chaseTimer");
  RWStructure(stream, &inst->chasePos, "chasePos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &inst->chasePursueDelayTimer, "chasePursueDelayTimer");
  RWBool(stream, &inst->chaseHunterChasing, "chaseHunterChasing");
  RWFloat(stream, &inst->eatSweetTimer, "eatSweetTimer");
  RWFloat(stream, &inst->totalEatSweetTimer, "totalEatSweetTimer");
  RWStructure(stream, &inst->killPosition, "killPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &inst->preyWasSick, "preyWasSick");
  RWBool(stream, &inst->huntWillFail, "huntWillFail");
  RWFloat(stream, &inst->landTimer, "landTimer");
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWIntLeaveSuccess(stream, &inst->chaseMode, "chaseMode");
  RWIntLeaveSuccess(stream, &inst->sneakMode, "sneakMode");
  RWFloat(stream, &inst->sneakHideTimer, "sneakHideTimer");
  RWFloat(stream, &inst->sneakHideFacingAngle, "sneakHideFacingAngle");
  RWFloat(stream, &inst->sneakFailureRange, "sneakFailureRange");
  SerialiseLookAt(stream, &inst->lookat, [scene] { return scene::sceneLookAtInsertBlank(app::appSceneGetLookAts(scene)); });
  RWBool(stream, &inst->disappointHunter, "disappointHunter");
  RWBool(stream, &inst->addedExclusionZoneAroundPrey, "addedExclusionZoneAroundPrey");
  RWStructure(stream, &inst->exclusionZoneCentrePos, "exclusionZoneCentrePos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &inst->preyPoisonedFlagSet, "preyPoisonedFlagSet");
  RWBool(stream, &inst->sweetsCreated, "sweetsCreated");
  RWFloat(stream, &inst->initialEatTimer, "initialEatTimer");
  RWPointer(stream, &inst->lifeSweet, "lifeSweet");
  RWBool(stream, &inst->preyKilled, "preyKilled");
  serialiseStreamRW_XuiHandleX(stream, &inst->huntAlert, "huntAlert");
  return 1;
}
DETIP_NATIVE(sub_823E2AD0, entitySceneControlPinataHuntInst_Serialise);

void entitySceneControlPinataHuntInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHunt, entitySceneControlPinataHuntClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHunt), serialise::SerialiseFuncOf<entitySceneControlPinataHuntInst_s, entitySceneControlPinataHuntInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
