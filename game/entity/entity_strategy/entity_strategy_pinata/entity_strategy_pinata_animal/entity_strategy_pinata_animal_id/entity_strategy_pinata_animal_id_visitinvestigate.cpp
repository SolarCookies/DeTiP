// entity_strategy_pinata_animal_id_visitinvestigate, native: a visitor that does not yet want to stay investigates what
// the garden is missing.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/generator2/generator2.h"
#include "game/requirements/requirements.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr uint32_t kStateStart = 3;
constexpr int32_t kStateGiveUp = 43;
constexpr uint32_t kStateWait = 134;
constexpr uint32_t kStateLook = 151;
constexpr int32_t kStrategyVisitInvestigate = 1231;
constexpr uint32_t kWalkInterrupts = 0x10000080;  // the interrupts that end the walk
constexpr uint32_t kRegionPerimeter = 3;

constexpr float kStopSeconds = 5.0f;  // 0x820E6E90
constexpr float kLookMin = 4.0f;      // 0x8216118C
constexpr float kLookMax = 6.0f;      // 0x821319B0

// The visitor stops at its spot: sub state 134 and a wait of 5 seconds.
void StopAndWait(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  strategy->subState = static_cast<int32_t>(kStateWait);
  AddWaitGoal(mind, kStopSeconds, kStopSeconds);
}

// The visitor looks at what it investigates: sub state 151, a turn to its position and a wait of 4 to 6 seconds.
void LookAndWait(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  strategy->subState = static_cast<int32_t>(kStateLook);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &strategy->_visitinvestigate.targetPos, 0);
  AddWaitGoal(mind, kLookMin, kLookMax);
}

// meGetWalkToLocation(strategy, state): the start (3) walks to the spot investigated, or to the nearest point of the
// garden's perimeter box when the spot is in the perimeter; one the animal cannot reach blocks the strategy for 5
// seconds (sub state 43). 134 stops and 151 looks, each with its wait.
void meGetWalkToLocation(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = ActorBody(Actor(strategy))->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateLook) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &strategy->_visitinvestigate.targetPos, 0);
    AddWaitGoal(mind, kLookMin, kLookMax);
    return;
  }
  if (state == kStateWait) {
    AddWaitGoal(mind, kStopSeconds, kStopSeconds);
    return;
  }
  if (state != kStateStart) {
    return;
  }
  ml::mlVec* spot = &strategy->_visitinvestigate.targetPos;
  ml::mlVec dest;
  bool reachable = false;
  garden::gardenMain_s* garden = ActorGarden(actor);
  if (garden::gardenRegionContainsPosition(app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden)), spot, kRegionPerimeter) != 0) {
    const ml::mlVec* box = garden::gardenPerimeterBoxGetNearest(garden, spot);
    const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
    reachable = garden::gardenPerimeterBoxGetAStarPosWithinClose(garden, box, &dest, space) != 0;
  } else if (support::supportPinataAStarIsWpSafeForActorX(actor, spot, 0) != 0) {
    dest = *spot;
    reachable = true;
  }
  if (!reachable) {
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyVisitInvestigate, kStopSeconds);
    strategy->subState = kStateGiveUp;
    return;
  }
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = 1.0f;  // 0x8215C734
  move.allowClipping = 1;
  meMoveToPosition(&move, &dest);
}
DETIP_NATIVE(sub_824A1B50, meGetWalkToLocation);

}  // namespace

// entityStrategyPinataAnimalIdVisitInvestigateCanDo(strategy): 1 when the garden has a generator whose visit
// requirements the actor does not meet yet, else 0.
float entityStrategyPinataAnimalIdVisitInvestigateCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  generator2::generator2Generator_s* generator = scene::scenePinataGetGenerator(app::appSceneGetPinata(actor->scene));
  if (generator != nullptr && generator2::generator2GeneratorAreVisitRequirementsMet(generator, actor->_pinata.tag) == 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824A16F8, entityStrategyPinataAnimalIdVisitInvestigateCanDo);

// entityStrategyPinataAnimalIdVisitInvestigateIntendToDo(strategy): 1 when something in the garden meets a requirement
// (its position is kept), else 0.
float entityStrategyPinataAnimalIdVisitInvestigateIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* closest = requirements::requirementsMetGetClosestInGarden(Actor(strategy));
  if (closest == nullptr) {
    return 0.0f;
  }
  avatar::avatarPosGet(closest, &strategy->_visitinvestigate.targetPos);
  return 1.0f;
}
DETIP_NATIVE(sub_824A1760, entityStrategyPinataAnimalIdVisitInvestigateIntendToDo);

// entityStrategyPinataAnimalIdVisitInvestigateInit(strategy): the walk to it.
void entityStrategyPinataAnimalIdVisitInvestigateInit(entityStrategyPinataAnimalInst_s* strategy) {
  meGetWalkToLocation(strategy, kStateStart);
}
DETIP_NATIVE(sub_824A17C8, entityStrategyPinataAnimalIdVisitInvestigateInit);

// entityStrategyPinataAnimalIdVisitInvestigateTick(strategy): the walk ends (or an interrupt stops it) with a look at
// the spot, or a plain stop when the walk failed on its own; the animal picks something else after either, or at once
// in sub state 43.
void entityStrategyPinataAnimalIdVisitInvestigateTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kWalkInterrupts);
  switch (strategy->subState) {
    case static_cast<int32_t>(kStateStart): {
      // Retail quirk: an interrupted walk reads the reached flag the move tick did not write (zero here).
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 && interrupted == 0) {
        return;
      }
      actor::actorMindInst_s* throughBody = MindThroughBody(Actor(strategy));
      if (reached == 0 && interrupted == 0) {
        StopAndWait(strategy, throughBody);
      } else {
        LookAndWait(strategy, throughBody);
      }
      return;
    }
    case kStateGiveUp:
      DoSomething(strategy);
      return;
    case static_cast<int32_t>(kStateWait):
    case static_cast<int32_t>(kStateLook):
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A17D0, entityStrategyPinataAnimalIdVisitInvestigateTick);

}  // namespace detip::native::entity
