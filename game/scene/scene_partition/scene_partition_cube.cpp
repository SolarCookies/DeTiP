// scene_partition_cube, native: the scene's space partition into cubes: its set up over the scene's bounds, the cubes
// an instance occupies, and the iterators over the instances in a box of cubes.
//
// Each cube of the grid holds a chain of nodes (scenePartitionCubeData_s, blocks of the partition's page list) with
// thirty entries each. An instance is entered in every cube its cylinder covers; an iteration stamps each instance it
// visits in its slot, so an instance in several cubes is visited once.

#include <algorithm>
#include <atomic>
#include <cstring>

#include "game/app/app_trap_areas.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/ds/ds_pagelist.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

namespace fpu = ml::fpu;

constexpr float kMargin = 0.1f;            // 0x8215C720, added to every radius
constexpr float kDefaultMin = -500.0f;     // 0x82161764, the bounds of a scene without its own
constexpr float kDefaultMax = 500.0f;      // 0x82161768

// The mask of the instances the moving point iterator visits.
constexpr uint32_t kMovingPointMask = 1;

// The scene types the partition covers beside the trap areas (33, 34 and the mods'); any other scene gets a single cube at
// the origin.
constexpr int32_t kPartitionedSceneTypes[] = {1, 30, 4, 6, 19};

// A world position relative to the grid as a cube index: times 1 / edge, one cube lower below zero, then fctiwz.
int32_t CubeIndex(float relative, float inverseEdge) {
  const float scaled = relative < 0.0f ? inverseEdge * relative - 1.0f : inverseEdge * relative;
  return fpu::ConvertToInt32TowardZero(scaled);
}

// A cube index clamped to the partition's range on that axis, then made relative to its lowest cube.
int32_t ClampToPartition(const scenePartitionCubeWorkspace_s* partition, int axis, int32_t value) {
  const int32_t lowest = partition->min[axis];
  const int32_t highest = partition->max[axis];
  if (value < lowest) {
    value = lowest;
  } else if (value > highest) {
    value = highest;
  }
  return value - partition->min[axis];
}

// The partition's stamp moved on atomically (lwarx, addi 1, stwcx.): the new stamp.
int32_t NextStamp(scenePartitionCubeWorkspace_s* partition) {
  return std::atomic_ref<int32_t>(partition->lastPartitionSearchId).fetch_add(1, std::memory_order_acq_rel) + 1;
}

// The chain head of cube (x, y, z).
Ptr<scenePartitionCubeData_s>* CubeAt(const scenePartitionCubeWorkspace_s* partition, int32_t x, int32_t y, int32_t z) {
  const int32_t index = partition->size[1] * z + partition->size[0] * y + x;
  return partition->cubeGrid.get() + index;
}

// A node for the partition's chains: the first freed one, else a new one from the page list's container (as
// dsPageListInsert, which the original inlines); cleared, its first entry inst and the rest free.
scenePartitionCubeData_s* NewNode(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* inst) {
  scenePartitionCubeData_s* node = static_cast<scenePartitionCubeData_s*>(ds::dsPageListInsert(&partition->cubeList));
  std::memset(node, 0, sizeof(scenePartitionCubeData_s));
  node->entries[0] = inst;
  node->numFree = kScenePartitionCubeEntries - 1;
  return node;
}

// inst put in the first empty entry of a node with free entries. Retail quirk: with no empty entry found the free count
// still goes down.
void AddToNode(scenePartitionCubeData_s* node, scenePartitionInst_s* inst) {
  const int32_t free = node->numFree;
  for (Ptr<scenePartitionInst_s>& entry : node->entries) {
    if (entry == nullptr) {
      entry = inst;
      break;
    }
  }
  node->numFree = free - 1;
}

// inst added to a cube: into the first node of its chain with a free entry, or a new node at the chain's end.
void AddToCube(scenePartitionCubeWorkspace_s* partition, Ptr<scenePartitionCubeData_s>* cube, scenePartitionInst_s* inst) {
  Ptr<scenePartitionCubeData_s>* link = cube;
  for (scenePartitionCubeData_s* node = *link; node != nullptr; node = *link) {
    if (node->numFree != 0) {
      AddToNode(node, inst);
      return;
    }
    link = &node->next;
  }
  *link = NewNode(partition, inst);
}

// A node left with no entries taken out of its chain and given back to the page list (as dsPageListRemove would):
// its in use word cleared and its queue node put at the front of the free queue.
void FreeNode(scenePartitionCubeWorkspace_s* partition, Ptr<scenePartitionCubeData_s>* link, scenePartitionCubeData_s* node) {
  ds::dsLinkedQueueNode_s* const entry = ds::PageListFreeNode(node);
  ds::dsLinkedQueueSentinel_s& free = partition->cubeList.freeListSentinel;
  *link = node->next;
  ++partition->cubeList.numFreeBlocks;
  node->numFree = 0;
  if (free.last == nullptr) {
    free.last = entry;
  }
  entry->next = free.first;
  free.first = entry;
}

// The bounds of the partition in world units: the fixed world box when the settings have one, else the scene's
// background bounds, else the default bounds.
void PartitionBounds(const app::appScene_s* scene, float lo[3], float hi[3]) {
  const scenePartitionCubeStaticWorkspace_s* settings = scenePartitionCubeGetStaticWorkspace();
  const float halfWidth = settings->worldHalfWidth;
  if (halfWidth > 0.0f) {
    const float halfHeight = settings->worldHalfHeight;
    if (halfHeight > 0.0f) {
      lo[0] = -halfWidth;
      lo[1] = -halfHeight;
      lo[2] = -halfWidth;
      hi[0] = halfWidth;
      hi[1] = halfHeight;
      hi[2] = halfWidth;
      return;
    }
  }
  const sceneExtentBounds_s& bounds = scene->extent.bgBound;
  lo[0] = bounds.min.x;
  lo[1] = bounds.min.y;
  lo[2] = bounds.min.z;
  hi[0] = bounds.max.x;
  hi[1] = bounds.max.y;
  hi[2] = bounds.max.z;
  if (bounds.isValid == 0) {
    for (int axis = 0; axis < 3; ++axis) {
      lo[axis] = kDefaultMin;
      hi[axis] = kDefaultMax;
    }
  }
}

// The three components of a vector or a cube index by axis.
float Axis(const ml::mlVec* v, int axis) {
  return axis == 0 ? v->x : axis == 1 ? v->y : v->z;
}

int32_t& Axis(ml::mlIntVec_s* v, int axis) {
  return axis == 0 ? v->x : axis == 1 ? v->y : v->z;
}

}  // namespace

// scenePartitionCubeGetStaticWorkspace(): the partition's settings, made cleared on first use as the guest's block
// starts cleared.
scenePartitionCubeStaticWorkspace_s* scenePartitionCubeGetStaticWorkspace() {
  static scenePartitionCubeStaticWorkspace_s* const settings = New<scenePartitionCubeStaticWorkspace_s>();
  return settings;
}

// scenePartition_meCalculateCubeMinMax(partition, a, b, radius, outMin, outMax): the cubes the box between corners a
// and b (in either order per axis), grown by radius + 0.1, covers: its lowest cube per axis in outMin, its highest in
// outMax, both clamped to the partition and relative to its lowest cube. Returns the partition, which the original
// leaves in r3 and its hit test callers use.
scenePartitionCubeWorkspace_s* scenePartition_meCalculateCubeMinMax(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* a, const ml::mlVec* b, float radius, ml::mlIntVec_s* outMin, ml::mlIntVec_s* outMax) {
  const float edge = static_cast<float>(scenePartitionCubeGetStaticWorkspace()->cubeSize);
  float lo[3];
  float hi[3];
  for (int axis = 0; axis < 3; ++axis) {
    const float from = Axis(a, axis);
    const float to = Axis(b, axis);
    lo[axis] = std::min(to, from);
    hi[axis] = std::max(from, to);
  }
  const float grown = radius + kMargin;
  const float inverseEdge = 1.0f / edge;
  for (int axis = 0; axis < 3; ++axis) {
    const float origin = static_cast<float>(partition->offset[axis]);
    const float low = (lo[axis] - grown) - origin;
    const float high = (hi[axis] + grown) - origin;
    Axis(outMin, axis) = CubeIndex(low, inverseEdge);
    Axis(outMax, axis) = CubeIndex(high, inverseEdge);
    Axis(outMin, axis) = ClampToPartition(partition, axis, Axis(outMin, axis));
    Axis(outMax, axis) = ClampToPartition(partition, axis, Axis(outMax, axis));
  }
  return partition;
}
DETIP_NATIVE(sub_822679E0, scenePartition_meCalculateCubeMinMax);

// scenePartition_meCommonIterator(partition, min, max, mask, callback, slot, context): callback(inst, context) on every
// instance in the cubes from min to max whose mask meets mask and that this iteration has not visited yet (its stamp in
// slot), then on the partition entry of every background avatar of the scene whose mask meets mask. A callback
// returning 0 ends the iteration. The stamp moves on even when the partition has no cubes.
void scenePartition_meCommonIterator(scenePartitionCubeWorkspace_s* partition, const ml::mlIntVec_s* min, const ml::mlIntVec_s* max, uint32_t mask, scenePartitionIteratorCallback callback, uint32_t slot, void* context) {
  const bool hasCubes = partition->cubeGrid != nullptr;
  const int32_t stamp = NextStamp(partition);
  if (!hasCubes) {
    return;
  }
  for (int32_t z = min->z; z <= max->z; ++z) {
    for (int32_t y = min->y; y <= max->y; ++y) {
      for (int32_t x = min->x; x <= max->x; ++x) {
        for (scenePartitionCubeData_s* node = *CubeAt(partition, x, y, z); node != nullptr; node = node->next) {
          for (const Ptr<scenePartitionInst_s>& entry : node->entries) {
            scenePartitionInst_s* const inst = entry;
            if (inst == nullptr || (inst->listMask & mask) == 0 || inst->iteratorFlag[slot] == stamp) {
              continue;
            }
            inst->iteratorFlag[slot] = stamp;
            if (callback(inst, context) == 0) {
              return;
            }
          }
        }
      }
    }
  }
  const app::appScene_s* scene = partition->_common.scene;
  for (ds::dsLinkedListNode_s* link = scene->obj.backgroundListSentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    scenePartitionInst_s* const inst = avatar::avatarInstGetPartitionInst(avatar::avatarInstFromSceneListNode(link));
    if ((inst->listMask & mask) == 0) {
      continue;
    }
    if (callback(inst, context) == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82267B88, scenePartition_meCommonIterator);

// _scenePartitionCubeRemoveOccupancy(partition, inst, min, max): inst taken out of the cubes from min to max; a node
// left with no entries is unlinked and freed (the rest of that cube's chain is not searched). The instance then
// occupies no cube (-1 in both corners). Nothing happens without a partition or with min.x below 0. (Listed under
// scene_pinata_foodsource as scenePinataFoodSourceDisable; it is the partition's.)
void _scenePartitionCubeRemoveOccupancy(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* inst, const ml::mlIntVec_s* min, const ml::mlIntVec_s* max) {
  if (partition == nullptr) {
    return;
  }
  const int32_t x0 = min->x;
  const int32_t y0 = min->y;
  const int32_t x1 = max->x;
  const int32_t y1 = max->y;
  const int32_t z1 = max->z;
  if (x0 < 0) {
    return;
  }
  for (int32_t z = min->z; z <= z1; ++z) {
    for (int32_t y = y0; y <= y1; ++y) {
      for (int32_t x = x0; x <= x1; ++x) {
        Ptr<scenePartitionCubeData_s>* link = CubeAt(partition, x, y, z);
        for (scenePartitionCubeData_s* node = *link; node != nullptr; node = *link) {
          for (Ptr<scenePartitionInst_s>& entry : node->entries) {
            if (entry == inst) {
              entry = nullptr;
              ++node->numFree;
              break;
            }
          }
          if (node->numFree == kScenePartitionCubeEntries) {
            FreeNode(partition, link, node);
            break;
          }
          link = &node->next;
        }
      }
    }
  }
  inst->occupiedMin = {-1, -1, -1};
  inst->occupiedMax = {-1, -1, -1};
}
DETIP_NATIVE(sub_822676E0, _scenePartitionCubeRemoveOccupancy);

// _scenePartitionCubeUpdateOccupancy(partition, inst): the cubes the instance's cylinder covers worked out again; when
// they changed it leaves the old ones and joins every new one.
void _scenePartitionCubeUpdateOccupancy(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* inst) {
  if (partition == nullptr) {
    return;
  }
  const prim::PrimCylinder_s& cylinder = inst->cylinder;
  const float radius = cylinder.radius;
  const float height = cylinder.axis.y;
  ml::mlVec low{cylinder.base.x - radius, cylinder.base.y, cylinder.base.z - radius};
  ml::mlVec high{cylinder.base.x + radius, height + cylinder.base.y, cylinder.base.z + radius};
  ml::mlIntVec_s cubeMin;
  ml::mlIntVec_s cubeMax;
  scenePartition_meCalculateCubeMinMax(partition, &low, &high, 0.0f, &cubeMin, &cubeMax);
  const bool sameMin = cubeMin.x == inst->occupiedMin.x && cubeMin.y == inst->occupiedMin.y && cubeMin.z == inst->occupiedMin.z;
  if (sameMin && cubeMax.x == inst->occupiedMax.x && cubeMax.y == inst->occupiedMax.y && cubeMax.z == inst->occupiedMax.z) {
    return;
  }
  _scenePartitionCubeRemoveOccupancy(partition, inst, &inst->occupiedMin, &inst->occupiedMax);
  for (int32_t cz = cubeMin.z; cz <= cubeMax.z; ++cz) {
    for (int32_t cy = cubeMin.y; cy <= cubeMax.y; ++cy) {
      for (int32_t cx = cubeMin.x; cx <= cubeMax.x; ++cx) {
        AddToCube(partition, CubeAt(partition, cx, cy, cz), inst);
      }
    }
  }
  inst->occupiedMin = cubeMin;
  inst->occupiedMax = cubeMax;
}
DETIP_NATIVE(sub_822673C0, _scenePartitionCubeUpdateOccupancy);

// _scenePartitionCubeMovingPointIterator(partition, points, mask, callback, slot, context): the frustum hit callback
// over the cubes the six points cover (each coordinate cut to an integer first). The mask and callback the callers pass
// are not read: the original always visits mask 1 with sceneObjHitTestFrustumVolCallback. Retail quirk: the box
// starts at the origin rather than at the first point, so it always reaches the origin.
void _scenePartitionCubeMovingPointIterator(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* points, [[maybe_unused]] uint32_t mask, [[maybe_unused]] scenePartitionIteratorCallback callback, uint32_t slot, void* context) {
  float lo[3] = {0.0f, 0.0f, 0.0f};
  float hi[3] = {0.0f, 0.0f, 0.0f};
  for (int point = 0; point < 6; ++point) {
    for (int axis = 0; axis < 3; ++axis) {
      const float value = static_cast<float>(fpu::ConvertToInt32TowardZero(Axis(&points[point], axis)));
      lo[axis] = std::min(value, lo[axis]);
      hi[axis] = std::max(value, hi[axis]);
    }
  }
  const ml::mlVec low = {lo[0], lo[1], lo[2]};
  const ml::mlVec high = {hi[0], hi[1], hi[2]};
  ml::mlIntVec_s cubeMin;
  ml::mlIntVec_s cubeMax;
  scenePartition_meCalculateCubeMinMax(partition, &low, &high, 0.0f, &cubeMin, &cubeMax);
  scenePartition_meCommonIterator(partition, &cubeMin, &cubeMax, kMovingPointMask, sceneObjHitTestFrustumVolCallback, slot, context);
}
DETIP_NATIVE(sub_82267870, _scenePartitionCubeMovingPointIterator);

// _scenePartitionCubeSceneInit(scene, min, max, size, offset): the cube grid over the scene's bounds: the origin
// (offset) half an edge below zero on every axis, the lowest and highest cube per axis, and the cubes per row, per layer
// and in all. A scene of a type the partition does not cover gets one cube at the origin.
void _scenePartitionCubeSceneInit(app::appScene_s* scene, int32_t* min, int32_t* max, int32_t* size, int32_t* offset) {
  bool partitioned = app::IsTrapArea(app::appSceneGetThreadId(scene));
  for (const int32_t type : kPartitionedSceneTypes) {
    if (app::appSceneIsThreadId(scene, type)) {
      partitioned = true;
      break;
    }
  }
  if (!partitioned) {
    for (int axis = 0; axis < 3; ++axis) {
      min[axis] = 0;
      max[axis] = 0;
      size[axis] = 1;
      offset[axis] = 0;
    }
    return;
  }
  float lo[3];
  float hi[3];
  PartitionBounds(scene, lo, hi);
  const int32_t edge = scenePartitionCubeGetStaticWorkspace()->cubeSize;
  const int32_t start = -(edge / 2);
  offset[2] = start;
  offset[0] = start;
  offset[1] = start;
  const float inverseEdge = 1.0f / static_cast<float>(edge);
  for (int axis = 0; axis < 3; ++axis) {
    min[axis] = CubeIndex(lo[axis] - static_cast<float>(offset[axis]), inverseEdge);
  }
  for (int axis = 0; axis < 3; ++axis) {
    max[axis] = CubeIndex(hi[axis] - static_cast<float>(offset[axis]), inverseEdge);
  }
  const int32_t perRow = max[0] - min[0] + 1;
  size[0] = perRow;
  const int32_t perLayer = (max[1] - min[1] + 1) * perRow;
  size[1] = perLayer;
  size[2] = (max[2] - min[2] + 1) * perLayer;
}
DETIP_NATIVE(sub_82267D60, _scenePartitionCubeSceneInit);

}  // namespace detip::native::scene
