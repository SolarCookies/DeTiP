// scene_astar, native: the scene's A* workspace: loading its graph, and asking it about positions (the floor height, the
// surface type, whether a position or the nodes around it are clear or solid), the searches for a free position or a
// free cylinder, and its serialiser.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/app/app_trap_areas.h"
#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_astar_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

namespace fpu = ml::fpu;

using astar::aStarData_s;
using astar::aStarDataPP_s;
using astar::aStarNodeList_s;
using astar::aStarSurfaceTable_s;
using ml::mlVec;

constexpr float kFar = std::bit_cast<float>(0x7F7FFFFFu);  // 0x82161304: FLT_MAX, no node found yet
constexpr float kHalfCell = 8.0f;                          // 0x82152408: half a node's square
constexpr float kCellSize = 16.0f;                         // 0x8200843C: a node's square
constexpr float kOutsideTolerance = 0.75f;                 // 0x8212BF74: of a node's half square, how far outside a turned box a node may lie

// The region shapes (sceneRegion_s.shape): below kShapeBox a sphere or cylinder.
constexpr uint16_t kShapeBox = 1;

// The visibility test from one node to another the cylinder search asks with.
constexpr uint32_t kVisibilityFlags = 1;

// The scenes that load a graph even when the passes switches do not ask every scene to (appSceneId_e), beside
// the trap areas (33, 34 and the mods').
constexpr int32_t kSceneIdsWithAStar[] = {1, 30, 4, 19};

// The structure type the graph is saved as (aStarDataPP_s).
constexpr uint32_t kTypeIdAStarDataPP = 13003;

// The node a list unit holds.
int32_t UnitNode(const uint8_t* unit) {
  return static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(unit) >> astar::kNodeListUnitNodeShift);
}

// The node of data closest to position, -1 for none.
int32_t ClosestNode(const aStarData_s* data, const mlVec* position) {
  int32_t node = 0;
  if (!astar::aStarDataPPGetClosestNodeToPosition(data, position, &node)) {
    return -1;
  }
  return node;
}

// *out is the position of node in data.
void CopyNodePosition(const aStarData_s* data, int32_t node, mlVec* out) {
  const mlVec& position = astar::Node(data, node)->position;
  *out = position;
}

// A grabbed list destroyed and freed.
void FreeList(aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

// A random index below count, as the original picks one: the random float times count, toward zero.
int32_t RandomIndex(int32_t count) {
  return static_cast<int32_t>(ml::RandomUnit() * static_cast<float>(count));
}

// Whether node can be seen from sourceNode on the scene's graph.
bool NodeVisible(const sceneAStarWorkspace_s* aStarWorkspace, int32_t sourceNode, int32_t node, const aStarSurfaceTable_s* surfaceTable) {
  return sceneVisibilityAStarCheckFromNodeToNode(aStarWorkspace->scene, sourceNode, node, kVisibilityFlags, surfaceTable) != 0;
}

}  // namespace

// sceneAStarLoad(aStarWorkspace, scene, isSerialising): the workspace takes the scene and builds its graph, when every
// scene does or the scene is one of those with a graph.
void sceneAStarLoad(sceneAStarWorkspace_s* aStarWorkspace, app::appScene_s* scene, [[maybe_unused]] int32_t isSerialising) {
  bool load = sceneAStarGetPreProcess()->loadForEveryScene != 0 || app::IsTrapArea(app::appSceneGetThreadId(scene));
  for (const int32_t id : kSceneIdsWithAStar) {
    if (load) {
      break;
    }
    load = app::appSceneIsThreadId(scene, id);
  }
  if (!load) {
    return;
  }
  aStarWorkspace->scene = scene;
  sceneAStarInitSetupData(scene, 0);
}
DETIP_NATIVE(sub_8225BD38, sceneAStarLoad);

// sceneAStarGetFloorY(aStarWorkspace, position, floorY): *floorY is the floor height of the node closest to position.
// 0 without a graph or a node.
int32_t sceneAStarGetFloorY(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float* floorY) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return 0;
  }
  const int32_t node = ClosestNode(data, position);
  if (node == -1) {
    return 0;
  }
  *floorY = astar::Node(aStarWorkspace->data, node)->position.y;
  return 1;
}
DETIP_NATIVE(sub_8225BDF8, sceneAStarGetFloorY);

// sceneAStarGetNodeFromPosition(aStarWorkspace, position): the node closest to position, -1 for none (IDA has it with
// the rex_ prefix).
int32_t sceneAStarGetNodeFromPosition(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return -1;
  }
  return ClosestNode(data, position);
}
DETIP_NATIVE(sub_8225BE80, sceneAStarGetNodeFromPosition);

// sceneAStarGetUnoccupiedPositionWithinRegion(aStarWorkspace, region, excludeRegion, out, freeSpaceRadius,
// surfaceTable): *out is a random usable position in region and outside excludeRegion, on the floor. A sphere or
// cylinder region asks the radius search around its centre; a box grabs the clear nodes of its bounds (of its four
// turned corners when it is turned, dropping the nodes too far outside it), picks one at random and moves up to half a
// node either way inside the bounds. 0 when there is none, or for any other shape.
int32_t sceneAStarGetUnoccupiedPositionWithinRegion(sceneAStarWorkspace_s* aStarWorkspace, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, mlVec* out, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  const uint16_t shape = sceneRegionGetShape(region);
  if (shape < kShapeBox) {
    return sceneAStarGetUnoccupiedPositionWithinRadiusSource(aStarWorkspace, nullptr, sceneRegionGetCentre(region), 0.0f, sceneRegionGetRadius(region), nullptr, nullptr, out, 0, 0, freeSpaceRadius, surfaceTable, 1, 0);
  }
  if (shape != kShapeBox) {
    return 0;
  }

  // The box's bounds about its centre.
  const bool turned = !(sceneRegionGetBoxYaw(region) == 0.0f);
  float minX;
  float minZ;
  float maxX;
  float maxZ;
  if (turned) {
    // Retail quirk: the turned box takes its half size in x for z as well.
    const float half = sceneRegionGetRadius(region);
    const float negHalf = -half;
    mlVec corners[4] = {{negHalf, 0.0f, negHalf}, {negHalf, 0.0f, half}, {half, 0.0f, negHalf}, {half, 0.0f, half}};
    for (mlVec& corner : corners) {
      ml::mlVecRotateYaw(&corner, &corner, sceneRegionGetBoxYaw(region));
    }
    minX = std::min(corners[2].x, corners[3].x);
    minZ = std::min(corners[2].z, corners[3].z);
    maxX = std::max(corners[3].x, corners[2].x);
    maxZ = std::max(corners[3].z, corners[2].z);
    minX = std::min(corners[1].x, minX);
    minZ = std::min(corners[1].z, minZ);
    maxX = std::max(maxX, corners[1].x);
    maxZ = std::max(maxZ, corners[1].z);
    minX = std::min(corners[0].x, minX);
    minZ = std::min(corners[0].z, minZ);
    maxX = std::max(maxX, corners[0].x);
    maxZ = std::max(maxZ, corners[0].z);
  } else {
    maxX = sceneRegionGetRadius(region);
    maxZ = sceneRegionGetBoxHalfZ(region);
    minX = -maxX;
    minZ = -maxZ;
  }
  const mlVec* centre = sceneRegionGetCentre(region);
  const float lowX = centre->x + minX;
  const float lowZ = centre->z + minZ;
  const float highX = centre->x + maxX;
  const float highZ = centre->z + maxZ;
  const mlVec low = {lowX, centre->y, lowZ};
  const mlVec high = {highX, centre->y, highZ};
  aStarNodeList_s* list = sceneAStarListGrabUnoccupiedNodesXZBox(aStarWorkspace, &low, &high, freeSpaceRadius, surfaceTable);
  if (list == nullptr) {
    return 0;
  }

  // A turned box drops the nodes more than three quarters of a half node outside it; every node in excludeRegion goes.
  if (turned || excludeRegion != nullptr) {
    float distance = 0.0f;
    uint8_t* unit = list->nodeList.base;
    uint8_t* top = list->nodeList.top;
    while (unit < top) {
      // Retail reads the node through the graph before it tests that there is one (a grabbed list means there is).
      const aStarData_s* data = aStarWorkspace->data;
      mlVec nodePosition;
      CopyNodePosition(data, UnitNode(unit), &nodePosition);
      const float nodeRadius = data != nullptr ? kHalfCell : 0.0f;
      bool drop = false;
      if (turned && sceneRegionBoxIsInRegion(region, &nodePosition, &distance) == 0) {
        drop = distance > nodeRadius * kOutsideTolerance;
      }
      if (!drop && excludeRegion != nullptr) {
        drop = sceneRegionBoxIsInRegion(excludeRegion, &nodePosition, &distance) != 0;
      }
      if (drop) {
        ds::dsList2RemoveBlockQuick(&list->nodeList, unit);
        top -= sizeof(uint16_t);
      } else {
        unit += sizeof(uint16_t);
      }
    }
  }

  const uint8_t* first = list->nodeList.base;
  if (list->nodeList.top == first) {
    FreeList(list);
    return 0;
  }
  const int32_t index = RandomIndex(list->nodeList.listSize);
  CopyNodePosition(list->data, UnitNode(first + static_cast<uint32_t>(index) * sizeof(uint16_t)), out);
  FreeList(list);

  // Up to half a node either way, then back inside the bounds by whole units.
  const float jitterX = ml::RandomUnit();
  out->x = jitterX * kCellSize + out->x - kHalfCell;
  const float jitterZ = ml::RandomUnit();
  const float z = jitterZ * kCellSize + out->z - kHalfCell;
  out->z = z;
  int32_t x = fpu::ConvertToInt32TowardZero(out->x);
  const int32_t lowXUnits = fpu::ConvertToInt32TowardZero(lowX);
  const int32_t highXUnits = fpu::ConvertToInt32TowardZero(highX);
  if (x < lowXUnits) {
    x = lowXUnits;
  } else if (x > highXUnits) {
    x = highXUnits;
  }
  int32_t zUnits = fpu::ConvertToInt32TowardZero(z);
  const int32_t lowZUnits = fpu::ConvertToInt32TowardZero(lowZ);
  const int32_t highZUnits = fpu::ConvertToInt32TowardZero(highZ);
  out->x = static_cast<float>(x);
  if (zUnits < lowZUnits) {
    zUnits = lowZUnits;
  } else if (zUnits > highZUnits) {
    zUnits = highZUnits;
  }
  out->z = static_cast<float>(zUnits);
  return meGetFloorPosition(aStarWorkspace, out);
}
DETIP_NATIVE(sub_8225BED8, sceneAStarGetUnoccupiedPositionWithinRegion);

// sceneAStarGetUnoccupiedCylinderWithinRadiusSource(aStarWorkspace, position, source, radiusMin, radiusMax,
// cylinderRadius, region, ownRegion, out, flags, tag, freeSpaceRadius, surfaceTable, preferNearest, needVisibility):
// *out is the centre of a free cylinder of cylinderRadius whose whole lies between the radii of source.
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, const mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility) {
  if (position == nullptr) {
    position = source;
  }
  if (radiusMin > 0.0f) {
    radiusMin += cylinderRadius;
  }
  aStarNodeList_s* list = sceneAStarListGrabUnoccupiedNodes(aStarWorkspace, nullptr, position, source, radiusMin, radiusMax - cylinderRadius, region, ownRegion, flags, tag, freeSpaceRadius, surfaceTable);
  if (list == nullptr) {
    return 0;
  }
  return sceneAStarGetUnoccupiedCylinderFromNodeList(aStarWorkspace, position, source, cylinderRadius, list, region, ownRegion, out, flags, tag, freeSpaceRadius, surfaceTable, preferNearest, needVisibility);
}
DETIP_NATIVE(sub_8225C6E8, sceneAStarGetUnoccupiedCylinderWithinRadiusSource);

// sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(aStarWorkspace, position, min, max, cylinderRadius, region,
// ownRegion, out, flags, tag, freeSpaceRadius, surfaceTable): *out is the centre of a free cylinder of cylinderRadius
// on a clear node of the box. Retail ignores ownRegion, flags and tag and searches with the exclusion regions on.
int32_t sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, const mlVec* min, const mlVec* max, float cylinderRadius, const sceneRegion_s* region, [[maybe_unused]] const sceneRegion_s* ownRegion, mlVec* out, [[maybe_unused]] uint32_t flags, [[maybe_unused]] uint32_t tag, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  aStarNodeList_s* list = sceneAStarListGrabUnoccupiedNodesXZBoxEx(aStarWorkspace, nullptr, position, min, max, region, nullptr, kSceneAStarGrabExcludeRegions, 0, freeSpaceRadius, surfaceTable);
  if (list == nullptr) {
    return 0;
  }
  return sceneAStarGetUnoccupiedCylinderFromNodeList(aStarWorkspace, position, position, cylinderRadius, list, region, nullptr, out, kSceneAStarGrabExcludeRegions, 0, freeSpaceRadius, surfaceTable, 0, 0);
}
DETIP_NATIVE(sub_8225C7E0, sceneAStarGetUnoccupiedCylinderWithinXZBoxSource);

// sceneAStarGetUnoccupiedCylinderFromNodeList(aStarWorkspace, position, source, cylinderRadius, nodeList, region,
// ownRegion, out, flags, tag, freeSpaceRadius, surfaceTable, preferNearest, needVisibility): of the nodes of nodeList,
// those whose whole cylinder of cylinderRadius is unoccupied are candidates; *out is the nearest to position (with
// preferNearest), else a random one (seen from source's node, with needVisibility). nodeList is destroyed. 1 when
// one was found.
int32_t sceneAStarGetUnoccupiedCylinderFromNodeList(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, const mlVec* source, float cylinderRadius, aStarNodeList_s* nodeList, const sceneRegion_s* region, const sceneRegion_s* ownRegion, mlVec* out, uint32_t flags, uint32_t tag, [[maybe_unused]] float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility) {
  aStarData_s* data = aStarWorkspace->data;
  int32_t found = 0;
  int32_t nearest = -1;
  float nearestDistance = kFar;

  // Retail quirk: the closest node's result is not checked; off the grid the search starts from the clamped cell the
  // lookup leaves.
  int32_t sourceNode = 0;
  astar::aStarDataPPGetClosestNodeToPosition(data, source, &sourceNode);
  mlVec sourcePosition;
  CopyNodePosition(data, sourceNode, &sourcePosition);

  // How many nodes a whole cylinder covers, counted around the source's node.
  aStarNodeList_s* cylinder = sceneAStarListGrabNodes(aStarWorkspace, &sourcePosition, 0.0f, cylinderRadius);
  const int32_t cylinderNodes = cylinder->nodeList.listSize;
  const uint32_t grabFlags = flags | kSceneAStarGrabUnoccupiedOnly;
  aStarNodeList_s* candidates = astar::aStarNodeListAlloc(data);
  Ptr<aStarNodeList_s> scratch = astar::aStarNodeListAlloc(data);

  const uint8_t* top = nodeList->nodeList.top;
  for (const uint8_t* unit = nodeList->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    const int32_t node = UnitNode(unit);
    mlVec nodePosition;
    CopyNodePosition(data, node, &nodePosition);
    aStarNodeList_s* grabbed = sceneAStarListGrabUnoccupiedNodes(aStarWorkspace, &scratch, position, &nodePosition, 0.0f, cylinderRadius, region, ownRegion, grabFlags, tag, 0.0f, surfaceTable);
    scratch = grabbed;
    if (static_cast<int32_t>(grabbed->nodeList.listSize) == cylinderNodes) {
      // The inlined dsList2Insert: the unit joins the candidates, partial bit and all.
      const uint32_t partial = *reinterpret_cast<const uint16_t*>(unit) & 1u;
      uint16_t* block = static_cast<uint16_t*>(ds::dsList2Insert(&candidates->nodeList));
      *block = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) | partial);
      const float distance = DistanceSq(nodePosition, *position);
      if (distance < nearestDistance && (needVisibility == 0 || NodeVisible(aStarWorkspace, sourceNode, node, surfaceTable))) {
        nearest = node;
        nearestDistance = distance;
      }
    }
    aStarNodeList_s* emptied = scratch;
    emptied->nodeList.listSize = 0;
    emptied->nodeList.top = emptied->nodeList.base;
  }

  const int32_t count = candidates->nodeList.listSize;
  if (count > 0) {
    int32_t chosen = -1;
    bool picked = true;
    if (preferNearest != 0 && nearest != -1) {
      chosen = nearest;
    } else if (needVisibility != 0) {
      // Random candidates until one is seen from the source's node; none when they run out.
      picked = false;
      while (candidates->nodeList.top != candidates->nodeList.base) {
        const int32_t index = RandomIndex(candidates->nodeList.listSize);
        uint8_t* block = candidates->nodeList.base + static_cast<uint32_t>(index) * candidates->nodeList.blockSize;
        const int32_t node = UnitNode(block);
        if (NodeVisible(aStarWorkspace, sourceNode, node, surfaceTable)) {
          chosen = node;
          picked = true;
          break;
        }
        ds::dsList2RemoveBlockQuick(&candidates->nodeList, block);
      }
    } else {
      const int32_t index = RandomIndex(count);
      chosen = UnitNode(candidates->nodeList.base + static_cast<uint32_t>(index) * candidates->nodeList.blockSize);
    }
    if (picked && chosen != -1) {
      found = 1;
      CopyNodePosition(data, chosen, out);
    }
  }

  FreeList(nodeList);
  FreeList(candidates);
  FreeList(cylinder);
  if (scratch != nullptr) {
    FreeList(scratch);
  }
  return found;
}
DETIP_NATIVE(sub_8225C8A8, sceneAStarGetUnoccupiedCylinderFromNodeList);

// sceneAStarGetUnoccupiedPositionWithinXZBoxSource(aStarWorkspace, position, min, max, region, ownRegion, out, flags,
// tag, freeSpaceRadius, surfaceTable): *out is a random usable node of the box, on the floor; cheap nodes first, then
// any unless the flags ask for cheap ones only. Retail ignores position, ownRegion and tag. 0 when there is none.
int32_t sceneAStarGetUnoccupiedPositionWithinXZBoxSource(sceneAStarWorkspace_s* aStarWorkspace, [[maybe_unused]] const mlVec* position, const mlVec* min, const mlVec* max, const sceneRegion_s* region, [[maybe_unused]] const sceneRegion_s* ownRegion, mlVec* out, uint32_t flags, [[maybe_unused]] uint32_t tag, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  aStarNodeList_s* list = sceneAStarListGrabUnoccupiedNodesXZBoxEx(aStarWorkspace, nullptr, nullptr, min, max, region, nullptr, flags | kSceneAStarGrabCheapOnly, 0, freeSpaceRadius, surfaceTable);
  if (list == nullptr) {
    if ((flags & kSceneAStarGrabCheapOnly) != 0) {
      return 0;
    }
    list = sceneAStarListGrabUnoccupiedNodesXZBoxEx(aStarWorkspace, nullptr, nullptr, min, max, region, nullptr, flags, 0, freeSpaceRadius, surfaceTable);
    if (list == nullptr) {
      return 0;
    }
  }
  const uint8_t* first = list->nodeList.base;
  const int32_t index = RandomIndex(list->nodeList.listSize);
  CopyNodePosition(list->data, UnitNode(first + static_cast<uint32_t>(index) * sizeof(uint16_t)), out);
  FreeList(list);
  return meGetFloorPosition(aStarWorkspace, out);
}
DETIP_NATIVE(sub_8225CD10, sceneAStarGetUnoccupiedPositionWithinXZBoxSource);

// sceneAStarGetSurfaceTypeAtPosition(aStarWorkspace, position): the surface type of the node closest to position, 0
// for none.
uint8_t sceneAStarGetSurfaceTypeAtPosition(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return 0;
  }
  const int32_t node = ClosestNode(data, position);
  if (node == -1) {
    return 0;
  }
  return astar::SurfaceOf(astar::Node(data, node));
}
DETIP_NATIVE(sub_8225CEB0, sceneAStarGetSurfaceTypeAtPosition);

// sceneAStarIsPositionClear(aStarWorkspace, position, surfaceTable): whether the node closest to position is clear;
// a position without a graph or node counts as clear.
int32_t sceneAStarIsPositionClear(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, const aStarSurfaceTable_s* surfaceTable) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return 1;
  }
  const int32_t node = ClosestNode(data, position);
  if (node == -1) {
    return 1;
  }
  return astar::aStarDataIsNodeClear(data, node, surfaceTable) ? 1 : 0;
}
DETIP_NATIVE(sub_8225CF40, sceneAStarIsPositionClear);

// sceneAStarIsPositionRadiusAllClear(aStarWorkspace, position, radius, surfaceTable): whether every node within radius
// of position is clear (it stops asking at the first that is not); 1 without nodes.
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float radius, const aStarSurfaceTable_s* surfaceTable) {
  int32_t allClear = 1;
  aStarNodeList_s* list = sceneAStarListGrabNodes(aStarWorkspace, position, 0.0f, radius);
  if (list == nullptr) {
    return allClear;
  }
  const int32_t count = list->nodeList.listSize;
  const uint8_t* unit = list->nodeList.base;
  for (int32_t i = 0; i < count && allClear != 0; ++i, unit += sizeof(uint16_t)) {
    if (!astar::aStarDataIsNodeClear(list->data, UnitNode(unit), surfaceTable)) {
      allClear = 0;
    }
  }
  FreeList(list);
  return allClear;
}
DETIP_NATIVE(sub_8225CFB0, sceneAStarIsPositionRadiusAllClear);

// sceneAStarIsPositionNoneSolid(aStarWorkspace, position, surfaceTable): whether the node closest to position is not
// solid; a position without a graph or node counts as not solid.
int32_t sceneAStarIsPositionNoneSolid(const sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, const aStarSurfaceTable_s* surfaceTable) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return 1;
  }
  const int32_t node = ClosestNode(data, position);
  if (node == -1) {
    return 1;
  }
  return astar::aStarDataIsSolid(data, node, surfaceTable) ? 0 : 1;
}
DETIP_NATIVE(sub_8225D058, sceneAStarIsPositionNoneSolid);

// sceneAStarIsPositionRadiusNoneSolid(aStarWorkspace, position, radius, surfaceTable): whether no node of the first
// layer within radius of position is solid (it stops asking at the first that is); 1 without nodes.
int32_t sceneAStarIsPositionRadiusNoneSolid(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float radius, const aStarSurfaceTable_s* surfaceTable) {
  int32_t noneSolid = 1;
  aStarNodeList_s* list = sceneAStarListGrabNodes(aStarWorkspace, position, 0.0f, radius);
  if (list == nullptr) {
    return noneSolid;
  }
  const uint8_t* top = list->nodeList.top;
  const aStarDataPP_s* graph = reinterpret_cast<const aStarDataPP_s*>(aStarWorkspace->data.get());
  for (const uint8_t* unit = list->nodeList.base; unit < top && noneSolid != 0; unit += sizeof(uint16_t)) {
    const int32_t node = UnitNode(unit);
    if (node < graph->numberOfNodesBase && astar::aStarDataIsSolid(list->data, node, surfaceTable)) {
      noneSolid = 0;
    }
  }
  FreeList(list);
  return noneSolid;
}
DETIP_NATIVE(sub_8225D0D0, sceneAStarIsPositionRadiusNoneSolid);

// sceneAStarListGetNearestNodePos(aStarWorkspace, list, position, out): *out is the position of the list's node
// nearest to position. 0 for an empty list.
int32_t sceneAStarListGetNearestNodePos([[maybe_unused]] const sceneAStarWorkspace_s* aStarWorkspace, const aStarNodeList_s* list, const mlVec* position, mlVec* out) {
  const int32_t count = list->nodeList.listSize;
  const aStarData_s* data = list->data;
  float nearestDistance = kFar;
  const uint8_t* nearest = nullptr;
  const uint8_t* unit = list->nodeList.base;
  for (int32_t i = 0; i < count; ++i, unit += sizeof(uint16_t)) {
    const mlVec& nodePosition = astar::Node(data, UnitNode(unit))->position;
    const float distance = DistanceSq(nodePosition, *position);
    if (distance < nearestDistance) {
      nearestDistance = distance;
      nearest = unit;
    }
  }
  if (nearest == nullptr) {
    return 0;
  }
  CopyNodePosition(data, UnitNode(nearest), out);
  return 1;
}
DETIP_NATIVE(sub_8225D180, sceneAStarListGetNearestNodePos);

// sceneAStarListGetNearestClearNodePos(aStarWorkspace, list, position, out, surfaceTable): *out is the position of the
// list's node nearest to position that is not solid, not occupied and (with a surface table) on a surface the table
// lets through. 0 when there is none.
int32_t sceneAStarListGetNearestClearNodePos([[maybe_unused]] const sceneAStarWorkspace_s* aStarWorkspace, const aStarNodeList_s* list, const mlVec* position, mlVec* out, const aStarSurfaceTable_s* surfaceTable) {
  const int32_t count = list->nodeList.listSize;
  const aStarData_s* data = list->data;
  float nearestDistance = kFar;
  const uint8_t* nearest = nullptr;
  const uint8_t* unit = list->nodeList.base;
  for (int32_t i = 0; i < count; ++i, unit += sizeof(uint16_t)) {
    const astar::aStarNodeData_s* entry = astar::Node(data, UnitNode(unit));
    const uint32_t flags = entry->flags;
    if (astar::GetBits(flags, astar::kNodeSolidCountShift, 4) != 0) {
      continue;  // solid
    }
    if (surfaceTable != nullptr && surfaceTable->costs[astar::SurfaceOf(entry)] == 0.0f) {
      continue;  // a surface the table does not let through
    }
    if (astar::GetBits(flags, astar::kNodeOccupancyCountShift, 5) != 0) {
      continue;  // occupied
    }
    const float distance = DistanceSq(entry->position, *position);
    if (distance < nearestDistance) {
      nearestDistance = distance;
      nearest = unit;
    }
  }
  if (nearest == nullptr) {
    return 0;
  }
  CopyNodePosition(data, UnitNode(nearest), out);
  return 1;
}
DETIP_NATIVE(sub_8225D3B8, sceneAStarListGetNearestClearNodePos);

// meGetFloorPosition(aStarWorkspace, position): position's height set to the floor of its closest node. 0 without a
// graph or node.
int32_t meGetFloorPosition(const sceneAStarWorkspace_s* aStarWorkspace, mlVec* position) {
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return 0;
  }
  const int32_t node = ClosestNode(data, position);
  if (node == -1) {
    return 0;
  }
  position->y = astar::Node(data, node)->position.y;
  return 1;
}
DETIP_NATIVE(sub_8225D4F8, meGetFloorPosition);

// sceneAStarWorkspace_Serialise(stream, toBeSerialised): the graph (cleared when a read fails), the node states'
// address and the door states. A read into a workspace without node states fails at once.
int32_t sceneAStarWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneAStarWorkspace_s* toBeSerialised) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneAStarWorkspace_s));
  if (stream->streamType == serialise::kStreamRead && toBeSerialised->nodes == nullptr) {
    return 0;
  }
  aStarDataPP_s* data = reinterpret_cast<aStarDataPP_s*>(toBeSerialised->data.get());
  bool serialised = false;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, data, "data", kTypeIdAStarDataPP, 1) != 0) {
    astar::aStarDataPP_Serialise(stream, data);
    serialised = serialise::serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!serialised) {
    if (stream->streamType == serialise::kStreamRead && data != nullptr) {
      gl::glMemClear1(data, 0, sizeof(aStarDataPP_s));
    }
    stream->success = 0;
  }
  serialise::serialiseStreamRW_AddressX(stream, toBeSerialised->nodes.get(), "aStarNodes");
  stream->isSerialisingLoop = 1;
  for (uint8_t& door : toBeSerialised->doorStatus) {
    serialise::RWByte(stream, &door, "doorStatus");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_8225D578, sceneAStarWorkspace_Serialise);

}  // namespace detip::native::scene
