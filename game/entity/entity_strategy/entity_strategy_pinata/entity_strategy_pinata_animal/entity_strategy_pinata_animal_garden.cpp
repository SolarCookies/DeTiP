// entity_strategy_pinata_animal_garden, native: moving a pinata animal into, around and out of the garden, and the
// save of the egg it looks after (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_garden.cpp).

#include <cmath>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The region ids a garden keeps.
constexpr uint32_t kRegionInside = 2;
constexpr uint32_t kRegionPerimeter = 3;

// The flag a region is excluded by.
constexpr uint32_t kRegionExcluded = 4;

// The search flags the free place searches ask for.
constexpr uint32_t kSearchFlags = 4;

constexpr float kNoRadius = -1.0f;         // 0x820F5ABC
constexpr float kNarrowMargin = 36.0f;     // 0x821619F4
constexpr float kWideMargin = 72.0f;       // 0x821619F8
constexpr float kEdgeTolerance = 2.0000000e-7f;  // 0x82161288 (0x3456BF95)

// The move the garden moves ask meMoveToPosition for: the strategy, its move mask (1 a walk, 2 a walk that goes round
// what is in the way), urgency 1, decelerating, starting quickly, finishing when stationary, to a safe destination,
// starting from a run, crossing boundaries as `cross` says, the close enough check ignored as `ignoreClose` says and
// the no fly period obeyed as `obeyNoFly` says.
void FillMove(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy, uint32_t moveMask, uint32_t cross, uint32_t ignoreClose, uint32_t obeyNoFly) {
  context->urgency = 1.0f;
  context->animalStrategy = strategy;
  context->radiusThreshold = kNoRadius;
  context->decel = 1;
  context->isPlayerDirected = 0;
  context->ignoreActorOccupancy = 0;
  context->startMovingQuickly = 1;
  context->finishWhenStationary = 1;
  context->ignoreObstructions = 0;
  context->makeDestinationSafe = 1;
  context->useFrontPosition = 0;
  context->selectPointGrabFlags = 1;
  context->moveCloseWhenFail = 0;
  context->failIfCantMatchTargetMoveMode = 0;
  context->startFromRun = 1;
  context->forceGardenRegion = 0;
  context->moveMask = moveMask;
  context->allowClipping = 0;
  context->isWillingToCrossBoundaries = cross;
  context->ignoreCloseEnoughCheck = ignoreClose;
  context->obeyNoFlyPeriod = obeyNoFly;
}

// The scene's garden (the pinata workspace's) and the region set of its scene.
garden::gardenMain_s* SceneGarden(app::appScene_s* scene) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
}

scene::sceneRegionWorkspace_s* GardenRegions(garden::gardenMain_s* garden) {
  return app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
}

// 1 when a centre lies within the tolerance of a box's low side (a NaN centre counts as on it), else 0.
uint32_t NearLowSide(float centre, float low) {
  if (centre < low - kEdgeTolerance) {
    return 0;
  }
  return !(centre > low + kEdgeTolerance) ? 1 : 0;
}

}  // namespace

// entityStrategyPinataAnimalGardenMoveIntoGarden(strategy, pos, retry): the animal walks to pos in the garden, or
// without one to a random point no further from the garden's centre than it is now.
uint32_t entityStrategyPinataAnimalGardenMoveIntoGarden(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t retry) {
  if (pos != nullptr) {
    return entityStrategyPinataAnimalGardenMoveToPointInGarden(strategy, pos, 1u, 1u, retry);
  }
  mlVec here;
  avatar::avatarPosGet(Actor(strategy), &here);
  const float distance = Length(here);
  return entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, 0.0f, distance, 1u, retry);
}
DETIP_NATIVE(sub_8243AF98, entityStrategyPinataAnimalGardenMoveIntoGarden);

// entityStrategyPinataAnimalGardenMoveToPointInGarden(strategy, pos, a, b, retry): the animal walks to pos (crossing
// boundaries as a says, the close enough check ignored as b says). When no path reaches it and retry is set, the move
// is dropped, the goals cleared and a walk round what is in the way asked for instead. The move's result, 0 when it
// gave up.
uint32_t entityStrategyPinataAnimalGardenMoveToPointInGarden(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos, uint32_t a, uint32_t b, uint32_t retry) {
  entityStrategyPinataAnimalMoveContext_s context;
  FillMove(&context, strategy, 1, a, b, 1);
  avatar::avatarInst_s* actor = Actor(strategy);
  uint32_t result = static_cast<uint32_t>(meMoveToPosition(&context, pos));
  mlVec here;
  avatar::avatarPosGet(actor, &here);
  ds::dsList_s* path = nullptr;
  if (support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &here, pos, 0u) != 0) {
    return result;
  }
  if (retry == 0) {
    return 0;
  }
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalMoveAbort(strategy);
  actor::actorMindGoalListClear(mind);
  FillMove(&context, strategy, 2, a, b, 0);
  result = static_cast<uint32_t>(meMoveToPosition(&context, pos));
  return result;
}
DETIP_NATIVE(sub_8243B420, entityStrategyPinataAnimalGardenMoveToPointInGarden);

// entityStrategyPinataAnimalGarden_meGetPosInPerimeter(actor, pos, out, wide): a free place for the actor near the
// garden's perimeter, written to out. The search box is a margin (36, or 72 when wide) and the actor's size around
// the boundary point closest to pos; when pos lies inside the perimeter's box the box stays centred, else it moves a
// further half box along x and z, toward the low side when the point lies on it. The perimeter region is excluded and
// the actor stops affecting the path finder for the search. The search's result.
uint32_t entityStrategyPinataAnimalGarden_meGetPosInPerimeter(avatar::avatarInst_s* actor, const ml::mlVec* pos, ml::mlVec* out, uint32_t wide) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  mlVec centre = {0.0f, 0.0f, 0.0f};
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(scene);
  const astar::aStarSurfaceTable_s* source = PathSurfaces(actor);
  const float reach = BodySize(body);
  garden::gardenMain_s* garden = SceneGarden(scene);
  scene::sceneRegionWorkspace_s* regions = GardenRegions(garden);
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
  const int32_t outside = garden::gardenRegionGetClosestBoundaryPoint(regions, kRegionPerimeter, pos, &centre, 1u);
  const float margin = wide != 0 ? kWideMargin : kNarrowMargin;
  const float half = (reach * 2.0f + margin) * 0.5f;
  mlVec perimeterLow;
  mlVec perimeterHigh;
  scene::sceneRegionGetBoundingBoxXZ(regions, kRegionPerimeter, &perimeterLow, &perimeterHigh);
  const float perimeterLowX = perimeterLow.x;
  const float perimeterLowZ = perimeterLow.z;
  const bool inside = outside == 0 && !(pos->x < perimeterLowX) && pos->x < perimeterHigh.x && !(pos->z < perimeterLowZ) && pos->z < perimeterHigh.z;
  const float cx = centre.x;
  const float cz = centre.z;
  mlVec boxLow;
  mlVec boxHigh;
  if (inside) {
    boxLow = {cx - half, centre.y - half, cz - half};
    boxHigh = {half + cx, half + centre.y, half + cz};
  } else {
    const uint32_t lowX = NearLowSide(cx, perimeterLowX);
    const uint32_t lowZ = NearLowSide(cz, perimeterLowZ);
    float lowCornerX = cx - half;
    float highCornerX = half + cx;
    if (lowX != 0) {
      lowCornerX -= half;
      highCornerX -= half;
    } else {
      lowCornerX += half;
      highCornerX += half;
    }
    float lowCornerZ = cz - half;
    float highCornerZ = half + cz;
    if (lowZ != 0) {
      lowCornerZ -= half;
      highCornerZ -= half;
    } else {
      lowCornerZ += half;
      highCornerZ += half;
    }
    boxHigh.x = highCornerX;
    boxHigh.y = half + centre.y;
    boxHigh.z = highCornerZ;
    boxLow.x = lowCornerX;
    boxLow.y = centre.y - half;
    boxLow.z = lowCornerZ;
  }
  // The perimeter region is marked excluded (its flags, also set in its region set's units' flags). Retail quirk: with
  // no perimeter region the original reads and writes through guest address 0.
  scene::sceneRegion_s* perimeter = FindRegion(GardenRegions(garden), kRegionPerimeter);
  const uint32_t flags = *scene::sceneRegionGetFlags(perimeter) | kRegionExcluded;
  scene::sceneRegionWorkspace_s* owner = scene::sceneRegionGetWorkspace(perimeter);
  *scene::sceneRegionGetFlags(perimeter) = flags;
  *scene::sceneRegionWorkspaceGetAllUnitsFlags(owner) |= flags;
  pinataobj::pinataobjAffectAStar(actor, 0u);
  scene::sceneRegion_s* insideRegion = FindRegion(GardenRegions(garden), kRegionInside);
  const int32_t found = scene::sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(astar, &centre, &boxLow, &boxHigh, reach, insideRegion, nullptr, out, kSearchFlags, 0u, space, source);
  pinataobj::pinataobjAffectAStar(actor, 1u);
  garden::gardenRegionSetExclusionRegion(garden, static_cast<int32_t>(kRegionPerimeter), 0u);
  return static_cast<uint32_t>(found);
}
DETIP_NATIVE(sub_8243B8C0, entityStrategyPinataAnimalGarden_meGetPosInPerimeter);

// entityStrategyPinataAnimalGardenGetPosInPerimeter(actor, pos, out, narrowOnly): a free place by the perimeter with
// the narrow margin, then (unless narrowOnly) the wide one, then any free place in the inside region away from the
// perimeter. The last search's result.
uint32_t entityStrategyPinataAnimalGardenGetPosInPerimeter(avatar::avatarInst_s* actor, const ml::mlVec* pos, ml::mlVec* out, uint32_t narrowOnly) {
  uint32_t found = entityStrategyPinataAnimalGarden_meGetPosInPerimeter(actor, pos, out, 0u);
  if (found != 0 || narrowOnly != 0) {
    return found;
  }
  found = entityStrategyPinataAnimalGarden_meGetPosInPerimeter(actor, pos, out, 1u);
  if (found != 0) {
    return found;
  }
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* source = PathSurfaces(actor);
  garden::gardenMain_s* garden = SceneGarden(scene);
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
  scene::sceneRegion_s* perimeter = FindRegion(GardenRegions(garden), kRegionPerimeter);
  scene::sceneRegion_s* insideRegion = FindRegion(GardenRegions(garden), kRegionInside);
  return static_cast<uint32_t>(scene::sceneAStarGetUnoccupiedPositionWithinRegion(app::appSceneGetAStarWorkspace(scene), insideRegion, perimeter, out, space, source));
}
DETIP_NATIVE(sub_8243B7D0, entityStrategyPinataAnimalGardenGetPosInPerimeter);

// entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, minRadius, maxRadius, a, b): the animal walks to a free
// place between minRadius and maxRadius of where it stands, in the garden's perimeter region. The walk's result, or 0
// when no place was free.
uint32_t entityStrategyPinataAnimalGardenMoveToRandomPoint(entityStrategyPinataAnimalInst_s* strategy, float minRadius, float maxRadius, uint32_t a, uint32_t b) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* source = PathSurfaces(actor);
  const float reach = BodySize(body);
  const float space = StandSpace(body);
  mlVec here;
  avatar::avatarPosGet(actor, &here);
  scene::sceneRegion_s* perimeter = FindRegion(app::appSceneGetRegionWorkspace(JuiceGardenScene(actor)), kRegionPerimeter);
  mlVec place;
  if (scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(app::appSceneGetAStarWorkspace(scene), nullptr, &here, minRadius, maxRadius, reach, perimeter, nullptr, &place, kSearchFlags, 0u, space, source, 0, 0) == 0) {
    return 0;
  }
  return entityStrategyPinataAnimalGardenMoveToPointInGarden(strategy, &place, a, 0u, b);
}
DETIP_NATIVE(sub_8243B288, entityStrategyPinataAnimalGardenMoveToRandomPoint);

// entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy): the animal walks to a free place by the garden's
// perimeter whose spot is clear of solids (tested crossing boundaries, then the mind's own setting put back). It may
// cross boundaries on the way when it is on a first visit, or when the place's closest path node is a boundary node.
uint32_t entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  actor::actorMindInst_s* mind = ActorMind(actor);
  const astar::aStarSurfaceTable_s* source = PathSurfaces(actor);
  const float reach = BodySize(body);
  mlVec here;
  mlVec place;
  avatar::avatarPosGet(actor, &here);
  if (entityStrategyPinataAnimalGarden_meGetPosInPerimeter(actor, &here, &place, 0u) == 0) {
    return 0;
  }
  const uint32_t wasCrossing = entityMindPinataAnimalInstGetWillCrossBoundarySurface(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind));
  AdjustSurfaceCosts(mind, 1);
  const int32_t clear = scene::sceneAStarIsPositionRadiusNoneSolid(app::appSceneGetAStarWorkspace(scene), &place, reach, source);
  AdjustSurfaceCosts(mind, wasCrossing);
  if (clear == 0) {
    return 0;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;
  if (ActorBodyFlags(actor)[kFlagInGarden] == 0) {
    // Retail quirk: with no garden the original reads its path data through guest address 0.
    const astar::aStarData_s* data = app::appSceneGetAStarData(garden::gardenMainGetScene(garden));
    int32_t node = -1;
    int32_t closest = 0;
    if (data != nullptr && astar::aStarDataPPGetClosestNodeToPosition(data, &place, &closest)) {
      node = closest;
    }
    if (garden::gardenAStarIsBoundaryNode(garden, node) != 0) {
      context.isWillingToCrossBoundaries = 1;
    }
  } else {
    context.isWillingToCrossBoundaries = 1;
  }
  return static_cast<uint32_t>(meMoveToPosition(&context, &place));
}
DETIP_NATIVE(sub_8243B5A0, entityStrategyPinataAnimalGardenMoveToOutsidePerimeter);

// entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(strategy, out): a free place for the animal at one
// of the path nodes on the line from it to the origin: from the third node that lies in the perimeter region on,
// until one has a free place. 1 with the place in out, else 0 (and out zeroed when there were nodes to try).
uint32_t entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(scene);
  const astar::aStarData_s* nodes = app::appSceneGetAStarData(scene);
  garden::gardenMain_s* garden = SceneGarden(scene);
  const astar::aStarSurfaceTable_s* source = PathSurfaces(actor);
  const float reach = BodySize(body);
  const float space = StandSpace(body);
  mlVec here;
  avatar::avatarPosGet(actor, &here);
  garden::gardenRegionGetRegionIdFromPosition(garden, &here);
  const mlVec origin = {0.0f, 0.0f, 0.0f};
  astar::aStarNodeList_s* list = scene::sceneAStarListGrabNodesLine(astar, &here, &origin);
  if (list == nullptr) {
    return 0;
  }
  const uint32_t count = list->nodeList.listSize;
  int32_t inPerimeter = 0;
  uint32_t found = 0;
  mlVec nodePos;
  for (uint32_t i = 0; i < count && found == 0; ++i) {
    nodePos = GraphNode(nodes, NodeListEntry(list, i))->position;
    if (garden::gardenRegionGetRegionIdFromPosition(garden, &nodePos) != static_cast<int32_t>(kRegionPerimeter)) {
      continue;
    }
    if (++inPerimeter < 3) {
      continue;
    }
    scene::sceneRegion_s* perimeter = FindRegion(app::appSceneGetRegionWorkspace(JuiceGardenScene(actor)), kRegionPerimeter);
    found = static_cast<uint32_t>(scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(astar, nullptr, &nodePos, 0.0f, reach, reach, perimeter, nullptr, out, kSearchFlags, 0u, space, source, 0, 0));
  }
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
  if (found != 0) {
    return 1;
  }
  *out = {0.0f, 0.0f, 0.0f};
  return 0;
}
DETIP_NATIVE(sub_8243B020, entityStrategyPinataAnimalGardenGetClosestSafePointInsideGardenX);

// entityStrategyPinataAnimalEgg_Serialise(stream, egg): the egg an animal looks after (8 bytes): currentEgg, timer.
int32_t entityStrategyPinataAnimalEgg_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEgg_s* egg) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, 8);
  serialise::RWPointer(stream, &egg->currentEgg, "currentEgg");
  serialise::RWFloat(stream, &egg->timer, "timer");
  return 1;
}
DETIP_NATIVE(sub_8243AED8, entityStrategyPinataAnimalEgg_Serialise);

}  // namespace detip::native::entity
