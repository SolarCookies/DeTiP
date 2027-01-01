// scene_astar_list, native: lists of A* nodes the scene gathers around a point, in a box or along a line, and the node
// occupancy, solidity and cost those lists register while an object stands on them.

#include <cstdint>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_astar_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "lib/intersect/intersect.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

using astar::aStarData_s;
using astar::aStarNodeData_s;
using astar::aStarNodeList_s;
using astar::aStarSurfaceTable_s;
using ml::mlVec;

constexpr float kListCost = 5.0f;  // 0x820E6E90, the cost a kSceneAStarListCost list adds to its nodes
constexpr float kHalfCell = 8.0f;  // 0x82152408: half a node's square, the box a volume list update tests a node by

// A node list unit: the node index above a bit that marks a partial occupancy.
constexpr uint32_t kUnitPartial = 0x1;

// The counts of a node's flags the list code changes (their widths; astar_types.h has their shifts), the occupancy
// count's bits, and the dead end bit.
constexpr uint32_t kSolidCountBits = 4;
constexpr uint32_t kPartialOccupancyCountBits = 4;
constexpr uint32_t kOccupancyCountBits = 5;
constexpr uint32_t kOccupancyMask = 0xF800;
constexpr uint32_t kDeadEnd = 1u << astar::kNodeDeadEndShift;

// The flags2 bit a volume list update marks the nodes it found inside a volume with.
constexpr uint8_t kNodeScratch = 1u << astar::kNodeScratchShift;

// The region type the exclusion test asks the scene's regions for.
constexpr uint32_t kRegionTypeExclusion = 4;

// The flags the grabs pass the scene's visibility tests (sceneVisibilityStaticWorkspace_s, filled by the pinata game).
constexpr uint32_t kVisibilityFlags = 1;

// The volume record type and id the volume list update asks dbFindChunk for: any of each. The beta passed them in.
constexpr uint8_t kVolumeChunkType = 0;
constexpr uint16_t kVolumeChunkId = 0xFFFF;

// sceneAStarListGrab_s (name proposed): what the grab callbacks read, 0x28 bytes on the caller's stack in the original.
// It only lives for the call that passes it, so it holds plain pointers.
struct sceneAStarListGrab_s {
  app::appScene_s* scene;                   // +0x00 the workspace's scene
  const mlVec* position;                    // +0x04 what the visibility test measures from
  const sceneRegion_s* region;              // +0x08 the nodes must lie in it, or null
  const sceneRegion_s* ownRegion;           // +0x0C the exclusion test lets it through
  uint32_t flags;                           // +0x10 kSceneAStarGrab... bits
  uint32_t tag;                             // +0x14 objTag_e the exclusion test asks for
  Ptr<aStarNodeList_s>* nodeList;           // +0x18 where the grabbed nodes go
  float freeSpaceRadius;                    // +0x1C
  const aStarSurfaceTable_s* surfaceTable;  // +0x20
  uint32_t surfaceTypeMask;                 // +0x24
};

// sceneAStarListVolumes_s (name proposed): what the volume list occupancy callback reads, 0x24 bytes on the caller's
// stack in the original.
struct sceneAStarListVolumes_s {
  const ml::mlMtx44* basis;                // +0x00 the avatar's matrix
  const model::modelInst_s* volumeMasks;   // +0x04 the avatar's drawn model, which has a surface mask per volume id
  const anim::animPose_s* pose;            // +0x08
  const db::dbModelVolume_s* firstUnit;    // +0x0C the first volume, null for none
  uint32_t surfaceMask;                    // +0x10 the surfaces the volumes need
  uint8_t chunkType;                       // +0x14 what dbFindChunk looks for
  uint16_t chunkId;                        // +0x16
  uint32_t unknown_18;                     // +0x18 0
  int32_t representation;                  // +0x1C
  Ptr<aStarNodeList_s>* nodeList;          // +0x20
};

// sceneAStarListCylinder_s (name proposed): what the cylinder occupancy callback reads, 0x1C bytes on the caller's
// stack in the original.
struct sceneAStarListCylinder_s {
  uint32_t markAllAsOccupied;      // +0x00
  int32_t closestNode;             // +0x04 -1 for none
  const mlVec* position;           // +0x08
  float radiusSquared;             // +0x0C
  int32_t representation;          // +0x10
  uint32_t unknown_14;             // +0x14
  Ptr<aStarNodeList_s>* nodeList;  // +0x18
};

// The grab record of a grab from the workspace into list, with the fields the callbacks need cleared.
sceneAStarListGrab_s StartGrab(const sceneAStarWorkspace_s* aStarWorkspace, Ptr<aStarNodeList_s>* list) {
  sceneAStarListGrab_s grab{};
  grab.scene = aStarWorkspace->scene;
  grab.region = nullptr;
  grab.ownRegion = nullptr;
  grab.flags = 0;
  grab.tag = 0;
  grab.nodeList = list;
  return grab;
}

// The list *nodeList (made on the first node) gains node as a full unit.
void AppendNode(const aStarData_s* data, Ptr<aStarNodeList_s>* nodeList, int32_t node) {
  if (*nodeList == nullptr) {
    *nodeList = astar::aStarNodeListAlloc(const_cast<aStarData_s*>(data));
  }
  uint16_t* unit = static_cast<uint16_t*>(ds::dsList2Insert(&(*nodeList)->nodeList));
  *unit = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) & 0xFFFEu);
}

// A list's units taken off the graph data, the list then left empty.
void UnregisterAndEmpty(const aStarData_s* data, aStarNodeList_s* list, int32_t representation) {
  const uint8_t* top = list->nodeList.top;
  for (const uint8_t* unit = list->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    meUnregisterListUnit(data, reinterpret_cast<const uint16_t*>(unit), representation);
  }
  list->nodeList.listSize = 0;
  list->nodeList.top = list->nodeList.base;
}

// The tests both unoccupied node grabs end with: the scene's visibility test, the exclusion regions and the grab's own
// region. Whether the node at nodePosition passes them.
bool PassesRegionTests(const mlVec* nodePosition, const sceneAStarListGrab_s* grab, uint32_t flags) {
  if ((flags & kSceneAStarGrabVisibleOnly) != 0) {
    const sceneVisibilityStaticWorkspace_s* tests = sceneVisibilityGetStaticWorkspace();
    if ((flags & kSceneAStarGrabExcludeRegions) != 0) {
      const sceneVisibilityCheckWithExclusionsFunc test = tests->checkWithExclusionsFn;
      if (test != nullptr && test(grab->scene, nodePosition, grab->position, kVisibilityFlags, grab->ownRegion, grab->surfaceTable) == 0) {
        return false;
      }
    } else {
      const sceneVisibilityCheckFunc test = tests->checkFn;
      if (test != nullptr && test(grab->scene, nodePosition, grab->position, kVisibilityFlags, grab->surfaceTable) == 0) {
        return false;
      }
    }
  }
  if ((flags & kSceneAStarGrabExcludeRegions) != 0) {
    const sceneRegion_s* region = sceneRegionGetRegionFlagsWithIgnoreOption(&grab->scene->region, nodePosition, kRegionTypeExclusion, 0, grab->tag);
    if (region != nullptr && region != grab->ownRegion) {
      return false;
    }
  }
  float distance = 0.0f;
  return grab->region == nullptr || meInRegion(grab->region, nodePosition, &distance) != 0;
}

// The free space test of the grabs: a node's free space (0 for unlimited) has to hold the grab's radius.
bool HoldsFreeSpace(const aStarNodeData_s* entry, const sceneAStarListGrab_s* grab) {
  const float freeSpace = entry->freeSpaceRadius;
  return freeSpace == 0.0f || !(grab->freeSpaceRadius > freeSpace);
}

// A count of a node's flags one up (step 1) or one down (step -1), wrapping in its bits as the original's rlwimi does.
void StepCount(uint16_t& flags, uint32_t shift, uint32_t width, int32_t step) {
  astar::SetBits(flags, shift, width, astar::GetBits(flags, shift, width) + static_cast<uint32_t>(step));
}

}  // namespace

// sceneAStarListGrabUnoccupiedNodesXZBox(aStarWorkspace, min, max, freeSpaceRadius, surfaceTable): the clear nodes in
// the box whose free space holds freeSpaceRadius. Null without a graph or without such nodes.
aStarNodeList_s* sceneAStarListGrabUnoccupiedNodesXZBox(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* min, const mlVec* max, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = nullptr;
  grab.freeSpaceRadius = freeSpaceRadius;
  grab.surfaceTable = surfaceTable;
  astar::_aStarDataPPXZBoxGrabIterator(data, min, max, meBoxIteratorCallback_GrabUnoccupiedNodes, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A358, sceneAStarListGrabUnoccupiedNodesXZBox);

// sceneAStarListGrabUnoccupiedNodes(aStarWorkspace, nodeList, position, source, radiusMin, radiusMax, region,
// ownRegion, flags, tag, freeSpaceRadius, surfaceTable): the usable nodes between the radii of source, by the grab's
// flags, added to *nodeList (a new list when nodeList is null). position (source when null) is what the scene's
// visibility test measures from. Null without a graph.
aStarNodeList_s* sceneAStarListGrabUnoccupiedNodes(sceneAStarWorkspace_s* aStarWorkspace, Ptr<aStarNodeList_s>* nodeList, const mlVec* position, const mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, uint32_t flags, uint32_t tag, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  if (position == nullptr) {
    position = source;
  }
  sceneAStarListGrab_s grab{};
  grab.scene = aStarWorkspace->scene;
  grab.position = position;
  grab.region = region;
  grab.ownRegion = ownRegion;
  grab.flags = flags;
  grab.tag = tag;
  grab.freeSpaceRadius = freeSpaceRadius;
  grab.surfaceTable = surfaceTable;
  grab.nodeList = nodeList != nullptr ? nodeList : &list;
  astar::aStarDataPPDonutGrabIterator(data, source, radiusMin, radiusMax, meDonutIteratorCallback_GrabUnoccupiedNodes, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A290, sceneAStarListGrabUnoccupiedNodes);

// sceneAStarListGrabUnoccupiedNodesXZBoxEx(aStarWorkspace, nodeList, position, min, max, region, ownRegion, flags, tag,
// freeSpaceRadius, surfaceTable): the usable nodes in the box, by the grab's flags, in a new list. Retail ignores
// nodeList, ownRegion and tag (every caller passes none) and grabs with no own region and no tag. Null without a
// graph or without such nodes.
aStarNodeList_s* sceneAStarListGrabUnoccupiedNodesXZBoxEx(sceneAStarWorkspace_s* aStarWorkspace, [[maybe_unused]] Ptr<aStarNodeList_s>* nodeList, const mlVec* position, const mlVec* min, const mlVec* max, const sceneRegion_s* region, [[maybe_unused]] const sceneRegion_s* ownRegion, uint32_t flags, [[maybe_unused]] uint32_t tag, float freeSpaceRadius, const aStarSurfaceTable_s* surfaceTable) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab{};
  grab.scene = aStarWorkspace->scene;
  grab.position = position;
  grab.region = region;
  grab.ownRegion = nullptr;
  grab.flags = flags;
  grab.tag = 0;
  grab.freeSpaceRadius = freeSpaceRadius;
  grab.surfaceTable = surfaceTable;
  grab.nodeList = &list;
  astar::_aStarDataPPXZBoxGrabIterator(data, min, max, meBoxIteratorCallback_GrabUnoccupiedNodesEx, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A3E8, sceneAStarListGrabUnoccupiedNodesXZBoxEx);

// sceneAStarListGrabNodes(aStarWorkspace, position, radiusMin, radiusMax): the nodes between the radii of position.
aStarNodeList_s* sceneAStarListGrabNodes(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float radiusMin, float radiusMax) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = position;
  grab.freeSpaceRadius = 0.0f;
  astar::aStarDataPPDonutGrabIterator(data, position, radiusMin, radiusMax, meDonutIteratorCallback_GrabNodesCost, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A470, sceneAStarListGrabNodes);

// sceneAStarListGrabNodesBox(aStarWorkspace, min, max): the nodes in the box.
aStarNodeList_s* sceneAStarListGrabNodesBox(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* min, const mlVec* max) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = nullptr;
  grab.freeSpaceRadius = 0.0f;
  astar::_aStarDataPPXZBoxGrabIterator(data, min, max, meDonutIteratorCallback_GrabNodesCost, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A500, sceneAStarListGrabNodesBox);

// sceneAStarListGrabNodesLine(aStarWorkspace, from, to): the nodes along the line, on both layers.
aStarNodeList_s* sceneAStarListGrabNodesLine(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* from, const mlVec* to) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = nullptr;
  grab.freeSpaceRadius = 0.0f;
  astar::meLineGrabBothLayersIterator(data, from, to, meDonutIteratorCallback_GrabNodesCost, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A590, sceneAStarListGrabNodesLine);

// sceneAStarListGrabNodesWithCost(aStarWorkspace, position, radius): the nodes within radius of position.
aStarNodeList_s* sceneAStarListGrabNodesWithCost(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float radius) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = position;
  grab.freeSpaceRadius = 0.0f;
  astar::aStarDataPPDonutGrabIterator(data, position, 0.0f, radius, meDonutIteratorCallback_GrabNodesCost, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A620, sceneAStarListGrabNodesWithCost);

// sceneAStarListGrabNodesWithSurfaceType(aStarWorkspace, position, radius, surfaceTypeMask): the nodes within radius of
// position whose surface type is in the mask.
aStarNodeList_s* sceneAStarListGrabNodesWithSurfaceType(sceneAStarWorkspace_s* aStarWorkspace, const mlVec* position, float radius, uint32_t surfaceTypeMask) {
  Ptr<aStarNodeList_s> list = nullptr;
  const aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return nullptr;
  }
  sceneAStarListGrab_s grab = StartGrab(aStarWorkspace, &list);
  grab.position = position;
  grab.surfaceTypeMask = surfaceTypeMask;
  grab.freeSpaceRadius = 0.0f;
  astar::aStarDataPPDonutGrabIterator(data, position, 0.0f, radius, meDonutIteratorCallback_GrabNodesSurfaceType, &grab);
  return *grab.nodeList;
}
DETIP_NATIVE(sub_8225A6B0, sceneAStarListGrabNodesWithSurfaceType);

// sceneAStarListRegister(nodeList, representation): every unit of the list registered on its graph.
void sceneAStarListRegister(aStarNodeList_s* nodeList, int32_t representation) {
  const uint8_t* top = nodeList->nodeList.top;
  for (const uint8_t* unit = nodeList->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    meRegisterListUnit(nodeList->data, reinterpret_cast<const uint16_t*>(unit), representation);
  }
}
DETIP_NATIVE(sub_8225A748, sceneAStarListRegister);

// sceneAStarListUnregister(nodeList, representation): every unit of the list taken off its graph.
void sceneAStarListUnregister(aStarNodeList_s* nodeList, int32_t representation) {
  const uint8_t* top = nodeList->nodeList.top;
  for (const uint8_t* unit = nodeList->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    meUnregisterListUnit(nodeList->data, reinterpret_cast<const uint16_t*>(unit), representation);
  }
}
DETIP_NATIVE(sub_8225A798, sceneAStarListUnregister);

// sceneAStarListUpdateFromCylinder(aStarWorkspace, nodeList, representation, position, radius, markAllAsOccupied):
// *nodeList (made when there is none, else taken off the graph and emptied) becomes the nodes within radius of
// position, registered; the nodes inside the radius, or all with markAllAsOccupied, and the node closest to position
// count in full, the rest of the cylinder's nodes partly.
void sceneAStarListUpdateFromCylinder(sceneAStarWorkspace_s* aStarWorkspace, Ptr<aStarNodeList_s>* nodeList, int32_t representation, const mlVec* position, float radius, uint32_t markAllAsOccupied) {
  aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return;
  }
  aStarNodeList_s* list = *nodeList;
  if (list == nullptr) {
    *nodeList = astar::aStarNodeListAlloc(data);
  } else {
    UnregisterAndEmpty(data, list, representation);
  }
  sceneAStarListCylinder_s cylinder{};
  cylinder.nodeList = nodeList;
  cylinder.markAllAsOccupied = markAllAsOccupied;
  cylinder.position = position;
  int32_t closest = -1;
  const aStarData_s* graph = aStarWorkspace->data;
  int32_t node = 0;
  if (graph != nullptr && astar::aStarDataPPGetClosestNodeToPosition(graph, position, &node)) {
    closest = node;
  }
  cylinder.closestNode = closest;
  cylinder.radiusSquared = radius * radius;
  cylinder.representation = representation;
  astar::aStarDataPPDonutGrabIterator(data, position, 0.0f, radius, meDonutIteratorCallback_UpdateOccupancyCylinder, &cylinder);
}
DETIP_NATIVE(sub_8225A7E8, sceneAStarListUpdateFromCylinder);

// sceneAStarListUpdateFromAvatarVolumeList(aStarWorkspace, avatar, nodeList, representation, basis, pose, centre,
// radius, firstUnit, surfaceMask): *nodeList (made when there is none, else taken off the graph and emptied) becomes
// the nodes within radius of centre, registered: in full where one of the avatar's volumes of surfaceMask touches the
// node's square, else partly. The beta's last three arguments (a chunk type, a chunk id and a flag) are fixed in
// retail at 0, 0xFFFF and 0.
void sceneAStarListUpdateFromAvatarVolumeList(sceneAStarWorkspace_s* aStarWorkspace, const avatar::avatarInst_s* avatar, Ptr<aStarNodeList_s>* nodeList, int32_t representation, const ml::mlMtx44* basis, const anim::animPose_s* pose, const mlVec* centre, float radius, const db::dbModelVolume_s* firstUnit, uint32_t surfaceMask) {
  aStarData_s* data = aStarWorkspace->data;
  if (data == nullptr) {
    return;
  }
  aStarNodeList_s* list = *nodeList;
  if (list == nullptr) {
    *nodeList = astar::aStarNodeListAlloc(data);
  } else {
    UnregisterAndEmpty(data, list, representation);
  }
  sceneAStarListVolumes_s volumes{};
  volumes.basis = basis;
  volumes.volumeMasks = avatar::avatarInstGetModel(avatar);
  volumes.pose = pose;
  volumes.firstUnit = firstUnit;
  volumes.surfaceMask = surfaceMask;
  volumes.chunkType = kVolumeChunkType;
  volumes.chunkId = kVolumeChunkId;
  volumes.unknown_18 = 0;
  volumes.representation = representation;
  volumes.nodeList = nodeList;
  astar::aStarDataPPDonutGrabIterator(data, centre, 0.0f, radius, meDonutIteratorCallback_UpdateOccupancyVolumeList, &volumes);

  // The callback marked the nodes it found inside a volume, so it would not test them twice: clear the marks.
  const aStarNodeList_s* grabbed = *nodeList;
  const uint8_t* top = grabbed->nodeList.top;
  for (const uint8_t* unit = grabbed->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    const int32_t node = static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(unit) >> astar::kNodeListUnitNodeShift);
    uint8_t& flags2 = astar::Node(data, node)->flags2;
    if ((flags2 & kNodeScratch) != 0) {
      flags2 = static_cast<uint8_t>(flags2 & ~kNodeScratch);
    }
  }
}
DETIP_NATIVE(sub_8225A8F8, sceneAStarListUpdateFromAvatarVolumeList);

// sceneAStarListRelease(nodeList, representation): *nodeList taken off its graph, destroyed and forgotten.
void sceneAStarListRelease(Ptr<aStarNodeList_s>* nodeList, int32_t representation) {
  if (*nodeList == nullptr) {
    return;
  }
  const aStarNodeList_s* list = *nodeList;
  const uint8_t* top = list->nodeList.top;
  for (const uint8_t* unit = list->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    meUnregisterListUnit((*nodeList)->data, reinterpret_cast<const uint16_t*>(unit), representation);
  }
  aStarNodeList_s* released = *nodeList;
  ds::dsList2Destruct(&released->nodeList);
  gl::glMemFree(released);
  *nodeList = nullptr;
}
DETIP_NATIVE(sub_8225AA58, sceneAStarListRelease);

// meDonutIteratorCallback_GrabUnoccupiedNodes(data, node, nodePosition, callerData): node joins the grab's list when
// it is clear (or only unoccupied, by the flags), its extra cost, dead end and free space suit the grab, and it passes
// the scene's visibility test and the region tests.
uint32_t meDonutIteratorCallback_GrabUnoccupiedNodes(const aStarData_s* data, int32_t node, const mlVec* nodePosition, void* callerData) {
  const sceneAStarListGrab_s* grab = static_cast<const sceneAStarListGrab_s*>(callerData);
  const uint32_t flags = grab->flags;
  if ((flags & kSceneAStarGrabUnoccupiedOnly) != 0) {
    if ((astar::Node(data, node)->flags & kOccupancyMask) != 0) {
      return 0;
    }
  } else if (!astar::aStarDataIsNodeClear(data, node, grab->surfaceTable)) {
    return 0;
  }
  if ((flags & kSceneAStarGrabCheapOnly) != 0 && astar::Node(data, node)->extraCostScale > 1.0f) {
    return 0;
  }
  if ((flags & kSceneAStarGrabCostlyOnly) != 0 && !(astar::Node(data, node)->extraCostScale > 1.0f)) {
    return 0;
  }
  if ((flags & kSceneAStarGrabNoDeadEnds) != 0 && (astar::Node(data, node)->flags & kDeadEnd) != 0) {
    return 0;
  }
  if (!HoldsFreeSpace(astar::Node(data, node), grab) || !PassesRegionTests(nodePosition, grab, flags)) {
    return 0;
  }
  AppendNode(data, grab->nodeList, node);
  return 0;
}
DETIP_NATIVE(sub_8225AAE0, meDonutIteratorCallback_GrabUnoccupiedNodes);

// meDonutIteratorCallback_GrabNodesCost(data, node, nodePosition, callerData): node joins the grab's list.
uint32_t meDonutIteratorCallback_GrabNodesCost(const aStarData_s* data, int32_t node, [[maybe_unused]] const mlVec* nodePosition, void* callerData) {
  const sceneAStarListGrab_s* grab = static_cast<const sceneAStarListGrab_s*>(callerData);
  AppendNode(data, grab->nodeList, node);
  return 0;
}
DETIP_NATIVE(sub_8225AD18, meDonutIteratorCallback_GrabNodesCost);

// meDonutIteratorCallback_GrabNodesSurfaceType(data, node, nodePosition, callerData): node joins the grab's list when
// its surface type is in the grab's mask (the shift takes the low six bits of the type, as slw does).
uint32_t meDonutIteratorCallback_GrabNodesSurfaceType(const aStarData_s* data, int32_t node, [[maybe_unused]] const mlVec* nodePosition, void* callerData) {
  const sceneAStarListGrab_s* grab = static_cast<const sceneAStarListGrab_s*>(callerData);
  const uint32_t surface = astar::SurfaceOf(astar::Node(data, node));
  const uint32_t shift = surface & 0x3Fu;
  const uint32_t bit = shift < 32 ? 1u << shift : 0u;
  if ((bit & grab->surfaceTypeMask) == 0) {
    return 0;
  }
  AppendNode(data, grab->nodeList, node);
  return 0;
}
DETIP_NATIVE(sub_8225AD80, meDonutIteratorCallback_GrabNodesSurfaceType);

// meDonutIteratorCallback_UpdateOccupancyCylinder(data, node, nodePosition, callerData): node joins the cylinder's
// list and is registered, in full inside the radius, with markAllAsOccupied or as the closest node, else partly.
uint32_t meDonutIteratorCallback_UpdateOccupancyCylinder(const aStarData_s* data, int32_t node, const mlVec* nodePosition, void* callerData) {
  const sceneAStarListCylinder_s* cylinder = static_cast<const sceneAStarListCylinder_s*>(callerData);
  const mlVec* centre = cylinder->position;
  uint32_t partial = 0;
  if (cylinder->markAllAsOccupied == 0) {
    const float distanceSquared = DistanceSqXZ(*nodePosition, *centre);
    if (!(distanceSquared < cylinder->radiusSquared) && node != cylinder->closestNode) {
      partial = kUnitPartial;
    }
  }
  uint16_t* unit = static_cast<uint16_t*>(ds::dsList2Insert(&(*cylinder->nodeList)->nodeList));
  *unit = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) | partial);
  meRegisterListUnit(data, unit, cylinder->representation);
  return 0;
}
DETIP_NATIVE(sub_8225AE20, meDonutIteratorCallback_UpdateOccupancyCylinder);

// meDonutIteratorCallback_UpdateOccupancyVolumeList(data, node, nodePosition, callerData): node joins the update's
// list and is registered, in full (and marked) when one of the volumes touches its square, else partly. A node
// already marked is left alone.
uint32_t meDonutIteratorCallback_UpdateOccupancyVolumeList(const aStarData_s* data, int32_t node, const mlVec* nodePosition, void* callerData) {
  const sceneAStarListVolumes_s* volumes = static_cast<const sceneAStarListVolumes_s*>(callerData);
  if ((astar::Node(data, node)->flags2 & kNodeScratch) != 0) {
    return 0;
  }
  const ml::mlMtx44* basis = volumes->basis;
  const model::modelInst_s* volumeMasks = volumes->volumeMasks;
  const anim::animPose_s* pose = volumes->pose;
  const uint32_t surfaceMask = volumes->surfaceMask;
  const uint32_t chunkType = volumes->chunkType;
  const uint32_t chunkId = volumes->chunkId;
  const mlVec boxMin = {nodePosition->x - kHalfCell, 0.0f, nodePosition->z - kHalfCell};
  const mlVec boxMax = {nodePosition->x + kHalfCell, 0.0f, nodePosition->z + kHalfCell};
  uint32_t partial = kUnitPartial;
  for (const db::dbModelVolume_s* unit = volumes->firstUnit; unit != nullptr; unit = debug::dbFindChunk(unit, surfaceMask, chunkType, chunkId)) {
    const int32_t id = static_cast<int16_t>(unit->switchId);
    if ((model::modelInstGetVolumeTypeMask(volumeMasks, id) & surfaceMask) == 0) {
      continue;
    }
    mlVec centre;
    const float volumeRadius = db::meSphereTransform(unit, basis, pose, &centre);
    centre.y = 0.0f;
    if (intersect::intrStaticSphereAABB(&centre, volumeRadius, &boxMin, &boxMax) != 0) {
      uint8_t& flags2 = astar::Node(data, node)->flags2;
      flags2 = static_cast<uint8_t>(flags2 | kNodeScratch);
      partial = 0;
      break;
    }
  }
  uint16_t* added = static_cast<uint16_t*>(ds::dsList2Insert(&(*volumes->nodeList)->nodeList));
  *added = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) | partial);
  meRegisterListUnit(data, added, volumes->representation);
  return 0;
}
DETIP_NATIVE(sub_8225AEB8, meDonutIteratorCallback_UpdateOccupancyVolumeList);

// meBoxIteratorCallback_GrabUnoccupiedNodes(data, node, nodePosition, callerData): node joins the grab's list when it
// is clear and its free space (0 for unlimited) holds the grab's radius.
uint32_t meBoxIteratorCallback_GrabUnoccupiedNodes(const aStarData_s* data, int32_t node, [[maybe_unused]] const mlVec* nodePosition, void* callerData) {
  const sceneAStarListGrab_s* grab = static_cast<const sceneAStarListGrab_s*>(callerData);
  if (!astar::aStarDataIsNodeClear(data, node, grab->surfaceTable)) {
    return 0;
  }
  const float freeSpace = astar::Node(data, node)->freeSpaceRadius;
  if (!(freeSpace == 0.0f) && grab->freeSpaceRadius > freeSpace) {
    return 0;
  }
  AppendNode(data, grab->nodeList, node);
  return 0;
}
DETIP_NATIVE(sub_8225B028, meBoxIteratorCallback_GrabUnoccupiedNodes);

// meBoxIteratorCallback_GrabUnoccupiedNodesEx(data, node, nodePosition, callerData): node joins the grab's list when
// it is clear, its extra cost, dead end and free space suit the grab, and it passes the scene's visibility test and the
// region tests.
uint32_t meBoxIteratorCallback_GrabUnoccupiedNodesEx(const aStarData_s* data, int32_t node, const mlVec* nodePosition, void* callerData) {
  const sceneAStarListGrab_s* grab = static_cast<const sceneAStarListGrab_s*>(callerData);
  const uint32_t flags = grab->flags;
  if (!astar::aStarDataIsNodeClear(data, node, grab->surfaceTable)) {
    return 0;
  }
  if ((flags & kSceneAStarGrabCheapOnly) != 0 && astar::Node(data, node)->extraCostScale > 1.0f) {
    return 0;
  }
  if ((flags & kSceneAStarGrabNoDeadEnds) != 0 && (astar::Node(data, node)->flags & kDeadEnd) != 0) {
    return 0;
  }
  if (!HoldsFreeSpace(astar::Node(data, node), grab) || !PassesRegionTests(nodePosition, grab, flags)) {
    return 0;
  }
  AppendNode(data, grab->nodeList, node);
  return 0;
}
DETIP_NATIVE(sub_8225B0D8, meBoxIteratorCallback_GrabUnoccupiedNodesEx);

// meRegisterListUnit(data, unit, representation): the unit's node gains what the representation stands for: one
// occupancy (a partial one for a partial unit), one solid, or the list cost; the counts wrap in their bits. Partial
// units are not solid and cost nothing.
void meRegisterListUnit(const aStarData_s* data, const uint16_t* unit, int32_t representation) {
  const uint32_t value = *unit;
  const uint32_t partial = value & kUnitPartial;
  const int32_t node = static_cast<int32_t>(value >> astar::kNodeListUnitNodeShift);
  aStarNodeData_s* entry = astar::Node(data, node);
  if (representation == kSceneAStarListOccupancy) {
    if (partial != 0) {
      StepCount(entry->flags, astar::kNodePartialOccupancyCountShift, kPartialOccupancyCountBits, 1);
    } else {
      StepCount(entry->flags, astar::kNodeOccupancyCountShift, kOccupancyCountBits, 1);
    }
  } else if (representation == kSceneAStarListSolid) {
    if (partial != 0) {
      return;
    }
    StepCount(entry->flags, astar::kNodeSolidCountShift, kSolidCountBits, 1);
  } else if (representation == kSceneAStarListCost) {
    if (partial != 0) {
      return;
    }
    const float raised = entry->extraCostScale + kListCost;
    entry->extraCostScale = raised;
    if (raised < 1.0f) {
      entry->extraCostScale = 1.0f;
    }
  }
}
DETIP_NATIVE(sub_8225B2B0, meRegisterListUnit);

// meUnregisterListUnit(data, unit, representation): what meRegisterListUnit added taken back; the cost never goes
// below 1.
void meUnregisterListUnit(const aStarData_s* data, const uint16_t* unit, int32_t representation) {
  const uint32_t value = *unit;
  const uint32_t partial = value & kUnitPartial;
  const int32_t node = static_cast<int32_t>(value >> astar::kNodeListUnitNodeShift);
  aStarNodeData_s* entry = astar::Node(data, node);
  if (representation == kSceneAStarListOccupancy) {
    if (partial != 0) {
      StepCount(entry->flags, astar::kNodePartialOccupancyCountShift, kPartialOccupancyCountBits, -1);
    } else {
      StepCount(entry->flags, astar::kNodeOccupancyCountShift, kOccupancyCountBits, -1);
    }
  } else if (representation == kSceneAStarListSolid) {
    if (partial != 0) {
      return;
    }
    StepCount(entry->flags, astar::kNodeSolidCountShift, kSolidCountBits, -1);
  } else if (representation == kSceneAStarListCost) {
    if (partial != 0) {
      return;
    }
    const float lowered = entry->extraCostScale - kListCost;
    entry->extraCostScale = lowered;
    if (lowered < 1.0f) {
      entry->extraCostScale = 1.0f;
    }
  }
}
DETIP_NATIVE(sub_8225B390, meUnregisterListUnit);

}  // namespace detip::native::scene
