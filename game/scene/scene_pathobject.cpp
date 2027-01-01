// scene_pathobject, native: a scene's path objects, what the avatars occupy the A* graph with: made and freed, their
// node lists registered and released, their extra cost zones and the hot spots they avoid, and their serialisers; and
// the partition's closest object search the linker placed beside them.

#include "game/scene/scene_region.h"

#include <cmath>

#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/prim/prim.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/profile.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kExtraCost = 5.0f;  // 0x820E6E90: the extra cost a zone or a hot spot adds to its nodes

// The partition's iteration slots (scenePartitionWorkspace_s.isLocked).
constexpr uint32_t kPartitionSlots = 3;

// The message a freed path object sends to every avatar of its scene, with itself (objMsgId_Scene_PathObjectRemoved).
constexpr uint32_t kMsgPathObjectRemoved = 175;
struct PathObjectRemovedMsg_s {
  obj::objMsg_s msg;
  Ptr<scenePathObject_s> pathObject;
};

// The avatar's partition list mask bit that says it has a path object.
constexpr uint32_t kPartitionMaskPathObject = 0x10;

// The node allocation grows of a path object's avoid and ignore lists.
constexpr uint16_t kPathObjectListAllocSize = 4;

// A cylinder's header (PrimUnit_s): its type, the guest's size of a PrimCylinder_s and valid.
constexpr uint8_t kPrimCylinderSize = 32;

// The node types of the structures a path object saves.
constexpr uint32_t kNodeAStarInst = 13004;
constexpr uint32_t kNodeAStarNodeList = 13008;
constexpr uint32_t kNodePrimCylinder = 9049;

// scenePartitionClosest_s (name proposed): the closest object search's state, on scenePartitionFindClosest's frame.
struct ClosestSearch_s {
  scenePartitionInst_s* found;
  scenePartitionClosestFilterFunc filter;  // nonzero keeps the entry; none keeps every one
  void* filterData;
  const ml::mlVec* pos;
  float radiusSquared;
  float distance;  // squared, of the closest found
};

// The nodes of a node list of graph: each node's extra cost changed by delta, never below 1.
void AddListCost(const astar::aStarNodeList_s* list, const astar::aStarData_s* graph, float delta) {
  const uint8_t* const top = list->nodeList.top;
  for (const uint8_t* unit = list->nodeList.base; unit < top; unit += sizeof(uint16_t)) {
    const uint32_t node = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(unit)) >> astar::kNodeListUnitNodeShift;
    astar::aStarNodeData_s* const entry = reinterpret_cast<astar::aStarNodeData_s*>(graph->nodes + graph->nodeStride * node);
    const float cost = entry->extraCostScale + delta;
    entry->extraCostScale = cost;
    if (cost < 1.0f) {
      entry->extraCostScale = 1.0f;
    }
  }
}

// A node list destroyed (its buffer kept as a spare or freed) and freed.
void FreeNodeList(astar::aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

// The read or write of a structure the path object points to: read back into a new cleared allocation when the stream
// has it, written when there is one.
template <typename T>
void SerialiseOptional(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialiseFunc)(serialise::serialiseStream_s*, T*)) {
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, nodeType, name, 1);
    if (node == nullptr) {
      return;
    }
    T* const structure = static_cast<T*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(T))));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, structure, name, nodeType);
    *field = structure;
    serialiseFunc(stream, structure);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  T* const structure = *field;
  if (structure == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, structure, name, nodeType, 1);
  serialiseFunc(stream, structure);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The avoid units of a path object, first and one past the last.
scenePathObjectAvoidUnit_s* AvoidBegin(const scenePathObject_s* pathObject) {
  return reinterpret_cast<scenePathObjectAvoidUnit_s*>(pathObject->avoidList.base.get());
}

scenePathObjectAvoidUnit_s* AvoidEnd(const scenePathObject_s* pathObject) {
  return reinterpret_cast<scenePathObjectAvoidUnit_s*>(pathObject->avoidList.top.get());
}

}  // namespace

// scenePartitionFindClosest(partition, pos, unused, mask, filter, filterData, radius) (name proposed): the partition
// entry of the mask closest to pos within radius that the filter keeps, null for none. The search takes the first free
// iteration slot of the partition (slot 0, still busy, when none is free) and frees it afterwards.
scenePartitionInst_s* scenePartitionFindClosest(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused, uint32_t mask, scenePartitionClosestFilterFunc filter, void* filterData, float radius) {
  DETIP_ZONE("scenePartitionFindClosest");
  ClosestSearch_s search;
  search.radiusSquared = radius * radius;
  search.pos = pos;
  search.found = nullptr;
  search.filter = filter;
  search.distance = 0.0f;
  search.filterData = filterData;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < kPartitionSlots; ++i) {
    if (partition->_common.isLocked[i] == 0) {
      partition->_common.isLocked[i] = 1;
      slot = i;
      break;
    }
  }
  ml::mlIntVec_s min;
  ml::mlIntVec_s max;
  scenePartition_meCalculateCubeMinMax(partition, pos, pos, radius, &min, &max);
  scenePartition_meCommonIterator(partition, &min, &max, mask, scenePartitionFindClosestCallback, slot, &search);
  scenePartitionInst_s* const found = search.found;
  partition->_common.isLocked[slot] = 0;
  return found;
}
DETIP_NATIVE(sub_82268340, scenePartitionFindClosest);

// scenePartitionFindClosestCallback(inst, search) (name proposed): an entry the filter keeps taken as the closest when
// it is nearer (squared, from its cylinder's base) than the radius or the closest so far. Always 1, to go on.
int32_t scenePartitionFindClosestCallback(scenePartitionInst_s* inst, void* search) {
  ClosestSearch_s* const closest = static_cast<ClosestSearch_s*>(search);
  const scenePartitionClosestFilterFunc filter = closest->filter;
  if (filter != nullptr && filter(inst, closest->filterData) == 0) {
    return 1;
  }
  const ml::mlVec* const pos = closest->pos;
  const ml::mlVec& base = inst->cylinder.base;
  const float distance = DistanceSq(base, *pos);
  const float best = closest->found == nullptr ? closest->radiusSquared : closest->distance;
  if (distance < best) {
    closest->distance = distance;
    closest->found = inst;
  }
  return 1;
}
DETIP_NATIVE(sub_82268408, scenePartitionFindClosestCallback);

// scenePathObjectInsert(pathObjects, avatar, flags, flightModel, surfacesAffectedBy, occupancyModel, volumeMask,
// representation, position, radius, height, pathingRadius, onUnregister, onRegister): a new path object from the scene's
// page list, cleared and filled, with its avoid and ignore lists, an empty cylinder, and its footprint placed at
// position.
scenePathObject_s* scenePathObjectInsert(scenePathObjectSystem_s* pathObjects, avatar::avatarInst_s* avatar, uint32_t flags, uint32_t flightModel, uint32_t surfacesAffectedBy, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, const ml::mlVec* position, float radius, float height, float pathingRadius, scenePathObjectCallback onUnregister, scenePathObjectCallback onRegister) {
  scenePathObject_s* const object = static_cast<scenePathObject_s*>(ds::dsPageListInsert(&pathObjects->pathObjectList));
  gl::glMemClear1(object, 0, static_cast<uint32_t>(sizeof(scenePathObject_s)));
  object->pathingRadius = pathingRadius;
  object->pathObjectWorkspace = pathObjects;
  object->avatar = avatar;
  object->flags = flags;
  object->flightModel = flightModel;
  object->surfacesAffectedBy = surfacesAffectedBy;
  object->occupancyModel = occupancyModel;
  object->volumeMask = volumeMask;
  object->representation = representation;
  object->nodeListPreRelease = onUnregister;
  object->nodeListUpdated = onRegister;
  ds::dsList2ConstructX(&object->avoidList, static_cast<int32_t>(sizeof(scenePathObjectAvoidUnit_s)), 0, 0);
  object->avoidList.allocSize = kPathObjectListAllocSize;
  ds::dsList2ConstructX(&object->extraCostIgnoreList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  object->extraCostIgnoreList.allocSize = kPathObjectListAllocSize;
  object->cylinder.head.type = prim::kPrimTypeCylinder;
  object->cylinder.head.size = kPrimCylinderSize;
  object->cylinder.head.valid = 1;
  object->cylinder.base = ml::mlVec{0.0f, 0.0f, 0.0f};
  object->cylinder.axis = ml::mlVec{0.0f, 0.0f, 0.0f};
  object->cylinder.radius = 0.0f;
  avatar::avatarPathObjectTickEx(object, position, radius, height);
  return object;
}
DETIP_NATIVE(sub_822684C0, scenePathObjectInsert);

// scenePathObjectFree(pathObject): every avatar of the scene told it goes (message 175), its avatar's path object bit
// cleared, its extra cost zone, lists, node list and search freed, and its page given back to the scene's page list
// (dsPageListRemove, inlined: its in use word cleared and its queue node put at the front of the free queue).
void scenePathObjectFree(scenePathObject_s* pathObject) {
  PathObjectRemovedMsg_s msg;
  obj::objMsgInit(&msg.msg, kMsgPathObjectRemoved);
  msg.pathObject = pathObject;
  sceneObjMsgSendToAllInScene(pathObject->pathObjectWorkspace->scene, &msg.msg);
  avatar::avatarInst_s* const avatar = pathObject->avatar;
  if (avatar != nullptr) {
    uint32_t* const mask = avatar::avatarInstGetPartitionListMask(avatar);
    *mask &= ~kPartitionMaskPathObject;
  }
  if (pathObject->extraCostNodeList != nullptr) {
    scenePathObjectClearExtraCostZone(pathObject);
  }
  ds::dsList2Destruct(&pathObject->extraCostIgnoreList);
  const scenePathObjectCallback onUnregister = pathObject->nodeListPreRelease;
  if (onUnregister != nullptr) {
    astar::aStarNodeList_s* const list = pathObject->nodeList;
    if (list != nullptr) {
      onUnregister(pathObject->pathObjectWorkspace->scene, list, pathObject->representation);
    }
  }
  sceneAStarListRelease(&pathObject->nodeList, static_cast<int32_t>(pathObject->representation));
  astar::aStarInst_s* const search = pathObject->aStarInstance;
  if (search != nullptr) {
    astar::aStarInstFree(search);
    pathObject->aStarInstance = nullptr;
  }
  ds::dsList2Destruct(&pathObject->avoidList);

  ds::dsPageList_s* const pages = &pathObject->pathObjectWorkspace->pathObjectList;
  ds::dsLinkedQueueSentinel_s& free = pages->freeListSentinel;
  ++pages->numFreeBlocks;
  pathObject->pathObjectWorkspace = nullptr;
  ds::dsLinkedQueueNode_s* const link = ds::PageListFreeNode(pathObject);
  if (free.last == nullptr) {
    free.last = link;
  }
  link->next = free.first;
  free.first = link;
}
DETIP_NATIVE(sub_822685F0, scenePathObjectFree);

// scenePathObject_Serialise(stream, pathObject): its fields, its A* search and node lists behind their pointers, its
// callbacks, its cylinders, its avoid list and its ignore list. Always 1. The callbacks are saved as function addresses,
// so the ones the avatars install have to be installed with serialiseFunctionAddressInstall.
int32_t scenePathObject_Serialise(serialise::serialiseStream_s* stream, scenePathObject_s* pathObject) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePathObject_s));
  serialise::RWPointer(stream, &pathObject->pathObjectWorkspace, "pathObjectWorkspace");
  serialise::RWPointer(stream, &pathObject->avatar, "avatar");
  serialise::RWInt(stream, &pathObject->flags, "flags");
  serialise::RWInt(stream, &pathObject->flightModel, "flightModel");
  serialise::RWInt(stream, &pathObject->occupancyModel, "occupancyModel");
  serialise::RWIntLeaveSuccess(stream, &pathObject->volumeMask, "volumeMask");
  serialise::RWInt(stream, &pathObject->representation, "representation");
  serialise::RWIntLeaveSuccess(stream, &pathObject->surfacesAffectedBy, "surfacesAffectedBy");
  SerialiseOptional(stream, &pathObject->aStarInstance, "aStarInstance", kNodeAStarInst, astar::aStarInst_Serialise);
  SerialiseOptional(stream, &pathObject->nodeList, "nodeList", kNodeAStarNodeList, astar::aStarNodeList_Serialise);
  serialise::RWFunction(stream, &pathObject->nodeListUpdated, "nodeListUpdated");
  serialise::RWFunction(stream, &pathObject->nodeListPreRelease, "nodeListPreRelease");
  SerialiseOptional(stream, &pathObject->extraCostNodeList, "extraCostNodeList", kNodeAStarNodeList, astar::aStarNodeList_Serialise);
  serialise::RWFloat(stream, &pathObject->extraCostRadius, "extraCostRadius");
  serialise::RWStructure(stream, &pathObject->cylinder, "cylinder", kNodePrimCylinder, 1, prim::PrimCylinder_Serialise);
  serialise::RWStructure(stream, &pathObject->previousCylinder, "previousCylinder", kNodePrimCylinder, 1, prim::PrimCylinder_Serialise);
  serialise::RWFloat(stream, &pathObject->pathingRadius, "pathingRadius");
  ds::dsList2_s* const avoid = &pathObject->avoidList;
  for (uint8_t* unit = ds::dsList2SerialiseInitX(stream, avoid, static_cast<int32_t>(sizeof(scenePathObjectAvoidUnit_s)), "avoidList"); unit != nullptr; unit = ds::dsList2SerialiseLoopX(stream, avoid, unit)) {
    scenePathObjectAvoidUnit_Serialise(stream, reinterpret_cast<scenePathObjectAvoidUnit_s*>(unit));
  }
  ds::dsList2_s* const ignore = &pathObject->extraCostIgnoreList;
  for (uint8_t* unit = ds::dsList2SerialiseInitX(stream, ignore, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "extraCostIgnoreList"); unit != nullptr; unit = ds::dsList2SerialiseLoopX(stream, ignore, unit)) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Ptr<avatar::avatarInst_s>));
    serialise::RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(unit), "avatar");
  }
  return 1;
}
DETIP_NATIVE(sub_82268AF8, scenePathObject_Serialise);

// scenePathObjectSetExtraCostZone(pathObject): for an object with extra cost, its zone (the nodes within its cylinder's
// radius plus the extra cost radius of its centre) made anew and their cost raised by 5. The zone's nodes are found in
// the graph of the object's A* search, read before the old zone goes; the search must exist (the original reads through
// it unchecked).
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject) {
  if ((pathObject->flags & kScenePathObjectFlagExtraCost) == 0) {
    return;
  }
  const astar::aStarData_s* const graph = pathObject->aStarInstance->data;
  if (pathObject->extraCostNodeList != nullptr) {
    scenePathObjectClearExtraCostZone(pathObject);
  }
  const avatar::avatarInst_s* const avatar = pathObject->avatar;
  const float radius = pathObject->extraCostRadius + pathObject->cylinder.radius;
  astar::aStarNodeList_s* const list = sceneAStarListGrabNodesWithCost(&avatar::avatarInstGetScene(avatar)->aStar, &pathObject->cylinder.base, radius);
  pathObject->extraCostNodeList = list;
  if (list == nullptr) {
    return;
  }
  AddListCost(list, graph, kExtraCost);
}
DETIP_NATIVE(sub_82269388, scenePathObjectSetExtraCostZone);

// scenePathObjectClearExtraCostZone(pathObject): for an object with extra cost, its zone's cost taken back (in the
// zone's own graph) and the zone's list freed.
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject) {
  astar::aStarNodeList_s* const zone = pathObject->extraCostNodeList;
  if (zone == nullptr || (pathObject->flags & kScenePathObjectFlagExtraCost) == 0) {
    return;
  }
  AddListCost(zone, zone->data, -kExtraCost);
  FreeNodeList(zone);
  pathObject->extraCostNodeList = nullptr;
}
DETIP_NATIVE(sub_82269550, scenePathObjectClearExtraCostZone);

// scenePathObjectSetAvoidableHotspots(pathObject): for each path object it avoids, the nodes within that object's
// cylinder radius plus the avoid distance made the avoid unit's hot spot, their cost raised by 5.
void scenePathObjectSetAvoidableHotspots(scenePathObject_s* pathObject) {
  if (pathObject->avoidList.top == pathObject->avoidList.base) {
    return;
  }
  scenePathObjectAvoidUnit_s* const top = AvoidEnd(pathObject);
  for (scenePathObjectAvoidUnit_s* unit = AvoidBegin(pathObject); unit < top; ++unit) {
    app::appScene_s* const scene = pathObject->pathObjectWorkspace->scene;
    scenePathObject_s* const hotspot = unit->pathObject;
    const float radius = unit->distance + hotspot->cylinder.radius;
    astar::aStarNodeList_s* const list = sceneAStarListGrabNodesWithCost(&scene->aStar, &hotspot->cylinder.base, radius);
    unit->hotSpotNodeList = list;
    if (list != nullptr) {
      AddListCost(list, list->data, kExtraCost);
    }
  }
}
DETIP_NATIVE(sub_82269728, scenePathObjectSetAvoidableHotspots);

// scenePathObjectClearAvoidableHotspots(pathObject): from the last avoid unit back to the first, its hot spot's cost
// taken back and its node list freed.
void scenePathObjectClearAvoidableHotspots(scenePathObject_s* pathObject) {
  if (pathObject->avoidList.top == pathObject->avoidList.base) {
    return;
  }
  scenePathObjectAvoidUnit_s* const first = AvoidBegin(pathObject);
  scenePathObjectAvoidUnit_s* const last = AvoidEnd(pathObject) - 1;
  if (last < first) {
    return;
  }
  for (scenePathObjectAvoidUnit_s* unit = last; unit >= first; --unit) {
    astar::aStarNodeList_s* const list = unit->hotSpotNodeList;
    if (list == nullptr) {
      continue;
    }
    AddListCost(list, list->data, -kExtraCost);
    FreeNodeList(list);
    unit->hotSpotNodeList = nullptr;
  }
}
DETIP_NATIVE(sub_82269930, scenePathObjectClearAvoidableHotspots);

// scenePathObjectAStarRegister(pathObject): the path object's node list registered on the graph, and its register
// callback told.
void scenePathObjectAStarRegister(scenePathObject_s* pathObject) {
  astar::aStarNodeList_s* const list = pathObject->nodeList;
  if (list == nullptr) {
    return;
  }
  sceneAStarListRegister(list, static_cast<int32_t>(pathObject->representation));
  const scenePathObjectCallback onRegister = pathObject->nodeListUpdated;
  if (onRegister == nullptr || pathObject->nodeList == nullptr) {
    return;
  }
  onRegister(pathObject->pathObjectWorkspace->scene, pathObject->nodeList, pathObject->representation);
}
DETIP_NATIVE(sub_822692C0, scenePathObjectAStarRegister);

// scenePathObjectAStarUnregister(pathObject): its release callback told, and its node list taken off the graph.
void scenePathObjectAStarUnregister(scenePathObject_s* pathObject) {
  astar::aStarNodeList_s* const list = pathObject->nodeList;
  if (list == nullptr) {
    return;
  }
  const scenePathObjectCallback onUnregister = pathObject->nodeListPreRelease;
  if (onUnregister != nullptr) {
    onUnregister(pathObject->pathObjectWorkspace->scene, list, pathObject->representation);
  }
  sceneAStarListUnregister(pathObject->nodeList, static_cast<int32_t>(pathObject->representation));
}
DETIP_NATIVE(sub_82269328, scenePathObjectAStarUnregister);

// scenePathObjectAvoidUnit_Serialise(stream, unit): its path object, its hot spot's node list and its distance. Returns
// 1.
int32_t scenePathObjectAvoidUnit_Serialise(serialise::serialiseStream_s* stream, scenePathObjectAvoidUnit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePathObjectAvoidUnit_s));
  serialise::RWPointer(stream, &unit->pathObject, "pathObject");
  serialise::RWPointer(stream, &unit->hotSpotNodeList, "hotSpotNodeList");
  serialise::RWFloat(stream, &unit->distance, "distance");
  return 1;
}
DETIP_NATIVE(sub_822691E0, scenePathObjectAvoidUnit_Serialise);

// scenePathObjectSwitchAstarRepresentation(pathObject, representation): the object's A* footprint updated twice at its
// avatar's extent base, as wide as the extent's radius times the scale's z and as tall as the extent's height times the
// scale's y: first only taking the old nodes away under the old representation, then placing it under the new one.
void scenePathObjectSwitchAstarRepresentation(scenePathObject_s* pathObject, uint32_t representation) {
  avatar::avatarInst_s* const avatar = pathObject->avatar;
  const ml::mlVec pos = *avatar::avatarInstGetExtentBase(avatar);
  const ml::mlVec* const scale = avatar::avatarInstGetScale(avatar);
  const float width = scale->z * avatar::avatarInstGetExtentRadius(avatar);
  const float height = (avatar::avatarInstGetExtentHeight(avatar) - avatar::avatarInstGetExtentBelow(avatar)) * scale->y;
  pathObject->flags |= kScenePathObjectFlagRemoveOnly;
  const float radius = std::fabs(width);
  const float tall = std::fabs(height);
  avatar::avatarPathObjectTickEx(pathObject, &pos, radius, tall);
  const uint32_t now = pathObject->flags;
  pathObject->representation = representation;
  pathObject->flags = now & ~kScenePathObjectFlagRemoveOnly;
  avatar::avatarPathObjectTickEx(pathObject, &pos, radius, tall);
}
DETIP_NATIVE(sub_82268A28, scenePathObjectSwitchAstarRepresentation);

// The fields of a path object the actor module reads inline (native only).
uint32_t* scenePathObjectGetFlags(scenePathObject_s* pathObject) {
  return &pathObject->flags;
}

ds::dsList2_s* scenePathObjectGetIgnoreList(scenePathObject_s* pathObject) {
  return &pathObject->extraCostIgnoreList;
}

}  // namespace detip::native::scene
