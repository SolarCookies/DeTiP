// entity_strategy_pinata_animal_investigate_reaction, native: an animal investigating something of interest and
// reacting to it, and the save of the investigate, nearby interest and reaction state.
//
// The reaction (entityStrategyPinataAnimalInvestigateReactionInst_s) keeps what the animal does in plantReaction, the
// kind of reaction it was asked for in interest, and what it reacts to in target.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_access.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

namespace fpu = ml::fpu;

// What the animal does about fruit and veg (plantReaction).
constexpr int32_t kReactionWalkAway = 2;
constexpr int32_t kReactionDisappointed = 4;
constexpr int32_t kReactionSmash = 8;
constexpr int32_t kReactionDone = 16;
constexpr uint32_t kReactionBreak = 8;  // the reaction table's bit for breaking the target

constexpr int32_t kStrategyEat = 1105;
constexpr int32_t kStrategyDrink = 1104;
constexpr uint32_t kMsgGetFood = 269;  // +4 of the answer: the food

constexpr float kWalkAwaySpeed = 1.0f;      // 0x8215C734
constexpr float kWalkAwayDeviation = 0.5f;  // 0x820CC70C

// The kinds of reaction asked for (interest).
constexpr int32_t kReactionKindEat = 1;
constexpr int32_t kReactionKindEatProduce = 2;  // eat a sleeping bif plant whose weed ability is 4, 16, 32 or 128
constexpr int32_t kReactionKindCheer = 3;
constexpr int32_t kReactionKindMeet = 4;        // and 5
constexpr int32_t kReactionKindTaunt = 6;       // at a house (class 18) of a hit group holding a disliked tag
constexpr int32_t kReactionKindFruit = 8;       // at fruit or veg (classes 17 and 36)
constexpr int32_t kTargetTypeHouse = 18;
constexpr int32_t kTargetTypeFruit = 17;
constexpr int32_t kTargetTypeVeg = 36;
constexpr uint32_t kBodyDrinking = 1081;        // a flag byte held for the drink try
constexpr uint32_t kBodyTired = 1120;           // a flag byte: the "is rested" test passes while it is clear
constexpr uint32_t kTagGroupDisliked = 1024;

// The food message (269): the answer at +4.
struct MsgGetFood {
  obj::objMsg_s header;
  Ptr<scene::scenePinataFoodSource_s> food;
};

// Whether an animal's (or class 2 avatar's) body is rested: its tired flag clear.
bool IsRested(avatar::avatarInst_s* avatar) {
  const int32_t type = TagClass(avatar);
  return (type == 0 || type == 2) && ActorBody(avatar) != nullptr && BodyFlag(ActorBody(avatar), kBodyTired) == 0;
}

// The reaction played with a transition and a wait until standing; 1.
int32_t PlayReaction(actor::actorMindInst_s* mind, const char* transition) {
  AddTransitionThenStand(mind, transition);
  return 1;
}

// Without another reaction the animal drinks from the target's first drink source when it is edible: the drink
// strategy tried with the source offered and the body's drink flag held for the try. 1 when it drinks. (Stage 1 calls
// the source the target's toy.)
int32_t DrinkFromTarget(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  ds::dsList_s* sources = JuiceOf(reaction->target)->drinkSourceList;
  if (sources == nullptr) {
    return 0;
  }
  scene::scenePinataFoodSource_s* source = *reinterpret_cast<Ptr<scene::scenePinataFoodSource_s>*>(static_cast<uint8_t*>(sources->base));
  if (source == nullptr || (source->flags & scene::kFoodSourceEnabled) == 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(mind->actor);
  const uint8_t drinking = BodyFlag(body, kBodyDrinking);
  BodyFlag(body, kBodyDrinking) = 1;
  strategy->_selectorTryToDoTargets.foodSource = source;
  const int32_t drinks = entityStrategyPinataSelectorTryToDo(strategy, kStrategyDrink, &strategy->_selector);
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  BodyFlag(body, kBodyDrinking) = drinking != 0 ? 1 : 0;
  return drinks != 0 ? 1 : 0;
}

// Whether the house's hit group holds a tag the animal reacts to: one whose requirements it meets, or one whose base
// tag is in its dislikes.
bool HouseHoldsDislike(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  const ds::dsList2_s* hits = support::meOpenAvatarHitGroup(target);
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = entityScenePinataGarden(actor->scene);
  if (hits == nullptr) {
    return false;
  }
  auto* end = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(static_cast<const uint8_t*>(hits->top));
  for (auto* entry = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(static_cast<const uint8_t*>(hits->base)); entry < end; ++entry) {
    const int32_t tag = entry->value;
    if (requirements::requirementsMetFromTag(garden, tag, 2, actor, 0) != 0) {
      return true;
    }
    const support::supportPinataTagGroup_Unit_s* dislikes = JuiceOf(actor)->reactionUnit;
    if (dislikes != nullptr) {
      const int32_t base = support::supportPinataAnimalGetBaseTag(tag);
      if (support::supportPinataTagGroupIsTagInGroup(base, &dislikes->tagGroup, kTagGroupDisliked) != 0) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

// entityStrategyPinataAnimalInvestigate_Serialise(stream, investigate): target, approachWp, flyApproachTimer (20 bytes).
int32_t entityStrategyPinataAnimalInvestigate_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInvestigate_s* investigate) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalInvestigate_s)));
  serialise::RWPointer(stream, &investigate->target, "target");
  serialise::RWStructure(stream, &investigate->approachWp, "approachWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &investigate->flyApproachTimer, "flyApproachTimer");
  return 1;
}
DETIP_NATIVE(sub_824A8E58, entityStrategyPinataAnimalInvestigate_Serialise);

// entityStrategyPinataAnimalReactToNearbyInterest_Serialise(stream, react): target, nearbyCandidate,
// nearbyCandidateAbortTimer (12 bytes).
int32_t entityStrategyPinataAnimalReactToNearbyInterest_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalReactToNearbyInterest_s* react) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalReactToNearbyInterest_s)));
  serialise::RWPointer(stream, &react->target, "target");
  serialise::RWPointer(stream, &react->nearbyCandidate, "nearbyCandidate");
  serialise::RWFloat(stream, &react->nearbyCandidateAbortTimer, "nearbyCandidateAbortTimer");
  return 1;
}
DETIP_NATIVE(sub_824A8F80, entityStrategyPinataAnimalReactToNearbyInterest_Serialise);

// entityStrategyPinataAnimalInvestigateReactionInst_Serialise(stream, reaction): plantReaction and interest (through
// the enum macro, which drops their results), target (12 bytes).
int32_t entityStrategyPinataAnimalInvestigateReactionInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInvestigateReactionInst_s* reaction) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalInvestigateReactionInst_s)));
  serialise::RWIntLeaveSuccess(stream, &reaction->plantReaction, "plantReaction");
  serialise::RWIntLeaveSuccess(stream, &reaction->interest, "interest");
  serialise::RWPointer(stream, &reaction->target, "target");
  return 1;
}
DETIP_NATIVE(sub_824A9060, entityStrategyPinataAnimalInvestigateReactionInst_Serialise);

// meSelectReactionFromAggression(strategy, target): one reaction picked at random from those the animal's aggression
// level allows (the strategy's reaction table, a bit per reaction); breaking the target (bit 3) only when the target
// can still be broken. 0 when none is allowed.
uint32_t meSelectReactionFromAggression(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(actor);
  uint32_t reactions = strategy->_table.reactions[level];
  if ((reactions & kReactionBreak) != 0 && support::supportPinataFightGetBreakAtemptsForObject(nullptr, actor, target) == 0) {
    reactions &= ~kReactionBreak;
  }
  uint32_t count = 0;
  for (uint32_t bit = 1; bit != 0; bit <<= 1) {
    if ((reactions & bit) != 0) {
      ++count;
    }
  }
  // The inlined random float: the calling thread's seed advanced one step, its mantissa a float in [0, 1).
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const uint32_t pick = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(unit * FloatOfSigned(static_cast<int32_t>(count)) + 1.0f));
  uint32_t seen = 0;
  for (uint32_t bit = 1; bit != 0; bit <<= 1) {
    if ((reactions & bit) != 0) {
      ++seen;
      if (seen == pick) {
        return bit;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824A88D8, meSelectReactionFromAggression);

// meBeginReactionToFruitAndVeg(reaction, strategy, mind): the reaction started: a smash (8) of the reaction's target,
// a disappointed look (4), or a meander away from the target (2, 0 without a destination). 1 when one started.
int32_t meBeginReactionToFruitAndVeg(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  const int32_t kind = reaction->plantReaction;
  if (kind == kReactionWalkAway) {
    ml::mlVec destination;
    if (meSelectWalkAwayDestination(&destination, Actor(strategy), reaction->target) == 0) {
      return 0;
    }
    entityStrategyPinataAnimalMoveMeanderToDestination(strategy, &destination, kWalkAwaySpeed, kWalkAwayDeviation, 0, 1, 1);
    return 1;
  }
  if (kind == kReactionDisappointed) {
    AddTransitionGoal(mind, kTransitionDisappoint);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
    return 1;
  }
  if (kind != kReactionSmash) {
    return 0;
  }
  entityStrategyPinataAnimalSmash_s& smash = strategy->_smash;
  smash.mode = 0;
  smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&smash.loadUnit.unit);
  smash.target = reaction->target;
  entityStrategyPinataAnimalSmashBegin(strategy);
  return 1;
}
DETIP_NATIVE(sub_824A89F8, meBeginReactionToFruitAndVeg);

// meTickReactionToFruitAndVeg(reaction, strategy, mind): 1 once the reaction is over: the meander away arrived, the
// disappointed look's goals ran out, the smash succeeded (then the reaction is done, 16, and the smash released), or
// it was done already.
int32_t meTickReactionToFruitAndVeg(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  uint32_t result = 0;
  switch (reaction->plantReaction) {
    case kReactionWalkAway:
      return entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0 ? 1 : 0;
    case kReactionDisappointed:
      return GoalListEmpty(mind) ? 1 : 0;
    case kReactionSmash:
      if (entityStrategyPinataAnimalSmashTick(strategy, &result) == 0) {
        return 0;
      }
      reaction->plantReaction = kReactionDone;
      // The smash released: the opponent asked for (the answer is dropped), the smash marked done and its assets freed.
      support::supportPinataMsg_Send_GetOpponent(Actor(strategy));
      strategy->_smash.mode = 4;
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
      return 1;
    case kReactionDone:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824A8B20, meTickReactionToFruitAndVeg);

// meEatFood(reaction, strategy): the reaction's target asked for its food (message 269); with food the animal tries
// the eat strategy (1105) on it, the food offered for the try only. 1 when it eats.
int32_t meEatFood(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = reaction->target;
  MsgGetFood msg = MakeMsg<MsgGetFood>(kMsgGetFood);
  SendTo(target, &msg);
  scene::scenePinataFoodSource_s* food = msg.food;
  if (food == nullptr) {
    return 0;
  }
  strategy->_selectorTryToDoTargets.foodSource = food;
  const int32_t eats = entityStrategyPinataSelectorTryToDo(strategy, kStrategyEat, &strategy->_selector);
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  return eats != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824A8DC8, meEatFood);

namespace {

constexpr float kWalkAwayLeast = 16.0f;   // 0x8200843C
constexpr float kReachScale = 2.0f;       // 0x820E6F80
constexpr float kWalkAwaySector = std::bit_cast<float>(0x3EC90FDBu);  // 0x82161504, pi / 8
constexpr uint32_t kRegionGarden = 3;

}  // namespace

// meSelectWalkAwayDestination(out, actor, from): a free place for the actor in the sector facing away from `from`
// (pi / 8 wide), between its reach (at least 16) and that plus twice its reach (at least 16) more, in the garden's
// perimeter region. 1 when one was found, else 0.
uint32_t meSelectWalkAwayDestination(ml::mlVec* out, avatar::avatarInst_s* actor, avatar::avatarInst_s* from) {
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* surfaces = scene::scenePathObjectGetSurfaceTable(actor->_pathObject.pathObject);
  garden::gardenMain_s* garden = entityScenePinataGarden(actor->scene);
  ml::mlVec position;
  ml::mlVec fromPosition;
  float yaw = 0.0f;
  avatarPosGet(actor, &position);
  avatarPosGet(from, &fromPosition);
  ml::mlVecGetYawTo(&fromPosition, &position, &yaw);
  const actor::actorBodyInst_s* body = ActorBody(actor);
  const float reach = pinataactor::BodySize(body);
  const float twice = reach * kReachScale;
  const float least = std::max(kWalkAwayLeast, reach);
  const float extra = std::max(kWalkAwayLeast, twice);
  const float most = extra + least;
  const scene::sceneRegion_s* perimeter = entitySceneFindRegion(garden::gardenMainGetScene(garden), kRegionGarden);
  return support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &position, yaw, kWalkAwaySector, 4, least, most, reach, pinataactor::StandSpace(body), perimeter, nullptr, out, 0, 0, 0, surfaces, 0) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824A8C28, meSelectWalkAwayDestination);

// entityStrategyPinataAnimalInvestigateReactionBegin(reaction, strategy, target, kind): the reaction starts on the
// target. A rested animal only eats; otherwise by kind it eats (1, or 2 for some produce), cheers at the target (3),
// meets it (4, 5, unless the target rests), taunts a house holding a disliked tag (6, else drinks from the target's
// drink source) or reacts to fruit and veg by its aggression (8). 1 when a reaction started (the meet's own answer for
// 4 and 5).
int32_t entityStrategyPinataAnimalInvestigateReactionBegin(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, int32_t kind) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  reaction->interest = kind;
  reaction->plantReaction = 0;
  reaction->target = target;
  if (IsRested(actor) && kind != kReactionKindEat && kind != kReactionKindEatProduce) {
    return 0;
  }
  switch (kind) {
    case kReactionKindEat:
      return meEatFood(reaction, strategy);
    case kReactionKindEatProduce:
      // The target is a sleeping bif plant (InterestClassify's kind 2): eaten when its weed ability is one of these.
      switch (*avatar::avatarInstGetBifPlantSpecialAbility(target)) {
        case 4:
        case 16:
        case 32:
        case 128:
          return meEatFood(reaction, strategy);
        default:
          return 0;
      }
    case kReactionKindCheer: {
      ml::mlVec pos;
      avatarPosGet(target, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      return PlayReaction(mind, kTransitionCheer);
    }
    case kReactionKindMeet:
    case kReactionKindMeet + 1:
      if (IsRested(target)) {
        return 0;
      }
      // The original passes the target and the kind on as they stood in its registers.
      return support::supportPinataActorStrategyTryToMeetTarget(strategy, target);
    case kReactionKindTaunt:
      if (TagClass(target) == kTargetTypeHouse && HouseHoldsDislike(strategy, target)) {
        return PlayReaction(mind, kTransitionTaunt);
      }
      return DrinkFromTarget(reaction, strategy, mind);
    case kReactionKindFruit: {
      const int32_t type = TagClass(target);
      if (type != kTargetTypeFruit && type != kTargetTypeVeg) {
        return 0;
      }
      reaction->plantReaction = static_cast<int32_t>(meSelectReactionFromAggression(strategy, target));
      return meBeginReactionToFruitAndVeg(reaction, strategy, mind);
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824A8358, entityStrategyPinataAnimalInvestigateReactionBegin);

}  // namespace detip::native::entity
