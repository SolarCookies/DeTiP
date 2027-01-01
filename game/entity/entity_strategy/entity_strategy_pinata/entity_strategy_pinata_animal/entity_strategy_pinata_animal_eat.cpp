// entity_strategy_pinata_animal_eat, native: a pinata animal eating: finding a food source, walking to it and claiming
// it, the messages about food going away, logging an eat (what it does to the eater, and whether it can now evolve),
// and leaving off.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_strategy/entity_strategy_pending_eat.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/variants/variant_change.h"
#include "game/modding/variants/variant_meals.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/astar/astar_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/sweet_tags.h"
#include "game/tags/tags_dormant.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::entity {

using namespace strategy;
using scene::scenePinataFoodSource_s;

namespace {

// The eat's modes (entityStrategyPinataAnimalEat_meSetMode).
constexpr uint32_t kModeEat = 1;
constexpr uint32_t kModeApproach = 2;   // walking to the food
constexpr uint32_t kModeFetch = 3;      // walking to what the food is attached to
constexpr uint32_t kModeFightWait = 4;  // fighting for food on an attached avatar, waiting for the fight to start
constexpr uint32_t kModeFight = 5;
constexpr uint32_t kModeWon = 6;        // cheering, then back to the approach
constexpr uint32_t kModeChew = 7;
constexpr uint32_t kModeBite = 8;
constexpr uint32_t kModeDone = 9;
constexpr uint32_t kModeCoughUp = 11;

// The pinata body flag bytes the eat reads (their guest offset less 0x410).
constexpr uint32_t kFlagPreyHeld = 12;   // +1052 an animal prey is held in the air
constexpr uint32_t kFlagNoGrowth = 72;   // +1112
constexpr uint32_t kFlagTired = 80;      // +1120

// The food requirements in the actor's requirement set, by requirement id ("likesfood" is id 20 in the names at
// 0x82BA6D68), and the happy meter event each gives.
constexpr uint32_t kRequirementLikesFood = 20;
constexpr uint32_t kRequirementLovesFood = 21;
constexpr uint32_t kRequirementDislikesFood = 22;
constexpr uint32_t kRequirementHatesFood = 23;
constexpr uint32_t kRequirementEat = 2;
constexpr uint32_t kHappyEventLikesFood = 7;
constexpr uint32_t kHappyEventLovesFood = 8;
constexpr uint32_t kHappyEventDislikesFood = 9;
constexpr uint32_t kHappyEventHatesFood = 10;
constexpr uint32_t kHappyEventOwnValue = 32000;  // the event's value taken from the species' table

constexpr uint32_t kMsgActionEvent = 11;         // the bite anim event (69) at its action's kind
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgLetFoodGo = 167;
constexpr uint32_t kMsgFoodClaimed = 286;        // +4 the eater, 0 when given up (receivers only test it, so natively 1 or 0)
constexpr uint32_t kMsgOwnerGoneA = 316;
constexpr uint32_t kMsgOwnerGoneB = 317;
constexpr uint32_t kMsgSourceEaten = 322;
constexpr uint32_t kMsgIsBeingEaten = 343;       // the answer at +4
constexpr uint32_t kMsgBiteLeft = 343;           // asked of the food after a bite: +4 nonzero while there is more to eat
constexpr uint32_t kMsgSendGrowthSpurt = 510;    // objMsgId_PinataActor_SendGrowthSpurt
constexpr uint32_t kMsgHappyMeterEvent = 517;    // objMsgId_PinataActor_HappyMeterEvent: +4 the event, +8 its value
constexpr uint32_t kMsgSweetNSourMeterEvent = 519;  // objMsgId_PinataActor_SweetNSourMeterEvent: +4 the event, +8 its value
constexpr uint32_t kMsgClearIfEating = 521;
constexpr uint32_t kMsgCheckResidency = 529;     // objMsgId_PinataActor_CheckResidency
constexpr uint32_t kMsgGetIsPoisonous = 623;     // objMsgId_PinataObj_GetIsPoisonous: the answer at +4
constexpr uint16_t kAnimEventBite = 69;

constexpr uint32_t kRememberEat = 9;             // the requirements memory's eat event
constexpr uint32_t kPlayerStatAte = 9273;        // the player stat set by every eat
constexpr int32_t kTagJackOLantern = 681;        // supportPinataTag_Produce_jackolantern: gives a growth spurt
constexpr int32_t kStrategyIdEvolve = 1093;
constexpr float kPoisonedHealth = 0.25f;         // 0x8212F904
constexpr uint32_t kHealthPoisoned = 2;
constexpr int32_t kTypeEaterOwnDietA = 32;       // the requirement units' tags whose own diet always counts
constexpr int32_t kTypeEaterOwnDietB = 29;

// The food sources the animal gives up on are kept (at most 5) for 10 seconds.
constexpr uint32_t kRecentFoodMax = 5;
constexpr float kRecentFoodSeconds = 10.0f;  // 0x8210A9F4
constexpr float kClaimTolerance = 0.1f;      // 0x8215C720

// The eat's time limits ("idTimer" in the save): the eat ends, done, at 0.
constexpr float kStartTimeout = 30.0f;     // 0x820E74F4
constexpr float kFetchTimeout = 60.0f;     // 0x821611C0
constexpr float kFightTimeout = 6.0f;      // 0x821319B0
constexpr float kFightTurnSeconds = 3.0f;  // 0x8212B3DC

// Fight states (supportPinataMsg_Send_GetFightState): the eat waits for 8 before it takes the food over (names proposed).
constexpr int32_t kFightStateNone = 0;
constexpr uint32_t kFightStateFighting = 1;
constexpr int32_t kFightStateSettled = 8;

constexpr uint32_t kAbilityMove = 3;
constexpr uint32_t kAbilityTurn = 4;
constexpr uint32_t kAbilityAct = 10;

// An animal of tag 63 eats a bad sweet only to cough it up again.
constexpr int32_t kTagCoughsUpSweets = 63;

// The garden region the eat stays in.
constexpr uint32_t kGardenRegion = 3;

// The node type of a recent target's structure in a save (entityStrategyPinataAnimalEatRecentTarget_s).
constexpr uint32_t kNodeTypeEatRecentTarget = static_cast<uint32_t>(-22527);

// The food source type of an animal (prey), which the food search skips.
constexpr uint32_t kFoodSourceTypeAnimal = 0x20000000u;

// A message with a pointer after its id (an avatar or a source).
struct EatMsgPointer_s {
  obj::objMsg_s header;
  Ptr<void> pointer;
};

// A message with a value after its id (an answer, or whether the food is claimed). Natively a pointer sits further in and
// is wider than a value, so the two are kept apart: a pointer written into a value message runs over its sender's stack.
struct EatMsgValue_s {
  obj::objMsg_s header;
  uint32_t value;
};

// A message with an event and its value (517 and 519).
struct EatMsgEvent_s {
  obj::objMsg_s header;
  uint32_t event;
  uint32_t value;
};

using RecentTarget = entityStrategyPinataAnimalEatRecentTargets_s;

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body);
}

pinataactor::pinataactorInst_s* PinataPart(avatar::avatarInst_s* actor) {
  return pinataactor::PinataActorOf(actor);
}

// The position of a food source (its partition entry's cylinder base).
const ml::mlVec* SourcePos(const scenePinataFoodSource_s* food) {
  return &food->partition.cylinder.base;
}

// The food source's own avatar (a fruit, or the plant a head grows on): the one eaten.
avatar::avatarInst_s* SourceAvatar(const scenePinataFoodSource_s* food) {
  return food->avatar;
}

// The eat logged and stopped when one is in progress.
void LogEatInProgress(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_eat.rememberEating == 0) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
  strategy->_eat.rememberEating = 0;
}

void SetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  entityStrategyPinataAnimalEat_meSetMode(strategy, mode);
}

// The eat ends (mode 9), done or not.
void EndEat(entityStrategyPinataAnimalInst_s* strategy, uint32_t done) {
  strategy->_eat.rememberFailedTarget = done;
  SetMode(strategy, kModeDone);
}

// The first recent food entry whose source is the avatar's food source, removed. The source is asked of the avatar for
// every entry, as the original does.
void ForgetRecentFood(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  ds::dsList2_s* list = &strategy->_eat.recentTargetsList;
  RecentTarget* end = reinterpret_cast<RecentTarget*>(static_cast<uint8_t*>(list->top));
  for (RecentTarget* entry = reinterpret_cast<RecentTarget*>(static_cast<uint8_t*>(list->base)); entry < end; ++entry) {
    scenePinataFoodSource_s* source = support::supportPinataMsg_Send_GetFoodSource(avatar);
    if (entry->foodSource == source) {
      ds::dsList2RemoveBlock(list, entry);
      return;
    }
  }
}

// The flag the strategy moves pass: 0 for a normal or hungry animal whose body's +1120 flag is clear, else 1.
uint32_t MoveFlag(avatar::avatarInst_s* actor) {
  const uint32_t state = actor->_pinata.tagClass;
  if (state == 0 || state == 2) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    if (body != nullptr && PinataBody(body)->flags[kFlagTired] == 0) {
      return 0;
    }
  }
  return 1;
}

// A happy meter event (517) sent to the actor, with the species' own value. The value is stored before the event, as
// the original does.
void SendHappyMeterEvent(avatar::avatarInst_s* actor, uint32_t event) {
  EatMsgEvent_s msg;
  obj::objMsgInit(&msg.header, kMsgHappyMeterEvent);
  msg.value = kHappyEventOwnValue;
  msg.event = event;
  actor::SendMsg(actor, &msg.header);
}

// The requirement of the actor's requirement set by id, null without a set.
const requirements::reqAnimal_Structure_s* ActorRequirement(const requirements::requirementsManagerUnit_s* set, uint32_t id) {
  return set != nullptr ? set->requirements[id].get() : nullptr;
}

// The happy meter event of the first food requirement the food meets, checked likes, dislikes, loves, hates (the
// original's order); nothing when it meets none.
void LogFoodRequirements(avatar::avatarInst_s* actor, avatar::avatarInst_s* food) {
  pinatajuice::pinatajuiceInst_s& juice = PinataPart(actor)->juice;
  const requirements::requirementsManagerUnit_s* set = juice.requirementsUnit;
  garden::gardenMain_s* manager = juice.garden;
  const requirements::reqAnimal_Structure_s* likes = ActorRequirement(set, kRequirementLikesFood);
  const requirements::reqAnimal_Structure_s* loves = ActorRequirement(set, kRequirementLovesFood);
  const requirements::reqAnimal_Structure_s* dislikes = ActorRequirement(set, kRequirementDislikesFood);
  const requirements::reqAnimal_Structure_s* hates = ActorRequirement(set, kRequirementHatesFood);
  const auto met = [&](const requirements::reqAnimal_Structure_s* requirement) { return requirements::requirementsMet(manager, requirement, food, 1, actor, nullptr) != 0; };
  if (met(likes)) {
    SendHappyMeterEvent(actor, kHappyEventLikesFood);
  } else if (met(dislikes)) {
    SendHappyMeterEvent(actor, kHappyEventDislikesFood);
  } else if (met(loves)) {
    SendHappyMeterEvent(actor, kHappyEventLovesFood);
  } else if (met(hates)) {
    SendHappyMeterEvent(actor, kHappyEventHatesFood);
  }
}

// What an eat of food does to the eater, once the source is set eaten (meLogEat with a food).
void LogFood(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, avatar::avatarInst_s* food) {
  const int32_t eaterTag = actor->_pinata.tag;
  const int32_t foodTag = food->_pinata.tag;
  requirements::requirementsMemoryRememberEvent(kRememberEat, actor, food, 1);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kPlayerStatAte);
  // The food's tag is read again here, as the original does.
  if (food->_pinata.tag == kTagJackOLantern && actor->_pinata.isMature == 0 && PinataBody(body)->flags[kFlagNoGrowth] == 0) {
    EatMsgValue_s msg;
    obj::objMsgInit(&msg.header, kMsgSendGrowthSpurt);
    msg.value = 0;
    actor::SendMsg(actor, &msg.header);
  }
  EatMsgValue_s poisonous;
  obj::objMsgInit(&poisonous.header, kMsgGetIsPoisonous);
  poisonous.value = 0;
  actor::SendMsg(food, &poisonous.header);
  if (poisonous.value != 0 && !modding::variants::IsVariantItemOf(eaterTag, foodTag)) {  // native only: what makes a mod's variant does no harm
    support::supportPinataMsg_Send_SetHealth(actor, kPoisonedHealth, kHealthPoisoned, 0);
  }
  obj::objMsg_s residency;
  obj::objMsgInit(&residency, kMsgCheckResidency);
  actor::SendMsg(actor, &residency);
  if (support::supportPinataTagIsPest(eaterTag) != 0 && tags::BehaviourTag(foodTag) == tags::kSweetJoyous) {
    EatMsgEvent_s msg;
    obj::objMsgInit(&msg.header, kMsgSweetNSourMeterEvent);
    msg.event = 0;
    msg.value = kHappyEventOwnValue;
    actor::SendMsg(actor, &msg.header);
  }
  // No happy meter event for a normal or hungry animal whose body's +1120 flag is clear (the inverse of MoveFlag).
  if (MoveFlag(actor) != 0) {
    LogFoodRequirements(actor, food);
  }
  const int32_t trick = support::supportPinataAnimalTricksShouldDoAutoTrick(actor, food);
  if (trick != 0) {
    entityBodyPinataAnimalTricksRequestTrick(AnimalBody(actor), trick);
  }
}

// The food source's flags with its use count (5 bits at 0x0F800000) one up.
uint32_t AddUse(uint32_t bits) {
  return (bits & ~scene::kFoodSourceRefCount) | ((bits + (1u << scene::kFoodSourceRefCountShift)) & scene::kFoodSourceRefCount);
}

// An avatar's abilities to move, turn and act, set on (1) or off (0).
void SetAbilities(avatar::avatarInst_s* avatar, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityMove, on);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityTurn, on);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityAct, on);
}

// Whether a food source is in the partition, held and edible.
bool IsEdible(const scenePinataFoodSource_s* food) {
  constexpr uint32_t kWanted = scene::kFoodSourceExists | scene::kFoodSourceValid | scene::kFoodSourceEnabled;
  return (food->flags & kWanted) == kWanted;
}

bool IsBeingEaten(avatar::avatarInst_s* food) {
  EatMsgValue_s msg;
  obj::objMsgInit(&msg.header, kMsgIsBeingEaten);
  msg.value = 0;
  actor::SendMsg(food, &msg.header);
  return msg.value != 0;
}

// Nobody eats the food any more: a held prey is let down, and the food told (286).
void Unclaim(scenePinataFoodSource_s* food) {
  avatar::avatarInst_s* const eaten = SourceAvatar(food);
  if ((food->flags & scene::kFoodSourceType) == kFoodSourceTypeAnimal) {
    PinataBody(ActorBody(eaten))->flags[kFlagPreyHeld] = 0;
  }
  food->claimedBy = nullptr;
  EatMsgValue_s msg;
  obj::objMsgInit(&msg.header, kMsgFoodClaimed);
  msg.value = 0;
  actor::SendMsg(eaten, &msg.header);
}

// The eat's time limit runs down by the tick's step (never below 0, a NaN stays); when it runs out the eat ends, done.
// The limit is tested as a word, so -0 runs down as well.
void RunDownTimeout(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(strategy->idTimer) == 0) {
    return;
  }
  const float left = strategy->idTimer - actor->_timer.secs;
  const float timer = -left >= 0.0f ? 0.0f : left;
  strategy->idTimer = timer;
  if (timer == 0.0f) {
    EndEat(strategy, 1);
  }
}

// Whether the animal stands in the garden region (or near its edge).
bool InGarden(avatar::avatarInst_s* actor) {
  return garden::gardenRegionContainsPositionNudged(PinataPart(actor)->juice.garden, kGardenRegion, &actor->position) != 0;
}

// The eat in mode 8, chewing: the food is asked whether a bite is left; if so the animal eats on, else the eat is
// logged and the food let go. 1 when the eat is over for good (logged, not coughed up), else 0.
int32_t Chew(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, scenePinataFoodSource_s* food) {
  avatar::avatarInst_s* eaten = SourceAvatar(food);
  const int32_t eatenTag = eaten->_pinata.tag;
  EatMsgValue_s msg;
  obj::objMsgInit(&msg.header, kMsgBiteLeft);
  msg.value = 0;
  actor::SendMsg(eaten, &msg.header);
  if (msg.value != 0) {
    PinataBody(body)->targetAvatar = eaten;
    AddTransitionGoal(ActorMind(actor), kTransitionEat);
    return 0;
  }
  strategy->_eat.eatingValid = 0;
  int32_t over = 0;
  if (entityStrategyPinataAnimalEat_meLogEat(strategy, actor, body, food) == 1) {
    if (tags::IsBadSweet(eatenTag) && actor->_pinata.tag == kTagCoughsUpSweets) {
      SetMode(strategy, kModeCoughUp);
    } else {
      over = 1;
    }
  }
  strategy->_eat.rememberEating = 0;
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  return over;
}

// The A* surface table the visibility tests run on: the actor's path object's search's.
const astar::aStarSurfaceTable_s* PathSurfaces(avatar::avatarInst_s* actor) {
  return &scene::scenePathObjectGetAStar(actor->_pathObject.pathObject)->surfaces;
}

}  // namespace

// entityStrategyPinataAnimalEatReleaseForStrategyId(strategy): GetFood's Release: an eat in progress is logged, the
// food source let go.
void entityStrategyPinataAnimalEatReleaseForStrategyId(entityStrategyPinataAnimalInst_s* strategy) {
  LogEatInProgress(strategy);
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
}
DETIP_NATIVE(sub_82439298, entityStrategyPinataAnimalEatReleaseForStrategyId);

// entityStrategyPinataAnimalEatMessage(strategy, msg): the eat's messages: 167 lets the food go; 160 (an avatar went
// away) ends the eat when it was the food's owner and forgets it as recent food (and as the body's claim); 11, the
// bite anim event (69) at the right moment, bites; 316 and 317 end the eat when they are about the food's owner; 322
// ends it for the source eaten, or forgets the source; 521 (is it available to meet) is answered 0 while the animal eats.
void entityStrategyPinataAnimalEatMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  scenePinataFoodSource_s* food = strategy->_eat.foodSource;
  avatar::avatarInst_s* actor = Actor(strategy);
  auto* about = reinterpret_cast<EatMsgPointer_s*>(msg);
  switch (msg->id) {
    case kMsgLetFoodGo:
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      return;
    case kMsgAvatarGone: {
      auto* gone = static_cast<avatar::avatarInst_s*>(about->pointer.get());
      if (food == nullptr) {
        ForgetRecentFood(strategy, gone);
        return;
      }
      if (gone == strategy->_eat.target) {
        EndEat(strategy, 0);
      } else {
        ForgetRecentFood(strategy, gone);
      }
      pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
      if (about->pointer.get() == body->targetAvatar.get()) {
        body->targetAvatar = nullptr;
      }
      return;
    }
    case kMsgActionEvent:
      if (reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action->kind == kAnimEventBite && strategy->_eat.mode == static_cast<int32_t>(kModeChew) && strategy->_eat.eatingValid == 1) {
        SetMode(strategy, kModeBite);
      }
      return;
    case kMsgOwnerGoneA:
    case kMsgOwnerGoneB:
      if (food != nullptr && about->pointer.get() == strategy->_eat.target.get()) {
        EndEat(strategy, 0);
      }
      return;
    case kMsgSourceEaten: {
      auto* source = static_cast<scenePinataFoodSource_s*>(about->pointer.get());
      if (source == food) {
        EndEat(strategy, 0);
        return;
      }
      ds::dsList2_s* list = &strategy->_eat.recentTargetsList;
      RecentTarget* end = reinterpret_cast<RecentTarget*>(static_cast<uint8_t*>(list->top));
      for (RecentTarget* entry = reinterpret_cast<RecentTarget*>(static_cast<uint8_t*>(list->base)); entry < end; ++entry) {
        if (entry->foodSource == source) {
          ds::dsList2RemoveBlock(list, entry);
          return;
        }
      }
      return;
    }
    case kMsgClearIfEating:
      if (food != nullptr) {
        reinterpret_cast<EatMsgValue_s*>(msg)->value = 0;
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824392F0, entityStrategyPinataAnimalEatMessage);

// entityStrategyPinataAnimalEatBegin(strategy, mode): the animal's goals replaced by a stand (goal 35), the eat set up
// for the food source in use (its owner the target), and a move to the front of the owner started. 1 when it started
// (the eat in mode 1), else 0.
int32_t entityStrategyPinataAnimalEatBegin(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  strategy->_eat.target = SourceAvatar(strategy->_eat.foodSource);
  strategy->_eat.requirementsType = static_cast<int32_t>(mode);
  strategy->_eat.eatingValid = 0;
  strategy->_eat.rememberEating = 0;
  strategy->_eat.rememberFailedTarget = 1;
  const uint32_t flag = MoveFlag(actor);
  if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_eat.target, 1, 0, flag, &strategy->_eat.hasToMoveToTarget) == 0) {
    return 0;
  }
  SetMode(strategy, kModeEat);
  return 1;
}
DETIP_NATIVE(sub_82439508, entityStrategyPinataAnimalEatBegin);

// entityStrategyPinataAnimalEatExitInterrupted(strategy): an eat in progress is logged and the eat ends, done.
void entityStrategyPinataAnimalEatExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  LogEatInProgress(strategy);
  EndEat(strategy, 1);
}
DETIP_NATIVE(sub_82439B38, entityStrategyPinataAnimalEatExitInterrupted);

// entityStrategyPinataAnimalEat_meIsFoodSourceValid(food): the food search's filter: 0 for a source of kind 2 (the top
// nibble of its flags), else 1 when scenePinataFoodSourceGetValid finds nothing against it. The search's data (the
// actor) is not read.
int32_t entityStrategyPinataAnimalEat_meIsFoodSourceValid(scenePinataFoodSource_s* food, [[maybe_unused]] void* data) {
  if ((food->flags & scene::kFoodSourceType) == kFoodSourceTypeAnimal) {
    return 0;
  }
  return scene::scenePinataFoodSourceGetValid(food) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8243A398, entityStrategyPinataAnimalEat_meIsFoodSourceValid);

// entityStrategyPinataAnimalEat_meSearchForNewFoodSource(strategy, actor, mind): the closest valid food source of the
// animal's diet within its range (its own stats' search radius) becomes the one in use and the eat begins; without a
// diet the eat ends first (done), without a source or a start it ends (not done).
void entityStrategyPinataAnimalEat_meSearchForNewFoodSource(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  // The owner's stats through the actor's juice pointer (+120); the original reads the radius at +1296 of a null owner
  // as well.
  auto* teamJuice = static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  const stats::statsCommon_s* owner = nullptr;
  if (teamJuice != nullptr && teamJuice->statsUnit != nullptr) {
    owner = teamJuice->statsUnit->common;
  }
  const float range = stats::statsCommonGetSearchRadius(owner);
  pinatajuice::pinatajuiceInst_s& juice = PinataPart(actor)->juice;
  const requirements::requirementsManagerUnit_s* set = juice.requirementsUnit;
  bool own = juice.avatar->_pinata.isMature != 0;
  if (!own && set != nullptr) {
    const int32_t type = set->tag;
    own = type == kTypeEaterOwnDietA || type == kTypeEaterOwnDietB;
  }
  const requirements::reqAnimal_Structure_s* diet;
  if (own) {
    diet = set != nullptr ? set->requirements[kRequirementEat].get() : nullptr;
  } else {
    diet = requirements::requirementsGetWorkspace()->defaultRequirement;
  }
  if (diet == nullptr) {
    actor::actorMindGoalListClear(mind);
    EndEat(strategy, 1);
  }
  float distance;
  scenePinataFoodSource_s* found = scene::scenePinataFoodSourceSearchFindClosestCustom(actor, nullptr, &distance, range, diet, static_cast<uint32_t>(strategy->_now.when), -1, nullptr, 1, entityStrategyPinataAnimalEat_meIsFoodSourceValid, actor);
  if (strategy->_eat.hasOpenedIntendedFoodSourceRef != 0) {
    scene::scenePinataFoodSourceCloseRef(strategy->_eat.intendedFoodSource);
    strategy->_eat.hasOpenedIntendedFoodSourceRef = 0;
  }
  strategy->_eat.intendedFoodSource = nullptr;
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  if (found != nullptr) {
    found->flags = AddUse(found->flags);
    strategy->_eat.foodSource = found;
    strategy->_eat.hasOpenedFoodSourceRef = 1;
    if (entityStrategyPinataAnimalEatBegin(strategy, 2) != 0) {
      return;
    }
  } else {
    strategy->_eat.foodSource = nullptr;
  }
  actor::actorMindGoalListClear(mind);
  EndEat(strategy, 0);
}
DETIP_NATIVE(sub_8243A3E8, entityStrategyPinataAnimalEat_meSearchForNewFoodSource);

// entityStrategyPinataAnimalEat_meAttemptToClaim(strategy, actor, mind, body): the food is claimed once the animal has
// reached it and it has not moved since the animal set out (within 0.1). Otherwise the animal walks to it again (the
// eat ends, done, when it cannot), remembering where the food is once that move is done.
void entityStrategyPinataAnimalEat_meAttemptToClaim(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, [[maybe_unused]] actor::actorBodyInst_s* body) {
  const ml::mlVec pos = *SourcePos(strategy->_eat.foodSource);
  if (!ml::mlVecIsNearlyEqual(&pos, &strategy->_eat.originalFoodWp, kClaimTolerance)) {
    const uint32_t flag = MoveFlag(actor);
    if (support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_eat.target, 1, 0, flag, &strategy->_eat.hasToMoveToTarget) == 0) {
      EndEat(strategy, 1);
      return;
    }
    if (strategy->_eat.hasToMoveToTarget != 0) {
      strategy->_eat.originalFoodWp = pos;
      return;
    }
  }
  entityStrategyPinataAnimalEat_meClaimFood(strategy, actor, mind);
}
DETIP_NATIVE(sub_8243A568, entityStrategyPinataAnimalEat_meAttemptToClaim);

// entityStrategyPinataAnimalEat_meLogEat(strategy, actor, body, source): an eat of the food source logged. The source
// is set eaten (by the strategy's actor), and when it has a food avatar (its +8) the eater remembers the eat, the eat
// player stat is set, a jack o'lantern gives a growth spurt, a poisonous food sets the eater's health to 0.25, the
// residency is checked, a pest eating a zzzzzz sweet gets a sweet and sour event, the first of its food requirements
// the food meets (likes, dislikes, loves, hates) gives its happy meter event and an auto trick may follow. With or
// without a food the actor's evolve type is then worked out again, and when it can change the Evolve strategy (1093)
// is requested. Always 1.
int32_t entityStrategyPinataAnimalEat_meLogEat(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, scenePinataFoodSource_s* source) {
  avatar::avatarInst_s* food = nullptr;
  if (source != nullptr) {
    food = SourceAvatar(source);
    scene::scenePinataFoodSourceSetEaten(source, Actor(strategy));
    if (food != nullptr) {
      LogFood(actor, body, food);
    }
  }
  int32_t type = static_cast<int32_t>(support::supportPinataAnimalEvolveGetTypePossible(actor));
  if (type == 0) {
    type = modding::variants::VariantTypeOfMeal(actor, food);  // native only: a mod's custom variant
  }
  PinataPart(actor)->canEvolveType = static_cast<uint32_t>(type);
  if (type != 0) {
    strategy->_selector.priorityNextStrategy = kStrategyIdEvolve;
  } else {
    cheats::cheatsVariantAte(actor, food);  // native only: the cheat Undoable Variants (game/cheats)
  }
  return 1;
}
DETIP_NATIVE(sub_8243A6B8, entityStrategyPinataAnimalEat_meLogEat);

// entityStrategyPinataAnimalEatRecentTargets_Serialise(stream, recent): a food source the animal gave up on (8 bytes
// on the guest): foodSource, delayTimer.
int32_t entityStrategyPinataAnimalEatRecentTargets_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEatRecentTargets_s* recent) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(RecentTarget));
  serialise::RWPointer(stream, &recent->foodSource, "foodSource");
  serialise::RWFloat(stream, &recent->delayTimer, "delayTimer");
  return 1;
}
DETIP_NATIVE(sub_8243A9F0, entityStrategyPinataAnimalEatRecentTargets_Serialise);

// entityStrategyPinataAnimalEat_meClaimFood(strategy, actor, mind): the animal claims its food when it can see it (or
// what it is attached to) and the diet allows it: the eat requirement of a grown animal or of tags 32 and 29, else
// babyeatreq, through requirementsMet. A claimed source gets the eater (an animal prey held in the air), is told (286)
// and the animal stands, turns to it and eats (mode 7); the attached case goes straight to mode 3. Otherwise the
// failure is remembered and the eat ends (mode 9).
void entityStrategyPinataAnimalEat_meClaimFood(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  const uint32_t type = static_cast<uint32_t>(strategy->_eat.requirementsType);
  pinatajuice::pinatajuiceInst_s& juice = PinataPart(actor)->juice;
  const requirements::requirementsManagerUnit_s* set = juice.requirementsUnit;
  const requirements::reqAnimal_Structure_s* diet;
  const bool babyDiet = juice.avatar->_pinata.isMature == 0 && static_cast<int32_t>(type) == 2 && (set == nullptr || (set->tag != kTypeEaterOwnDietA && set->tag != kTypeEaterOwnDietB));
  if (babyDiet) {
    diet = requirements::requirementsGetWorkspace()->defaultRequirement;
  } else {
    diet = requirements::requirementsManagerLookUp(set, type);
  }
  avatar::avatarInst_s* attached = support::supportPinataMsg_Send_GetParentAttachedTo(strategy->_eat.target, 0);
  const astar::aStarSurfaceTable_s* surfaces = PathSurfaces(actor);
  const auto fail = [&] {
    strategy->_eat.rememberFailedTarget = 1;
    SetMode(strategy, kModeDone);
  };
  if (attached != nullptr) {
    if (scene::sceneVisibilityAStarCheckFromAvatarToAvatar(actor, attached, 1, nullptr, surfaces) == 0) {
      fail();
      return;
    }
    SetMode(strategy, kModeFetch);
    return;
  }
  if (scene::sceneVisibilityAStarCheckFromAvatarToAvatar(actor, strategy->_eat.target, 1, nullptr, surfaces) == 0) {
    fail();
    return;
  }
  scenePinataFoodSource_s* food = strategy->_eat.foodSource;
  const uint32_t offered = static_cast<uint32_t>(strategy->_now.when);
  if (food == nullptr) {
    fail();
    return;
  }
  const uint32_t flags = food->flags;
  if ((flags & scene::kFoodSourceValid) == 0 || (flags & scene::kFoodSourceEnabled) == 0 || food->claimedBy != nullptr || diet == nullptr) {
    fail();
    return;
  }
  if (requirements::requirementsMet(juice.garden, diet, SourceAvatar(food), offered, actor, nullptr) == 0) {
    fail();
    return;
  }
  avatar::avatarInst_s* eaten = SourceAvatar(food);
  if ((food->flags & scene::kFoodSourceType) == kFoodSourceTypeAnimal) {
    PinataBody(ActorBody(eaten))->flags[kFlagPreyHeld] = 1;
  }
  food->claimedBy = actor;
  EatMsgValue_s msg;
  obj::objMsgInit(&msg.header, kMsgFoodClaimed);
  msg.value = 1;
  actor::SendMsg(eaten, &msg.header);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, SourcePos(strategy->_eat.foodSource), 0);
  SetMode(strategy, kModeChew);
}
DETIP_NATIVE(sub_8243A020, entityStrategyPinataAnimalEat_meClaimFood);

// entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy): the food let go. A source in the partition, held and
// edible gives its avatar abilities 3, 4 and 10 back when this animal ate it (and is then unclaimed: a held prey let
// down, told 286 with no eater) or when it was its only user; a failed eat remembers the source for 10 seconds (at
// most 5). The reference is closed, and the source, the target and the body's claim forgotten.
void entityStrategyPinataAnimalEat_meCleanupFoodSource(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenePinataFoodSource_s* food = strategy->_eat.foodSource;
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (food != nullptr) {
    const uint32_t flags = food->flags;
    if ((flags & scene::kFoodSourceExists) != 0 && (flags & scene::kFoodSourceValid) != 0 && (flags & scene::kFoodSourceEnabled) != 0) {
      avatar::avatarInst_s* avatar = SourceAvatar(food);
      if (food->claimedBy == actor) {
        SetAbilities(avatar, 1);
        const uint32_t now = food->flags;
        if ((now & scene::kFoodSourceValid) != 0 && (now & scene::kFoodSourceEnabled) != 0 && food->claimedBy == actor) {
          Unclaim(food);
        }
      } else if ((flags & scene::kFoodSourceRefCount) == (1u << scene::kFoodSourceRefCountShift)) {
        SetAbilities(avatar, 1);
      }
      if (strategy->_eat.recentTargetsList.listSize < kRecentFoodMax && strategy->_eat.rememberFailedTarget != 0) {
        RecentTarget block{};
        block.foodSource = food;
        block.delayTimer = kRecentFoodSeconds;
        ds::dsList2InsertAndSetBlock(&strategy->_eat.recentTargetsList, &block);
      }
    }
    if (strategy->_eat.hasOpenedFoodSourceRef != 0) {
      scene::scenePinataFoodSourceCloseRef(food);
      strategy->_eat.hasOpenedFoodSourceRef = 0;
    }
    strategy->_eat.foodSource = nullptr;
  }
  strategy->_eat.target = nullptr;
  PinataBody(body)->targetAvatar = nullptr;
}
DETIP_NATIVE(sub_8243A1F0, entityStrategyPinataAnimalEat_meCleanupFoodSource);

// entityStrategyPinataAnimalEatLetLostGo(), native only: after a load, the food let go of that animals of a missing mod were
// after (game/tags/tags_dormant.h), as entityStrategyPinataAnimalEat_meCleanupFoodSource does it for one that leaves. Else
// nobody could pick it up or sell it. Food that is in someone's mouth already goes by itself (supportPinataAvatarEatTick).
void entityStrategyPinataAnimalEatLetLostGo() {
  for (const tags::LeftFood& left : tags::GardenDormant().TakeLeftFood()) {
    auto* const food = static_cast<scenePinataFoodSource_s*>(left.food);
    const uint32_t uses = (food->flags & scene::kFoodSourceRefCount) >> scene::kFoodSourceRefCountShift;
    if (avatar::avatarInst_s* const avatar = SourceAvatar(food); avatar != nullptr && IsEdible(food) && !IsBeingEaten(avatar)) {
      if (left.claimed || uses <= left.uses) {
        SetAbilities(avatar, 1);
      }
      if (left.claimed) {
        Unclaim(food);
      }
    }
    for (uint32_t i = 0; i < std::min(uses, left.uses); ++i) {
      scene::scenePinataFoodSourceCloseRef(food);
    }
  }
}

// entityStrategyPinataAnimalEat_Serialise(stream, eat): the eat state (76 bytes on the guest): foodSource,
// intendedFoodSource, hasOpenedFoodSourceRef, hasOpenedIntendedFoodSourceRef, requirementsType, mode, target,
// hasToMoveToTarget, eatingValid, originalFoodWp, rememberEating, recentTargetsList, rememberFailedTarget.
int32_t entityStrategyPinataAnimalEat_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEat_s* eat) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalEat_s));
  serialise::RWPointer(stream, &eat->foodSource, "foodSource");
  serialise::RWPointer(stream, &eat->intendedFoodSource, "intendedFoodSource");
  serialise::RWBool(stream, &eat->hasOpenedFoodSourceRef, "hasOpenedFoodSourceRef");
  serialise::RWBool(stream, &eat->hasOpenedIntendedFoodSourceRef, "hasOpenedIntendedFoodSourceRef");
  serialise::RWInt(stream, &eat->requirementsType, "requirementsType");
  serialise::RWInt(stream, &eat->mode, "mode");
  serialise::RWPointer(stream, &eat->target, "target");
  serialise::RWBool(stream, &eat->hasToMoveToTarget, "hasToMoveToTarget");
  serialise::RWBool(stream, &eat->eatingValid, "eatingValid");
  serialise::RWStructure(stream, &eat->originalFoodWp, "originalFoodWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &eat->rememberEating, "rememberEating");
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &eat->recentTargetsList, static_cast<int32_t>(sizeof(RecentTarget)), "recentTargetsList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &eat->recentTargetsList, block)) {
    serialise::RWStructure(stream, reinterpret_cast<RecentTarget*>(block), "recentTargetsList", kNodeTypeEatRecentTarget, 1, entityStrategyPinataAnimalEatRecentTargets_Serialise);
  }
  serialise::RWBool(stream, &eat->rememberFailedTarget, "rememberFailedTarget");
  return 1;
}
DETIP_NATIVE(sub_8243AAB0, entityStrategyPinataAnimalEat_Serialise);

// entityStrategyPinataAnimalEatTick(strategy, reached, abandoned): the eat goes on, by its mode. 1 waits for its
// goals, then walks to the food (2: claimed on arriving, the eat ends when the walk fails) or to what holds it (3,
// then 4); 4 and 5 fight for food on an attached avatar and take it over when the fight is won (6 cheers and walks
// on); 7 and 11 wait for their goals; 8 chews (see Chew). The eat's time limit runs down in modes 1 to 5. An animal
// that leaves the garden region while starting or walking abandons the eat. *reached starts at 1 and gets the walk's
// result, *abandoned at 0. 1 when the eat is over (abandoned, done, or modes 7, 9 and 11 with no goals left), else 0.
int32_t entityStrategyPinataAnimalEatTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* reached, uint32_t* abandoned) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t mode = static_cast<uint32_t>(strategy->_eat.mode);
  scenePinataFoodSource_s* food = strategy->_eat.foodSource;
  *reached = 1;
  *abandoned = 0;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const auto abandon = [&] {
    *abandoned = 1;
    return 1;
  };
  switch (mode) {
    case kModeEat:
      if (GoalListEmpty(mind)) {
        if (!InGarden(actor)) {
          return abandon();
        }
        SetMode(strategy, kModeApproach);
      }
      break;
    case kModeApproach: {
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, reached);
      if (moved != 0) {
        if (!InGarden(actor)) {
          return abandon();
        }
        if (*reached != 0) {
          entityStrategyPinataAnimalEat_meAttemptToClaim(strategy, actor, mind, body);
          break;
        }
      } else if (*reached != 0) {
        break;
      }
      actor::actorMindGoalListClear(mind);
      EndEat(strategy, 1);
      break;
    }
    case kModeFetch:
      if (entityStrategyPinataAnimalMoveTickX(strategy, reached) != 0) {
        if (*reached == 0) {
          EndEat(strategy, 1);
        } else {
          SetMode(strategy, kModeFightWait);
        }
      }
      break;
    case kModeFightWait:
      if (support::supportPinataMsg_Send_GetFightState(actor) == kFightStateSettled) {
        SetMode(strategy, kModeFight);
      }
      break;
    case kModeFight: {
      const int32_t state = support::supportPinataMsg_Send_GetFightState(actor);
      if (support::supportPinataMsg_Send_GetOpponent(actor) == nullptr || !GoalListEmpty(mind)) {
        return 0;
      }
      if (state == kFightStateSettled || state == kFightStateNone) {
        const uint32_t flags = food->flags;
        if ((flags & scene::kFoodSourceExists) == 0 || (flags & scene::kFoodSourceValid) == 0) {
          EndEat(strategy, 0);
          return 0;
        }
        // The holder gets its abilities back and the food's own avatar, now the target, loses them. The target is read
        // again for every call, as the original does.
        support::supportPinataMsg_Send_AbilityModify(strategy->_eat.target, kAbilityMove, 1);
        support::supportPinataMsg_Send_AbilityModify(strategy->_eat.target, kAbilityTurn, 1);
        support::supportPinataMsg_Send_AbilityModify(strategy->_eat.target, kAbilityAct, 1);
        avatar::avatarInst_s* owner = SourceAvatar(food);
        strategy->_eat.target = owner;
        support::supportPinataMsg_Send_AbilityModify(owner, kAbilityMove, 0);
        support::supportPinataMsg_Send_AbilityModify(strategy->_eat.target, kAbilityTurn, 0);
        support::supportPinataMsg_Send_AbilityModify(strategy->_eat.target, kAbilityAct, 0);
        avatar::avatarInst_s* attached = support::supportPinataMsg_Send_GetParentAttachedTo(strategy->_eat.target, 0);
        if ((food->flags & scene::kFoodSourceEnabled) != 0 && attached == nullptr) {
          SetMode(strategy, kModeWon);
        }
      }
      break;
    }
    case kModeWon:
      if (!GoalListEmpty(mind)) {
        return 0;
      }
      if (food == nullptr) {
        EndEat(strategy, 0);
        return 0;
      }
      if ((food->flags & scene::kFoodSourceEnabled) != 0) {
        SetMode(strategy, kModeApproach);
      }
      return 0;
    case kModeChew:
    case kModeCoughUp:
      return GoalListEmpty(mind) ? 1 : 0;
    case kModeBite:
      if (!GoalListEmpty(mind)) {
        return 0;
      }
      return Chew(strategy, actor, body, food);
    case kModeDone:
      return 1;
    default:
      return 0;
  }
  RunDownTimeout(strategy, actor);
  return 0;
}
DETIP_NATIVE(sub_82439600, entityStrategyPinataAnimalEatTick);

// entityStrategyPinataAnimalEat_meSetMode(strategy, mode): the eat's mode set and started. 1 notes where the food is
// and gives the eat 30 seconds; 2 takes the food's own abilities and claims it (a food no longer in the partition,
// held and edible makes it look for another, 0); 3 walks to what holds the food within 60 seconds; 4 turns to the
// holder for 3 seconds, makes it the opponent and fights; 5 starts the fight (when there is a holder) and gives it 6
// seconds; 6 cheers and waits to stand; 7 takes the food's abilities, claims it, eats and waits to stand; 8 starts
// eating an edible food whose avatar is not on its way out of the scene (else the eat ends, not done); 9 lets the food go; 11 coughs up. 1 unless 2
// looked for another food.
int32_t entityStrategyPinataAnimalEat_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenePinataFoodSource_s* food = strategy->_eat.foodSource;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->_eat.mode = static_cast<int32_t>(mode);
  switch (mode) {
    case kModeEat:
      strategy->idTimer = kStartTimeout;
      strategy->_eat.originalFoodWp = *SourcePos(food);
      return 1;
    case kModeApproach: {
      const uint32_t flags = food->flags;
      avatar::avatarInst_s* owner = SourceAvatar(food);
      if ((flags & scene::kFoodSourceExists) == 0 || (flags & scene::kFoodSourceValid) == 0 || (flags & scene::kFoodSourceEnabled) == 0) {
        entityStrategyPinataAnimalEat_meSearchForNewFoodSource(strategy, actor, mind);
        return 0;
      }
      SetAbilities(owner, 0);
      if (strategy->_eat.hasToMoveToTarget == 0) {
        entityStrategyPinataAnimalEat_meAttemptToClaim(strategy, actor, mind, body);
      }
      return 1;
    }
    case kModeFetch: {
      strategy->idTimer = kFetchTimeout;
      avatar::avatarInst_s* holder = support::supportPinataMsg_Send_GetParentAttachedTo(strategy->_eat.target, 0);
      ml::mlVec pos;
      entityStrategyPinataAnimalSmashFindApproachPosition(strategy, &pos, holder);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);  // urgency 2 and no radius threshold, the original's values
      meMoveToPosition(&context, &pos);
      return 1;
    }
    case kModeFightWait: {
      avatar::avatarInst_s* holder = support::supportPinataMsg_Send_GetParentAttachedTo(strategy->_eat.target, 0);
      if (holder == nullptr) {
        EndEat(strategy, 1);
        return 1;
      }
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, holder, kFightTurnSeconds);
      support::supportPinataMsg_Send_SetOpponent(actor, holder);
      AddTransitionGoal(mind, kTransitionFight);
      return 1;
    }
    case kModeFight: {
      avatar::avatarInst_s* holder = support::supportPinataMsg_Send_GetParentAttachedTo(strategy->_eat.target, 0);
      if (holder != nullptr) {
        support::supportPinataMsg_Send_SetFightState(actor, kFightStateFighting);
        support::supportPinataMsg_Send_SetProduceWillFallNext(holder, food);
      }
      strategy->idTimer = kFightTimeout;
      return 1;
    }
    case kModeWon:
      strategy->idTimer = kStartTimeout;
      AddTransitionGoal(mind, kTransitionCheer);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return 1;
    case kModeChew:
      SetAbilities(SourceAvatar(food), 0);
      PinataBody(ActorBody(actor))->targetAvatar = SourceAvatar(food);
      AddTransitionGoal(mind, kTransitionEat);
      strategy->_eat.eatingValid = 1;
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return 1;
    case kModeBite:
      if ((food->flags & scene::kFoodSourceEnabled) != 0 && strategy->_eat.target->deleteListNode.prevPtr == nullptr) {
        scene::scenePinataFoodSourceStartEating(food, actor);
        strategy->_eat.rememberEating = 1;
        return 1;
      }
      EndEat(strategy, 0);
      return 1;
    case kModeDone:
      entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      return 1;
    case kModeCoughUp:
      AddTransitionGoal(mind, kTransitionCoughUp);
      return 1;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_82439B98, entityStrategyPinataAnimalEat_meSetMode);

}  // namespace detip::native::entity
