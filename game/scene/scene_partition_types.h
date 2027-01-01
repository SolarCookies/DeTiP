#pragma once

// scene, native: the partition area's structures (scene_partition.cpp and scene_partition/): the cube grid the
// scene's objects are filed in, so tests near a point only visit the objects of the cubes around it. Names follow the
// beta PDB.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/ml/ml_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::scene {

struct scenePartitionCubeData_s;  // one node of a cube's chain

// scenePartitionWorkspace_s: what every partition starts with (20 bytes). isLocked has a word per hit test workspace
// of the scene's three, set while that workspace's iteration slot is taken.
struct scenePartitionWorkspace_s {
  int32_t isReady;
  Ptr<app::appScene_s> scene;
  int32_t isLocked[3];
};

// scenePartitionCubeWorkspace_s: the scene's cube partition (sceneMainWorkspace_s +0xA58, 124 bytes). min and max are
// the lowest and highest cube index per axis, size the cubes per row, per layer and in all, offset the world position
// of cube 0 per axis. cubeGrid has a chain per cube; the chains' nodes come from cubeList.
struct scenePartitionCubeWorkspace_s {
  scenePartitionWorkspace_s _common;
  int32_t min[3];
  int32_t max[3];
  int32_t size[3];
  int32_t offset[3];
  Ptr<Ptr<scenePartitionCubeData_s>> cubeGrid;
  int32_t lastPartitionSearchId;  // the stamp of the last iteration
  ds::dsPageList_s cubeList;
};

// scenePartitionInst_s: an object's entry in the partition (80 bytes). Its cylinder is where it stands: the base its
// position, the axis's y its height. occupiedMin and occupiedMax are the cubes it is filed in (-1 for none), relative to
// the partition's lowest cube; iteratorFlag holds, per iteration slot, the stamp of the last iteration that visited it.
struct scenePartitionInst_s {
  Ptr<void> object;
  prim::PrimCylinder_s cylinder;
  ml::mlIntVec_s occupiedMin;
  ml::mlIntVec_s occupiedMax;
  uint32_t listMask;
  int32_t staticObject;
  int32_t iteratorFlag[3];
};

// One node of a cube's chain (128 bytes, a block of the partition's cubeList): how many of its entries are free, thirty
// entries (an instance or null) and the next node. The beta PDB has the name but not the layout.
inline constexpr int kScenePartitionCubeEntries = 30;
struct scenePartitionCubeData_s {
  int32_t numFree;
  Ptr<scenePartitionInst_s> entries[kScenePartitionCubeEntries];
  Ptr<scenePartitionCubeData_s> next;
};

// The partition's settings (the static block at 0x82C4E77C): the cube edge in world units, and the half width and half
// height of a fixed world box the grid covers when both are above zero. sceneMainPinataInit sets them (an edge of 256,
// then 64 with the garden's box once the garden is known); the guest's block starts cleared.
struct scenePartitionCubeStaticWorkspace_s {
  int32_t cubeSize;
  float worldHalfWidth;
  float worldHalfHeight;
};

// What the iterators call for each instance they visit: callback(inst, context), 0 to end the iteration.
using scenePartitionIteratorCallback = int32_t (*)(scenePartitionInst_s* inst, void* context);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(scenePartitionWorkspace_s) == 20 && sizeof(scenePartitionCubeWorkspace_s) == 124 && sizeof(scenePartitionInst_s) == 80);
static_assert(offsetof(scenePartitionCubeWorkspace_s, cubeGrid) == 0x44 && offsetof(scenePartitionCubeWorkspace_s, cubeList) == 0x4C && offsetof(scenePartitionInst_s, occupiedMin) == 0x24);
static_assert(offsetof(scenePartitionInst_s, listMask) == 0x3C && offsetof(scenePartitionInst_s, iteratorFlag) == 0x44);
static_assert(sizeof(scenePartitionCubeData_s) == 128 && offsetof(scenePartitionCubeData_s, next) == 0x7C && sizeof(scenePartitionCubeStaticWorkspace_s) == 12);
#endif

}  // namespace detip::native::scene
