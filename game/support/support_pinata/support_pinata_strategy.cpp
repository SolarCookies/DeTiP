// support_pinata_strategy, native: what the pinata animal strategies share about strategies: so far how a walking
// strategy handles the interrupts on its path (a scare, a nudge, a call to go elsewhere).

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_rnd.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// The interrupts a path can be cut by (entityStrategyPinataAnimalInterrupt masks).
constexpr uint32_t kInterruptStop = 0x10001000;
constexpr uint32_t kInterruptNudge = 0x10004000;
constexpr uint32_t kInterruptCall = 0x10000040;
constexpr uint32_t kInterruptStumble = 0x10000400;
constexpr int32_t kStrategyCalled = 1083;
constexpr int32_t kSubStateInterrupted = 134;

constexpr float kNudgeChance = 0.5f;     // 0x820CC70C
constexpr float kLandMin = 1.0f;         // 0x8215C734
constexpr float kLandMax = 5.0f;         // 0x820E6E90
constexpr float kLandNoHeading = -1.0f;  // 0x820F5ABC
constexpr float kWaitShortest = 4.0f;    // 0x8216118C
constexpr float kWaitLongest = 10.0f;    // 0x8210A9F4
constexpr int32_t kLandMode = 7;
constexpr int32_t kLandRegion = 3;

}  // namespace

// supportPinataStrategyHandlePathInterrupts(strategy): 1 when the animal goes on (it is not on a path, or nothing cut
// it). A call to go elsewhere starts that strategy (0). A stumble restarts the goals with a quick stand (or a quick
// perch when the animal wants to perch); a stop, or a nudge half the time, restarts them with the animal stopping
// where it is: a hovering one lands, a climbing one stands quickly and waits until standing, then it stands (and a
// hovering one waits 4 to 10 seconds), and the strategy is interrupted (sub state 134, 0).
int32_t supportPinataStrategyHandlePathInterrupts(entity::entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  actor::actorMindInst_s* mind = Mind(actor);
  entity::entityStrategyPinataAnimalInst_s* own = AnimalStrategy(actor);
  const int32_t stopped = entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptStop);
  if (Flag(body, kFlagOnPath) == 0) {
    return 1;
  }
  const int32_t nudged = entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptNudge);
  const int32_t called = entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptCall);
  const int32_t stumbled = entity::entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptStumble);
  if (called != 0 && entity::entityStrategyPinataSelectorTryToDo(own, kStrategyCalled, &own->_selector) != 0) {
    return 0;
  }
  uint32_t nudgeStops = 0;
  if (nudged != 0) {
    // The nudge rolls on the audio cue list's seed of the calling thread (g_audioCueListRandomSeeds), not the maths'.
    nudgeStops = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kNudgeChance) ? 1u : 0u;
  }
  const uint32_t stops = static_cast<uint32_t>(stopped) | nudgeStops;
  if (stumbled == 0 && stops == 0) {
    return 1;
  }
  actor::actorMindGoalListClear(mind);
  if (stumbled != 0) {
    AddTransitionGoal(mind, Flag(body, kFlagWantsToPerch) != 0 ? kTransitionPerchQuick : kTransitionStandQuick);
  }
  if (stops == 0) {
    return 1;
  }
  actor::actorMindGoalListClear(mind);
  if (Flag(body, kFlagWantsToPerch) != 0) {
    AddTransitionGoal(mind, kTransitionPerchQuick);
  }
  if (Flag(body, kFlagHovers) != 0) {
    GoalAs<actor::actorMindGoal_GetFlying_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
    // The landing's target handle is a local holding none.
    const Ptr<ds::dsHandleUnit_s> noTarget = nullptr;
    supportPinataActorMindGoalAdd_LandAtTargetX(mind, kLandMode, &noTarget, 1, kLandRegion, kLandMin, kLandMax, kLandNoHeading);
  } else if (Flag(body, kFlagClimbing) != 0) {
    AddTransitionGoal(mind, kTransitionStandQuick);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  }
  actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GetStanding);
  if (Flag(body, kFlagHovers) != 0) {
    auto* wait = GoalAs<actor::actorMindGoal_Wait_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_Wait));
    wait->extra.timeMin = kWaitShortest;
    wait->extra.timeMax = kWaitLongest;
  }
  strategy->subState = kSubStateInterrupted;
  return 0;
}
DETIP_NATIVE(sub_8259FB88, supportPinataStrategyHandlePathInterrupts);

}  // namespace detip::native::support
