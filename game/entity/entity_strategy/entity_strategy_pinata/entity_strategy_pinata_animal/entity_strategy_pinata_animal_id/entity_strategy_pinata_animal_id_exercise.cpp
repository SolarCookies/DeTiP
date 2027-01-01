// entity_strategy_pinata_animal_id_exercise, native: the Exercise strategy: an animal runs round a circuit (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_exercise.cpp).

#include <bit>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/scene/scene_region_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

constexpr uint32_t kStateToTree = 3;
constexpr uint32_t kStateComeDown = 27;
constexpr uint32_t kStateClimb = 28;
constexpr uint32_t kStateEnd = 43;
constexpr uint32_t kStateFly = 57;
constexpr uint32_t kStateCircuit = 125;

constexpr int32_t kStrategyEscape = 1092;
constexpr uint32_t kStrategyExercise = 1095;
constexpr int32_t kStrategyPerch = 1147;

// The juice's flags (pinatajuiceRuntime_s.hasFlagsTo): it exercises by flying, it climbs trees.
constexpr uint32_t kJuiceFlagFlies = 0x2;
constexpr uint32_t kJuiceClimbsShift = 11;

constexpr uint32_t kRelationshipParent = 3;
constexpr int32_t kClimbSizeNone = 3;     // a climb size that climbs no trees

constexpr uint32_t kPerchAny = 7;   // the LandAtTargetX kinds the fly lands on
constexpr uint32_t kPerchTree = 4;

constexpr float kCircuitRange = 120.0f;   // 0x821613FC
constexpr float kTreeWaitSeconds = 7.5f;  // 0x8210A9FC
constexpr float kRunUrgency = 1.5f;       // 0x820F5AA8
constexpr float kLandMin = 20.0f;         // 0x8215C718
constexpr float kLandMax = 40.0f;         // 0x820E6E9C
constexpr float kLandRadius = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0: 0.8
constexpr float kLandSeconds = 60.0f;     // 0x821611C0

constexpr float kCircuitInner = std::bit_cast<float>(0x3F19999Au);  // 0x820CC430: 0.6
constexpr float kCircuitQuarter = 0.25f;                            // 0x8212F904
constexpr float kRingStep = std::bit_cast<float>(0x3F20D97Cu);      // 0x821619F0: a tenth of a turn

constexpr uint32_t kRingPoints = 10;
constexpr uint32_t kCircuitHalf = 6;  // the points of each half of the circuit
constexpr int32_t kCircuitPoints = 12;
constexpr uint32_t kRegionInGarden = 3;

// What meCountById counts: the relationships of an id.
struct countById_s {
  uint32_t id;
  uint32_t count;
};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalIdExercise_meSetSubState(strategy, state);
}

// An animal that climbs trees on its circuit: its juice's flag, unless its stats' climb size is 3.
bool ClimbsTrees(avatar::avatarInst_s* actor) {
  return Stats(actor)->actorCommon.movement.db.climb.climbSize != kClimbSizeNone && ((JuiceOf(actor)->runtime.hasFlagsTo >> kJuiceClimbsShift) & 1) != 0;
}

bool ExercisesByFlying(avatar::avatarInst_s* actor) {
  return (JuiceOf(actor)->runtime.hasFlagsTo & kJuiceFlagFlies) != 0;
}

// The move of the circuit and of the run to the tree: running at 1.5, without decelerating, clipping allowed.
entityStrategyPinataAnimalMoveContext_s RunContext(entityStrategyPinataAnimalInst_s* strategy, uint32_t makeDestinationSafe) {
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = kRunUrgency;
  move.decel = 0;
  move.allowClipping = 1;
  move.makeDestinationSafe = makeDestinationSafe;
  return move;
}

// The climb around goal (20): its directions and no stop.
void AddClimbAround(actor::actorMindInst_s* mind, int32_t direction, bool stopFirst) {
  auto* goal = GoalAs<actor::actorMindGoal_ClimbAround_s>(AddGoal(mind, actor::actorMindGoalId_ClimbAround));
  goal->extra.direction = direction;
  goal->extra.postEscapeDirection = direction;
  if (stopFirst) {
    goal->extra.stopMinTime = 0.0f;  // 0x8215C724
    goal->extra.stopMaxTime = 0.0f;
  } else {
    goal->extra.stopMaxTime = 0.0f;
    goal->extra.stopMinTime = 0.0f;
  }
}

// meExerciseRunAroundCircuit(strategy): once the run to the circuit's point is over the next point is taken, the index
// stepping by the circuit's direction and wrapping round its count, and the run goes on; a run that failed tries to
// Escape and ends the exercise when it cannot.
void meExerciseRunAroundCircuit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalExercise_s* circuit = &strategy->_exercise;
  ml::mlVec position;
  avatar::avatarPosGet(Actor(strategy), &position);
  uint32_t result = std::bit_cast<uint32_t>(position.x);  // the move tick's result shares the position's slot
  if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
    return;
  }
  if (result == 0) {
    if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyEscape, &strategy->_selector) == 0) {
      SetSubState(strategy, kStateEnd);
    }
    return;
  }
  int32_t index = circuit->destinationPointNumber + circuit->circuitDirection;
  circuit->destinationPointNumber = index;
  if (index < 0) {
    index = circuit->numberOfExercisePoints - 1;
    circuit->destinationPointNumber = index;
  } else if (index >= circuit->numberOfExercisePoints) {
    circuit->destinationPointNumber = 0;
  }
  SetSubState(strategy, kStateCircuit);
}
DETIP_NATIVE(sub_82456658, meExerciseRunAroundCircuit);

// One point of the circuit: (along, across) turned by yaw about the centre, at the centre's height.
void SetCircuitPoint(ml::mlVec* point, const ml::mlVec* centre, float yaw, float along, float across) {
  const float sine = math::mathSin(yaw);
  const float cosine = math::mathCos(yaw);
  const float cosAlong = cosine * along;
  const float sinAlong = sine * along;
  *point = {centre->x + cosAlong + across * sine, centre->y, centre->z + across * cosine - sinAlong};
}

// The actor's path object back on its AStar list (scenePathObjectAStarRegister with sceneAStarListRegister inlined:
// each unit of the list registered with the object's representation, then the register callback told), and its extra
// cost zone set again.
void ReregisterPathObject(scene::scenePathObject_s* object) {
  if (object == nullptr) {
    return;
  }
  astar::aStarNodeList_s* list = object->nodeList;
  if (list != nullptr) {
    const uint32_t representation = object->representation;
    const auto* end = reinterpret_cast<const uint16_t*>(static_cast<uint8_t*>(list->nodeList.top));
    for (auto* unit = reinterpret_cast<const uint16_t*>(static_cast<uint8_t*>(list->nodeList.base)); unit < end; ++unit) {
      scene::meRegisterListUnit(list->data, unit, static_cast<int32_t>(representation));
    }
    scene::scenePathObjectCallback onRegister = object->nodeListUpdated;
    if (onRegister != nullptr && object->nodeList != nullptr) {
      onRegister(object->pathObjectWorkspace->scene, object->nodeList, object->representation);
    }
  }
  scene::scenePathObjectSetExtraCostZone(object);
}

// meGetCircuit(strategy, from, centre, rot, range): a circuit of twelve points round centre, turned by the yaw of rot
// (from is not read). A ring of ten points is made at a random half width (between a quarter and all of the range,
// halved); the first six of its points, pushed out along by a random offset (between 0.6 and all of the range) and
// across by the step (a random 1 or -1, which also sets the starting point 0 or 5), make one half, six more from point
// 5 round the other. Every point must be in the garden and reachable: one hidden from the animal makes it try to
// escape (1092; 0 unless that starts), a visible one must be clear of obstacles at the animal's size and safe for it.
// 1 when the circuit fits, else 0.
int32_t meGetCircuit(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] const ml::mlVec* from, const ml::mlVec* centre, const ml::mlRot_s* rot, float range) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalExercise_s* circuit = &strategy->_exercise;
  const float inner = range * kCircuitInner;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(actor->scene);
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  const astar::aStarSurfaceTable_s* surfaces = &pathObject->aStarInstance->surfaces;
  const uint32_t offsetSeed = NextRandomSeed();
  const float quarter = range * kCircuitQuarter;
  const float offset = inner + (range - inner) * RandomUnit(offsetSeed);
  const uint32_t widthSeed = NextRandomSeed();
  const float halfWidth = (quarter + (range - quarter) * RandomUnit(widthSeed)) * 0.5f;

  struct ringPoint_s {
    float along;
    float across;
  };
  ringPoint_s ring[kRingPoints];
  float angle = 0.0f;
  for (uint32_t i = 0; i < kRingPoints; ++i) {
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    const float sinZero = sine * 0.0f;
    const float cosZero = cosine * 0.0f;
    angle += kRingStep;
    ring[i].across = cosine * halfWidth - sinZero;
    ring[i].along = cosZero + sine * halfWidth;
  }

  const float yaw = rot->y - ml::kHalfPi;
  if (static_cast<int32_t>(NextRandomSeed()) > 0) {
    circuit->circuitDirection = -1;
    circuit->destinationPointNumber = 5;
  } else {
    circuit->circuitDirection = 1;
    circuit->destinationPointNumber = 0;
  }
  for (uint32_t i = 0; i < kCircuitHalf; ++i) {
    const float side = static_cast<float>(circuit->circuitDirection) * halfWidth;
    const float along = ring[i].along + offset;
    const float across = ring[i].across + -side;
    SetCircuitPoint(&circuit->exercisePoint[i], centre, yaw, along, across);
  }
  int32_t next = 5;
  for (uint32_t i = 0; i < kCircuitHalf; ++i) {
    const ringPoint_s& point = ring[next];
    const float side = static_cast<float>(circuit->circuitDirection) * halfWidth;
    next = (next + 1) % static_cast<int32_t>(kRingPoints);
    const float along = point.along;
    const float across = point.across + -side;
    SetCircuitPoint(&circuit->exercisePoint[kCircuitHalf + i], centre, yaw, along, across);
  }

  circuit->numberOfExercisePoints = kCircuitPoints;
  bool safe = true;
  const scene::sceneRegionWorkspace_s* regions = app::appSceneGetGardenRegions(garden::gardenMainGetScene(pinataactor::PinataActorOf(actor)->juice.garden));
  for (int32_t i = 0;;) {
    const ml::mlVec* point = &circuit->exercisePoint[i];
    if (garden::gardenRegionContainsPosition(regions, point, kRegionInGarden) == 0) {
      return 0;
    }
    if (scene::sceneVisibilityAStarCheckFromAvatar(actor, point, 1, nullptr, surfaces) != 0) {
      actor::actorInstAStarUnregister(actor);
      const float size = ActorSize(actor);
      if (scene::sceneAStarIsPositionRadiusAllClear(astar, point, size, surfaces) == 0) {
        safe = false;
      }
      if (support::supportPinataAStarIsWpSafeForActorX(actor, point, 0) == 0) {
        safe = false;
      }
      ReregisterPathObject(actor->_pathObject.pathObject);
      if (!safe) {
        return 0;
      }
    } else if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyEscape, &strategy->_selector) == 0) {
      return 0;
    }
    ++i;
    if (!(i < circuit->numberOfExercisePoints)) {
      return 1;
    }
  }
}
DETIP_NATIVE(sub_82456800, meGetCircuit);

// meGetChildCircuit(strategy): an animal that exercises by flying always has one (1); any other has one when a circuit
// within its stats' range fits from its position round its parent (itself without one).
uint32_t meGetChildCircuit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  stats::statsActorAnimal_s* stats = Stats(actor);
  if (ExercisesByFlying(actor)) {
    return 1;
  }
  avatar::avatarInst_s* parent = strategy->_parent.currentParent;
  const float range = *stats::statsActorAnimalGetChildCircuitRange(stats);
  ml::mlVec centre;
  ml::mlRot_s rot;
  ml::mlVec from;
  avatar::avatarPosGet(parent != nullptr ? parent : actor, &centre);
  avatar::avatarRotGetPYR(actor, &rot);
  avatar::avatarPosGet(actor, &from);
  return meGetCircuit(strategy, &from, &centre, &rot, range) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82456738, meGetChildCircuit);

// meSelectClimbTarget(strategy, actor): the nearest tree of the climb targets within the stats' range, after the last
// one unless its wait ran out, becomes the strategy's target handle; 1 when there is one, else 0 (the wait and the last
// tree cleared).
uint32_t meSelectClimbTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalExercise_s* circuit = &strategy->_exercise;
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(actor->scene);
  stats::statsActorAnimal_s* stats = Stats(actor);
  const float range = *stats::statsActorAnimalGetSearchRange(stats);
  if (!(circuit->climbLastTargetTimer > 0.0f)) {
    circuit->climbLastTargetOwner = nullptr;
  }
  Ptr<ds::dsHandleUnit_s> found = nullptr;
  // The nearest climb target (type 8, which the search fixes; the original also passes 8 in r7, unread).
  ds::dsHandleUnit_s* tree = *support::supportPinataTargetFindNearest(&found, &targets->groupList, actor, stats->actorCommon.movement.db.climb.climbSize, range, circuit->climbLastTargetOwner);
  if (tree == nullptr) {
    circuit->climbLastTargetTimer = 0.0f;  // 0x8215C724
    circuit->climbLastTargetOwner = nullptr;
    return 0;
  }
  scene::scenePinataTargetHandle_s held = tree;
  scene::scenePinataTargetGroupHandleCopy(targets, &held, &strategy->targetHandle);
  return 1;
}
DETIP_NATIVE(sub_82456C80, meSelectClimbTarget);

}  // namespace

// entityStrategyPinataAnimalIdExerciseRelease(strategy): the circuit's handle let go when its target is gone, is the
// tree being climbed, or no tree is.
void entityStrategyPinataAnimalIdExerciseRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsHandleUnit_s* entry = strategy->targetGroup;
  if (entry == nullptr) {
    return;
  }
  if (static_cast<void*>(entry->object) != nullptr) {
    scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->targetGroup);
    avatar::avatarInst_s* climb = strategy->_exercise.climbLastTargetOwner;
    if (static_cast<avatar::avatarInst_s*>(target->target.owner) != climb && climb != nullptr) {
      return;
    }
  }
  ReleaseTargetHandle(Actor(strategy), &strategy->targetGroup);
}
DETIP_NATIVE(sub_82455C60, entityStrategyPinataAnimalIdExerciseRelease);

// entityStrategyPinataAnimalIdExerciseMessage(strategy, msg): the tree going away (160, 316, 317) is forgotten.
void entityStrategyPinataAnimalIdExerciseMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const auto id = static_cast<int32_t>(msg->id);
  if ((id != 160 && id != 316 && id != 317) || reinterpret_cast<pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar != strategy->_exercise.climbLastTargetOwner) {
    return;
  }
  strategy->_exercise.climbLastTargetOwner = nullptr;
  strategy->_exercise.climbLastTargetTimer = 0.0f;
}
DETIP_NATIVE(sub_82456088, entityStrategyPinataAnimalIdExerciseMessage);

// entityStrategyPinataAnimalIdExerciseCanDo(strategy): 1 for a tired animal whose paths have not kept failing, unless
// it exercises by flying and its body's no fly time still runs.
float entityStrategyPinataAnimalIdExerciseCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (IsRested(actor)) {
    return 0.0f;
  }
  if (ExercisesByFlying(actor) && AnimalBody(actor)->pinataBody.noFlyTimer > 0.0f) {
    return 0.0f;
  }
  if (support::supportPinataAStarHasPathingFailedLots(actor) != 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82455968, entityStrategyPinataAnimalIdExerciseCanDo);

// entityStrategyPinataAnimalIdExerciseIntendToDo(strategy): a tree climber with a tree to climb intends to; an animal
// with a parent follows its parent's circuit; one that exercises by flying always intends to; any other intends to when
// a circuit fits round it (120 units). 1 or 0.
float entityStrategyPinataAnimalIdExerciseIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_exercise.isIntendingToClimb = 0;
  if (ClimbsTrees(actor) && meSelectClimbTarget(strategy, actor) != 0) {
    strategy->_exercise.isIntendingToClimb = 1;
    return 1.0f;  // 0x8215C734
  }
  countById_s count{kRelationshipParent, 0};
  ds::dsListIterateAll(JuiceOf(actor)->juiceRelations.units, pinatajuice::meCountById, &count);
  bool intends;
  if (count.count != 0) {
    intends = meGetChildCircuit(strategy) != 0;
  } else if (ExercisesByFlying(Actor(strategy))) {
    intends = true;
  } else {
    avatar::avatarInst_s* self = Actor(strategy);
    ml::mlVec pos;
    ml::mlRot_s rot;
    avatar::avatarPosGet(self, &pos);
    avatar::avatarRotGetPYR(self, &rot);
    intends = meGetCircuit(strategy, &pos, &pos, &rot, kCircuitRange) != 0;
  }
  return intends ? 1.0f : 0.0f;  // 0x8215C734, 0x8215C724
}
DETIP_NATIVE(sub_82455A10, entityStrategyPinataAnimalIdExerciseIntendToDo);

// entityStrategyPinataAnimalIdExerciseInit(strategy): the animal no longer crosses reluctant surfaces, the exercise
// lasts a random time between the Exercise parameters' shortest and longest; one that exercises by flying flies (57),
// a tree climber with a tree runs to it (3), any other runs its circuit (125).
void entityStrategyPinataAnimalIdExerciseInit(entityStrategyPinataAnimalInst_s* strategy) {
  const auto* params = reinterpret_cast<const exerciseParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyExercise));
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (AnimalMind(actor)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
  const uint32_t seed = NextRandomSeed();
  const float shortest = params->timeMin;
  const float longest = params->timeMax;
  strategy->idTimer = shortest + (longest - shortest) * RandomUnit(seed);
  if (ExercisesByFlying(actor)) {
    SetSubState(strategy, kStateFly);
    return;
  }
  const bool toTree = ClimbsTrees(actor) && strategy->_exercise.isIntendingToClimb != 0;
  SetSubState(strategy, toTree ? kStateToTree : kStateCircuit);
}
DETIP_NATIVE(sub_82455B40, entityStrategyPinataAnimalIdExerciseInit);

// entityStrategyPinataAnimalIdExerciseTick(strategy): the exercise time runs down. Flying (57) ends with the goals;
// the circuit (125) runs on while there is time; the run to the tree (3) climbs it (28) when it got there, else ends;
// climbing (28) needs the body's climb flag and comes back down (27), and coming down (27) climbs again while there is
// time (both drop their goals once the climb is done or failed); the end (43) tries the Perch strategy for an animal
// that wants to perch, else picks something else.
void entityStrategyPinataAnimalIdExerciseTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  uint8_t* flags = ActorBodyFlags(actor);
  RunDown(strategy->idTimer, actor->_timer.secs);
  const auto timeLeft = [strategy] { return strategy->idTimer > 0.0f; };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFly:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateEnd);
      }
      return;
    case kStateCircuit:
      if (timeLeft()) {
        meExerciseRunAroundCircuit(strategy);
      } else {
        SetSubState(strategy, kStateEnd);
      }
      return;
    case kStateEnd:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (flags[kFlagWantsToPerch] != 0 && entityStrategyPinataSelectorTryToDo(strategy, kStrategyPerch, &strategy->_selector) != 0) {
        return;
      }
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    case kStateToTree: {
      uint32_t reached = 0;
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      const auto flag = static_cast<int32_t>(reached);
      if (moved == 0) {
        if (flag == 0) {
          SetSubState(strategy, kStateEnd);
        }
        return;
      }
      SetSubState(strategy, flag != 0 ? kStateClimb : kStateEnd);
      return;
    }
    case kStateClimb:
      if (flags[kFlagCanClimb] == 0) {
        SetSubState(strategy, kStateEnd);
        return;
      }
      if (flags[kFlagClimbDone] != 0 || flags[kFlagClimbFailed] != 0) {
        actor::actorMindGoalListClear(mind);
      }
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateComeDown);
      }
      return;
    case kStateComeDown:
      if (flags[kFlagClimbDone] != 0 || flags[kFlagClimbFailed] != 0) {
        actor::actorMindGoalListClear(mind);
      }
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, timeLeft() ? kStateClimb : kStateEnd);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82455CC8, entityStrategyPinataAnimalIdExerciseTick);

// entityStrategyPinataAnimalIdExercise_meSetSubState(strategy, state): ending a climb starts the tree's 7.5 second wait
// before it is picked again. The run to the tree (3) runs to its target, following its path (a climbable body climbs at
// once, 28); coming down (27) and climbing (28, ending without the climb flag) climb around the tree, the climb keeping
// the tree; the fly (57) flies around for the exercise time and lands on a perch (type 4 by a random draw when the
// stats allow perching, else 7); the circuit (125) runs to its next point, ending when the point is unsafe.
void entityStrategyPinataAnimalIdExercise_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  entityStrategyPinataAnimalExercise_s* circuit = &strategy->_exercise;
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t old = strategy->subState;
  uint8_t* flags = ActorBodyFlags(actor);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  if (old >= static_cast<int32_t>(kStateComeDown) && old <= static_cast<int32_t>(kStateClimb) && state == kStateEnd) {
    circuit->climbLastTargetTimer = kTreeWaitSeconds;
  }
  strategy->subState = static_cast<int32_t>(state);
  switch (state) {
    case kStateToTree: {
      if (flags[kFlagCanClimb] != 0) {
        SetSubState(strategy, kStateClimb);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s move = RunContext(strategy, 0);
      scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->targetGroup);
      meMoveToPosition(&move, &target->target.pos);
      const Ptr<ds::dsHandleUnit_s> handle = strategy->targetGroup;
      support::supportPinataActorMindGoalAdd_SetPathTarget(mind, &handle);
      AddTransitionGoal(mind, kTransitionPath);
      return;
    }
    case kStateComeDown:
      AddClimbAround(mind, 1, false);
      return;
    case kStateClimb: {
      if (flags[kFlagCanClimb] == 0) {
        SetSubState(strategy, kStateEnd);
        return;
      }
      AddClimbAround(mind, 0, true);
      scene::scenePinataTargetUnion_s* target = HandleTarget(strategy->targetGroup);
      circuit->climbLastTargetOwner = target->target.owner;
      return;
    }
    case kStateFly: {
      GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
      support::supportPinataActorMindGoalAdd_FlyAroundX(mind, strategy->idTimer);
      stats::statsActorAnimal_s* stats = Stats(actor);
      uint32_t perch = kPerchAny;
      if (stats->actorCommon.movement.db.fly.canPerch != 0 && static_cast<int32_t>(NextRandomSeed()) > 0) {
        perch = kPerchTree;
      }
      const Ptr<ds::dsHandleUnit_s> found = nullptr;
      support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, perch, &found, 0, 3, kLandMin, kLandMax, kLandRadius);
      auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
      land->extra.runOnlyIfLastGoalFailed = 1;
      land->extra.canLandOnReluctantSurface = 1;
      land->extra._common.flyRegion = 3;
      land->extra.timeOutTimer = kLandSeconds;
      return;
    }
    case kStateCircuit: {
      ml::mlVec* point = &circuit->exercisePoint[circuit->destinationPointNumber];
      if (support::supportPinataAStarIsWpSafeForActorX(actor, point, 0) == 0) {
        SetSubState(strategy, kStateEnd);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s move = RunContext(strategy, 1);
      meMoveToPosition(&move, &circuit->exercisePoint[circuit->destinationPointNumber]);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824560D0, entityStrategyPinataAnimalIdExercise_meSetSubState);

}  // namespace detip::native::entity
