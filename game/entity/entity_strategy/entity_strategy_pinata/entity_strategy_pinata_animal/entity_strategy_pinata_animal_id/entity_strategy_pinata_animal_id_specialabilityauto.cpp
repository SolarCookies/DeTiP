// entity_strategy_pinata_animal_id_specialabilityauto, native: the strategy where an animal uses its special ability
// on its own, without being directed (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_specialabilityauto.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kModeApproach = 3;  // to the subject
constexpr int32_t kModeDone = 43;
constexpr int32_t kModeStart = 134;
constexpr int32_t kModeSubjectGone = 151;

constexpr uint32_t kMsgYoink = 160;        // +4: the avatar taken
constexpr uint32_t kMsgSubjectDone = 327;  // +4 the subject, +8 zero when it is done

constexpr int32_t kStrategySpecialAbilityAuto = 1214;
constexpr int32_t kStrategyAbilityTarget = 1222;  // offered to the subject of the recruiting ability
constexpr uint32_t kStrategyBusyA = 1096;         // what keeps a subject from being recruited
constexpr uint32_t kStrategyBusyB = 1199;

constexpr int32_t kAbilityFoodFirst = 7;
constexpr int32_t kAbilityFoodLast = 8;
constexpr int32_t kAbilityProduce = 9;
constexpr int32_t kAbilityRecruit = 11;

constexpr uint32_t kBodyAwake = 1139;  // body flag byte
constexpr uint32_t kMoveWalkOrRun = 3;

constexpr float kBlockSeconds = 30.0f;  // 0x820E74F4

// Message 327: the subject (+4) is done with the ability when +8 is zero.
struct MsgSubjectDone_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> subject;
  int32_t stillGoing;
};

// The strategy blocked for 30 seconds and something else picked.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategySpecialAbilityAuto, kBlockSeconds);
  DoSomething(strategy);
}

entityBodyPinataAnimalSpecialAbility_s& Ability(avatar::avatarInst_s* actor) {
  return EntityAnimalBodyOf(ActorBody(actor))->_specialAbility;
}

}  // namespace

// entityStrategyPinataAnimalIdSpecialAbilityAutoInit(strategy): the body's potential target forgotten, the start mode.
void entityStrategyPinataAnimalIdSpecialAbilityAutoInit(entityStrategyPinataAnimalInst_s* strategy) {
  EntityAnimalBodyOf(Body(strategy))->_specialAbility.potentialTarget = nullptr;
  strategy->subState = kModeStart;
}
DETIP_NATIVE(sub_82498180, entityStrategyPinataAnimalIdSpecialAbilityAutoInit);

// entityStrategyPinataAnimalIdSpecialAbilityAutoMessage(strategy, msg): nothing handled; a yoink of the subject
// forgets it and the animal stops; a finished subject is forgotten.
void entityStrategyPinataAnimalIdSpecialAbilityAutoMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoink) {
    if (reinterpret_cast<MsgAvatar_s*>(msg)->avatar.get() == strategy->_specialAbilityAuto.target.get()) {
      strategy->_specialAbilityAuto.target = nullptr;
      entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, kModeSubjectGone);
    }
    return;
  }
  const auto* done = reinterpret_cast<const MsgSubjectDone_s*>(msg);
  if (id != kMsgSubjectDone || done->stillGoing != 0) {
    return;
  }
  if (strategy->_specialAbilityAuto.target.get() == done->subject.get()) {
    strategy->_specialAbilityAuto.target = nullptr;
  }
}
DETIP_NATIVE(sub_824985F8, entityStrategyPinataAnimalIdSpecialAbilityAutoMessage);

// entityStrategyPinataAnimalIdSpecialAbilityAutoCanDo(strategy): 1 for an animal with an automatic ability (its stats'
// ability asset id, 64 bits) whose body has one ready (usable automatically, has it, and unlimited uses or uses
// counted), wants to (+1139), and is grown when the ability is a producer's; else 0.
float entityStrategyPinataAnimalIdSpecialAbilityAutoCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint64_t aid = 0;
  std::memcpy(&aid, stats::statsActorCommonGetSpecialAbilityAid(ActorStats(actor)), sizeof(aid));
  const entityBodyPinataAnimalSpecialAbility_s& ability = Ability(actor);
  float result = 0.0f;
  if (aid != 0 && ability.canUseAutomatically != 0 && ability.hasSpecialAbility != 0 && (ability.hasUnlimitedUses != 0 || ability.usageCount != 0)) {
    if (BodyFlag(ActorBody(actor), kBodyAwake) != 0 && (ability.isProducer == 0 || actor->_pinata.isMature != 0)) {
      result = 1.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82497FF0, entityStrategyPinataAnimalIdSpecialAbilityAutoCanDo);

// entityStrategyPinataAnimalIdSpecialAbilityAutoIntendToDo(strategy): 1 when the body names a potential target or the
// ability's asset picks a suitable target near the animal, which becomes the subject; else 0.
float entityStrategyPinataAnimalIdSpecialAbilityAutoIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* subject = Ability(actor).potentialTarget;
  if (subject == nullptr) {
    uint8_t aid[asset::kAidSize];
    std::memcpy(aid, stats::statsActorCommonGetSpecialAbilityAid(ActorStats(actor)), sizeof(aid));
    void* data = asset::assetManOpen_821D1CD0(aid);
    subject = support::supportPinataSpecialAbilitySelectSuitableTarget(static_cast<const entityStatePinataSpecialParams_s*>(data), actor);
    asset::assetManCloseData(data);
    if (subject == nullptr) {
      return 0.0f;
    }
  }
  strategy->_specialAbilityAuto.target = subject;
  return 1.0f;
}
DETIP_NATIVE(sub_82498098, entityStrategyPinataAnimalIdSpecialAbilityAutoIntendToDo);

// entityStrategyPinataAnimalIdSpecialAbilityAutoTick(strategy): without a subject it gives up. Else the subject goes
// on the body's list for this frame and: the start walks to the subject (or, for an ability on itself, uses it; a
// recruiting ability offers the subject strategy 1222 unless it is busy with 1096 or 1199); the walk uses the ability
// at the end, or stops once the subject is gone (for a food ability, once its food source is); done, the ability is
// used and it gives up.
void entityStrategyPinataAnimalIdSpecialAbilityAutoTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* subject = strategy->_specialAbilityAuto.target;
  if (subject == nullptr) {
    GiveUp(strategy);
    return;
  }
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&EntityPinataBodyOf(ActorBody(Actor(strategy)))->_deflect.anticipatedContacts)) = subject;
  switch (strategy->subState) {
    case kModeApproach: {
      avatar::avatarInst_s* actor = Actor(strategy);
      uint32_t failed = 0;
      actor::actorMindInst_s* mind = ActorMind(actor);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &failed) != 0) {
        if (failed == 0) {
          GiveUp(strategy);
          return;
        }
        entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, kModeSubjectGone);
        return;
      }
      const int32_t ability = support::supportPinataSpecialAbilityGetAbilityId(actor);
      avatar::avatarInst_s* current = ActorStrategy(actor)->_specialAbilityAuto.target;
      if (current != nullptr) {
        if (ability < kAbilityFoodFirst || ability > kAbilityFoodLast) {
          return;
        }
        if (support::supportPinataMsg_Send_GetFoodSource(current) != nullptr) {
          return;
        }
      }
      actor::actorMindGoalListClear(mind);
      entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, kModeSubjectGone);
      return;
    }
    case kModeDone: {
      avatar::avatarInst_s* actor = Actor(strategy);
      entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategySpecialAbilityAuto, kBlockSeconds);
      if (support::supportPinataSpecialAbilityDoAbility(actor) != 0) {
        return;
      }
      GiveUp(strategy);
      return;
    }
    case kModeStart: {
      avatar::avatarInst_s* actor = Actor(strategy);
      const int32_t ability = support::supportPinataSpecialAbilityGetAbilityId(actor);
      avatar::avatarInst_s* current = strategy->_specialAbilityAuto.target;
      if (ability != kAbilityRecruit) {
        entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, current == actor ? kModeSubjectGone : kModeApproach);
        return;
      }
      const uint32_t busy = ActorStrategy(current)->_strategy.strategyId;
      if (busy != kStrategyBusyA && busy != kStrategyBusyB) {
        strategy->_selectorTryToDoTargets.avatar = current;
        const int32_t taken = TryToDo(strategy, kStrategyAbilityTarget);
        strategy->_selectorTryToDoTargets.avatar = nullptr;
        if (taken != 0) {
          return;
        }
      }
      GiveUp(strategy);
      return;
    }
    case kModeSubjectGone:
      if (GoalListEmpty(Mind(strategy))) {
        strategy->subState = kModeDone;
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824981A0, entityStrategyPinataAnimalIdSpecialAbilityAutoTick);

// entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, mode): the approach stands the animal up quickly
// and walks it to the subject (as an actor when its class is of type 1, else as an avatar); at the end a producing
// animal (ability 9 whose body is not ready to produce) plays the produce transition and stands, any other is done.
void entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(mode);
  const int32_t state = static_cast<int32_t>(mode);
  if (state == kModeApproach) {
    actor::actorMindInst_s* mind = ActorMind(actor);
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
    avatar::avatarInst_s* subject = strategy->_specialAbilityAuto.target;
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy)->moveMask = kMoveWalkOrRun;
    if (scene::scenePinataClassType(static_cast<int32_t>(subject->_pinata.tagClass)) == 1) {
      entityStrategyPinataAnimalMoveToActorX(&context, subject);
    } else {
      entityStrategyPinataAnimalMoveToAvatarX(&context, subject);
    }
    return;
  }
  if (state != kModeSubjectGone) {
    return;
  }
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorMindGoalListClear(mind);
  if (support::supportPinataSpecialAbilityGetAbilityId(actor) == kAbilityProduce && EntityAnimalBodyOf(ActorBody(actor))->readyToProduce == 0) {
    AddTransitionThenStand(mind, kTransitionProduceReady);
    return;
  }
  entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(strategy, kModeDone);
}
DETIP_NATIVE(sub_82498658, entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode);

}  // namespace detip::native::entity
