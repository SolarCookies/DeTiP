// entity_strategy_pinata_animal_id_ruffianvandalise, native: the ruffian strategy that smashes up something in the
// garden (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_ruffianvandalise.cpp).

#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodyTrampling = 1114;  // body flag byte

constexpr uint32_t kStateApproach = 3;
constexpr uint32_t kStateSmash = 8;
constexpr uint32_t kStateSmashed = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateStart = 100;

constexpr uint32_t kMsgAction = 11;   // +12: the action, its kind the goal that ended
constexpr uint16_t kGoalSmash = 89;
constexpr uint32_t kMsgYoink = 160;   // +4: the avatar taken
constexpr uint32_t kMsgRemoved = 316;  // +4: the avatar removed
constexpr uint32_t kMsgRemovedToo = 317;

constexpr int32_t kStrategyRuffianIdle = 1063;
constexpr uint32_t kRegionVandalise = 3;  // the garden region a ruffian smashes in (sceneRegion_s.regionId)

// The interrupt mask the tick handles (0x820E6DF4).
constexpr interruptMask_s kInterruptsVandalise = {{0x10000408u, 0x20000000u}};

constexpr float kBreakTimer = 2.0f;         // 0x820E6F80
constexpr float kBreakImpulse = 10.0f;      // 0x8210A9F4
constexpr float kMaxSmashAttempts = 20.0f;  // 0x8215C718
constexpr float kTurnSeconds = 5.0f;        // 0x820E6E90
constexpr float kApproachUrgency = 1.5f;    // 0x820F5AA8

using pinataactor::BodySize;
using pinataactor::StandSpace;

// Whether the smash attempts made are still under 20.
bool AttemptsLeft(const entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<float>(strategy->_smash.attempts) < kMaxSmashAttempts;
}

}  // namespace

// entityStrategyPinataAnimalIdRuffianVandaliseCanDo(strategy): 1 for a ruffian (tags 390 to 393), else 0.
float entityStrategyPinataAnimalIdRuffianVandaliseCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t tag = Actor(strategy)->_pinata.tag;
  return (tag >= 390 && tag <= 393) ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82490270, entityStrategyPinataAnimalIdRuffianVandaliseCanDo);

// entityStrategyPinataAnimalIdRuffianVandaliseInit(strategy): the body tramples, the smash state reset (its target the
// vandalise target, if any), then the start state.
void entityStrategyPinataAnimalIdRuffianVandaliseInit(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Body(strategy), kBodyTrampling) = 1;
  strategy->_smash.mode = 0;
  strategy->_smash.target = nullptr;
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
  avatar::avatarInst_s* target = strategy->_vandalise.target;
  if (target != nullptr) {
    strategy->_smash.target = target;
  }
  entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_824903A0, entityStrategyPinataAnimalIdRuffianVandaliseInit);

// entityStrategyPinataAnimalIdRuffianVandaliseRelease(strategy) (name proposed, 82490408 has none in IDA): the smash
// released and the body stops trampling.
void entityStrategyPinataAnimalIdRuffianVandaliseRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  ReleaseSmash(strategy, actor);
  BodyFlag(body, kBodyTrampling) = 0;
}
DETIP_NATIVE(sub_82490408, entityStrategyPinataAnimalIdRuffianVandaliseRelease);

// entityStrategyPinataAnimalIdRuffianVandaliseIntendToDo(strategy): the vandalise state is reset and the target
// offered kept (the offer cleared). A ruffian in the garden's region 3 (or of type 2 in region 2) that is free to
// fight and has no target looks for any ruffian target near it, in the ruffians' range. 1 with a target, else 0.
float entityStrategyPinataAnimalIdRuffianVandaliseIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t type = scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor);
  strategy->_vandalise.totalCoinValue = 0;
  strategy->_vandalise.targetPos.z = 0.0f;
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  strategy->_vandalise.targetPos.y = 0.0f;
  strategy->_vandalise.targetPos.x = 0.0f;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_vandalise.target = offered;
  const int32_t region = support::supportPinataAvatarGetGardenRegionAtPosition(actor);
  const bool inRegion = region == 2 ? type == 2 : region == 3;
  if (!inRegion || support::supportPinataActorIsAvailableToFight(actor) == 0) {
    return 0.0f;
  }
  avatar::avatarInst_s* self = Actor(strategy);
  app::appScene_s* scene = self->scene;
  garden::gardenMain_s* garden = appSceneGetGarden(scene);
  ml::mlVec pos = AvatarPos(self);
  if (strategy->_vandalise.target == nullptr) {
    const float range = garden::gardenMainGetRuffians(garden)->ruffiansControllerInst->vandaliseTargetRange;
    strategy->_vandalise.target = nullptr;
    avatar::avatarInst_s* target = nullptr;
    avatar::avatarInst_s* second = static_cast<avatar::avatarInst_s*>(strategy->_vandalise.attachedAvatar);
    scene::scenePinataSearchItemFindAnyRuffianTarget(scene, self, &pos, 0, 0, &target, &second, 0, range);
    strategy->_vandalise.target = target;
    strategy->_vandalise.attachedAvatar = second;
  }
  return strategy->_vandalise.target != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824902A0, entityStrategyPinataAnimalIdRuffianVandaliseIntendToDo);

// entityStrategyPinataAnimalIdRuffianVandaliseMessage(strategy, msg): the end of the smash goal (89) hits the target
// (impact 8); a yoink (160) or a removal (316, 317) of the target forgets it, and of the second target forgets that
// one and gives up (a removal only while smashing, 8).
void entityStrategyPinataAnimalIdRuffianVandaliseMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (id == kMsgAction) {
    if (static_cast<const actor::actorStrategyActionData_s*>(reinterpret_cast<MsgAction_s*>(msg)->action)->kind == kGoalSmash && strategy->_vandalise.target != nullptr) {
      ml::mlVec pos = AvatarPos(actor);
      support::supportPinataMsg_Send_Impact(strategy->_vandalise.target, actor, &pos, 0, 8, 0, -1, 0);
    }
    return;
  }
  const bool yoink = id == kMsgYoink;
  if (!yoink && id != kMsgRemoved && id != kMsgRemovedToo) {
    return;
  }
  avatar::avatarInst_s* avatar = reinterpret_cast<MsgAvatar_s*>(msg)->avatar;
  if (strategy->_vandalise.target == avatar) {
    strategy->_vandalise.target = nullptr;
    return;
  }
  if (strategy->_vandalise.attachedAvatar != avatar) {
    return;
  }
  strategy->_vandalise.attachedAvatar = nullptr;
  if (yoink || strategy->subState == static_cast<int32_t>(kStateSmash)) {
    entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateGiveUp);
  }
}
DETIP_NATIVE(sub_82490710, entityStrategyPinataAnimalIdRuffianVandaliseMessage);

// entityStrategyPinataAnimalIdRuffianVandaliseTick(strategy): its interrupts handled first. Approaching, the ruffian
// looks at the target and walks; once there with a clear line to it, it smashes (8), else gives up (40). Smashing:
// an interrupt sends it back to the approach with the target's break impulse set; else it smashes until the smash
// ends (smashed, 24) or the target falls off what held it, and after 20 attempts the ruffians pick something else.
// The finishing states wait for their goals.
void entityStrategyPinataAnimalIdRuffianVandaliseTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* smashTarget = strategy->_smash.target;
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsVandalise);
  uint32_t result = 0;
  switch (strategy->subState) {
    case kStateApproach: {
      avatar::avatarInst_s* target = strategy->_vandalise.target;
      if (target == nullptr) {
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, target);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0 || !GoalListEmpty(mind)) {
        return;
      }
      if (result == 0 || scene::sceneVisibilityAStarCheckFromAvatarToAvatar(actor, strategy->_vandalise.target, 1, nullptr, nullptr) == 0) {
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateSmash);
      return;
    }
    case kStateSmash: {
      if (smashTarget == nullptr) {
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateSmashed);
        return;
      }
      if (interrupted != 0) {
        auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(smashTarget->_teamData));
        juice->projectileImpacts.successiveHits = 0;
        juice->projectileImpacts.timer = kBreakImpulse;
        juice->impacts.successiveHits = 0;
        juice->impacts.timer = kBreakTimer;
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateApproach);
        return;
      }
      if (!AttemptsLeft(strategy)) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
        return;
      }
      if (entityStrategyPinataAnimalSmashTick(strategy, &result) != 0) {
        if (result == 0) {
          scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
          return;
        }
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateSmashed);
        return;
      }
      avatar::avatarInst_s* second = strategy->_vandalise.attachedAvatar;
      if (second == nullptr || support::supportPinataMsg_Send_GetParentAttachedTo(second, 1) != nullptr) {
        return;
      }
      entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateSmashed);
      return;
    }
    case kStateSmashed:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, kStateDone);
      }
      return;
    case kStateDone:
      if (GoalListEmpty(mind) && entityStrategyPinataSelectorTryToDo(strategy, kStrategyRuffianIdle, &strategy->_selector) == 0) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82490460, entityStrategyPinataAnimalIdRuffianVandaliseTick);

// entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(strategy, state): leaving the smash (8) releases it. The
// start (100) values the target and notes where it stands before the approach (3), which aims at it, turns to it and
// pops its state; the smash begins while attempts are left (else the ruffians pick something else); giving up looks
// disappointed, and the smashed state pays the target's value out as money and cheers.
void entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  for (;;) {
    avatar::avatarInst_s* actor = Actor(strategy);
    actor::actorMindInst_s* mind = ActorMind(actor);
    if (strategy->subState == static_cast<int32_t>(kStateSmash)) {
      ReleaseSmash(strategy, actor);
    }
    strategy->subState = static_cast<int32_t>(state);
    switch (state) {
      case kStateStart: {
        avatar::avatarInst_s* target = strategy->_vandalise.target;
        if (target == nullptr) {
          state = kStateGiveUp;
          continue;
        }
        strategy->_vandalise.totalCoinValue = support::supportPinataMsg_Send_CalculateValue(target, 0, 0);
        avatar::avatarPosGet(strategy->_vandalise.target, &strategy->_vandalise.targetPos);
        state = kStateApproach;
        continue;
      }
      case kStateApproach: {
        actor::actorMindInst_s* aimer = Mind(strategy);
        const ml::mlVec pos = AvatarPos(strategy->_vandalise.target);
        actor::actorMindGoalListClear(aimer);
        entityStrategyPinataAnimalIdRuffianVandalise_meAimForTarget(strategy);
        auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(aimer, actor::actorMindGoalId_TurnToFacePoint));
        AddTransitionGoal(aimer, kTransitionPopState);
        turn->extra.tolerance = kTurnSeconds;
        turn->extra.targetPosition = pos;
        return;
      }
      case kStateSmash:
        if (AttemptsLeft(strategy) && entityStrategyPinataAnimalSmashBegin(strategy) != 0) {
          return;
        }
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
        return;
      case kStateGiveUp:
        actor::actorMindGoalListClear(mind);
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      case kStateSmashed: {
        const int32_t value = strategy->_vandalise.totalCoinValue;
        if (value > 0) {
          support::supportPinataBootyCreateMoneyAtPos(mind->actor->scene, &strategy->_vandalise.targetPos, static_cast<uint32_t>(value), kBreakImpulse);
        }
        actor::actorMindGoalListClear(mind);
        AddTransitionThenStand(mind, kTransitionCheer);
        return;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82490840, entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState);

// entityStrategyPinataAnimalIdRuffianVandalise_meAimForTarget(strategy): where the ruffian stands to smash its target
// and the walk there. A type 2 ruffian first tries to move to the target's front (and is done when it can), then takes
// a free place within five reaches of the target in the garden; the others take a safe front approach position at
// two reaches. The walk runs (move mask 3, urgency 1.5), moving close when it fails. The walk's result.
uint32_t entityStrategyPinataAnimalIdRuffianVandalise_meAimForTarget(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  scene::sceneAStarWorkspace_s* astar = appSceneGetAStarWorkspace(actor->scene);
  const astar::aStarSurfaceTable_s* source = avatarGetPathObjectSurfaces(actor);
  const float reach = BodySize(body);
  const float space = StandSpace(body);
  ml::mlVec place{};
  if (scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor) == 2) {
    uint32_t arrived = 0;
    const uint32_t moved = support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, strategy->_vandalise.target, 0, 1, 0, &arrived);
    if (moved != 0) {
      return moved;
    }
  }
  if (scenecontrol::entitySceneControlPinataRuffiansGetRuffianType(actor) == 2) {
    const ml::mlVec targetPos = AvatarPos(strategy->_vandalise.target);
    const scene::sceneRegion_s* region = appSceneFindRegionById(garden::gardenMainGetScene(pinataactor::PinataActorOf(actor)->juice.garden), kRegionVandalise);
    scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(astar, nullptr, &targetPos, 0.0f, reach * kTurnSeconds, reach, region, nullptr, &place, 4, 0, space, source, 1, 0);
  } else {
    actor::actorBodyInst_s* ownBody = Body(strategy);
    const float distance = BodySize(ownBody) * 2.0f;
    support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &place, strategy->_vandalise.target, 1, 3, nullptr, distance);
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = 3;
  context.urgency = kApproachUrgency;
  context.moveCloseWhenFail = 1;
  return static_cast<uint32_t>(meMoveToPosition(&context, &place));
}
DETIP_NATIVE(sub_82490BF0, entityStrategyPinataAnimalIdRuffianVandalise_meAimForTarget);

}  // namespace detip::native::entity
