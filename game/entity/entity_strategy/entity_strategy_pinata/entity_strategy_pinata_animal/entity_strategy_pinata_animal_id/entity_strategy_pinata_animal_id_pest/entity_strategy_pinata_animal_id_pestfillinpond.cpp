// entity_strategy_pinata_animal_id_pestfillinpond, native: the PestFillInPond strategy: a pest carries soil to the
// water nearby and coughs it up there, filling the pond in.

#include <bit>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_access.h"
#include "game/tags/ruffian_tags.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestFillInPond = 1161;
constexpr uint32_t kSurfaceWater = 0x01800000;  // the surface types sceneAStarListGrabNodesWithSurfaceType keeps
constexpr float kSearchRadius = 200.0f;         // 8212D02C
constexpr float kApproachRadius = 16.0f;        // 8200843C

// The water surface types of a diggable surface.
constexpr uint32_t kSurfacePond = 674;
constexpr uint32_t kSurfaceRiver = 675;

// The scene's ground object: the pinata background (objDefId 23), whose surface is the diggable surface.
constexpr uint32_t kDefIdPinataBg = 23;

// The scene's diggable surface: that of its first background when it is the pinata background, else null.
const diggablesurface::diggablesurfaceInst_s* SceneDiggableSurface(const app::appScene_s* scene) {
  avatar::avatarInst_s* const ground = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (ground == nullptr || ground->objectInstance.defId != kDefIdPinataBg) {
    return nullptr;
  }
  return pinatabg::PinataBgOf(ground)->surface;
}

// The sub states.
constexpr uint32_t kStateApproach = 3;
constexpr uint32_t kStateCheer = 24;
constexpr uint32_t kStateFill = 34;
constexpr uint32_t kStateDisappointed = 40;
constexpr uint32_t kStateFindPond = 134;
constexpr uint32_t kStateWait = 151;

constexpr uint32_t kInterruptStop = 0x10000080u;  // the interrupt that stops the walk
constexpr uint32_t kBodyInGarden = 1139;          // body flag
constexpr float kStopWaitMin = 1.0f;              // 0x8215C734
constexpr float kStopWaitMax = 2.0f;              // 0x820E6F80

// The strategy's node list freed.
void FreeNodes(entityStrategyPinataAnimalInst_s* strategy) {
  astar::aStarNodeList_s* nodes = strategy->_pestFillInPond.waterNodeList;
  if (nodes != nullptr) {
    ds::dsList2Destruct(&nodes->nodeList);
    gl::glMemFree(nodes);
    strategy->_pestFillInPond.waterNodeList = nullptr;
  }
}

// meIsTargetPositionWater(strategy, pos): whether the garden's diggable surface has pond or river water at pos.
int32_t meIsTargetPositionWater(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const diggablesurface::diggablesurfaceInst_s* surface = SceneDiggableSurface(garden::gardenMainGetScene(scene::scenePinataGetGarden(actor->scene)));
  const uint32_t type = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtWorldPosition(surface, pos);
  return (type == kSurfacePond || type == kSurfaceRiver) ? 1 : 0;
}
DETIP_NATIVE(sub_8247BB80, meIsTargetPositionWater);

// meBuildWaterNodeList(strategy): the aStar nodes within 200 of the actor whose position is water, collected into the
// strategy's node list (allocated on the first one). Returns whether there are any.
int32_t meBuildWaterNodeList(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  astar::aStarData_s* graph = scene::sceneAStarGetData(app::appSceneGetAStar(scene));
  ml::mlVec actorPos;
  avatar::avatarPosGet(actor, &actorPos);
  FreeNodes(strategy);
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodesWithSurfaceType(app::appSceneGetAStar(actor->scene), &actorPos, kSearchRadius, kSurfaceWater);
  if (nodes != nullptr) {
    const uint8_t* end = nodes->nodeList.top;
    for (const uint8_t* node = nodes->nodeList.base; node < end; node += sizeof(uint16_t)) {
      const astar::aStarData_s* table = scene::sceneAStarGetData(app::appSceneGetAStar(scene));
      const uint16_t unit = *reinterpret_cast<const uint16_t*>(node);
      const uint32_t index = (static_cast<uint32_t>(unit) >> astar::kNodeListUnitNodeShift) & 0x7FFFFFFFu;
      const ml::mlVec pos = *reinterpret_cast<const ml::mlVec*>(static_cast<const uint8_t*>(table->nodes) + table->nodeStride * index);
      if (meIsTargetPositionWater(strategy, &pos) == 0) {
        continue;
      }
      if (strategy->_pestFillInPond.waterNodeList == nullptr) {
        strategy->_pestFillInPond.waterNodeList = astar::aStarNodeListAlloc(graph);
      }
      const uint32_t side = unit & 1u;
      auto* block = static_cast<uint16_t*>(ds::dsList2Insert(&static_cast<astar::aStarNodeList_s*>(strategy->_pestFillInPond.waterNodeList)->nodeList));
      *block = static_cast<uint16_t>(side | (index << astar::kNodeListUnitNodeShift));
    }
    ds::dsList2Destruct(&nodes->nodeList);
    gl::glMemFree(nodes);
  }
  return strategy->_pestFillInPond.waterNodeList != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_8247B848, meBuildWaterNodeList);

// meGetSurfaceRaiseRadius(strategy): how far from the water the pest stands: the ruffian scene's raise radius for a
// ruffian, else the body's size scaled plus 20; less 8, and at least 24.
float meGetSurfaceRaiseRadius(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float radius;
  if (tags::IsRuffianTag(actor->_pinata.tag)) {
    radius = scene::scenePinataGetGarden(actor->scene)->ruffians.ruffiansControllerInst->coughUpDirtRadius;
  } else {
    actor::actorBodyInst_s* body = ActorBody(actor);
    radius = body->actor->scale.z * body->radius + 20.0f;  // 8215C718
  }
  radius -= 8.0f;                    // 82152408
  const float overMinimum = radius - 24.0f;  // 821611D8
  return overMinimum >= 0.0f ? radius : 24.0f;
}
DETIP_NATIVE(sub_8247BB08, meGetSurfaceRaiseRadius);

// meBeginApproachWater(strategy): a point near the target water (the raise radius away) and the walk to it, finishing
// close and without the close enough check.
void meBeginApproachWater(entityStrategyPinataAnimalInst_s* strategy) {
  const float radius = meGetSurfaceRaiseRadius(strategy);
  ml::mlVec pos;
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &pos, &strategy->_pestFillInPond.targetWaterNodeWp, 1, 3, 1, 0, kApproachRadius, radius) == 0) {
    return;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveCloseWhenFail = 1;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
}
DETIP_NATIVE(sub_8247B988, meBeginApproachWater);

// entityStrategyPinataAnimalIdPestFillInPond_meDoSomething(strategy): the item list dropped, the pest harm strategies
// and the pond strategy blocked, a secondary behaviour counted, and unless the pest leaves it picks something else.
void meDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  DropItemList(strategy);
  BlockHarmStrategies(strategy);
  strategy->_pestSelectBehaviour.numTimesSecondaryBehavioursDone += 1;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyPestFillInPond, 1.0f);
  if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_8247BA68, meDoSomething);

}  // namespace

// entityStrategyPinataAnimalIdPestFillInPondTick(strategy): a pest outside the garden does something else. 3 walks to
// its water target (looking for other water, 134, or giving up, 40, once it is dry) and fills it in when it arrives
// (34), waiting (151) when stopped; 134 fills in from where it stands when the water is within its raise radius, else
// walks there (3); 34 cheers (24); 24 looks for more water while it has soil left; 151 walks again; 40 does something
// else. Each waits for its goals first.
void entityStrategyPinataAnimalIdPestFillInPondTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t stopped = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptStop);
  if (BodyFlag(ActorBody(actor), kBodyInGarden) == 0) {
    meDoSomething(strategy);
    return;
  }
  const auto goalsDone = [mind] { return GoalListEmpty(mind); };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateApproach:
      if (meIsTargetPositionWater(strategy, &strategy->_pestFillInPond.targetWaterNodeWp) == 0) {
        entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, meBuildWaterNodeList(strategy) != 0 ? kStateFindPond : kStateDisappointed);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        if (stopped != 0) {
          entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateWait);
        }
        return;
      }
      if (stopped != 0) {
        entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateWait);
        return;
      }
      entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, reached != 0 ? kStateFill : kStateDisappointed);
      return;
    case kStateCheer:
      if (!goalsDone()) {
        return;
      }
      if (strategy->_pestFillInPond.coughUpsRemaining != 0 && meBuildWaterNodeList(strategy) != 0) {
        entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateFindPond);
        return;
      }
      meDoSomething(strategy);
      return;
    case kStateFill:
      if (goalsDone()) {
        entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateCheer);
      }
      return;
    case kStateDisappointed:
      if (goalsDone()) {
        meDoSomething(strategy);
      }
      return;
    case kStateFindPond: {
      if (!goalsDone()) {
        return;
      }
      const float radius = meGetSurfaceRaiseRadius(strategy);
      const float distance = avatar::avatarPosGetDistanceToPoint(Actor(strategy), &strategy->_pestFillInPond.targetWaterNodeWp);
      entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, radius < distance ? kStateApproach : kStateFill);
      return;
    }
    case kStateWait:
      if (goalsDone()) {
        entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateApproach);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247AF00, entityStrategyPinataAnimalIdPestFillInPondTick);

// entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, state): 134 stands and takes the astar node of
// the water list nearest to it as its target; 3 sets off to the water; 151 waits a second or two; 34 uses up a soil,
// sets the body to cough it up at the target, stands, turns to the target and coughs; 24 cheers; 40 looks
// disappointed.
void entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalPestFillInPond_s& pond = strategy->_pestFillInPond;
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateFindPond: {
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      avatar::avatarInst_s* pest = Actor(strategy);
      ml::mlVec pos;
      avatar::avatarPosGet(pest, &pos);
      scene::sceneAStarListGetNearestNodePos(app::appSceneGetAStar(pest->scene), pond.waterNodeList, &pos, &pond.targetWaterNodeWp);
      return;
    }
    case kStateApproach:
      meBeginApproachWater(strategy);
      return;
    case kStateWait:
      AddWaitGoal(mind, kStopWaitMin, kStopWaitMax);
      return;
    case kStateFill:
      --pond.coughUpsRemaining;
      reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->targetPosition = pond.targetWaterNodeWp;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pond.targetWaterNodeWp, 0);
      AddTransitionThenStand(mind, kTransitionCoughUpSoil);
      return;
    case kStateCheer:
      AddCheerGoals(mind);
      return;
    case kStateDisappointed:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247B370, entityStrategyPinataAnimalIdPestFillInPond_meSetSubState);

// entityStrategyPinataAnimalIdPestFillInPondIntendToDo(strategy): 1 when there is water around, else 0.
float entityStrategyPinataAnimalIdPestFillInPondIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = meBuildWaterNodeList(strategy);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247AE20, entityStrategyPinataAnimalIdPestFillInPondIntendToDo);

// entityStrategyPinataAnimalIdPestFillInPondInit(strategy): no target yet, the soil from the stats, then looking for a
// pond.
void entityStrategyPinataAnimalIdPestFillInPondInit(entityStrategyPinataAnimalInst_s* strategy) {
  const stats::statsActorAnimal_s* stats = AnimalStats(Actor(strategy));
  const float far = std::bit_cast<float>(0x7F7FFFFFu);  // 82161304: FLT_MAX
  ml::mlVec& target = strategy->_pestFillInPond.targetWaterNodeWp;
  target = {far, far, far};
  strategy->_pestFillInPond.coughUpsRemaining = statsActorAnimalGetPestSoilCount(stats);
  entityStrategyPinataAnimalIdPestFillInPond_meSetSubState(strategy, kStateFindPond);
}
DETIP_NATIVE(sub_8247AE68, entityStrategyPinataAnimalIdPestFillInPondInit);

// entityStrategyPinataAnimalIdPestFillInPondRelease(strategy): the node list freed.
void entityStrategyPinataAnimalIdPestFillInPondRelease(entityStrategyPinataAnimalInst_s* strategy) {
  FreeNodes(strategy);
}
DETIP_NATIVE(sub_8247AEA8, entityStrategyPinataAnimalIdPestFillInPondRelease);

}  // namespace detip::native::entity
