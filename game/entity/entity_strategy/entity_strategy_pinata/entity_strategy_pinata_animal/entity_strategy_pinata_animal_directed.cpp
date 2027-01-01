// entity_strategy_pinata_animal_directed, native: the player directing a pinata animal: the directed commands (given,
// accepted, reissued), and the start and end of path callbacks that turn a command into the strategy it asks for.
//
// The commands are _directed's: `wanted` is the command given and waiting to be accepted (stage 1 calls it the pending
// one), `current` the one being carried out and `pending` the last completed one, kept to be given again.

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/ml/ml_serialise.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

namespace fpu = ml::fpu;

constexpr int32_t kStrategyIdNull = 1141;
constexpr int32_t kDirectedIdEnd = 25;     // the directed priority asset ends with this id
constexpr uint32_t kDirectedIds = 25;

constexpr float kGiveTimer = 3.0f;        // 0x8212B3DC: how long a given command waits to be accepted
constexpr float kReissueTimer = 15.0f;    // 0x82109684
constexpr uint32_t kRegionGarden = 3;

// The body's flag bytes the callbacks read or hold.
constexpr uint32_t kBodyTired = 1120;        // set for an animal that may be directed (stage 1: "not a pest", name proposed)
constexpr uint32_t kBodyInGarden = 1139;     // the animal is in the garden
constexpr uint32_t kBodyEatOffered = 1079;   // held for an eat or hunt try
constexpr uint32_t kBodyHuntBlocked = 1078;  // cleared for a hunt try
constexpr uint32_t kBodyDrinkOffered = 1081;
constexpr uint32_t kBodyWeeding = 1163;

constexpr uint32_t kCanPerch = 0x2;         // the juice's runtime flags: the animal can perch
constexpr int32_t kPerchTypes = 0xC3;       // a target of a perch type

// The tag classes (avatarInst_s._pinata.tagClass) the callbacks test.
constexpr int32_t kClassTree = 6;
constexpr int32_t kClassBuilding = 18;
constexpr int32_t kClassHouseBlock = 19;
constexpr int32_t kClassToyPod = 42;
constexpr int32_t kTagDastardos = 402;

// The start and end of path callbacks of each directed id (the static table at 82BF7C50, 16 bytes an id).
struct DirectedEntry {
  entityStrategyPinataAnimalPathCallbackFunc startOfPath;
  entityStrategyPinataAnimalPathCallbackFunc endOfPath;
  int32_t strategyId;
};

const DirectedEntry kDirectedTable[kDirectedIds] = {
    {nullptr, meEndOfPathMateWithTarget, 1141},                                  // 0
    {meStartOfPathEatTargetAtEndOfPath, meEndOfPathEatTarget, 1105},             // 1
    {meStartOfPathHuntTarget, nullptr, 1125},                                    // 2
    {nullptr, meEndOfPathRunAwayScared, 1199},                                   // 3
    {nullptr, meEndOfPathDrinkTarget, 1104},                                     // 4
    {nullptr, meEndOfPathStartFightWithRival, 1141},                             // 5
    {nullptr, meEndOfPathMeetTarget, 1141},                                      // 6
    {meStartOfPathGoInsideHouse, nullptr, 1108},                                 // 7
    {meStartOfPathPerchOnTarget, nullptr, 1100},                                 // 8
    {meStartOfPathGoClimbTree, meEndOfPathSpecialAbilityOnTarget, 1062},         // 9
    {meStartOfPathWeedTarget, nullptr, 1238},                                    // 10
    {meEndOfPathSpecialAbilityOnTarget, nullptr, 1117},                          // 11
    {nullptr, meEndOfPathSpecialAbilityOnTarget, 1115},                          // 12
    {nullptr, meEndOfPathSpecialAbilityOnTarget, 1236},                          // 13
    {meStartOfPathGoInsideGym, nullptr, 1107},                                   // 14
    {meStartOfPathGoInsideMine, nullptr, 1109},                                  // 15
    {meStartOfPathGoInsideHouseBlock, nullptr, 1059},                            // 16
    {meStartOfPathGoInsideProduceShed, nullptr, 1110},                           // 17
    {nullptr, meEndOfPathSpecialAbilityOnTarget, 1087},                          // 18
    {meStartOfPathDistractDastardos, nullptr, 1085},                             // 19
    {nullptr, meEndOfPathSpecialAbilityOnTarget, 1213},                          // 20
    {meEndOfPathSpecialAbilityOnTarget, nullptr, 1093},                          // 21
    {nullptr, meEndOfPathBeHuntedByTarget, 1141},                                // 22
    {nullptr, meEndOfPathUseToyPod, 1229},                                       // 23
    {meStartOfPathInteractWithHelper, nullptr, 1133},                            // 24
};

// The byte the directed function serialiser sets on its first call (0x83E9CE18).
uint8_t gDirectedFunctionRegistered;

// A timer counted down by the actor's step, kept at zero or more (fsel).
float CountDown(float timer, float step) {
  const float left = timer - step;
  return std::max(left, 0.0f);
}

// The original tests a timer's word, not its value.
bool TimerSet(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

// A directed command emptied, in the original's store order.
void CommandClear(entityStrategyPinataAnimalDirectedCommand_s* command) {
  command->isSet = 0;
  command->target = nullptr;
  command->reason = 0;
  command->wp = {};
  command->pendingCount = 0;
  command->expireTimer = 0.0f;
}

// The diet the eat and hunt searches look for: the animal's own (its requirements' eat requirement) when it is mature or
// its requirements are those of tag 32 or 29, else the default one.
const requirements::reqAnimal_Structure_s* SearchDiet(avatar::avatarInst_s* actor) {
  const requirements::requirementsManagerUnit_s* unit = JuiceOf(actor)->requirementsUnit;
  if (static_cast<avatar::avatarInst_s*>(JuiceOf(actor)->avatar)->_pinata.isMature == 0) {
    bool own = false;
    if (unit != nullptr) {
      own = unit->tag == 32 || unit->tag == 29;
    }
    if (!own) {
      return requirements::requirementsGetWorkspace()->defaultRequirement;
    }
  }
  return unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[2]) : nullptr;
}

// The nearest food source of the scene's partition around the animal for a food search (type -1 eat, 2 hunt) on
// target: null for none.
scene::scenePinataFoodSource_s* SearchFood(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t type) {
  scene::scenePinataFoodSourceSearch_s filter{};
  filter.eater = actor;
  filter.requirements = SearchDiet(actor);
  filter.type = type;
  filter.attachedTo = target;
  filter.requirementsData = static_cast<uint32_t>(strategy->_now.when);
  filter.skipInvalid = 1;
  filter.callback = nullptr;
  filter.callbackData = nullptr;
  ml::mlVec pos;
  avatarPosGet(actor, &pos);
  const scene::scenePartitionInst_s* found = entitySceneFindClosestFood(actor->scene, &pos, 64, &filter, FLT_MAX);
  return found != nullptr ? static_cast<scene::scenePinataFoodSource_s*>(static_cast<void*>(found->object)) : nullptr;
}

// A body byte put back as 0 or 1 after a call it was held for.
uint8_t Normalised(uint8_t value) {
  return value != 0 ? 1 : 0;
}

// A strategy tried with the target offered (_selectorTryToDoTargets.avatar) and the block time ignored: the
// selector's result.
int32_t TryToDoWithTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, int32_t strategyId) {
  strategy->_selectorTryToDoTargets.avatar = target;
  entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  const int32_t result = entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  return result;
}

// A strategy tried with a food source offered and the block time ignored: the selector's result.
int32_t TryToDoWithFood(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* food, int32_t strategyId) {
  entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  strategy->_selectorTryToDoTargets.foodSource = food;
  const int32_t result = entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  return result;
}

// The home type of a target's stats (statsAvatarHomeGetType).
uint32_t HomeType(avatar::avatarInst_s* target) {
  return stats::statsAvatarHomeGetType(entityAvatarPinataGetStats(target));
}

}  // namespace

// entityStrategyPinataAnimalDirectedTick(strategy): a given command not accepted in time is dropped (with the current
// one). The last completed command, once the animal is in the garden and its target in the actor's region, counts
// down and is then given again (its count carried over).
void entityStrategyPinataAnimalDirectedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalDirected_s& directed = strategy->_directed;
  if (directed.wanted.isSet != 0 && TimerSet(directed.wanted.expireTimer)) {
    const float timer = CountDown(directed.wanted.expireTimer, actor->_timer.secs);
    directed.wanted.expireTimer = timer;
    if (timer == 0.0f) {
      CommandClear(&directed.current);
      CommandClear(&directed.wanted);
    }
  }
  entityStrategyPinataAnimalDirectedCommand_s* completed = &directed.pending;
  if (completed->isSet == 0 || BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  ml::mlVec targetPos;
  entityStrategyPinataAnimalDirected_meGetTargetPos(&targetPos, completed->target, &completed->wp);
  if (garden::gardenRegionContainsPosition(entitySceneGetRegions(garden::gardenMainGetScene(garden)), &targetPos, kRegionGarden) == 0) {
    return;
  }
  if (!TimerSet(completed->expireTimer)) {
    return;
  }
  const float timer = CountDown(completed->expireTimer, actor->_timer.secs);
  completed->expireTimer = timer;
  if (!(timer == 0.0f)) {
    return;
  }
  entityStrategyPinataAnimalDirectedGive(strategy, actor, completed->target, &completed->wp, completed->reason, JuiceOf(actor)->lastDirectedBy);
  directed.wanted.pendingCount = completed->pendingCount;
  CommandClear(completed);
}
DETIP_NATIVE(sub_82436EC8, entityStrategyPinataAnimalDirectedTick);

// entityStrategyPinataAnimalDirectedGive(strategy, actor, target, pos, command, flag): a command (at target, or at pos
// without one) made the given one, waiting 3 seconds to be accepted; the actor and the target take the command's flag
// (the box that directed them). A command to the animal itself is ignored.
void entityStrategyPinataAnimalDirectedGive(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, const ml::mlVec* pos, int32_t command, uint8_t flag) {
  if (actor == target) {
    return;
  }
  JuiceOf(actor)->lastDirectedBy = flag;
  if (target != nullptr) {
    JuiceOf(target)->lastDirectedBy = flag;
  }
  avatar::avatarInst_s* self = Actor(strategy);
  const int32_t tagClass = TagClass(self);
  bool lookUp = true;
  if (tagClass == 0 || tagClass == 2) {
    actor::actorBodyInst_s* body = ActorBody(self);
    lookUp = body == nullptr || BodyFlag(body, kBodyTired) != 0;
  }
  if (lookUp) {
    // The target's position is worked out into a local nothing reads, as in the original.
    ml::mlVec unused;
    entityStrategyPinataAnimalDirected_meGetTargetPos(&unused, target, pos);
  }
  entityStrategyPinataAnimalDirectedCommand_s& wanted = strategy->_directed.wanted;
  wanted.target = target;
  wanted.isSet = 1;
  if (pos != nullptr) {
    wanted.wp = *pos;
  }
  wanted.reason = command;
  wanted.expireTimer = kGiveTimer;
}
DETIP_NATIVE(sub_82437050, entityStrategyPinataAnimalDirectedGive);

// entityStrategyPinataAnimalDirectedAccept(strategy): the given command becomes the current one.
void entityStrategyPinataAnimalDirectedAccept(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_directed.current = strategy->_directed.wanted;
  CommandClear(&strategy->_directed.wanted);
}
DETIP_NATIVE(sub_82437110, entityStrategyPinataAnimalDirectedAccept);

// entityStrategyPinataAnimalDirectedCompletedTryReissueAsPending(strategy): a current command issued fewer than 3 times
// is kept as the completed one, to be given again in 15 seconds; the current one is emptied.
void entityStrategyPinataAnimalDirectedCompletedTryReissueAsPending(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalDirectedCommand_s* current = &strategy->_directed.current;
  entityStrategyPinataAnimalDirectedCommand_s* completed = &strategy->_directed.pending;
  if (static_cast<uint32_t>(current->pendingCount) >= 3) {
    return;
  }
  *completed = *current;
  const int32_t count = completed->pendingCount;
  completed->isSet = 1;
  completed->pendingCount = count + 1;
  completed->expireTimer = kReissueTimer;
  if (current->isSet != 0) {
    CommandClear(current);
  }
}
DETIP_NATIVE(sub_82437198, entityStrategyPinataAnimalDirectedCompletedTryReissueAsPending);

// entityStrategyPinataAnimalDirectedGetWp(strategy, out): the current command's way point (its target's position, or
// its own), and 1; 0 without a current command.
int32_t entityStrategyPinataAnimalDirectedGetWp(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  const entityStrategyPinataAnimalDirectedCommand_s& current = strategy->_directed.current;
  if (current.isSet == 0) {
    return 0;
  }
  if (avatar::avatarInst_s* target = current.target; target != nullptr) {
    avatarPosGet(target, out);
    return 1;
  }
  *out = current.wp;
  return 1;
}
DETIP_NATIVE(sub_82437260, entityStrategyPinataAnimalDirectedGetWp);

// meEndOfPathMateWithTarget(strategy, actor, target, strategyId): two animals (class 0), the actor mature, mate; 1
// when it started.
int32_t meEndOfPathMateWithTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, [[maybe_unused]] int32_t strategyId) {
  if (TagClass(actor) != 0 || TagClass(target) != 0 || actor->_pinata.isMature == 0) {
    return 0;
  }
  const uint8_t flag = JuiceOf(actor)->lastDirectedBy;
  return entityStrategyPinataAnimalMate(strategy, target, flag) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824372E0, meEndOfPathMateWithTarget);

// meEndOfPathEatTarget(strategy, actor, target, strategyId): food the search finds on a target of a class other than an
// animal's is offered to the strategy (the body's eat flag held for the call, _next.when set); 1 when it was taken.
int32_t meEndOfPathEatTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) == 0) {
    return 0;
  }
  scene::scenePinataFoodSource_s* food = SearchFood(strategy, actor, target, -1);
  if (food == nullptr) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint8_t saved = BodyFlag(body, kBodyEatOffered);
  BodyFlag(body, kBodyEatOffered) = 1;
  entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  strategy->_next.when = 1;
  strategy->_selectorTryToDoTargets.foodSource = food;
  const int32_t result = entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  BodyFlag(body, kBodyEatOffered) = Normalised(saved);
  return result != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437348, meEndOfPathEatTarget);

// meEndOfPathDrinkTarget(strategy, actor, target, strategyId): the drink source nearest a target of a class other than
// an animal's is offered to the strategy (the body's drink flag held for the call); 1 when it was taken.
int32_t meEndOfPathDrinkTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) == 0) {
    return 0;
  }
  scene::scenePinataFoodSource_s* source = support::supportPinataAvatarDrinkGetClosestDrinkSourceFromAvatar(actor, target);
  if (source == nullptr) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint8_t saved = BodyFlag(body, kBodyDrinkOffered);
  BodyFlag(body, kBodyDrinkOffered) = 1;
  const int32_t result = TryToDoWithFood(strategy, source, strategyId);
  BodyFlag(body, kBodyDrinkOffered) = Normalised(saved);
  return result != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437498, meEndOfPathDrinkTarget);

// meStartOfPathHuntTarget(strategy, actor, target, strategyId): prey the search finds near the animal is offered to
// the strategy (the body's eat flag set and its hunt block cleared for the call); 1 when it was taken.
int32_t meStartOfPathHuntTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  scene::scenePinataFoodSource_s* prey = SearchFood(strategy, actor, target, 2);
  if (prey == nullptr) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint8_t savedEat = BodyFlag(body, kBodyEatOffered);
  const uint8_t savedBlock = BodyFlag(body, kBodyHuntBlocked);
  BodyFlag(body, kBodyHuntBlocked) = 0;
  BodyFlag(body, kBodyEatOffered) = 1;
  const int32_t result = TryToDoWithFood(strategy, prey, strategyId);
  BodyFlag(body, kBodyEatOffered) = Normalised(savedEat);
  BodyFlag(body, kBodyHuntBlocked) = Normalised(savedBlock);
  return result != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437538, meStartOfPathHuntTarget);

// meEndOfPathRunAwayScared(strategy, actor, target, strategyId): an animal the target naturally scares is told to be
// scared of it and offered the strategy; the selector's result, 0 when it is not scared.
int32_t meEndOfPathRunAwayScared(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  float scaredDistance = 0.0f;
  const float distance = avatar::avatarPosGetDistanceToAvatar(actor, target);
  if (support::supportPinataAnimalScareNaturalFearIsEligable(actor, target, distance, &scaredDistance) == 0) {
    return 0;
  }
  ml::mlVec pos;
  avatarPosGet(target, &pos);
  support::supportPinataMsg_Send_SetScared(actor, &pos, target, 1, scaredDistance);
  entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  return entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
}
DETIP_NATIVE(sub_82437690, meEndOfPathRunAwayScared);

// meEndOfPathStartFightWithRival(strategy, actor, rival, strategyId): two animals in the garden with animosity between
// them, the rival of class 0 or 2 and fights enabled in the scene (its pinata workspace's controllers), fight (class
// 0) or attack (class 2); 1 when it started.
int32_t meEndOfPathStartFightWithRival([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* rival, [[maybe_unused]] int32_t strategyId) {
  const int32_t tagClass = TagClass(rival);
  if (support::supportPinataActorAnimosityIsEligable(actor, rival) == 0) {
    return 0;
  }
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0 || BodyFlag(ActorBody(rival), kBodyInGarden) == 0) {
    return 0;
  }
  if (tagClass != 0 && tagClass != 2) {
    return 0;
  }
  if (entityScenePinataHasControllers(actor->scene) == 0) {
    return 0;
  }
  obj::objInst_s* started = nullptr;
  if (tagClass == 0) {
    started = support::supportPinataAnimalTryToFight(actor, rival, kStrategyIdNull);
  } else if (tagClass == 2) {
    started = support::supportPinataActorTryToAttack(actor, rival, kStrategyIdNull, 0);
  }
  return started != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82437728, meEndOfPathStartFightWithRival);

// meEndOfPathMeetTarget(strategy, actor, target, strategyId): an animal (class 0) tries to meet the target.
int32_t meEndOfPathMeetTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(actor) != 0) {
    return 0;
  }
  return support::supportPinataActorStrategyTryToMeetTarget(strategy, target);
}
DETIP_NATIVE(sub_82437808, meEndOfPathMeetTarget);

// meEndOfPathBeHuntedByTarget(strategy, actor, target, strategyId): the target, a pest or an animal of class 0 or 2 in
// the garden, hunts the animal when it can meet and eat it: a hunt controller made for both, both strategies switched
// to Null. 1 when the hunt started.
int32_t meEndOfPathBeHuntedByTarget([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, [[maybe_unused]] int32_t strategyId) {
  if (TagClass(actor) != 0 || TagClass(target) != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (body != nullptr && BodyFlag(body, kBodyTired) == 0) {
    return 0;
  }
  if (support::supportPinataTagIsPest(Tag(target)) == 0) {
    if (BodyFlag(ActorBody(target), kBodyInGarden) == 0) {
      return 0;
    }
    if (support::supportPinataTagIsPest(Tag(target)) != 0) {
      return 0;
    }
    const int32_t tagClass = TagClass(target);
    if (tagClass != 0 && tagClass != 2) {
      return 0;
    }
    actor::actorBodyInst_s* targetBody = ActorBody(target);
    if (targetBody == nullptr || BodyFlag(targetBody, kBodyTired) != 0) {
      return 0;
    }
  }
  if (support::supportPinataMsg_Send_IsAvailableToMeet(target) == 0 || support::supportPinataAnimalCanEatAvatarEx(target, actor, 0) == 0) {
    return 0;
  }
  avatar::avatarInst_s* controller = support::supportPinataHuntCreateController(target, actor);
  if (controller == nullptr) {
    return 0;
  }
  for (avatar::avatarInst_s* avatar : {actor, target}) {
    // An animal in a scene changes strategy now; one outside only has its initial strategy set.
    entityStrategyPinataAnimalInst_s* other = ActorStrategy(avatar);
    if (Actor(other)->scene != nullptr) {
      actor::actorStrategyInstSetStrategyId(&other->_strategy, kStrategyIdNull);
    } else {
      other->_strategy.initialStrategyId = kStrategyIdNull;
    }
  }
  entityStrategyPinataAnimalControllerSet(ActorStrategy(actor), controller);
  entityStrategyPinataAnimalControllerSet(ActorStrategy(target), controller);
  return 1;
}
DETIP_NATIVE(sub_82437828, meEndOfPathBeHuntedByTarget);

// meEndOfPathUseToyPod(strategy, actor, target, strategyId) (name proposed: the UseToyPod entry of the callback table):
// an animal (class 0) that may be directed, at a toy pod (class 42) that is ready (its stats' +840 is 1), is offered
// the strategy with the pod as its target. The selector's result.
int32_t meEndOfPathUseToyPod(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(actor) != 0 || TagClass(target) != kClassToyPod) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (body != nullptr && BodyFlag(body, kBodyTired) == 0) {
    return 0;
  }
  if (statsCommonGetStaysForObject(entityAvatarPinataGetStats(target)) != 1) {
    return 0;
  }
  strategy->_selectorTryToDoTargets.avatar = target;
  const int32_t result = entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  return result;
}
DETIP_NATIVE(sub_82437988, meEndOfPathUseToyPod);

// meStartOfPathGoInsideHouse(strategy, actor, target, strategyId): a building (class 18) of home type 0 or 1 is offered
// as the target. The selector's result, 0 for anything else.
int32_t meStartOfPathGoInsideHouse(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) != kClassBuilding || HomeType(target) >= 2) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437A40, meStartOfPathGoInsideHouse);

// meStartOfPathGoInsideProduceShed(strategy, actor, target, strategyId): an animal (class 0) whose produce shed is not
// busy goes into a building of home type 4 whose tag is the shed's. The selector's result, else 0.
int32_t meStartOfPathGoInsideProduceShed(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(actor) != 0) {
    return 0;
  }
  const stats::statsCommon_s* shed = Stats(actor);
  if (statsCommonGetProduceShedTag(shed) == 1 || TagClass(target) != kClassBuilding) {
    return 0;
  }
  if (HomeType(target) != 4 || statsCommonGetProduceShedTag(shed) != Tag(target)) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437AC8, meStartOfPathGoInsideProduceShed);

// meStartOfPathGoInsideGym(strategy, actor, target, strategyId): a building (class 18) of home type 2 is offered as the
// target. The selector's result, else 0.
int32_t meStartOfPathGoInsideGym(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) != kClassBuilding || HomeType(target) != 2) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437B90, meStartOfPathGoInsideGym);

// meStartOfPathGoClimbTree(strategy, actor, target, strategyId): a tree (class 6) is offered as the target.
int32_t meStartOfPathGoClimbTree(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) != kClassTree) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437C18, meStartOfPathGoClimbTree);

// meStartOfPathGoInsideHouseBlock(strategy, actor, target, strategyId): a house block (class 19) is offered as the
// target.
int32_t meStartOfPathGoInsideHouseBlock(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) != kClassHouseBlock) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437C88, meStartOfPathGoInsideHouseBlock);

// meStartOfPathGoInsideMine(strategy, actor, target, strategyId): a building (class 18) of home type 3 is offered as
// the target.
int32_t meStartOfPathGoInsideMine(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(target) != kClassBuilding || HomeType(target) != 3) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId);
}
DETIP_NATIVE(sub_82437CF8, meStartOfPathGoInsideMine);

// meStartOfPathEatTargetAtEndOfPath(strategy, actor, target, strategyId): 1 when the animal can eat the target and the
// target is not an animal (class 0).
int32_t meStartOfPathEatTargetAtEndOfPath([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, [[maybe_unused]] int32_t strategyId) {
  if (support::supportPinataAnimalCanEatAvatarEx(actor, target, 1) == 0) {
    return 0;
  }
  return TagClass(target) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437D80, meStartOfPathEatTargetAtEndOfPath);

// meStartOfPathPerchOnTarget(strategy, actor, target, strategyId): 1 when the animal goes to a perch of its target
// group.
int32_t meStartOfPathPerchOnTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, [[maybe_unused]] avatar::avatarInst_s* target, int32_t strategyId) {
  return meGoToPerch(strategy, actor, strategyId) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437DE8, meStartOfPathPerchOnTarget);

// meStartOfPathDistractDastardos(strategy, actor, target, strategyId): Dastardos (tag 402), with the animal's special
// ability on (and unlimited or used) and its ability 4, is offered as the target; 1 when it was taken.
int32_t meStartOfPathDistractDastardos(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (Tag(target) != kTagDastardos) {
    return 0;
  }
  const entityBodyPinataAnimalSpecialAbility_s& ability = AnimalBody(actor)->_specialAbility;
  if (ability.hasSpecialAbility == 0) {
    return 0;
  }
  if (ability.hasUnlimitedUses == 0 && ability.usageCount == 0) {
    return 0;
  }
  if (support::supportPinataSpecialAbilityGetAbilityId(actor) != 4) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437E18, meStartOfPathDistractDastardos);

// meEndOfPathSpecialAbilityOnTarget(strategy, actor, target, strategyId): the target offered; 1 when it was taken.
int32_t meEndOfPathSpecialAbilityOnTarget(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  return TryToDoWithTarget(strategy, target, strategyId) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437EC0, meEndOfPathSpecialAbilityOnTarget);

// meStartOfPathWeedTarget(strategy, actor, target, strategyId): the target offered; when it was taken the body's
// weeding flag is set. 1 when it was taken.
int32_t meStartOfPathWeedTarget(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TryToDoWithTarget(strategy, target, strategyId) == 0) {
    return 0;
  }
  BodyFlag(ActorBody(Actor(strategy)), kBodyWeeding) = 1;
  return 1;
}
DETIP_NATIVE(sub_82437F18, meStartOfPathWeedTarget);

// meStartOfPathInteractWithHelper(strategy, actor, target, strategyId) (name proposed: the InteractWithHelper entry of
// the callback table): an animal (class 0) and a helper (class 2) target, offered; 1 when it was taken.
int32_t meStartOfPathInteractWithHelper(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId) {
  if (TagClass(actor) != 0 || TagClass(target) != 2) {
    return 0;
  }
  return TryToDoWithTarget(strategy, target, strategyId) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82437F98, meStartOfPathInteractWithHelper);

// meGoToPerch(strategy, actor, strategyId): an animal that can perch, whose current target's group has a target of a
// perch type, offers the strategy with the group held in _selectorTryToDoTargets.handle (the group's handle taken when
// it is a new one); the handle is released after the try. 1 when it was taken.
int32_t meGoToPerch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t strategyId) {
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kCanPerch) == 0) {
    return 0;
  }
  ds::dsHandleUnit_s* group = support::supportPinataMsg_Send_GetTargetGroup(strategy->_now.target);
  if (group == nullptr) {
    return 0;
  }
  auto* perches = static_cast<scene::scenePinataTargetGroupUnit_s*>(static_cast<void*>(group->object));
  if (perches == nullptr) {
    return 0;
  }
  auto* entry = reinterpret_cast<const Ptr<ds::dsHandleUnit_s>*>(static_cast<const uint8_t*>(perches->targetList.base));
  auto* end = reinterpret_cast<const Ptr<ds::dsHandleUnit_s>*>(static_cast<const uint8_t*>(perches->targetList.top));
  if (entry >= end) {
    return 0;
  }
  for (;;) {
    ds::dsHandleUnit_s* handle = *entry;
    // A null handle has no target; the original reads its type from guest address 20 then (a stage 1 oddity).
    const scene::scenePinataTarget_s* perch = handle != nullptr ? static_cast<const scene::scenePinataTarget_s*>(static_cast<void*>(handle->object)) : nullptr;
    if (perch != nullptr && (perch->type & kPerchTypes) != 0) {
      break;
    }
    ++entry;
    if (!(entry < end)) {
      return 0;
    }
  }
  if (*entry == nullptr) {
    return 0;
  }
  Ptr<ds::dsHandleUnit_s>& held = strategy->_selectorTryToDoTargets.handle;
  ds::dsHandleWorkspace_s* handles = entityScenePinataTargetHandles(Actor(strategy)->scene);
  entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  if (group != held) {
    if (held != nullptr) {
      ds::dsHandleUnit_s* release = held;
      ds::dsHandleCompare(handles, &release);
      held = release;
    }
    ++group->refCount;
    held = group;
  }
  const int32_t result = entityStrategyPinataSelectorTryToDo(strategy, strategyId, &strategy->_selector);
  ds::dsHandleUnit_s* release = held;
  ds::dsHandleCompare(handles, &release);
  held = release;
  return result != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82438028, meGoToPerch);

// entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks(strategy): the start and end of path callbacks of the
// directed priority asset's ids appended to the strategy's path callbacks, in the asset's order.
void entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks(entityStrategyPinataAnimalInst_s* strategy) {
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid("directedpriority", aid);
  const auto* data = static_cast<const entityStrategyPinataAnimalDirectedPriority_s*>(asset::assetManOpen_821D1CD0(aid));
  if (data != nullptr) {
    ds::dsList2_s* list = &strategy->_directed.pathCallbacks;
    for (const int32_t directedId : data->ids) {
      if (directedId == kDirectedIdEnd) {
        break;
      }
      if (list->top == list->max) {
        ds::meRealloc(list, list->allocSize);
      }
      auto* slot = reinterpret_cast<entityStrategyPinataAnimalDirectedPathCallback_s*>(static_cast<uint8_t*>(list->top));
      list->listSize = static_cast<uint16_t>(list->listSize + 1);
      list->top = static_cast<uint8_t*>(list->top) + list->blockSize;
      const DirectedEntry& entry = kDirectedTable[directedId];
      slot->directedId = directedId;
      slot->startOfPath = entry.startOfPath;
      slot->endOfPath = entry.endOfPath;
      slot->strategyId = entry.strategyId;
    }
  }
  asset::assetManCloseData(data);
}
DETIP_NATIVE(sub_82438150, entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks);

// entityStrategyPinataAnimalDirected_meGetTargetPos(out, target, pos) (name proposed): where a command leads: the
// target's interact position, or pos without a target.
void entityStrategyPinataAnimalDirected_meGetTargetPos(ml::mlVec* out, avatar::avatarInst_s* target, const ml::mlVec* pos) {
  if (target != nullptr) {
    float radius = 0.0f;
    support::supportPinataAvatarGetInteractPosAndRadius(target, out, &radius, 1);
    return;
  }
  *out = *pos;
}
DETIP_NATIVE(sub_82438250, entityStrategyPinataAnimalDirected_meGetTargetPos);

// entityStrategyPinataAnimalDirectedId_Common_Structure_Serialise(stream, common): what the directed ids share (8
// bytes): directedId, sizeOf.
int32_t entityStrategyPinataAnimalDirectedId_Common_Structure_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedId_Common_Structure_s* common) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalDirectedId_Common_Structure_s)));
  serialise::RWInt(stream, &common->directedId, "directedId");
  serialise::RWInt(stream, &common->sizeOf, "sizeOf");
  return 1;
}
DETIP_NATIVE(sub_824382B8, entityStrategyPinataAnimalDirectedId_Common_Structure_Serialise);

// entityStrategyPinataAnimalDirectedId_Null_Structure_Serialise(stream, directed): the Null directed id (8 bytes):
// common.
int32_t entityStrategyPinataAnimalDirectedId_Null_Structure_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedId_Null_Structure_s* directed) {
  constexpr uint32_t kNodeCommon = static_cast<uint32_t>(-22531);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalDirectedId_Null_Structure_s)));
  serialise::RWStructure(stream, &directed->common, "common", kNodeCommon, 1, entityStrategyPinataAnimalDirectedId_Common_Structure_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824383A8, entityStrategyPinataAnimalDirectedId_Null_Structure_Serialise);

// entityStrategyPinataAnimalDirectedFunction_Serialise(stream, function): a directed callback entry (16 bytes): its
// directedId and strategyId (whose result is not kept). The first call marks the serialiser registered.
int32_t entityStrategyPinataAnimalDirectedFunction_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedFunction_s* function) {
  if (gDirectedFunctionRegistered == 0) {
    gDirectedFunctionRegistered = 1;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalDirectedFunction_s)));
  serialise::RWInt(stream, &function->directedId, "directedId");
  serialise::RWIntLeaveSuccess(stream, &function->strategyId, "strategyId");
  return 1;
}
DETIP_NATIVE(sub_82438470, entityStrategyPinataAnimalDirectedFunction_Serialise);

// entityStrategyPinataAnimalDirectedCommand_Serialise(stream, command): a directed command (32 bytes): isSet, target,
// wp, reason, expireTimer, pendingCount.
int32_t entityStrategyPinataAnimalDirectedCommand_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedCommand_s* command) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalDirectedCommand_s)));
  serialise::RWBool(stream, &command->isSet, "isSet");
  serialise::RWPointer(stream, &command->target, "target");
  serialise::RWStructure(stream, &command->wp, "wp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWIntLeaveSuccess(stream, &command->reason, "reason");
  serialise::RWFloat(stream, &command->expireTimer, "expireTimer");
  serialise::RWInt(stream, &command->pendingCount, "pendingCount");
  return 1;
}
DETIP_NATIVE(sub_82438570, entityStrategyPinataAnimalDirectedCommand_Serialise);

}  // namespace detip::native::entity
