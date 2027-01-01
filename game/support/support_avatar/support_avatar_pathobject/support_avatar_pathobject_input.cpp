// support_avatar_pathobject_input, native: the default node query a path object's walk uses through the A* graph, the
// walks to a point on the ground that first check whether the avatar needs to walk at all, and the walk itself: a path
// through the A* graph (kept while it is still clear, else searched again) turned into the direction to move in.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_types.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_mind_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_astar_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_avatar/support_avatar_support.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr float kAtPointTolerance = 2.0e-7f;  // 0x82161288
constexpr float kFacingShare = 0.9f;       // 0x82048198
constexpr float kTightTurnTolerance = 0.15f;  // 0x82161138
constexpr float kWalkSlowSpeed = 2.5f;     // 0x820E75DC: above it the walk eases its step in
constexpr float kLookahead = 5.0f;         // 0x820E6E90
constexpr float kLookaheadRacer = 50.0f;   // 0x820E74EC, for avatars of tag 41 and 101

constexpr ml::mlVec kZeroVector{0.0f, 0.0f, 0.0f};  // 0x820EB760

// The walk's results.
constexpr uint32_t kWalkNone = 0;
constexpr uint32_t kWalkDone = 1;     // whether or not a step was added
constexpr uint32_t kWalkBlocked = 2;  // also: no A* graph

// The path object's flag a walk sets, the A* data kind that has no patching, the state of a finished search and the
// node flags that block a node.
constexpr uint32_t kPathObjectFlagWalking = 0x2;
constexpr uint32_t kGraphKindNoPatching = 2;
constexpr uint32_t kAStarStateStart = 1;
constexpr uint32_t kAStarStateDone = 3;
constexpr uint16_t kNodeFlagsBlocked = 0xF800;

// The avatars whose walks may take the gates the animal knows (their pinata tag class), the gate states a walk may take,
// and the message told when a taken gate came to nothing.
constexpr uint32_t kTagClassAnimal = 2;
constexpr int32_t kGateStateFirst = 7;
constexpr int32_t kGateStateLast = 8;
constexpr uint32_t kMsgHotspotTaken = 533;
constexpr int32_t kTagRacerA = 41;
constexpr int32_t kTagRacerB = 101;

// The node of a graph by index (the graph's node stride; the original multiplies in 32 bits).
const astar::aStarNodeData_s* GraphNode(const astar::aStarData_s* graph, int32_t node) {
  return reinterpret_cast<const astar::aStarNodeData_s*>(graph->nodes + static_cast<uint32_t>(node) * graph->nodeStride);
}

// The avatar's path object (+908).
scene::scenePathObject_s* PathObjectOf(const avatar::avatarInst_s* avatar) {
  return avatar->_pathObject.pathObject;
}

// Every avoided object's extra cost zone cleared (or set), the path object's own first.
void ForEachAvoided(scene::scenePathObject_s* pathObject, void (*function)(scene::scenePathObject_s*)) {
  function(pathObject);
  const ds::dsList2_s& avoided = pathObject->extraCostIgnoreList;
  for (const uint8_t* entry = avoided.base; entry < avoided.top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    function(PathObjectOf(*reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry)));
  }
}

// The gate of state 7 or 8 the animal may take, marked as known: 1 when there was one, else 0.
uint32_t TakeHotspot(actor::actorMindInst_s* mind) {
  ds::dsList2_s& gates = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind)->_gates.gateList;
  for (uint8_t* entry = gates.base; entry < gates.top.get(); entry += sizeof(entity::entityMindPinataAnimalGateInst_s)) {
    auto* gate = reinterpret_cast<entity::entityMindPinataAnimalGateInst_s*>(entry);
    if (gate->state >= kGateStateFirst && gate->state <= kGateStateLast && gate->blockKnown == 0) {
      gate->blockKnown = 1;
      return 1;
    }
  }
  return 0;
}

// Whether the avatar's paths may use the gates: an animal whose stats allow it. Retail quirk: with no stats unit the flag
// is read from guest address 1648 (low memory, which reads as 0); natively it is 0.
uint32_t AllowsSpecialPaths(const avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tagClass != kTagClassAnimal) {
    return 0;
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  const stats::statsCommon_s* stats = nullptr;
  if (juice != nullptr && juice->statsUnit != nullptr) {
    stats = juice->statsUnit->common;
  }
  if (stats == nullptr) {
    return 0;
  }
  return stats::statsCommonGetUsesGatePaths(stats) != 0 ? 1u : 0u;
}

}  // namespace

// supportAvatarPathObjectInputInitNodeQueryDefault(avatar, query): the query cleared (no step limit, both answers 0).
void supportAvatarPathObjectInputInitNodeQueryDefault(avatar::avatarInst_s* avatar, supportAvatarPathObjectNodeQuery_s* query) {
  static_cast<void>(avatar);
  query->answer4 = 0;
  query->answer2 = 0;
  query->maxStep = 0.0f;
}
DETIP_NATIVE(sub_82289CE8, supportAvatarPathObjectInputInitNodeQueryDefault);

// supportAvatarPathObjectInputTraverseNodeQueryDefault(query, from, graph, to, kind): kind 1 asks whether the step from
// node `from` up to node `to` is allowed (refused without a limit, else when it rises no more than the limit); kinds 2
// and 4 return the query's answers; any other kind is allowed.
uint32_t supportAvatarPathObjectInputTraverseNodeQueryDefault(const supportAvatarPathObjectNodeQuery_s* query, int32_t from, const astar::aStarData_s* graph, int32_t to, int32_t kind) {
  if (kind == 1) {
    const float maxStep = query->maxStep;
    if (!(maxStep > 0.0f)) {
      return 0;
    }
    const float toHeight = GraphNode(graph, to)->position.y;
    const float fromHeight = GraphNode(graph, from)->position.y;
    if (toHeight - fromHeight > maxStep) {
      return 0;
    }
    return 1;
  }
  if (kind == 2) {
    return query->answer2;
  }
  if (kind == 4) {
    return query->answer4;
  }
  return 1;
}
DETIP_NATIVE(sub_82289D08, supportAvatarPathObjectInputTraverseNodeQueryDefault);

// supportAvatarPathObjectInputGenerateWalkToPointXZ(avatar, pad, dest, share, speed, tolerance, failed): a walk to dest
// generated unless the avatar is already there in x and z, or nearer to it than `share` of what is left of its facing
// (1 less 0.9 of how much it faces dest). Returns 2 without an A* graph, 0 for no walk, else the walk's result. *failed
// is cleared first. (The original also takes the node query initialiser and seven words it never reads.)
uint32_t supportAvatarPathObjectInputGenerateWalkToPointXZ(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, float share, float speed, float tolerance, uint32_t* failed) {
  const scene::sceneAStar_s* aStar = app::appSceneGetAStar(avatar->scene);
  if (aStar->data == nullptr) {
    return kWalkBlocked;
  }
  scene::scenePathObject_s* pathObject = PathObjectOf(avatar);
  if (pathObject == nullptr) {
    return kWalkBlocked;
  }
  *failed = 0;
  ml::mlVec offset{};
  ml::mlVec facing{};
  avatar::avatarPosGet(avatar, &offset);
  avatar::avatarRotGetDirectionVector(avatar, &facing);
  const float dx = dest->x - offset.x;
  const float dz = dest->z - offset.z;
  offset = {dx, 0.0f, dz};
  if (ml::mlVecIsNearlyEqual(&offset, &kZeroVector, kAtPointTolerance)) {
    return kWalkNone;
  }
  const float zz = dz * dz;
  const float xx = dx * dx;
  const float distance = std::sqrt(xx + zz);
  const float inverse = ml::mlFastInvSqrt(xx + zz);
  const float alongY = facing.y * (inverse * 0.0f);
  const float alongYZ = alongY + facing.z * (dz * inverse);
  const float facingShare = std::max(0.0f, alongYZ + inverse * dx * facing.x);
  const float limit = (1.0f - facingShare * kFacingShare) * share;
  if (!(distance > limit)) {
    return kWalkNone;
  }
  const astar::aStarData_s* graph = aStar->data;
  return meGenerateWalk(avatar, pad, dest, pathObject, graph, speed, tolerance, 0, failed, 0);
}
DETIP_NATIVE(sub_822897D0, supportAvatarPathObjectInputGenerateWalkToPointXZ);

// supportAvatarPathObjectInputGenerateWalkToPointUsingTurningCircleXZ(avatar, pad, dest, tight, least, radius, speed,
// tolerance, avoidBlocked, failed, direct): a walk to dest generated unless the turning circle it needs (for the
// avatar's turning radius, which supportAvatarGetMoveTurnRadius may widen) is below `least`; below `tight` the walk's
// tolerance becomes 0.15. Returns 2 without an A* graph, 0 for no walk, else the walk's result. *failed is cleared
// first. (The original also takes four words it never reads.)
uint32_t supportAvatarPathObjectInputGenerateWalkToPointUsingTurningCircleXZ(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, float tight, float least, float radius, float speed, float tolerance, uint32_t avoidBlocked, uint32_t* failed, uint32_t direct) {
  const scene::sceneAStar_s* aStar = app::appSceneGetAStar(avatar->scene);
  if (aStar->data == nullptr) {
    return kWalkBlocked;
  }
  scene::scenePathObject_s* pathObject = PathObjectOf(avatar);
  if (pathObject == nullptr) {
    return kWalkBlocked;
  }
  const astar::aStarData_s* graph = aStar->data;
  *failed = 0;
  supportAvatarGetMoveTurnRadius(avatar, &radius);
  ml::mlVec position{};
  avatar::avatarPosGet(avatar, &position);
  const float circle = supportActorMoveCalculateRequiredTurningCircle(avatar, dest, radius, 1);
  if (circle < least) {
    return kWalkNone;
  }
  if (circle < tight) {
    tolerance = kTightTurnTolerance;
  }
  return meGenerateWalk(avatar, pad, dest, pathObject, graph, speed, tolerance, avoidBlocked, failed, direct);
}
DETIP_NATIVE(sub_82289960, supportAvatarPathObjectInputGenerateWalkToPointUsingTurningCircleXZ);

// meCalculateMovementDirection(avatar, pathObject, graph, dest, targetNode, out, nodeOut): the direction to dest into
// out, as long as the straight line or the path (whichever is longer): the path through the A* graph kept while it is
// still clear and was not patched, else searched again (a gate of state 7 or 8 taken, and the avatar told when no path
// came of it). *nodeOut is cleared. Returns 1 with a direction, else 0. (The original also takes the node query
// initialiser and a 0, which it never reads; the node query it hands the search is its own default.)
uint32_t meCalculateMovementDirection(avatar::avatarInst_s* avatar, scene::scenePathObject_s* pathObject, const astar::aStarData_s* graph, const ml::mlVec* dest, int32_t targetNode, ml::mlVec* out, int32_t* nodeOut) {
  int32_t node = 0;
  ml::mlVec position{};
  supportAvatarPathObjectNodeQuery_s nodeQuery{};
  *nodeOut = 0;
  astar::aStarInst_s* aStar = pathObject->aStarInstance;
  pathObject->flags |= kPathObjectFlagWalking;
  avatar::avatarPosGet(avatar, &position);
  if (!astar::aStarDataPPGetClosestNodeToPosition(graph, &position, &node)) {
    return 0;
  }
  const int32_t startNode = node;
  uint32_t tookHotspot = 0;
  uint32_t searchAgain = 1;
  if (startNode != targetNode && graph->type != kGraphKindNoPatching) {
    const uint32_t special = AllowsSpecialPaths(avatar);
    actor::actorMindInst_s* mind = avatar_support::ActorPartOf(avatar)->mind.get();
    const uint32_t notPatched = astar::aStarPathTryPatchUp(aStar, startNode, targetNode, special) == 0 ? 1u : 0u;
    if (special != 0) {
      tookHotspot = TakeHotspot(mind);
    }
    searchAgain = tookHotspot | notPatched;
  }
  ds::dsList_s* path = aStar->path;
  nodeQuery.avatar = avatar;
  nodeQuery.answer4 = 0;
  nodeQuery.answer2 = 0;
  nodeQuery.traverse = &supportAvatarPathObjectInputTraverseNodeQueryDefault;
  nodeQuery.maxStep = 0.0f;
  scene::scenePathObjectAStarUnregister(pathObject);
  ds::dsList_s* walkPath = nullptr;
  if (path != nullptr && searchAgain == 0 && aStar->path != nullptr && astar::aStarPathIsStillClear(aStar->path, aStar)) {
    // The path is still clear: its ends moved to where the avatar and dest are.
    scene::scenePathObjectAStarRegister(pathObject);
    walkPath = aStar->path;
    auto* first = reinterpret_cast<astar::aStarPathUnit_s*>(walkPath->base.get());
    first->position.x = position.x;
    first->position.z = position.z;
    auto* last = reinterpret_cast<astar::aStarPathUnit_s*>(walkPath->top.get()) - 1;
    last->position.x = dest->x;
    last->position.z = dest->z;
  } else {
    ForEachAvoided(pathObject, &scene::scenePathObjectClearExtraCostZone);
    astar::aStarInstReset(aStar);
    aStar->currentNode = startNode;
    aStar->destinationNode = targetNode;
    aStar->status = kAStarStateStart;
    astar::aStarInstCalculatePath(aStar, &nodeQuery, pathObject->surfacesAffectedBy, &position, dest, avatar->_timer.secs, pathObject->pathingRadius);
    scene::scenePathObjectAStarRegister(pathObject);
    scene::scenePathObjectSetExtraCostZone(pathObject);
    if (aStar->status != kAStarStateDone || aStar->valid == 0) {
      if (tookHotspot != 0) {
        avatar_support::MsgStorage_s storage;
        auto* msg = reinterpret_cast<obj::objMsg_s*>(storage.bytes);
        obj::objMsgInit(msg, kMsgHotspotTaken);
        avatar->objectInstance.func->message(&avatar->objectInstance, msg);
      }
      return 0;
    }
    walkPath = astar::aStarInstGeneratePath(aStar, &position, dest);
  }
  if (walkPath == nullptr) {
    return 0;
  }
  const float straight = Distance(position, *dest);
  const float pathLength = astar::aStarPathGetLength(walkPath);
  const int32_t tag = avatar->_pinata.tag;
  float lookahead = kLookahead;
  if (tag == kTagRacerA || tag == kTagRacerB) {
    lookahead = kLookaheadRacer;
  }
  if (avatar->_pathObject.deflected != 0) {
    lookahead = 0.0f;
  }
  astar::meGetDirection(walkPath, out, &position, lookahead);
  const float length = std::max(pathLength, straight);
  ml::mlVecMeSetLength(out, length);
  return 1;
}
DETIP_NATIVE(sub_82289D80, meCalculateMovementDirection);

// meGenerateWalk(avatar, pad, dest, pathObject, graph, speed, tolerance, avoidBlocked, failed, direct): the next step of
// a walk to dest put on the pad's main stick: straight at dest when `direct`, else along the path
// meCalculateMovementDirection finds (*failed set when there is none). Above a speed of 2.5 the step's length eases
// from the tolerance (at most 0.15) up to the tolerance over the last 2.5 units. Returns 2 when `avoidBlocked` and
// dest's node is blocked, else 1. (The original also takes the node query initialiser and two words it never reads.)
uint32_t meGenerateWalk(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, scene::scenePathObject_s* pathObject, const astar::aStarData_s* graph, float speed, float tolerance, uint32_t avoidBlocked, uint32_t* failed, uint32_t direct) {
  int32_t node = 0;
  ml::mlVec step{};
  float x = 0.0f;
  float z = 0.0f;
  if (direct != 0) {
    avatar::avatarPosGet(avatar, &step);
    x = dest->x - step.x;
    z = dest->z - step.z;
    step.x = x;
    step.z = z;
  } else {
    if (!astar::aStarDataPPGetClosestNodeToPosition(graph, dest, &node)) {
      *failed = 1;
      return kWalkDone;
    }
    const int32_t targetNode = node;
    if (avoidBlocked != 0) {
      scene::scenePathObjectAStarUnregister(pathObject);
      const uint32_t blocked = (GraphNode(graph, targetNode)->flags & kNodeFlagsBlocked) != 0 ? 1u : 0u;
      scene::scenePathObjectAStarRegister(pathObject);
      if (blocked != 0) {
        return kWalkBlocked;
      }
    }
    scene::scenePathObjectSetAvoidableHotspots(pathObject);
    ForEachAvoided(pathObject, &scene::scenePathObjectClearExtraCostZone);
    step = {};
    const uint32_t found = meCalculateMovementDirection(avatar, pathObject, graph, dest, targetNode, &step, &node);
    scene::scenePathObjectClearAvoidableHotspots(pathObject);
    ForEachAvoided(pathObject, &scene::scenePathObjectSetExtraCostZone);
    if (node != 0) {
      return kWalkDone;
    }
    if (found == 0) {
      *failed = 1;
      return kWalkDone;
    }
    z = step.z;
    x = step.x;
  }
  float length = tolerance;
  if (speed > kWalkSlowSpeed) {
    const float distance = std::sqrt(x * x + z * z);
    const float from = std::min(kTightTurnTolerance, tolerance);
    length = ml::mlMap(distance, kWalkSlowSpeed, speed, from, tolerance);
  }
  step.y = 0.0f;
  ml::mlVecMeSetLength(&step, length);
  float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
  sticks[0] = step.z;
  sticks[1] = step.x;
  return kWalkDone;
}
DETIP_NATIVE(sub_82289A80, meGenerateWalk);

}  // namespace detip::native::support
