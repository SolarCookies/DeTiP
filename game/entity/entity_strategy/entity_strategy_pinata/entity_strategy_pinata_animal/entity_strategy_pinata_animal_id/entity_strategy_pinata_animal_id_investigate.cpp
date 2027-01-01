// entity_strategy_pinata_animal_id_investigate, native: the Investigate strategy: an animal investigates something new
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_investigate.cpp). Its CanDo sits in the
// InteractWithHelper file, as in stage 1.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/garden/garden_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kStrategyIdInvestigate = 1134;
constexpr uint32_t kExperienceInvestigate = 6;

// The sub states.
constexpr int32_t kSubStateApproach = 3;
constexpr int32_t kSubStateWatch = 89;
constexpr int32_t kSubStateStart = 90;
constexpr int32_t kSubStateHovered = 94;
constexpr int32_t kSubStateReact = 119;

// The interest kinds (entityStrategyPinataAnimalInterestClassify) the strategy tells apart: those that move, and the
// reactions to an egg or a flower and to fruit or a vegetable.
constexpr uint32_t kInterestMovesA = 4;
constexpr uint32_t kInterestMovesB = 5;
constexpr int32_t kReactionEgg = 3;
constexpr int32_t kReactionFlower = 6;
constexpr int32_t kReactionFruitAndVeg = 8;

// The tag classes of a fruit or vegetable the reaction ticks on.
constexpr int32_t kTagClassFruit = 17;
constexpr int32_t kTagClassVegetable = 36;

// The tags that never count what their juice's fly bit allows in the interest search.
constexpr int32_t kTagNoAirA = 32;
constexpr int32_t kTagNoAirB = 34;
constexpr int32_t kTagNoAirC = 119;

constexpr int32_t kRegionGarden = 3;
constexpr int32_t kRegionFlying = 3;
constexpr int32_t kRegionSwimming = 2;
constexpr int32_t kRegionOnFoot = 1;

constexpr uint32_t kLandAtTarget = 7;
constexpr uint32_t kLandRegionAny = 3;

constexpr float kReachSizes = 2.0f;                                   // 0x820E6F80
constexpr float kBlockSeconds = 5.0f;                                 // 0x820E6E90
constexpr float kHoursPerSecond = std::bit_cast<float>(0x3991A2B4u);  // 0x82161418: 1 / 3600
constexpr float kMoveUrgency = 1.5f;                                  // 0x820F5AA8
constexpr float kLandMin = 20.0f;                                     // 0x8215C718
constexpr float kLandMax = 40.0f;                                     // 0x820E6E9C
constexpr float kLandRadius = std::bit_cast<float>(0x3F4CCCCDu);      // 0x8204CCD0: 0.8
constexpr float kLandSeconds = 60.0f;                                 // 0x821611C0

// The stats of the animal's owner record (the juice's stats unit's data, guest actor +120's +48's +0), or null.
stats::statsActorAnimal_s* OwnerStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorAnimal_s>(juice->statsUnit->common.get());
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdInvestigate_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

// The move to an interest that moves: mask 3, urgency 1.5, failing when it cannot match the target's move mode, the
// rest as the default context.
void ApproachContext(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy) {
  DefaultMoveContext(context, strategy);
  context->moveMask = 3;
  context->urgency = kMoveUrgency;
  context->failIfCantMatchTargetMoveMode = 1;
}

}  // namespace

// meCanTargetMove(strategy): 1 when the interest is of a kind that moves (4 and 5), else 0.
static int32_t meCanTargetMove(entityStrategyPinataAnimalInst_s* strategy) {
  const uint32_t kind = entityStrategyPinataAnimalInterestClassify(strategy, strategy->_investigate.target);
  return kind == kInterestMovesA || kind == kInterestMovesB ? 1 : 0;
}
DETIP_NATIVE(sub_82471470, meCanTargetMove);

// entityStrategyPinataAnimalIdInvestigateMessage(strategy, msg): the interest going away (160, 316, 317) is forgotten.
void entityStrategyPinataAnimalIdInvestigateMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  avatar::avatarInst_s* interest = strategy->_investigate.target;
  if (id == 160) {
    if (interest == nullptr || MsgAvatar(msg) != interest) {
      return;
    }
  } else if (id == 316 || id == 317) {
    if (interest != MsgAvatar(msg)) {
      return;
    }
  } else {
    return;
  }
  strategy->_investigate.target = nullptr;
}
DETIP_NATIVE(sub_82470FB8, entityStrategyPinataAnimalIdInvestigateMessage);

// entityStrategyPinataAnimalIdInvestigateIntendToDo(strategy): 1 when the animal finds something of interest (an
// animal that is not of tag 32, 34 or 119 also counts what its juice's fly bit allows) and a safe place to investigate
// it from: an approach in front of a target that moves, else a place in front of it, within two sizes.
float entityStrategyPinataAnimalIdInvestigateIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  uint32_t allowBusy = (JuiceFlags(actor) >> 1) & 1u;
  if (tag == kTagNoAirA || tag == kTagNoAirB || tag == kTagNoAirC) {
    allowBusy = 0;
  }
  avatar::avatarInst_s* interest = nullptr;
  const uint32_t found = entityStrategyPinataAnimalInterestSelectBestTarget(strategy, &interest, 1, 0, 0, allowBusy);
  strategy->_investigate.target = interest;
  if (found == 0) {
    return 0.0f;
  }
  const uint32_t kind = ActorBodyFlags(Actor(strategy))[kFlagResident] != 0 ? 3u : 0u;
  if (meCanTargetMove(strategy) != 0) {
    actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
    if (support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &strategy->_investigate.approachWp, strategy->_investigate.target, 1, kind, nullptr, BodySize(body) * kReachSizes) != 0) {
      return 1.0f;
    }
  }
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  const int32_t safe = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &strategy->_investigate.approachWp, nullptr, strategy->_investigate.target, 1, kind, 0.0f, BodySize(body) * kReachSizes);
  return safe != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82470958, entityStrategyPinataAnimalIdInvestigateIntendToDo);

// entityStrategyPinataAnimalIdInvestigateInit(strategy): the hover timer cleared, the investigation remembered as
// experience 6 (the garden's investigation rate by the owner's experience time, in hours), Investigate blocked for 5
// seconds, and the approach starts (90). Without owner stats the original reads near guest address 0; natively those
// read as 0.
void entityStrategyPinataAnimalIdInvestigateInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_investigate.flyApproachTimer = 0.0f;
  avatar::avatarInst_s* target = strategy->_investigate.target;
  stats::statsActorAnimal_s* owner = OwnerStats(actor);
  const float experience = owner != nullptr ? *stats::statsActorAnimalGetInvestigateExperience(owner) : 0.0f;
  const uint32_t kept = owner != nullptr ? static_cast<uint32_t>(stats::statsActorAnimalGetInvestigateExperienceKept(owner)) : 0u;
  const float rate = pinataactor::PinataActorOf(actor)->juice.garden->time->timeScale;  // experience counts in clock time
  const float hours = rate * experience * kHoursPerSecond;
  support::supportPinataMemoryAddExperienceEx(actor, hours, kExperienceInvestigate, target, 0, 0, kept, 1);
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdInvestigate, kBlockSeconds);
  SetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_82470AB8, entityStrategyPinataAnimalIdInvestigateInit);

// entityStrategyPinataAnimalIdInvestigateTick(strategy): without an interest the animal does something else; while not
// starting (90) it looks at it. 90 starts the approach (3). Approaching, an interest outside the garden ends it; once
// there (a failed walk ends it too) a flier that may investigate from the air hovers out its timer (then 94);
// otherwise the interest has to be in the region the animal moves in (3 flying, 2 swimming, 1 on foot) and still
// interesting, and the investigation plays (89, then the reaction 119). The reaction to an egg or a flower (3, 6)
// lasts while the goals do; to fruit or a vegetable (8, the target's tag class 17 or 36) until its own tick ends it.
void entityStrategyPinataAnimalIdInvestigateTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (static_cast<avatar::avatarInst_s*>(strategy->_investigate.target) == nullptr) {
    DoSomething(strategy);
    return;
  }
  if (strategy->subState != kSubStateStart) {
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_investigate.target);
  }
  switch (strategy->subState) {
    case kSubStateApproach: {
      const uint32_t fromAir = (JuiceFlags(actor) >> 1) & 1u;
      if (support::supportPinataAvatarGetGardenRegionAtPosition(strategy->_investigate.target) != kRegionGarden) {
        actor::actorMindGoalListClear(mind);
        DoSomething(strategy);
        return;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        DoSomething(strategy);
        return;
      }
      if (fromAir != 0 && BodyFlags(body)[kFlagHovers] != 0 && std::bit_cast<uint32_t>(strategy->_investigate.flyApproachTimer) != 0) {
        if (RunDown(&strategy->_investigate.flyApproachTimer, actor) == 0.0f) {
          SetSubState(strategy, kSubStateHovered);
          return;
        }
      }
      avatar::avatarInst_s* target = strategy->_investigate.target;
      const uint8_t* moveFlags = ActorBodyFlags(Actor(strategy));
      int32_t region = kRegionFlying;
      if (moveFlags[kFlagInGarden] == 0) {
        region = moveFlags[kFlagRunning] != 0 ? kRegionSwimming : kRegionOnFoot;
      }
      if (region != static_cast<int32_t>(support::supportPinataAvatarGetGardenRegionAtPosition(target))) {
        DoSomething(strategy);
        return;
      }
      entityStrategyPinataAnimalInterestParams_s params{};
      params.strategy = strategy;
      params.mustBeSeen = 1;
      params.allowCarried = 0;
      params.allowScary = 0;
      params.allowBusy = fromAir;
      params.allowAvoided = 1;
      if (meIsCandidateOfInterest(&params, target) == 0) {
        DoSomething(strategy);
        return;
      }
      SetSubState(strategy, kSubStateWatch);
      return;
    }
    case kSubStateWatch:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kSubStateReact);
      }
      return;
    case kSubStateStart:
      SetSubState(strategy, kSubStateApproach);
      return;
    case kSubStateHovered:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kSubStateReact: {
      entityStrategyPinataAnimalInvestigateReactionInst_s* reaction = &strategy->_investigateReaction;
      const int32_t kind = reaction->interest;
      actor::actorMindInst_s* reactMind = ActorMind(Actor(strategy));
      if (kind == kReactionEgg || kind == kReactionFlower) {
        if (GoalListEmpty(reactMind)) {
          DoSomething(strategy);
        }
        return;
      }
      if (kind != kReactionFruitAndVeg) {
        return;
      }
      const int32_t tagClass = static_cast<int32_t>(static_cast<avatar::avatarInst_s*>(reaction->target)->_pinata.tagClass);
      if ((tagClass == kTagClassFruit || tagClass == kTagClassVegetable) && meTickReactionToFruitAndVeg(reaction, strategy, reactMind) != 0) {
        DoSomething(strategy);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82470B70, entityStrategyPinataAnimalIdInvestigateTick);

// entityStrategyPinataAnimalIdInvestigate_meSetSubState(strategy, subState): 3 goes to a safe place to investigate
// from (else does something else): to a target that moves as a run that has to match its move mode, the hover timer
// set from the parameters, else a meander. 89 turns to the interest and plays the investigate transition; 94 lands
// within 20 to 40 (a flier hovered out its timer); 119 begins the reaction to an interest still available, else the
// animal does something else.
void entityStrategyPinataAnimalIdInvestigate_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateApproach: {
      const mlVec* pos = &strategy->_investigate.approachWp;
      if (support::supportPinataAStarIsWpSafeForActorX(actor, pos, 0) == 0) {
        break;
      }
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, kGoalGetStanding);
      if (meCanTargetMove(strategy) != 0) {
        const auto* params = reinterpret_cast<const InvestigateParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdInvestigate));
        entityStrategyPinataAnimalMoveContext_s context;
        ApproachContext(&context, strategy);
        entityStrategyPinataAnimalMoveToActorX(&context, strategy->_investigate.target);
        strategy->_investigate.flyApproachTimer = params->hoverTime;
        return;
      }
      entityStrategyPinataAnimalMoveMeanderToDestination(strategy, pos, kMoveUrgency, 0.0f, 0, 1, 1);
      return;
    }
    case kSubStateWatch: {
      mlVec pos;
      avatar::avatarPosGet(strategy->_investigate.target, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddTransitionThenStand(mind, kTransitionInvestigate);
      return;
    }
    case kSubStateHovered: {
      actor::actorMindGoalListClear(mind);
      const Ptr<ds::dsHandleUnit_s> noTarget = nullptr;
      support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, static_cast<int32_t>(kLandAtTarget), &noTarget, 0, static_cast<int32_t>(kLandRegionAny), kLandMin, kLandMax, kLandRadius);
      AddLandAnywhere(mind, kLandSeconds, 1);
      return;
    }
    case kSubStateReact: {
      avatar::avatarInst_s* target = strategy->_investigate.target;
      if (support::supportPinataMsg_Send_IsAvailableForInteraction(target) != 0) {
        const uint32_t kind = entityStrategyPinataAnimalInterestClassify(strategy, strategy->_investigate.target);
        if (kind != 0 && entityStrategyPinataAnimalInvestigateReactionBegin(&strategy->_investigateReaction, strategy, strategy->_investigate.target, static_cast<int32_t>(kind)) != 0) {
          return;
        }
      }
      break;
    }
    default:
      return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82471008, entityStrategyPinataAnimalIdInvestigate_meSetSubState);

}  // namespace detip::native::entity
