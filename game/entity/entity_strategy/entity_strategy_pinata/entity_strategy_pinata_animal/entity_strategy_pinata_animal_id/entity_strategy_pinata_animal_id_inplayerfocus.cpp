// entity_strategy_pinata_animal_id_inplayerfocus, native: the InplayerFocus strategy: the animal the player focuses on
// rests and turns to what the player holds, then goes back to what it was doing.

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/scene/scene_pinata_types.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateStart = 91;
constexpr int32_t kSubStateFocus = 122;

constexpr int32_t kStrategyNoneToResume = 1190;
constexpr uint32_t kInterruptFocus = 0x10000800;
constexpr uint32_t kMsgPayment = 556;  // +8 the amount, +12 the answer

constexpr float kFocusSeconds = 120.0f;                             // 0x821613FC
constexpr float kCameraShare = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kItemShare = std::bit_cast<float>(0x3F666666u);    // 0x82048198: 0.9
constexpr float kTurnAngle = std::bit_cast<float>(0x3E32B8C2u);    // 0x821613E0: about 10 degrees
constexpr float kTurnPause = 0.5f;                                  // 0x820CC70C

// A timer run down by the actor's step, not below 0 (the original's fsel), when it is set.
void RunDownIfSet(float* timer, const avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(*timer) == 0) {
    return;
  }
  RunDown(timer, actor);
}

// The focus over: sub state 43, the goals cleared and the animal quickly standing.
void EndFocus(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kSubStateDone;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, kGoalGetStandingQuick);
}

}  // namespace

// meTryToTurnAnimal(strategy): while the player holds this animal (the held item's juice is picked up by it), the
// animal turns toward a point most of the way from the camera to the item. Facing more than about 10 degrees away, it
// turns (when it stands somewhere safe and its turn pause is over) and the pause is set to half a second; facing it,
// with the pause over, it may turn again by a 3 in 100 chance. 0 when it turned or may not turn yet, else 1.
static int32_t meTryToTurnAnimal(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    return 1;
  }
  scene::scenePinataCursorTargets_s* cursors = scene::appSceneGetPinataCursorTargets(scene);
  if (cursors == nullptr || static_cast<cursor::cursorInst_s*>(cursors->cursorShown) == nullptr) {
    return 1;
  }
  const cursor::cursorMarker_s* const marker = static_cast<cursor::cursorInst_s*>(cursors->cursorShown)->marker;
  if (marker == nullptr) {
    return 1;
  }
  avatar::avatarInst_s* item = marker->tokens[cursor::kMarkerTokenCarrier];
  if (item == nullptr || pinatajuice::pinatajuiceGetPickedUp(JuiceOf(marker->tokens[cursor::kMarkerTokenFirst])) != actor) {
    return 1;
  }
  mlVec target;
  mlVec itemPos;
  ml::mlRot_s pyr;
  mlVec pos;
  cam::camMainGetPos(&target);
  avatar::avatarPosGet(item, &itemPos);
  const mlVec camera = target * kCameraShare;
  target = camera + itemPos * kItemShare;
  avatar::avatarRotGetPYR(actor, &pyr);
  avatar::avatarPosGet(actor, &pos);
  float yaw = 0.0f;
  ml::mlVecGetYawTo(&pos, &target, &yaw);
  const float off = std::fabs(pyr.y - yaw);
  const float pause = strategy->idTimer;
  if (!(off <= kTurnAngle)) {
    if (pause > 0.0f) {
      if (pause > kTurnPause) {
        strategy->idTimer = kTurnPause;
      }
      return 1;
    }
    mlVec here;
    avatar::avatarPosGet(actor, &here);
    if (support::supportPinataAStarIsWpSafeForActorX(actor, &here, 0) != 0) {
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &target, 0);
    }
    strategy->idTimer = kTurnPause;
    return 0;
  }
  if (pause > 0.0f) {
    return 0;
  }
  const float roll = actor::RandomUnit() * 100.0f;
  if (static_cast<int32_t>(roll) > 2) {
    return 0;
  }
  strategy->idTimer = kTurnPause;
  return 1;
}
DETIP_NATIVE(sub_8246F0C0, meTryToTurnAnimal);

// entityStrategyPinataAnimalIdInplayerFocusIntendToDo(strategy): always 1; the strategy it interrupts kept.
float entityStrategyPinataAnimalIdInplayerFocusIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_inPlayerFocus.previousStrategy = static_cast<int32_t>(strategy->_strategy.strategyId);
  return 1.0f;
}
DETIP_NATIVE(sub_8246ED18, entityStrategyPinataAnimalIdInplayerFocusIntendToDo);

// entityStrategyPinataAnimalIdInplayerFocusMessage(strategy, msg): a payment (556) is handled and answered.
void entityStrategyPinataAnimalIdInplayerFocusMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (msg->id != kMsgPayment) {
    return;
  }
  auto* payment = reinterpret_cast<support::supportPinataMsgGiveMoney_s*>(msg);
  payment->taken = support::supportPinataActorInteractionHandleCashGiven(actor, payment->amount);
}
DETIP_NATIVE(sub_8246F078, entityStrategyPinataAnimalIdInplayerFocusMessage);

// entityStrategyPinataAnimalIdInplayerFocusInit(strategy): sub state 91; the animal turns to face the camera when it
// stands somewhere safe, then gets standing.
void entityStrategyPinataAnimalIdInplayerFocusInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = kSubStateStart;
  actor::actorMindGoalListClear(mind);
  mlVec camera;
  mlVec pos;
  cam::camMainGetPos(&camera);
  avatar::avatarPosGet(actor, &pos);
  if (support::supportPinataAStarIsWpSafeForActorX(actor, &pos, 0) != 0) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
  }
  AddGoal(mind, kGoalGetStanding);
}
DETIP_NATIVE(sub_8246ED30, entityStrategyPinataAnimalIdInplayerFocusInit);

// entityStrategyPinataAnimalIdInplayerFocusTick(strategy): the start gives the focus two minutes. While the player
// focuses on it the animal rests, turning to the player's held item when it can (a tired animal that is not type 2);
// a type 2 avatar, a rested one or one not in the garden leaves the focus when its time is over. Out of focus it
// stands quickly, then resumes the strategy it was interrupted in (or picks something to do).
void entityStrategyPinataAnimalIdInplayerFocusTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  uint8_t* flags = ActorBodyFlags(actor);
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptFocus);
  const int32_t state = strategy->subState;
  if (state == kSubStateDone) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    const int32_t next = strategy->_inPlayerFocus.previousStrategy;
    if (next == kStrategyNoneToResume || TryToDo(strategy, next) == 0) {
      DoSomething(strategy);
    }
    return;
  }
  if (state == kSubStateStart) {
    strategy->subState = kSubStateFocus;
    strategy->generalTimer = kFocusSeconds;
    strategy->idTimer = 1.0f;
    return;
  }
  if (state != kSubStateFocus) {
    return;
  }
  if (flags[kFlagInFocus] == 0) {
    EndFocus(strategy);
    return;
  }
  const uint32_t tagClass = actor->_pinata.tagClass;
  uint32_t tired = 1;
  if ((tagClass == kTagClassAnimal || tagClass == kTagClassType2) && ActorBody(actor) != nullptr) {
    tired = flags[kFlagNotRested];
  }
  const bool notInGarden = GroundMoveMask(ActorBody(actor)) != 3;
  RunDownIfSet(&strategy->idTimer, actor);
  RunDownIfSet(&strategy->generalTimer, actor);
  const bool isType2 = tagClass == kTagClassType2;
  if ((isType2 || tired == 0 || notInGarden) && !(strategy->generalTimer > 0.0f)) {
    pinataobj::pinataobjSetInteractionPossible(actor, 1);
    flags[kFlagInFocus] = 0;
    EndFocus(strategy);
    return;
  }
  if (!GoalListEmpty(mind)) {
    return;
  }
  const bool canTurn = tired != 0 && !isType2;
  if (canTurn && meTryToTurnAnimal(strategy) == 0 && flags[kFlagHovers] == 0 && flags[kFlagBusyA] == 0 && flags[kFlagLandsAfterMove] == 0) {
    return;
  }
  AddTransitionGoal(mind, kTransitionRest);
  AddGoal(mind, kGoalGetStanding);
}
DETIP_NATIVE(sub_8246EDB8, entityStrategyPinataAnimalIdInplayerFocusTick);

}  // namespace detip::native::entity
