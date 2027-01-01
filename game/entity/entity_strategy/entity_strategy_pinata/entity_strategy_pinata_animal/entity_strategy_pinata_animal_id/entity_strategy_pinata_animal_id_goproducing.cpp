// entity_strategy_pinata_animal_id_goproducing, native: the GoProducing strategy: a pinata that produces goods goes to
// its shed (a home of type 4 built for its kind) to make them.

#include "core/native.h"
#include "game/budget/budget.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr int32_t kStrategyIdFire = 1184;
constexpr int32_t kHomeTypeShed = 4;
constexpr int32_t kHomeResidentCount = 5;
constexpr int32_t kHappyModeContent = 2;
constexpr int32_t kShedClass = 18;
constexpr uint32_t kShedSearch = 2048;
constexpr int32_t kClassProduce = 25;

// The sub states (the home strategy's shared ones among them: 56 and 79 leave the home, 76 enters it).
constexpr uint32_t kSubStateAtEntrance = 3;
constexpr uint32_t kSubStateHidden = 6;
constexpr uint32_t kSubStateGiveUp = 40;
constexpr uint32_t kSubStateEnter = 47;
constexpr uint32_t kSubStateHomeLeft = 56;
constexpr uint32_t kSubStateWaitToEnter = 58;
constexpr uint32_t kSubStateProducing = 75;
constexpr uint32_t kSubStateEntering = 76;
constexpr uint32_t kSubStateLeaving = 79;
constexpr uint32_t kHomeSubStateLeave = 83;
constexpr uint32_t kSubStateLanding = 85;
constexpr uint32_t kSubStateStart = 91;
constexpr uint32_t kSubStateProduced = 95;
constexpr uint32_t kSubStateNoShed = 105;
constexpr uint32_t kSubStateScout = 127;
constexpr int32_t kScoutModeGiveUp = 3;

// The interrupt that lets a waiting pinata go into its shed, and the mask handled in the other sub states
// (0x820E6E68).
constexpr uint32_t kInterruptWaiting = 0x10000080u;
constexpr interruptMask_s kInterruptsAtWork = {{0x10000BDBu, 0x20000117u}};

constexpr uint32_t kMsgProducerHidden = 358;  // to the shed: the producer is inside
constexpr uint32_t kMsgProduce = 359;         // to the shed: +4 the produce tag, +8 0

// The body's flags.
constexpr uint32_t kBodyLanded = 1062;
constexpr uint32_t kBodyCanEnter = 1107;
constexpr uint32_t kBodyAwake = 1139;

constexpr float kHiddenWaitMin = 0.1f;  // 0x8215C720
constexpr float kHiddenWaitMax = 0.2f;  // 0x820C92DC
constexpr float kSulkSeconds = 60.0f;   // 0x821611C0
constexpr float kReachSizes = 2.0f;     // 0x820E6F80

// The search flags of the shed search: within the garden (2048).
constexpr scene::scenePinataSearchFlags_s kShedSearchFlags = {kShedSearch, 0, 0};

// objMsg_e 359: the shed makes a produce of the tag.
struct MsgProduce {
  obj::objMsg_s header;
  int32_t tag;     // +0x04
  uint32_t value;  // +0x08 0
};

// meDoesHomeMeetShedStandards(actor, home): 1 for a shed (home type 4) of the tag the actor's stats ask for. The shed
// search's filter (its context the actor).
int32_t meDoesHomeMeetShedStandards(void* context, avatar::avatarInst_s* home) {
  auto* actor = static_cast<avatar::avatarInst_s*>(context);
  stats::statsManagerUnit_s* unit = entityAvatarPinataHomeGetStatsUnit(home);
  if (static_cast<int32_t>(stats::statsAvatarHomeGetType(unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr)) != kHomeTypeShed) {
    return 0;
  }
  return stats::statsActorAnimalGetShedTag(pinataactor::OwnJuiceStats(actor)) == home->_pinata.tag ? 1 : 0;
}
DETIP_NATIVE(sub_82464828, meDoesHomeMeetShedStandards);

// The pinata heads for its shed's entrance at urgency 1; once there it waits its turn (58) or is at the entrance (3).
void MoveToShedEntrance(entityStrategyPinataAnimalInst_s* strategy) {
  // r5 is left over; the move reads only r3, r4, f1 and r6.
  if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, strategy->_now.target, 0, 0, 1.0f) != 0) {
    entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, strategy->_home.isFlyApproachingEntryTarget != 0 ? kSubStateWaitToEnter : kSubStateAtEntrance);
  }
}

// A mind that crosses reluctant surfaces stops.
void StopCrossingReluctantSurfaces(entityMindPinataAnimalInst_s* mind) {
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
}

bool Interrupted(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask) {
  return entityStrategyPinataAnimalInterruptHandleSingle(strategy, mask) != 0;
}

}  // namespace

// entityStrategyPinataAnimalIdGoProducingCanDo(strategy): 1 when the pinata can produce (a producer that can produce
// now) and the garden budget has room for its produce (its stats' produce tag), the produce then recorded as the last
// tag let through; 0 otherwise, with the reason recorded for the tag won't fit message. The budget is skipped (1) when
// it is off, for a client outside a sub garden, and for the tag the scene lets through.
float entityStrategyPinataAnimalIdGoProducingCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const entityBodyPinataAnimalSpecialAbility_s& ability = AnimalBody(actor)->_specialAbility;
  if (ability.isProducer == 0 || ability.canProduceNow == 0) {
    return 0.0f;
  }
  const int32_t tag = stats::statsActorAnimalGetProduceTag(pinataactor::OwnJuiceStats(actor));
  // The original inlines gardenBudgetGetIsTagAvailable for the produce here (budget::CheckTag runs its rules).
  if (budget::CheckTag(tag, kClassProduce, budget::CheckFrom::kTagAvailable) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82463260, entityStrategyPinataAnimalIdGoProducingCanDo);

// entityStrategyPinataAnimalIdGoProducingIntendToDo(strategy): 1 when a content pinata (happy mode 2 or more) has a
// shed to go to that none of its kind is in yet: the one it was offered, else (when its body allows it) the nearest
// shed meeting the shed standards. The shed is kept as the next target (cleared when there is none).
float entityStrategyPinataAnimalIdGoProducingIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  if (static_cast<uint32_t>(entityBodyPinataHappyMeterGetMode(&body->pinataBody)) < static_cast<uint32_t>(kHappyModeContent)) {
    return 0.0f;
  }
  avatar::avatarInst_s* shed = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (shed == nullptr) {
    if (body->_specialAbility.canUseAutomatically != 0) {
      // r10 still holds the 2048 the search block was given.
      shed = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &kShedClass, &kShedSearchFlags, kShedSearch, 0.0f, nullptr, 1, meDoesHomeMeetShedStandards, actor, nullptr);
    }
    if (shed == nullptr) {
      strategy->_next.target = nullptr;
      return 0.0f;
    }
  }
  const int32_t tag = actor->_pinata.tag;
  for (int32_t i = 0; i < kHomeResidentCount; ++i) {
    avatar::avatarInst_s* resident = entityAvatarPinataHomeGetResident(shed, static_cast<uint32_t>(i));
    if (resident != nullptr && resident->_pinata.tag == tag) {
      return 0.0f;
    }
  }
  strategy->_next.target = shed;
  return 1.0f;
}
DETIP_NATIVE(sub_82463680, entityStrategyPinataAnimalIdGoProducingIntendToDo);

// entityStrategyPinataAnimalIdGoProducingInit(strategy): the bed in its shed reserved, the trip started (sub state 91).
void entityStrategyPinataAnimalIdGoProducingInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  StopCrossingReluctantSurfaces(AnimalMind(actor));
  avatar::avatarInst_s* home = strategy->_now.target;
  strategy->_scout.mode = 0;
  if (home != nullptr) {
    entityAvatarPinataHomeReserveBed(home, actor);
  }
  entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_824637B8, entityStrategyPinataAnimalIdGoProducingInit);

// entityStrategyPinataAnimalIdGoProducingRelease(strategy): checked out of its shed, which is forgotten, and available
// for interaction again.
void entityStrategyPinataAnimalIdGoProducingRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  StopCrossingReluctantSurfaces(AnimalMind(actor));
  avatar::avatarInst_s* home = strategy->_now.target;
  if (home != nullptr) {
    entityAvatarPinataHomeCheckOut(home, actor, 1);
  }
  strategy->_now.target = nullptr;
  strategy->subState = 0;
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
}
DETIP_NATIVE(sub_82463830, entityStrategyPinataAnimalIdGoProducingRelease);

// entityStrategyPinataAnimalIdGoProducing_meHandleInterrupts(strategy): an interrupt that leads to another strategy
// tries it (the last one flagged wins, a fire 0x20000100 always), one that only stops this strategy makes the pinata
// pick something else; 1 when it handled one.
uint32_t entityStrategyPinataAnimalIdGoProducing_meHandleInterrupts(entityStrategyPinataAnimalInst_s* strategy) {
  struct Interrupt {
    uint32_t mask;
    int32_t id;  // the strategy it leads to, 0 for one that only stops this one
  };
  static constexpr Interrupt kInterrupts[] = {
      {0x10000001u, 1221}, {0x10000008u, 0}, {0x10000040u, 1083}, {0x10000010u, 1182}, {0x10000002u, 0}, {0x10000100u, 1211}, {0x10000200u, 0},
      {0x10000800u, 1219}, {0x20000001u, 1132}, {0x20000002u, 1057}, {0x20000010u, 1131}, {0x20000004u, 1094},
  };
  bool stop = false;
  int32_t id = kStrategyIdNone;
  for (const Interrupt& interrupt : kInterrupts) {
    if (Interrupted(strategy, interrupt.mask)) {
      if (interrupt.id == 0) {
        stop = true;
      } else {
        id = interrupt.id;
      }
    }
  }
  const bool fire = Interrupted(strategy, 0x20000100u);
  if (fire) {
    id = kStrategyIdFire;
  }
  if (fire || id != kStrategyIdNone) {
    entityStrategyPinataAnimalHomeFailX(strategy);
    entityStrategyPinataAnimalHomeStrategyChanged(strategy);
    if (TryToDo(strategy, id) == 0) {
      DoSomething(strategy);
    }
    return 1;
  }
  if (!stop) {
    return 0;
  }
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  DoSomething(strategy);
  return 1;
}
DETIP_NATIVE(sub_82464620, entityStrategyPinataAnimalIdGoProducing_meHandleInterrupts);

// entityStrategyPinataAnimalIdGoProducingTick(strategy): the trip to the shed and the stay in it. While travelling
// (3, 40, 58, 105, 127) the strategy's interrupts are handled first (a handled one ends the tick); otherwise the
// shared mask. Then by sub state: 3 moves to the shed (in when it arrives, 47; queued at the entrance when the waiting
// interrupt came; else it scouts, 127, or gives up, 40); 58 goes in once its goals are done and its body lets it;
// 127 scouts for the shed; 6 and 75 make the produce once the goals are done (message 359 to the shed, 95), staying
// at home meanwhile; 76 and 79 enter and leave; 40, 105, 56 and 91 pick something else to do.
void entityStrategyPinataAnimalIdGoProducingTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  int32_t waiting = 0;
  switch (strategy->subState) {
    case kSubStateAtEntrance:
    case kSubStateGiveUp:
    case kSubStateWaitToEnter:
    case kSubStateNoShed:
    case kSubStateScout:
      if (entityStrategyPinataAnimalIdGoProducing_meHandleInterrupts(strategy) != 0) {
        return;
      }
      waiting = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptWaiting);
      break;
    default:
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsAtWork);
      break;
  }

  switch (strategy->subState) {
    case kSubStateAtEntrance: {
      if (strategy->_now.target == nullptr) {
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateEnter);
      } else if (waiting != 0) {
        MoveToShedEntrance(strategy);
      } else if (strategy->_scout.mode == kScoutModeGiveUp) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 0);
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateGiveUp);
      } else {
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateScout);
      }
      return;
    }
    case kSubStateHidden:
    case kSubStateProducing: {
      if (!GoalListEmpty(mind)) {
        entityStrategyPinataAnimalHomeAtHomeTickX(strategy);
        return;
      }
      avatar::avatarInst_s* shed = strategy->_now.target;
      const int32_t produce = stats::statsActorAnimalGetProduceTag(pinataactor::OwnJuiceStats(actor));
      if (shed->scene != nullptr) {
        MsgProduce msg;
        obj::objMsgInit(&msg.header, kMsgProduce);
        msg.tag = produce;
        msg.value = 0;
        actor::SendMsg(shed, &msg.header);
      }
      entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateProduced);
      return;
    }
    case kSubStateGiveUp:
    case kSubStateNoShed:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kSubStateHomeLeft:
    case kSubStateStart:
      DoSomething(strategy);
      return;
    case kSubStateWaitToEnter:
      if (strategy->_now.target != nullptr) {
        if (!GoalListEmpty(mind)) {
          return;
        }
        if (FlagAt(actor, kBodyCanEnter) != 0) {
          support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
          entityStrategyPinataAnimalHomeEnterInit(strategy, 3, 0);
          return;
        }
      }
      strategy->subState = kSubStateGiveUp;
      return;
    case kSubStateEntering:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0 && strategy->subState == static_cast<int32_t>(kSubStateHomeLeft)) {
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateHidden);
      }
      return;
    case kSubStateLeaving:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0) {
        DoSomething(strategy);
      }
      return;
    case kSubStateLanding:
      if (FlagAt(actor, kBodyLanded) == 0) {
        entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateGiveUp);
      } else {
        strategy->subState = kSubStateGiveUp;
      }
      return;
    case kSubStateScout: {
      uint32_t succeeded = 0;
      if (entityStrategyPinataAnimalScoutTick(strategy, &succeeded) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, strategy->_now.target != nullptr && succeeded != 0 ? kSubStateStart : kSubStateGiveUp);
      return;
    }
    default:
      entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
      return;
  }
}
DETIP_NATIVE(sub_824638B0, entityStrategyPinataAnimalIdGoProducingTick);

// entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, subState): leaving the scout (127) crosses reluctant
// surfaces again. 6 hides in the shed for a moment and tells it the producer is in (75); 40 turns to the shed and looks
// disappointed; 47 enters it; 91 heads for its entrance; 95 clears the happy meter's events and the produce flag and
// leaves the shed (the home's 83); 105 sulks for a minute; 127 scouts for a safe spot in front of the shed (40 when
// there is none), unless the pinata is not in the garden, which picks something else to do.
void entityStrategyPinataAnimalIdGoProducing_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = Mind(strategy);
  avatar::avatarInst_s* actor = mind->actor;
  if (strategy->subState == static_cast<int32_t>(kSubStateScout)) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateHidden: {
      AddTransitionGoal(mind, kTransitionHidden);
      AddWaitGoal(mind, kHiddenWaitMin, kHiddenWaitMax);
      avatar::avatarInst_s* shed = strategy->_now.target;
      strategy->subState = kSubStateProducing;
      strategy->_home.target = shed;
      if (shed->scene != nullptr) {
        obj::objMsg_s msg;
        obj::objMsgInit(&msg, kMsgProducerHidden);
        actor::SendMsg(shed, &msg);
      }
      return;
    }
    case kSubStateGiveUp: {
      actor::actorMindGoalListClear(mind);
      avatar::avatarInst_s* shed = strategy->_now.target;
      if (shed != nullptr) {
        ml::mlVec pos;
        avatar::avatarPosGet(shed, &pos);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      }
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    }
    case kSubStateEnter:
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
      entityStrategyPinataAnimalHomeEnterInit(strategy, 3, 0);
      return;
    case kSubStateStart:
      MoveToShedEntrance(strategy);
      return;
    case kSubStateProduced: {
      entityBodyPinataInst_s* body = EntityPinataBodyOf(ActorBody(actor));
      support::supportPinataAnimalSetReadyToProduce(actor, 0);
      entityBodyPinataHappyMeter_s& meter = body->_happyMeter;
      meter.events.listSize = 0;
      meter.events.top = meter.events.base;
      meRecalcHappyMeterValue(body->pinataBody.actorBody.actor, &meter);
      AnimalBody(actor)->_specialAbility.canProduceNow = 0;
      strategy->_home.target = strategy->_now.target;
      // r5 and r6 are left over; the home's meSetSubState sets them before it reads them.
      entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateLeave);
      return;
    }
    case kSubStateNoShed: {
      auto* sulk = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
      sulk->extra.timeOutTimer = kSulkSeconds;
      sulk->extra.runOnlyIfLastGoalFailed = 0;
      sulk->extra.canLandOnReluctantSurface = 0;
      sulk->extra._common.flyRegion = 3;
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    }
    case kSubStateScout: {
      if (FlagAt(actor, kBodyAwake) == 0) {
        DoSomething(strategy);
        return;
      }
      entityMindPinataAnimalInst_s* animalMind = EntityAnimalMindOf(mind);
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 1);
      actor::actorBodyInst_s* body = Body(strategy);
      const float reach = body->actor->scale.z * body->radius * kReachSizes;
      ml::mlVec spot;
      // r7 and r8 hold the strategy's actor and its body's actor; the callee does not read them.
      const uint32_t found = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &spot, nullptr, strategy->_now.target, 1, 0, 0.0f, reach);
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 0);
      if (found != 0) {
        const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
        entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
        scout.blockageCriteria = 0;
        scout.urgency = 1.0f;
        scout.mode = 0;
        scout.attemptsRemaining = static_cast<int32_t>(strategy->_table.aggressionScouts[level]);
        scout.destinationWp = spot;
        if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
          return;
        }
      }
      entityStrategyPinataAnimalIdGoProducing_meSetSubState(strategy, kSubStateGiveUp);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82464058, entityStrategyPinataAnimalIdGoProducing_meSetSubState);

}  // namespace detip::native::entity
