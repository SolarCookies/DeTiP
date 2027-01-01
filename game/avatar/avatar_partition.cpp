// avatar_partition, native: an avatar's place in the scene's spatial partition: the cylinder it occupies, updated when
// it moved, and its partition instance's serialising.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::avatar {

namespace {

// The node type the partition instance is saved as.
constexpr uint32_t kInstanceNodeType = 11015;

// How far the cylinder may move before the partition is told (0x8215C720, 0.1).
constexpr float kCylinderTolerance = std::bit_cast<float>(0x3DCCCCCDu);

// The cylinder entered: kind 4 (a cylinder), its size 32 and valid.
constexpr uint8_t kPrimCylinderSize = 32;

}  // namespace

// avatarPartitionUpdateOccupancy(inst, force): the partition's cubes told where the avatar is when its cylinder moved
// (or with force), unless it is spatially irrelevant.
void avatarPartitionUpdateOccupancy(avatarInst_s* inst, int32_t force) {
  if (inst->_partition.spatiallyIrrelevant != 0) {
    return;
  }
  if (meUpdateCylinder(inst, force) != 0) {
    scene::_scenePartitionCubeUpdateOccupancy(app::appSceneGetPartitionCube(inst->scene), &inst->_partition.instance);
  }
}
DETIP_NATIVE(sub_821EB6B8, avatarPartitionUpdateOccupancy);

// avatarPartition_Serialise(stream, partition): the partition instance as a registered structure of its own (cleared
// on a failed read); a read clears the irrelevance and the last cylinder. Always 1.
int32_t avatarPartition_Serialise(serialiseStream_s* stream, avatarPartition_s* partition) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarPartition_s)));
  serialise::RWStructure(stream, &partition->instance, "instance", kInstanceNodeType, 1, scene::scenePartitionInst_Serialise);
  partition->spatiallyIrrelevant = stream->streamType == serialise::kStreamRead ? 0 : partition->spatiallyIrrelevant;
  if (stream->streamType == serialise::kStreamRead) {
    std::memset(&partition->lastValidCylinder, 0, sizeof(partition->lastValidCylinder));
  }
  return 1;
}
DETIP_NATIVE(sub_821EB718, avatarPartition_Serialise);

// meUpdateCylinder(inst, force): the cylinder the avatar occupies (its animated cylinder, rebuilt from its volumes with
// force) entered in its partition instance. 0, changing nothing, when it is within 0.1 of the last one and not forced.
int32_t meUpdateCylinder(avatarInst_s* inst, int32_t force) {
  avatarPartition_s& partition = inst->_partition;
  if (force != 0) {
    avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, 0);
  }
  const avatarExtentCylinder_s& extent = inst->_extent.animatedCylinder;
  const float height = extent.above - extent.below;
  const float radius = extent.radius * inst->scale.z;
  const float tall = height * inst->scale.y;
  prim::PrimCylinder_s cylinder{};
  cylinder.head.type = prim::kPrimTypeCylinder;
  cylinder.head.size = kPrimCylinderSize;
  cylinder.head.valid = 1;
  cylinder.base = extent.base;
  cylinder.radius = std::fabs(radius);
  cylinder.axis.x = 0.0f;
  cylinder.axis.y = std::fabs(tall);
  cylinder.axis.z = 0.0f;
  prim::PrimCylinder_s& last = partition.lastValidCylinder;
  if (force == 0 && ml::mlVecIsNearlyEqual(&cylinder.base, &last.base, kCylinderTolerance) && ml::mlVecIsNearlyEqual(&cylinder.axis, &last.axis, kCylinderTolerance)) {
    return 0;
  }
  last = cylinder;
  partition.instance.cylinder = cylinder;
  return 1;
}
DETIP_NATIVE(sub_821EB818, meUpdateCylinder);

}  // namespace detip::native::avatar
