// scene_partition_inst, native: an object's place in the scene partition: setting it up, its serialiser, and the
// partition's own teardown.

#include <cstring>

#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "game/scene/scene_misc.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr const char* kNameObject = "object";
constexpr const char* kNameCylinder = "cylinder";
constexpr const char* kNameListMask = "listMask";
constexpr const char* kNameStaticObject = "staticObject";

}  // namespace

// scenePartitionInstInitialise(partitionInstance, object): the instance cleared for object, in no cube and never
// visited.
void scenePartitionInstInitialise(scenePartitionInst_s* partitionInstance, void* object) {
  std::memset(partitionInstance, 0, sizeof(scenePartitionInst_s));
  partitionInstance->iteratorFlag[0] = -1;
  partitionInstance->iteratorFlag[1] = -1;
  partitionInstance->iteratorFlag[2] = -1;
  partitionInstance->occupiedMin.z = -1;
  partitionInstance->occupiedMin.y = -1;
  partitionInstance->occupiedMin.x = -1;
  partitionInstance->object = object;
  partitionInstance->occupiedMax.x = -1;
  partitionInstance->occupiedMax.y = partitionInstance->occupiedMin.y;
  partitionInstance->occupiedMax.z = partitionInstance->occupiedMin.z;
}
DETIP_NATIVE(sub_822680E8, scenePartitionInstInitialise);

// scenePartitionInst_Serialise(stream, toBeSerialised): its object (a pointer), its cylinder (cleared when a read of it
// fails, which fails the stream), its list mask (the result not kept) and whether it is static. Always 1.
int32_t scenePartitionInst_Serialise(serialise::serialiseStream_s* stream, scenePartitionInst_s* toBeSerialised) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePartitionInst_s));
  serialise::RWPointer(stream, &toBeSerialised->object, kNameObject);
  serialise::RWStructure(stream, &toBeSerialised->cylinder, kNameCylinder, prim::kTypeIdPrimCylinder, 1, prim::PrimCylinder_Serialise);
  serialise::RWIntLeaveSuccess(stream, &toBeSerialised->listMask, kNameListMask);
  serialise::RWBool(stream, &toBeSerialised->staticObject, kNameStaticObject);
  return 1;
}
DETIP_NATIVE(sub_82268168, scenePartitionInst_Serialise);

// scenePartitionSceneKill(partitionWorkspace): the partition's chain heads freed, its node container destructed and the
// partition no longer ready (name proposed). The original, given no workspace, stores 0 at guest address 0; natively
// that is left out.
void scenePartitionSceneKill(scenePartitionCubeWorkspace_s* partitionWorkspace) {
  if (partitionWorkspace == nullptr) {
    return;
  }
  if (partitionWorkspace->cubeGrid != nullptr) {
    gl::glMemFree(partitionWorkspace->cubeGrid.get());
    partitionWorkspace->cubeGrid = nullptr;
  }
  ds::dsMemoryContainerDestruct(&partitionWorkspace->cubeList.memoryContainer);
  partitionWorkspace->_common.isReady = 0;
}
DETIP_NATIVE(sub_822682D0, scenePartitionSceneKill);

}  // namespace detip::native::scene
