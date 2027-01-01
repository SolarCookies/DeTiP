// entity_strategy_pinata_animal_id_trappedbreakout, native: a trapped animal breaks out of its trap: it finds the
// closest obstruction it can break, and either smashes it, leaves it to the ruffians' control, or walks back to where
// it was.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kBodySleepy = 1078;       // u8
constexpr uint32_t kBodyWalkingBack = 1094;  // u8
constexpr uint32_t kStateStart = 3;
constexpr uint32_t kStateBroken = 8;
constexpr uint32_t kStateWalkBack = 164;
constexpr uint16_t kGoalIdSmash = 73;        // the action kind of the smash goal's end
constexpr int32_t kStrategyAfterBreakout = 1235;
constexpr int32_t kStrategyRuffianBreakout = 1198;
constexpr int32_t kTagLeafos = 383;

// The interrupts the breakout handles (the two masks at 0x820E6DE4).
constexpr interruptMask_s kBreakoutInterrupts = {{0x10000408u, 0x20000000u}};

// The search for the obstruction to break (the flags at 0x820E65A4: any attribute, in the garden).
constexpr scene::scenePinataSearchFlags_s kObstructionSearch = {0, scene::kSearchLocationGarden, 0};

constexpr float kSmashTime = 10.0f;  // 0x8210A9F4
constexpr float kSmashGap = 2.0f;    // 0x820E6F80

// scenePinataSearch_meIsObstructionBreakableByActor as the search's extra test (the context the actor's slot).
int32_t IsObstructionBreakable(void* context, avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(scene::scenePinataSearch_meIsObstructionBreakableByActor(context, avatar));
}

// The move context of the breakout's walks: the default one at urgency 1.
void FillMoveContext(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy) {
  DefaultMoveContext(context, strategy)->urgency = 1.0f;  // 0x8215C734
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdTrappedBreakout_meSetSubState(strategy, state);
}

// The trap destroyed by the animal (its position asked for first, as the original does) and something else picked.
void DestroyTrap(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_trappedBreakout.smashTarget, &pos);
  // The original passes no position (0) and two more words, 0 and 8, which the impact's declaration leaves out.
  support::supportPinataMsg_Send_ImpactInstantDestruction(strategy->_trappedBreakout.smashTarget, actor, nullptr);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

}  // namespace

// entityStrategyPinataAnimalIdTrappedBreakoutCanDo(strategy): 0 for a sleepy normal avatar (tag class 0), else 1.
float entityStrategyPinataAnimalIdTrappedBreakoutCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (PinataBodyFlag(actor, kBodySleepy) != 0 && actor->_pinata.tagClass == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8249E0E0, entityStrategyPinataAnimalIdTrappedBreakoutCanDo);

// entityStrategyPinataAnimalIdTrappedBreakoutInit(strategy): the start state.
void entityStrategyPinataAnimalIdTrappedBreakoutInit(entityStrategyPinataAnimalInst_s* strategy) {
  SetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_8249E118, entityStrategyPinataAnimalIdTrappedBreakoutInit);

// entityStrategyPinataAnimalIdTrappedBreakoutTick(strategy): once broken out, an interrupt the breakout handles sets
// the trap's smash timings (10 and 2 seconds) and starts over; otherwise the animal picks something else when its move
// is done and failed. Walking back, a move that ends picks something else when it failed, else the animal tries
// strategy 1235 and picks something else when that does not start.
void entityStrategyPinataAnimalIdTrappedBreakoutTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  const int32_t handled = entityStrategyPinataAnimalInterruptHandleMask(strategy, &kBreakoutInterrupts);
  const uint32_t state = static_cast<uint32_t>(strategy->subState);
  uint32_t result = 0;
  if (state == kStateBroken) {
    if (handled != 0) {
      pinatajuice::pinatajuiceInst_s* trap = JuiceOf(strategy->_trappedBreakout.smashTarget);
      trap->projectileImpacts.timer = kSmashTime;
      trap->projectileImpacts.successiveHits = 0;
      trap->impacts.timer = kSmashGap;
      trap->impacts.successiveHits = 0;
      SetSubState(strategy, kStateStart);
      return;
    }
    if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0 || result != 0) {
      return;
    }
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    return;
  }
  if (state != kStateWalkBack || entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
    return;
  }
  if (result == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    return;
  }
  PinataBodyFlag(body, kBodyWalkingBack) = 0;
  if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterBreakout, &strategy->_selector) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_8249E120, entityStrategyPinataAnimalIdTrappedBreakoutTick);

// entityStrategyPinataAnimalIdTrappedBreakout_meSetSubState(strategy, state): the start finds the closest obstruction
// the animal can break (kept as the trap) and lets it cross reluctant surfaces: Leafos (383) walks to the trap's safe
// front (at twice his reach), turns to it and clicks his fingers; the ruffians (390 to 393, 403) try strategy 1198 on
// it. Broken, the trap is destroyed and the animal picks something else. Walking back, the animal walks to where it
// was trapped (the escape's scout destination, copied to its exit once).
void entityStrategyPinataAnimalIdTrappedBreakout_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  entityStrategyPinataAnimalEscape_s* escape = &strategy->_escape;
  if (state == kStateWalkBack) {
    if (escape->isExitWpValid == 0) {
      escape->exitWp = escape->scoutDestinationWp;
      escape->isExitWpValid = 1;
    }
    entityStrategyPinataAnimalMoveContext_s context;
    FillMoveContext(&context, strategy);
    meMoveToPosition(&context, &escape->exitWp);
    return;
  }
  if (state == kStateBroken) {
    DestroyTrap(strategy, actor);
    return;
  }
  if (state != kStateStart) {
    return;
  }
  avatar::avatarInst_s* self = actor;
  avatar::avatarInst_s* trap = scene::scenePinataSearchFindClosestPinataTagCustom(AvatarScene(actor), actor, nullptr, 1, 0, nullptr, &kObstructionSearch, IsObstructionBreakable, 0.0f, &self);
  strategy->_trappedBreakout.smashTarget = trap;
  if (trap == nullptr) {
    return;
  }
  ml::mlVec trapPos;
  avatar::avatarPosGet(trap, &trapPos);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), 1);
  const int32_t tag = actor->_pinata.tag;
  if (IsRuffianTag(tag)) {
    strategy->_selectorTryToDoTargets.avatar = strategy->_trappedBreakout.smashTarget;
    entityStrategyPinataSelectorTryToDo(strategy, kStrategyRuffianBreakout, &strategy->_selector);
    strategy->_selectorTryToDoTargets.avatar = nullptr;
    return;
  }
  if (tag != kTagLeafos) {
    return;
  }
  const float reach = BodySize(Body(strategy)) * 2.0f;  // 0x820E6F80
  ml::mlVec front;
  if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &front, nullptr, strategy->_trappedBreakout.smashTarget, 1, 0, 0.0f, reach) == 0) {
    return;
  }
  actor::actorMindInst_s* actorMind = ActorMind(actor);
  entityStrategyPinataAnimalMoveContext_s context;
  FillMoveContext(&context, strategy);
  meMoveToPosition(&context, &front);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(actorMind, &trapPos, 0);
  AddTransitionGoal(actorMind, kTransitionClickFingers);
}
DETIP_NATIVE(sub_8249E2D0, entityStrategyPinataAnimalIdTrappedBreakout_meSetSubState);

// entityStrategyPinataAnimalIdTrappedBreakoutMessage(strategy, msg): when the smash goal ends (an action of kind 73) the
// trap is destroyed (its position asked for first) and the animal picks something else.
void entityStrategyPinataAnimalIdTrappedBreakoutMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgAction || reinterpret_cast<entityMsgAction_s*>(msg)->action->kind != kGoalIdSmash) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(kStateBroken);
  DestroyTrap(strategy, actor);
}
DETIP_NATIVE(sub_8249E250, entityStrategyPinataAnimalIdTrappedBreakoutMessage);

}  // namespace detip::native::entity
