// entity_strategy_pinata_animal_id_specialability, native: the strategy where an animal uses its special ability on a
// subject (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_specialability.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kModeGiveUp = 40;
constexpr int32_t kModeUse = 42;
constexpr int32_t kModeSubjectGone = 43;
constexpr int32_t kModeExitInterrupted = 48;
constexpr int32_t kModeSubjectBusy = 151;

constexpr uint32_t kMsgQueryBusy = 638;    // answered at +4: nonzero while the subject is busy
constexpr uint32_t kMsgYoink = 160;        // +4: the avatar taken
constexpr uint32_t kMsgSubjectDone = 327;  // +4 the subject, +8 zero when it is done

constexpr int32_t kAbilityFight = 6;
constexpr int32_t kFactoryUnitFight = 1;  // the factory unit kind of a fight

constexpr uint32_t kBodyRested = 1120;  // body flag bytes
constexpr uint32_t kBodyAwake = 1139;

constexpr float kTurnSeconds = 3.0f;  // 0x8212B3DC
constexpr float kBusyWaitMin = 0.5f;  // 0x820CC70C
constexpr float kBusyWaitMax = 1.0f;  // 0x8215C734

// Message 638: asks whether the avatar is busy, answered at +4.
struct MsgQueryBusy_s {
  obj::objMsg_s header;
  int32_t busy;
};

// Message 327: the subject (+4) is done with the ability when +8 is zero.
struct MsgSubjectDone_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> subject;
  int32_t stillGoing;
};

// Whether the subject answers busy to message 638.
bool SubjectIsBusy(avatar::avatarInst_s* subject) {
  MsgQueryBusy_s msg;
  obj::objMsgInit(&msg.header, kMsgQueryBusy);
  msg.busy = 0;
  obj::objInstSendMsg(actor::AsObj(subject), &msg.header);
  return msg.busy != 0;
}

// The ability's asset closed and forgotten.
void CloseAbilityAsset(entityStrategyPinataAnimalInst_s* strategy) {
  const void* data = strategy->_specialAbility.abilityParams;
  if (data != nullptr) {
    asset::assetManCloseData(data);
    strategy->_specialAbility.abilityParams = nullptr;
  }
}

}  // namespace

// entityStrategyPinataAnimalIdSpecialAbilityInit(strategy): a busy subject waits; otherwise the ability is used when
// its conditions hold, else the animal gives up.
void entityStrategyPinataAnimalIdSpecialAbilityInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (SubjectIsBusy(strategy->_specialAbility.target)) {
    entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, kModeSubjectBusy);
    return;
  }
  // The original also hands the subject over in r4, which the conditions test does not read.
  const uint32_t valid = support::supportPinataSpecialAbilityConditionsValid(actor);
  entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, valid != 0 ? kModeUse : kModeGiveUp);
}
DETIP_NATIVE(sub_82497768, entityStrategyPinataAnimalIdSpecialAbilityInit);

// entityStrategyPinataAnimalIdSpecialAbilityRelease(strategy): the ability's asset closed; a subject the ability was
// being used on is told it no longer is.
void entityStrategyPinataAnimalIdSpecialAbilityRelease(entityStrategyPinataAnimalInst_s* strategy) {
  CloseAbilityAsset(strategy);
  if (strategy->subState == kModeUse) {
    avatar::avatarInst_s* subject = strategy->_specialAbility.target;
    if (subject != nullptr) {
      support::supportPinataMsg_Send_SetSubjectOfSpecialAbility(subject, 0);
    }
  }
}
DETIP_NATIVE(sub_824977F8, entityStrategyPinataAnimalIdSpecialAbilityRelease);

// entityStrategyPinataAnimalIdSpecialAbilityMessage(strategy, msg): nothing handled; a yoink of the subject forgets it
// and the animal stops; a finished subject is forgotten.
void entityStrategyPinataAnimalIdSpecialAbilityMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoink) {
    if (reinterpret_cast<MsgAvatar_s*>(msg)->avatar.get() == strategy->_specialAbility.target.get()) {
      strategy->_specialAbility.target = nullptr;
      entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, kModeSubjectGone);
    }
    return;
  }
  const auto* done = reinterpret_cast<const MsgSubjectDone_s*>(msg);
  if (id != kMsgSubjectDone || done->stillGoing != 0) {
    return;
  }
  if (strategy->_specialAbility.target.get() == done->subject.get()) {
    strategy->_specialAbility.target = nullptr;
  }
}
DETIP_NATIVE(sub_82497B40, entityStrategyPinataAnimalIdSpecialAbilityMessage);

// entityStrategyPinataAnimalIdSpecialAbilityExitInterrupted(strategy): an interrupted fight ability resumes the fight
// the scene's factory made (its first unit of kind 1); sub state 48.
void entityStrategyPinataAnimalIdSpecialAbilityExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataSpecialAbilityGetAbilityId(actor) == kAbilityFight) {
    scenecontrol::entitySceneControlPinataFactoryInst_s* factory = scene::scenePinataGetFactory(app::appSceneGetPinata(actor->scene));
    if (factory != nullptr) {
      const ds::dsList2_s& units = factory->sceneControlList;
      const uint8_t* end = units.top;
      for (const uint8_t* block = units.base; block < end; block += units.blockSize) {
        const auto* unit = reinterpret_cast<const scenecontrol::entitySceneControlPinataFactoryUnit_s*>(block);
        if (unit->id == kFactoryUnitFight) {
          if (unit->control != nullptr) {
            scenecontrol::entitySceneControlPinataFight2ResumeFight(reinterpret_cast<scenecontrol::entitySceneControlPinataFight2Inst_s*>(static_cast<obj::objInst_s*>(unit->control)));
          }
          break;
        }
      }
    }
  }
  strategy->subState = kModeExitInterrupted;
}
DETIP_NATIVE(sub_82497BA0, entityStrategyPinataAnimalIdSpecialAbilityExitInterrupted);

// entityStrategyPinataAnimalIdSpecialAbilityCanDo(strategy): 1 for an animal with an ability (its stats' ability asset
// id, 64 bits) whose body has one ready (hasSpecialAbility, and unlimited uses or uses counted), when it is rested or
// its body's +1139 is set.
float entityStrategyPinataAnimalIdSpecialAbilityCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  uint64_t aid = 0;
  std::memcpy(&aid, stats::statsActorCommonGetSpecialAbilityAid(ActorStats(actor)), sizeof(aid));
  const entityBodyPinataAnimalSpecialAbility_s& ability = EntityAnimalBodyOf(ActorBody(actor))->_specialAbility;
  float result = 0.0f;
  if (aid != 0 && ability.hasSpecialAbility != 0 && (ability.hasUnlimitedUses != 0 || ability.usageCount != 0)) {
    const uint32_t kind = actor->_pinata.tagClass;
    actor::actorBodyInst_s* own = ActorBody(actor);
    const bool rested = (kind == 0 || kind == 2) && own != nullptr && BodyFlag(own, kBodyRested) == 0;
    if (rested || BodyFlag(ActorBody(actor), kBodyAwake) != 0) {
      result = 1.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_824975C8, entityStrategyPinataAnimalIdSpecialAbilityCanDo);

// entityStrategyPinataAnimalIdSpecialAbilityIntendToDo(strategy): the target offered (taken from the selector's
// targets, which are cleared) becomes the subject; the species' ability asset is opened and kept when the target suits
// the ability, else closed again. 1 when it suits, else 0.
float entityStrategyPinataAnimalIdSpecialAbilityIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (target == nullptr) {
    return 0.0f;  // 0x8215C724
  }
  strategy->_specialAbility.target = target;
  uint8_t aid[asset::kAidSize];
  std::memcpy(aid, stats::statsActorCommonGetSpecialAbilityAid(stats), sizeof(aid));
  void* data = asset::assetManOpen_821D1CD0(aid);
  if (support::supportPinataSpecialAbilityIsTargetSuitable(actor, target) == 0) {
    asset::assetManCloseData(data);
    return 0.0f;  // 0x8215C724
  }
  strategy->_specialAbility.abilityParams = data;
  return 1.0f;  // 0x8215C734
}
DETIP_NATIVE(sub_82497678, entityStrategyPinataAnimalIdSpecialAbilityIntendToDo);

// entityStrategyPinataAnimalIdSpecialAbilityTick(strategy): without a subject the animal does something else; with one
// the subject is added to the body's list for this frame and, by mode once the goals are done: giving up and a gone
// subject pick something else, the use ends as the subject gone, and a busy subject is asked again (still busy: wait
// again, else the animal is directed at it and picks something else).
void entityStrategyPinataAnimalIdSpecialAbilityTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* subject = strategy->_specialAbility.target;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (subject == nullptr) {
    DoSomething(strategy);
    return;
  }
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(&EntityPinataBodyOf(ActorBody(actor))->_deflect.anticipatedContacts)) = subject;
  const bool idle = GoalListEmpty(mind);
  switch (strategy->subState) {
    case kModeGiveUp:
      if (idle) {
        DoSomething(strategy);
      }
      return;
    case kModeUse:
      if (idle) {
        entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, kModeSubjectGone);
      }
      return;
    case kModeSubjectGone:
      DoSomething(strategy);
      return;
    case kModeSubjectBusy:
      if (!idle) {
        return;
      }
      if (SubjectIsBusy(strategy->_specialAbility.target)) {
        entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, kModeSubjectBusy);
        return;
      }
      support::supportPinataMsg_Send_DirectedTowardsAvatar(Actor(strategy), strategy->_specialAbility.target, 0);
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82497860, entityStrategyPinataAnimalIdSpecialAbilityTick);

// entityStrategyPinataAnimalIdSpecialAbility_meSetMode(strategy, mode): leaving the use tells the subject it no longer
// is one. Giving up (40) stands and looks disappointed; the use (42) stands, turns to the subject (3 seconds), does the
// special on it and tells it so; a gone subject (43) closes the ability's asset; a busy one (151) stands and waits half
// a second to a second.
void entityStrategyPinataAnimalIdSpecialAbility_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->subState == kModeUse && strategy->_specialAbility.target != nullptr) {
    support::supportPinataMsg_Send_SetSubjectOfSpecialAbility(strategy->_specialAbility.target, 0);
  }
  strategy->subState = static_cast<int32_t>(mode);
  switch (static_cast<int32_t>(mode)) {
    case kModeGiveUp: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    }
    case kModeUse: {
      actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
      actor::actorMindInst_s* mind = ActorMind(actor);
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      pinataactor::PinataBodyOf(body)->targetAvatar = strategy->_specialAbility.target;
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_specialAbility.target, kTurnSeconds);
      AddTransitionThenStand(mind, kTransitionSpecialOnTarget);
      support::supportPinataMsg_Send_SetSubjectOfSpecialAbility(strategy->_specialAbility.target, 1);
      return;
    }
    case kModeSubjectGone:
      CloseAbilityAsset(strategy);
      return;
    case kModeSubjectBusy: {
      actor::actorMindInst_s* mind = ActorMind(actor);
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddWaitGoal(mind, kBusyWaitMin, kBusyWaitMax);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82497C40, entityStrategyPinataAnimalIdSpecialAbility_meSetMode);

}  // namespace detip::native::entity
