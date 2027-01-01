// scene_partition, native: the scene's space partition into cubes: setting it up for a scene.

#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_misc.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The page list blocks the set up's container is sized for: one per four cubes, and sixteen more.
constexpr int32_t kCubesPerNode = 4;
constexpr int32_t kExtraNodes = 16;

}  // namespace

// scenePartitionSceneInit(partitionWorkspace, scene): the cubes over the scene's bounds, an empty chain per cube, and the
// node page list on a memory container of a node per four cubes and sixteen more.
void scenePartitionSceneInit(scenePartitionCubeWorkspace_s* partitionWorkspace, app::appScene_s* scene) {
  _scenePartitionCubeSceneInit(scene, partitionWorkspace->min, partitionWorkspace->max, partitionWorkspace->size, partitionWorkspace->offset);
  const int32_t cubes = partitionWorkspace->size[2];
  partitionWorkspace->cubeGrid = static_cast<Ptr<scenePartitionCubeData_s>*>(gl::glMemAllocCleared(static_cast<uint32_t>(cubes) * static_cast<uint32_t>(sizeof(Ptr<scenePartitionCubeData_s>))));
  const uint32_t nodes = static_cast<uint32_t>(cubes / kCubesPerNode + kExtraNodes);
  ds::dsPageList_s& list = partitionWorkspace->cubeList;
  ds::dsMemoryContainerConstruct(&list.memoryContainer, nodes * static_cast<uint32_t>(sizeof(scenePartitionCubeData_s)));
  list.freeListSentinel.first = nullptr;
  list.freeListSentinel.last = nullptr;
  list.blockSize = static_cast<uint32_t>(sizeof(scenePartitionCubeData_s));
  list.numFreeBlocks = 0;
  partitionWorkspace->lastPartitionSearchId = 0;
}
DETIP_NATIVE(sub_82267328, scenePartitionSceneInit);

}  // namespace detip::native::scene
