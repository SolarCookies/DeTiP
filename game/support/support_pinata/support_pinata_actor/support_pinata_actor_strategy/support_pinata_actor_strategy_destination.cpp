// support_pinata_actor_strategy_destination, native: where a pinata strategy sends its animal: a safe spot near a point
// or in front of a target, kept within the regions the strategy allows, found on the scene's A* grid.
//
// The original passes a float in the integer register of its argument's place, so the "unused" registers stage 1 names
// in these functions' and their callees' calls are the float arguments' places; the native calls pass the real
// arguments by name.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_region_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b1.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);    // 0x821612B0
constexpr float kSectorStep = std::bit_cast<float>(0x3EA0D973u);           // 0x82161A48, about pi / 10
constexpr int32_t kSectorCount = 10;
constexpr float kTrapMargin = 128.0f;                                      // 0x82161134
constexpr float kGardenInset = std::bit_cast<float>(0x4101999Au);          // 0x821616D8, 8.1

constexpr uint32_t kRegionRestricted = 3;  // the last region kind
constexpr uint32_t kRegionFlagExcluded = 4;
constexpr uint32_t kSearchFlagsDefault = 1;  // the grab flags a search starts with (the sector search's caller's word)

constexpr int32_t kStateSleeping = 9;  // the target states whose own facing the approach takes
constexpr int32_t kStateHouse = 18;

constexpr uint32_t kDiggableSurfaceControl = 23;  // the scene control class of the diggable surface

// The A* surfaces an actor's path object searches with.
const astar::aStarSurfaceTable_s* PathSurfaces(const avatar::avatarInst_s* actor) {
  return &actor->_pathObject.pathObject->aStarInstance->surfaces;
}

// The actor's garden (its juice's), null without a juice.
garden::gardenMain_s* ActorGarden(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  return juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
}

// The regions of a garden's scene.
scene::sceneRegionWorkspace_s* GardenRegions(const garden::gardenMain_s* garden) {
  return app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
}

// The region of a garden with id, null when there is none.
scene::sceneRegion_s* FindRegion(scene::sceneRegionWorkspace_s* regions, int32_t id) {
  auto* region = reinterpret_cast<scene::sceneRegion_s*>(static_cast<uint8_t*>(regions->regionList.base));
  const auto* end = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<uint8_t*>(regions->regionList.top));
  for (; region < end; ++region) {
    if (static_cast<int32_t>(region->regionId) == id) {
      return region;
    }
  }
  return nullptr;
}

// The scaled radius of the actor's body.
float BodyRadius(avatar::avatarInst_s* actor) {
  const entity::entityBodyPinataInst_s* body = PinataBody(actor);
  return body->pinataBody.actorBody.actor->scale.z * body->pinataBody.actorBody.radius;
}

// The space the actor's body needs. radius gets the scaled radius.
float BodySpace(avatar::avatarInst_s* actor, float& radius) {
  const actor::actorBodyInst_s* body = &PinataBody(actor)->pinataBody.actorBody;
  radius = pinataactor::BodySize(body);
  return pinataactor::StandSpace(body);
}

// The diggable surface of a garden: its scene's diggable surface control when that is the diggable surface class, its
// surface; null otherwise.
diggablesurface::diggablesurfaceInst_s* GardenDiggableSurface(const garden::gardenMain_s* garden) {
  const avatar::avatarInst_s* control = scene::sceneMainGetDiggableSurfaceAvatar(garden::gardenMainGetScene(garden));
  if (control == nullptr || control->objectInstance.defId != static_cast<int32_t>(kDiggableSurfaceControl)) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(control);
}

// meTryUsePointAsDestination(actor, out, scene, garden, point, kind, enabled, exclusive, region, speed, space): with
// enabled and no speed, point becomes the destination (adjusted onto the grid) when it is safe for the actor and inside
// the allowed regions (the kind's mutually exclusive region with exclusive set, else region when given). 1 when it did.
uint32_t meTryUsePointAsDestination(avatar::avatarInst_s* actor, ml::mlVec* out, app::appScene_s* scene, garden::gardenMain_s* garden, const ml::mlVec* point, int32_t kind, uint32_t enabled, uint32_t exclusive, int32_t region, float speed, float space) {
  if (enabled == 0 || !(speed == 0.0f)) {
    return 0;
  }
  if (supportPinataAStarIsWpSafeForActorX(actor, point, 0) == 0) {
    return 0;
  }
  *out = *point;
  supportPinataAStarNodeAdjustWp(out, out, 0, scene, space);
  bool inside = true;
  if (exclusive != 0) {
    inside = garden::gardenRegionContainsPositionMutuallyExclusive(garden, static_cast<uint32_t>(kind), out) != 0;
  } else if (region != 0) {
    inside = garden::gardenRegionContainsPosition(GardenRegions(garden), out, static_cast<uint32_t>(region)) != 0;
  }
  if (!inside) {
    return 0;
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
  return 1;
}
DETIP_NATIVE(sub_82556DF0, meTryUsePointAsDestination);

// meGetRegionRestrictions(flags, allowed, excluded, garden, kind, exclusive, region): the regions a destination search
// keeps to. With exclusive: the kind's region is allowed and the next kind's region (none after kind 3) is marked
// excluded (its flags and its workspace's flags get bit 4, and so does *flags). Else the region asked for, or none.
void meGetRegionRestrictions(uint32_t* flags, scene::sceneRegion_s** allowed, int32_t* excluded, garden::gardenMain_s* garden, int32_t kind, uint32_t exclusive, int32_t region) {
  if (exclusive == 0) {
    if (region == 0) {
      *allowed = nullptr;
      return;
    }
    *allowed = FindRegion(GardenRegions(garden), region);
    return;
  }
  scene::sceneRegionWorkspace_s* regions = GardenRegions(garden);
  *allowed = FindRegion(regions, kind);
  const int32_t next = kind == static_cast<int32_t>(kRegionRestricted) ? 0 : kind + 1;
  *excluded = next;
  if (next == 0) {
    return;
  }
  // The original marks the region without a null check; natively a missing one is passed over.
  scene::sceneRegion_s* found = FindRegion(regions, next);
  if (found == nullptr) {
    return;
  }
  scene::sceneRegionWorkspace_s* owner = found->regionWorkspace;
  found->flags |= kRegionFlagExcluded;
  owner->allUnitsFlags |= found->flags;
  *flags |= kRegionFlagExcluded;
}
DETIP_NATIVE(sub_82556F08, meGetRegionRestrictions);

}  // namespace

// supportPinataActorStrategyDestinationSelectOutsideTrap(strategy, out): a destination outside the trap the animal is
// in (its mind's trap node list): a random unoccupied node clear for the body inside the trap's XZ box (grown by at
// least 128, clipped 8.1 inside the garden's restricted region), in out, adjusted onto the grid. 1 when there was one.
// Retail quirk: an empty grab returns without freeing its list.
uint32_t supportPinataActorStrategyDestinationSelectOutsideTrap(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  app::appScene_s* scene = actor->scene;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(scene);
  astar::aStarNodeList_s* trap = AnimalMind(Mind(actor))->_trapped.trapNodes;
  astar::aStarData_s* astarData = astar->data;
  const astar::aStarSurfaceTable_s* surfaces = PathSurfaces(actor);
  const float bodyRadius = BodyRadius(actor);
  if (trap == nullptr || NodeListEmpty(trap)) {
    return 0;
  }
  ml::mlVec low;
  ml::mlVec high;
  avatar::avatarPosGet(actor, &low);
  avatar::avatarPosGet(actor, &high);
  float minX = low.x;
  float minZ = low.z;
  float maxX = high.x;
  float maxZ = high.z;
  const astar::aStarData_s* nodes = astar->data;
  for (const uint16_t* unit = NodeListBegin(trap); unit < NodeListEnd(trap); ++unit) {
    const ml::mlVec* node = NodePosition(nodes, static_cast<uint32_t>(*unit) >> 1);
    const float x = node->x;
    const float z = node->z;
    const float belowX = x - minX;
    const float belowZ = z - minZ;
    minX = belowX >= 0.0f ? minX : x;
    minZ = belowZ >= 0.0f ? minZ : z;
    const float aboveX = x - maxX;
    maxX = aboveX >= 0.0f ? x : maxX;
    const float aboveZ = z - maxZ;
    maxZ = aboveZ >= 0.0f ? z : maxZ;
  }
  const float margin = std::max(bodyRadius, kTrapMargin);
  ml::mlVec boxLow{minX - margin, 0.0f, minZ - margin};
  high = {margin + maxX, 0.0f, margin + maxZ};
  garden::gardenRegionClipOffset(PinataActor(actor)->juice.garden, kRegionRestricted, &boxLow, kGardenInset);
  garden::gardenRegionClipOffset(PinataActor(actor)->juice.garden, kRegionRestricted, &high, kGardenInset);
  scene::sceneAStarListRegister(trap, 1);
  const float grabRadius = BodyRadius(actor);
  astar::aStarNodeList_s* grabbed = scene::sceneAStarListGrabUnoccupiedNodesXZBox(astar, &boxLow, &high, grabRadius, PathSurfaces(actor));
  scene::sceneAStarListUnregister(trap, 1);
  if (grabbed == nullptr || NodeListEmpty(grabbed)) {
    return 0;
  }
  astar::aStarNodeList_s* clear = astar::aStarNodeListAlloc(astarData);
  meCollectClearNodes(clear, grabbed, astar, surfaces, bodyRadius);
  const uint32_t count = clear->nodeList.listSize;
  const float space = entity::entityBodyPinataGetStandSpaceForFreespace(body);
  uint32_t found = 0;
  if (static_cast<int32_t>(count) > 0) {
    const float range = static_cast<float>(count);
    const int32_t index = static_cast<int32_t>(RandomUnit() * range);
    const uint16_t picked = NodeListBegin(clear)[index];
    const ml::mlVec* node = NodePosition(astar->data, static_cast<uint32_t>(picked) >> 1);
    *out = *node;
    supportPinataAStarNodeAdjustWp(out, out, 0, scene, space);
    found = 1;
  }
  NodeListFree(grabbed);
  NodeListFree(clear);
  return found;
}
DETIP_NATIVE(sub_82555F00, supportPinataActorStrategyDestinationSelectOutsideTrap);

// supportPinataActorStrategyDestinationSelectNearestTarget(strategy, out, target): the unoccupied A* node nearest the
// actor around the target's position (within twice the body's radius) that is clear for the body, in out (adjusted
// onto the grid). 1 when there was one.
uint32_t supportPinataActorStrategyDestinationSelectNearestTarget(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const Ptr<ds::dsHandleUnit_s>* target) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  const ds::dsHandleUnit_s* holder = *target;
  const auto* targetNode = holder != nullptr ? static_cast<const scene::scenePinataTarget_s*>(holder->object.get()) : nullptr;
  const astar::aStarSurfaceTable_s* surfaces = PathSurfaces(actor);
  app::appScene_s* scene = actor->scene;
  scene::sceneAStarWorkspace_s* astar = app::appSceneGetAStarWorkspace(scene);
  astar::aStarData_s* astarData = astar->data;
  float bodyRadius = 0.0f;
  const float space = BodySpace(actor, bodyRadius);
  ml::mlVec actorPos;
  avatar::avatarPosGet(actor, &actorPos);
  // Without a target the original measures from guest address 8; natively the grab measures from the actor alone.
  const ml::mlVec* source = targetNode != nullptr ? &targetNode->pos : nullptr;
  astar::aStarNodeList_s* grabbed = scene::sceneAStarListGrabUnoccupiedNodes(astar, nullptr, &actorPos, source, 0.0f, bodyRadius * 2.0f, nullptr, nullptr, 0, 0, space, surfaces);
  if (grabbed == nullptr) {
    return 0;
  }
  uint32_t found = 0;
  if (grabbed->nodeList.listSize != 0) {
    astar::aStarNodeList_s* clear = astar::aStarNodeListAlloc(astarData);
    meCollectClearNodes(clear, grabbed, astar, surfaces, bodyRadius);
    if (!NodeListEmpty(clear)) {
      astar::aStarNodeList_s* sorted = nullptr;
      supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(&sorted, clear, &actorPos, 0.0f);
      const uint32_t index = static_cast<uint32_t>(*NodeListBegin(sorted)) >> 1;
      const ml::mlVec* node = NodePosition(astarData, index);
      *out = *node;
      supportPinataAStarNodeAdjustWp(out, out, 0, scene, space);
      found = 1;
      NodeListFree(sorted);
    }
    NodeListFree(clear);
  }
  NodeListFree(grabbed);
  return found;
}
DETIP_NATIVE(sub_82556330, supportPinataActorStrategyDestinationSelectNearestTarget);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, exclusive, region, enabled, source, speed,
// radius): a destination for the strategy's animal near point, in out: point itself when it is safe and in the allowed
// regions, else an unoccupied spot of the body's size between speed (the inner radius) and radius plus twice the body's
// radius of it on the scene's A* grid (the regions restricted while it searches). 1 when one was found.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* surfaces = PathSurfaces(actor);
  int32_t exclusion = 0;
  float bodyRadius = 0.0f;
  const float space = BodySpace(actor, bodyRadius);
  garden::gardenMain_s* garden = ActorGarden(actor);
  const int32_t kind = BodyRegionKind(PinataBody(actor));
  pinataobj::pinataobjAffectAStar(actor, 0);
  if (meTryUsePointAsDestination(actor, out, scene, garden, point, kind, enabled, exclusive, region, speed, space) != 0) {
    pinataobj::pinataobjAffectAStar(actor, 1);
    return 1;
  }
  uint32_t flags = kSearchFlagsDefault;
  scene::sceneRegion_s* allowed = nullptr;
  meGetRegionRestrictions(&flags, &allowed, &exclusion, garden, kind, exclusive, region);
  const float searchRadius = bodyRadius * 2.0f + radius;
  const int32_t found = scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(app::appSceneGetAStarWorkspace(scene), nullptr, point, speed, searchRadius, bodyRadius, allowed, nullptr, out, flags, 0, space, surfaces, static_cast<int32_t>(enabled), static_cast<int32_t>(source));
  if (exclusive != 0 && exclusion != 0) {
    garden::gardenRegionSetExclusionRegion(garden, static_cast<uint32_t>(exclusion), 0);
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
  if (found != 0) {
    supportPinataAStarNodeAdjustWp(out, out, 0, scene, space);
  }
  return static_cast<uint32_t>(found);
}
DETIP_NATIVE(sub_82556550, supportPinataActorStrategyDestinationSelectNearPoint);

// supportPinataActorStrategyDestinationSelectSafePointSectorExpand(strategy, out, point, exclusive, region, yaw, speed,
// radius): like SelectNearPoint, but the fallback search widens from yaw in ten sectors of about pi / 10. The search's
// grab flags start as 1 (the word the original's only caller passes on the stack, written in place).
uint32_t supportPinataActorStrategyDestinationSelectSafePointSectorExpand(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, float yaw, float speed, float radius) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* surfaces = PathSurfaces(actor);
  int32_t exclusion = 0;
  float bodyRadius = 0.0f;
  const float space = BodySpace(actor, bodyRadius);
  garden::gardenMain_s* garden = ActorGarden(actor);
  const int32_t kind = BodyRegionKind(PinataBody(actor));
  pinataobj::pinataobjAffectAStar(actor, 0);
  if (meTryUsePointAsDestination(actor, out, scene, garden, point, kind, 1, exclusive, region, speed, space) != 0) {
    pinataobj::pinataobjAffectAStar(actor, 1);
    return 1;
  }
  uint32_t flags = kSearchFlagsDefault;
  scene::sceneRegion_s* allowed = nullptr;
  meGetRegionRestrictions(&flags, &allowed, &exclusion, garden, kind, exclusive, region);
  const uint32_t found = supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, point, yaw, kSectorStep, kSectorCount, speed, bodyRadius * 2.0f + radius, bodyRadius, space, allowed, nullptr, out, 0, flags, 0, surfaces, 1);
  if (exclusive != 0 && exclusion != 0) {
    garden::gardenRegionSetExclusionRegion(garden, static_cast<uint32_t>(exclusion), 0);
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
  if (found != 0) {
    supportPinataAStarNodeAdjustWp(out, out, 0, scene, space);
  }
  return found;
}
DETIP_NATIVE(sub_825567A0, supportPinataActorStrategyDestinationSelectSafePointSectorExpand);

// supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, out, distance, target, exclusive, region, speed,
// radius): a safe destination in front of target, in out, set on the ground (on the garden's diggable surface inside the
// restricted region, else on the scene's safe floor); *distance (when given) gets the target's distance to it. 1 when
// one was found.
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  garden::gardenMain_s* garden = ActorGarden(actor);
  diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(garden);
  scene::sceneExtentWorkspace_s* extent = app::appSceneGetExtent(actor->scene);
  pinataobj::pinataobjAffectAStar(actor, 0);
  ml::mlVec front;
  supportPinataAvatarFrontGetPosition(actor, target, &front, 0, 0);
  const uint32_t found = supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &front, exclusive, region, 1, 0, speed, radius);
  pinataobj::pinataobjAffectAStar(actor, 1);
  if (found == 0) {
    return found;
  }
  supportPinataAStarNodeAdjustWpForActor(out, actor, 0);
  if (garden::gardenRegionContainsPositionMutuallyExclusive(garden, kRegionRestricted, out) != 0) {
    out->y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, out);
  } else {
    scene::sceneExtentGetSafeFloorPositionFromXZ(extent, out);
  }
  if (distance != nullptr) {
    *distance = avatar::avatarPosGetDistanceToPoint(target, out);
  }
  return found;
}
DETIP_NATIVE(sub_825569F8, supportPinataActorStrategyDestinationGetSafeFrontPosition);

// supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, out, target, exclusive, kind, closer,
// speed): a safe destination at the approach position in front of target (facing the way the target faces when it is
// the actor itself, sleeps (9) or is a house (18), else the way from the actor to it; the yaw wrapped into one turn),
// in out, within speed of it. *closer (when given) tells whether the actor is already closer to the target than that,
// in the region kind asked for (0: any). 1 when one was found.
uint32_t supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, avatar::avatarInst_s* target, uint32_t exclusive, int32_t kind, uint32_t* closer, float speed) {
  avatar::avatarInst_s* actor = StrategyActor(strategy);
  pinataobj::pinataobjAffectAStar(actor, 0);
  float yaw = 0.0f;
  float approachDistance = 0.0f;
  if (actor == target) {
    ml::mlRot_s rotation;
    avatar::avatarRotGetPYR(actor, &rotation);
    yaw = rotation.y;
  } else {
    float heading = 0.0f;
    const int32_t state = static_cast<int32_t>(target->_pinata.tagClass);
    if (state == kStateSleeping || state == kStateHouse) {
      ml::mlRot_s rotation;
      avatar::avatarRotGetPYR(target, &rotation);
      heading = rotation.y;
    } else {
      ml::mlVec actorPos;
      ml::mlVec targetPos;
      avatar::avatarPosGet(actor, &actorPos);
      avatar::avatarPosGet(target, &targetPos);
      float yawTo = 0.0f;
      ml::mlVecGetYawTo(&targetPos, &actorPos, &yawTo);
      heading = yawTo;
    }
    const float turns = heading * ml::kInverseTwoPi;
    const float whole = static_cast<float>(ml::fpu::ConvertToInt64(turns));
    yaw = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
  }
  ml::mlVec approach;
  supportPinataAvatarFrontGetApproachPositionUsingYaw(actor, target, yaw, &approach, &approachDistance);
  const uint32_t found = supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &approach, exclusive, kind, 1, 0, 0.0f, speed);
  if (closer != nullptr) {
    *closer = 0;
    if (supportPinataActorIsCloserToTargetThanDestinationIs(actor, target, &approach) != 0) {
      if (kind == 0 || kind == BodyRegionKind(PinataBody(actor))) {
        *closer = 1;
      }
    }
  }
  pinataobj::pinataobjAffectAStar(actor, 1);
  if (found != 0) {
    supportPinataAStarNodeAdjustWpForActor(out, actor, 0);
  }
  return found;
}
DETIP_NATIVE(sub_82556B58, supportPinataActorStrategyDestinationGetSafeFrontApproachPosition);

// meCollectClearNodes(out, nodes, astar, surfaces, radius): every node of nodes whose position is clear for radius on
// the A* grid pushed on out, with its partial flag.
void meCollectClearNodes(astar::aStarNodeList_s* out, const astar::aStarNodeList_s* nodes, scene::sceneAStarWorkspace_s* astar, const astar::aStarSurfaceTable_s* surfaces, float radius) {
  for (const uint16_t* unit = NodeListBegin(nodes); unit < NodeListEnd(nodes); ++unit) {
    const uint32_t index = static_cast<uint32_t>(*unit) >> 1;
    const ml::mlVec pos = *NodePosition(astar->data, index);
    if (scene::sceneAStarIsPositionRadiusAllClear(astar, &pos, radius, surfaces) == 0) {
      continue;
    }
    const uint32_t low = static_cast<uint32_t>(*unit) & 1u;
    NodeListPush(out, static_cast<uint16_t>((index << 1) | low));
  }
}
DETIP_NATIVE(sub_82556D10, meCollectClearNodes);

}  // namespace detip::native::support
