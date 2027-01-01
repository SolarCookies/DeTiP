// lod, native: a skeleton's level of detail: which joints the current LOD level poses, from the joints' own LOD levels
// or from a table of joint counts per level.

#include "lib/skeleton/skeleton.h"

#include <algorithm>

#include "core/native.h"

namespace detip::native::skeleton {

namespace {

// The joint's own LOD level, through skeletonGetJointPtr.
uint8_t JointLod(const skeleton* skel, uint32_t index) {
  const skeletonJoint* joint;
  skeletonGetJointPtr(skel, index, &joint);
  return joint->lod;
}

}  // namespace

// skeletonSetLODTableBuffer(skel, table): the joint counts per LOD level skeletonSetLOD reads from now on.
void skeletonSetLODTableBuffer(skeleton* skel, const uint16_t* table) {
  skel->lodTableDataPtr = table;
}
DETIP_NATIVE(sub_82934820, skeletonSetLODTableBuffer);

// skeletonGetLODByJoint(skel): the current LOD (the joint count of the level when there is a LOD table).
uint16_t skeletonGetLODByJoint(const skeleton* skel) {
  return skel->lod;
}
DETIP_NATIVE(sub_82934828, skeletonGetLODByJoint);

// skeletonSetLOD(skel, level): the current LOD becomes level, or the joint count the LOD table gives level.
void skeletonSetLOD(skeleton* skel, uint32_t level) {
  const uint16_t* table = skel->lodTableDataPtr;
  if (table == nullptr) {
    skel->lod = static_cast<uint16_t>(level);
    return;
  }
  skel->lod = table[level];
}
DETIP_NATIVE(sub_82934830, skeletonSetLOD);

// skeletonComputeLODMask(skel): lodMask[joint] is 1 for each joint whose own LOD level is at most the current LOD,
// else 0.
// Stage 1 not verified yet.
void skeletonComputeLODMask(skeleton* skel) {
  const uint16_t joints = skeletonGetNumJoints(skel);
  for (uint32_t i = 0; i < joints; ++i) {
    const uint8_t joint_lod = JointLod(skel, i);
    const uint16_t lod = skel->lod;
    skel->lodMask[i] = joint_lod > lod ? 0 : 1;
  }
}
DETIP_NATIVE(sub_82934858, skeletonComputeLODMask);

// skeletonJointInCurrentLOD(skel, joint): nonzero when joint is posed at the current LOD: its lodMask entry without a
// LOD table, joint < the LOD's joint count with one.
uint32_t skeletonJointInCurrentLOD(const skeleton* skel, uint16_t joint) {
  if (skel->lodTableDataPtr == nullptr) {
    return skel->lodMask[joint];
  }
  return joint < skel->lod ? 1u : 0u;
}
DETIP_NATIVE(sub_829348C0, skeletonJointInCurrentLOD);

// skeletonGetLODNumLevels(skel): the LOD levels: one more than the highest joint LOD level without a LOD table, else
// the table entries up to the one that holds every joint. A table without such an entry is read past its end.
uint16_t skeletonGetLODNumLevels(const skeleton* skel) {
  if (skel->lodTableDataPtr == nullptr) {
    const uint16_t joints = skeletonGetNumJoints(skel);
    uint16_t highest = 0;
    for (uint32_t i = 0; i < joints; ++i) {
      const uint8_t joint_lod = JointLod(skel, i);
      highest = std::max<uint16_t>(highest, joint_lod);
    }
    return static_cast<uint16_t>(highest + 1);
  }
  uint32_t levels = 0;
  uint16_t joints = skeletonGetNumJoints(skel);
  if (skel->lodTableDataPtr[0] != joints) {
    uint32_t entry = 0;
    do {
      ++levels;
      ++entry;
      joints = skeletonGetNumJoints(skel);
    } while (skel->lodTableDataPtr[entry] != joints);
  }
  return static_cast<uint16_t>(levels + 1);
}
DETIP_NATIVE(sub_829348F0, skeletonGetLODNumLevels);

}  // namespace detip::native::skeleton
