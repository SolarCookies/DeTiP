// entity_strategy_pinata_animal_id_groom, native: the Groom strategy: an animal grooms itself. Its finishing step
// (82465C38) the link order put in the GrowUp file; it lives here.

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr int32_t kStrategyIdGroom = 1113;

// The sub states.
constexpr uint32_t kSubStateWalk = 3;      // walking to a node of the grooming surface
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateGroom = 67;    // grooming for the timer
constexpr uint32_t kSubStateStart = 134;

// The body's flags: in the garden, and swimming (grooming ends at once).
constexpr uint32_t kBodyInGarden = 1139;
constexpr uint32_t kBodySwimming = 1064;

// The A* surfaces an animal grooms on.
constexpr uint32_t kGroomSurfaces = 0x01800000;

// The groom list destroyed, freed and forgotten.
void FreeGroomList(entityStrategyPinataAnimalInst_s* strategy) {
  astar::aStarNodeList_s* list = strategy->_groom.waterNodes;
  if (list == nullptr) {
    return;
  }
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
  strategy->_groom.waterNodes = nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdGroomInit(strategy): the grooming starts (sub state 134).
void entityStrategyPinataAnimalIdGroomInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_82465380, entityStrategyPinataAnimalIdGroomInit);

// entityStrategyPinataAnimalIdGroomRelease(strategy): the list freed, the sub state cleared.
void entityStrategyPinataAnimalIdGroomRelease(entityStrategyPinataAnimalInst_s* strategy) {
  FreeGroomList(strategy);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82465388, entityStrategyPinataAnimalIdGroomRelease);

// entityStrategyPinataAnimalIdGroom_meFinish(strategy) (name proposed): the list freed and the animal does something
// else.
void entityStrategyPinataAnimalIdGroom_meFinish(entityStrategyPinataAnimalInst_s* strategy) {
  FreeGroomList(strategy);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82465C38, entityStrategyPinataAnimalIdGroom_meFinish);

// entityStrategyPinataAnimalIdGroomCanDo(strategy): 1 for an animal on its preferred surface that has a groom anim
// (the paddle groom one under water), else 0.
float entityStrategyPinataAnimalIdGroomCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataActorIsOnSurfaceWithPreference(actor, 0) == 0) {
    return 0.0f;
  }
  const char* anim = ActorBody(actor)->_hit.water.isUnderWater != 0 ? "paddlegroom" : "groom";
  return avatar::avatarAnimTableGetAnimTableEntry(actor, anim, nullptr) != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824652C0, entityStrategyPinataAnimalIdGroomCanDo);

// entityStrategyPinataAnimalIdGroomTick(strategy): out of the garden the grooming ends. An animal that grooms at a
// surface first walks to a node of one near it; then it grooms until its timer runs out (or it swims), stands, and
// finishes.
void entityStrategyPinataAnimalIdGroomTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (FlagAt(actor, kBodyInGarden) == 0) {
    entityStrategyPinataAnimalIdGroom_meFinish(strategy);
    return;
  }
  switch (strategy->subState) {
    case kSubStateWalk: {
      uint32_t reached = 0;
      const int32_t ended = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      if (ended != 0 && reached != 0) {
        entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, kSubStateGroom);
        return;
      }
      // Retail: a walk still under way with nothing reached yet finishes the grooming too.
      if (reached == 0) {
        entityStrategyPinataAnimalIdGroom_meFinish(strategy);
      }
      return;
    }
    case kSubStateDone:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdGroom_meFinish(strategy);
      }
      return;
    case kSubStateGroom:
      if (FlagAt(actor, kBodySwimming) == 0) {
        CountDown(strategy->idTimer, StepOf(actor));
        if (strategy->idTimer > 0.0f) {
          return;
        }
      }
      entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, kSubStateDone);
      return;
    case kSubStateStart: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (*stats::statsCommonGetGroomsAtSurface(pinataactor::OwnJuiceStats(actor)) == 0) {
        entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, kSubStateGroom);
        return;
      }
      const float radius = *stats::statsCommonGetSearchRadius(pinataactor::OwnJuiceStats(actor));
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      FreeGroomList(strategy);
      astar::aStarNodeList_s* list = scene::sceneAStarListGrabNodesWithSurfaceType(app::appSceneGetAStar(actor->scene), &pos, radius, kGroomSurfaces);
      strategy->_groom.waterNodes = list;
      entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, list != nullptr ? kSubStateWalk : kSubStateGroom);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824653F0, entityStrategyPinataAnimalIdGroomTick);

// entityStrategyPinataAnimalIdGroom_meSetSubState(strategy, subState): the start and the end stand the animal up; the
// groom draws its time between the parameters' bounds and plays the groom transition; the walk heads for a random
// node of the grooming surfaces' list.
void entityStrategyPinataAnimalIdGroom_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Body(strategy)->actor;
  app::appScene_s* scene = actor->scene;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateDone:
    case kSubStateStart:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kSubStateGroom: {
      const auto* params = reinterpret_cast<const GroomParams*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGroom));
      const float roll = RandomUnitStep();
      strategy->idTimer = params->timeMin + (params->timeMax - params->timeMin) * roll;
      AddTransitionGoal(mind, kTransitionGroom);
      return;
    }
    case kSubStateWalk: {
      const astar::aStarNodeList_s* list = strategy->_groom.waterNodes;
      const uint16_t count = list->nodeList.listSize;
      const float roll = RandomUnitStep();
      const float nodes = static_cast<float>(static_cast<int32_t>(count));
      const int32_t pick = ml::fpu::ConvertToInt32TowardZero(roll * nodes);
      const astar::aStarData_s* data = scene::sceneAStarGetData(app::appSceneGetAStar(scene));
      const auto* unit = reinterpret_cast<const uint16_t*>(list->nodeList.base + static_cast<uint32_t>(pick) * list->nodeList.blockSize);
      const uint32_t node = static_cast<uint32_t>(*unit) >> astar::kNodeListUnitNodeShift;
      const auto* nodeData = reinterpret_cast<const astar::aStarNodeData_s*>(data->nodes + node * data->nodeStride);
      ml::mlVec target = nodeData->position;
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.urgency = 1.0f;
      context.allowClipping = 1;
      meMoveToPosition(&context, &target);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824657E0, entityStrategyPinataAnimalIdGroom_meSetSubState);

}  // namespace detip::native::entity
