// skeleton_build, native: an actor's own skeleton state: the joint map of the effects it has enabled, its look at
// targets and the runtime data of its joints, and their save and load.

#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "ml/ml_quat.h"
#include "core/native.h"

namespace detip::native::skeleton {

namespace {

using serialise::serialiseStream_s;

// The node types of the skeleton structures (negative as the original loads them).
constexpr int32_t kLookAtBuildNodeType = -19470;
constexpr int32_t kBuildJointNodeType = -19476;
constexpr int32_t kKeepRotationNodeType = -19475;
constexpr int32_t kFreezeJointNodeType = -19477;
constexpr int32_t kBodyTurnNodeType = -19478;
constexpr uint32_t kQuatNodeType = 1015;
constexpr uint32_t kMtxNodeType = 1017;

// Every block of a dsList2_s as a registered structure of nodeType (dsList2SerialiseInitX and dsList2SerialiseLoopX),
// each block named as the list.
template <typename T>
void SerialiseList(serialiseStream_s* stream, ds::dsList2_s* list, const char* name, int32_t nodeType, int32_t (*serialise)(serialiseStream_s*, T*)) {
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(T)), name); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    serialise::RWStructure(stream, reinterpret_cast<T*>(block), name, static_cast<uint32_t>(nodeType), 1, serialise);
  }
}

}  // namespace

// meGetVariableNameHash(name): the 16 bit hash of a variable name, h * 33 + c over its (signed) characters; 0 without
// a name. A serialise tree function the linker placed here.
uint32_t meGetVariableNameHash(const char* name) {
  if (name == nullptr) {
    return 0;
  }
  uint32_t hash = 0;
  for (const char* at = name; true; ++at) {
    const uint32_t c = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(*at))) & 0xFFFF;
    if (c == 0) {
      break;
    }
    hash = (hash << 5) + hash + c;
  }
  return hash & 0xFFFF;
}
DETIP_NATIVE(sub_82282F60, meGetVariableNameHash);

// skeletonBuildConstruct(build, inst, avatar): a new build's lists sized for the skeleton's joints (the runtime joints,
// the keep rotation joints with identity quaternions, the freeze joints), its look ats invalid. A build that already
// has a skeleton is left as it is.
void skeletonBuildConstruct(skeletonBuild_s* build, skeletonInst_s* inst, avatar::avatarInst_s* avatar) {
  if (build->skeleton != nullptr) {
    return;
  }
  build->activeJointMap = nullptr;
  build->resetCurrentRot = 0xFFFFFFFF;
  if (inst != nullptr) {
    int32_t runtimeJoints = 0;
    int32_t keepRotationJoints = 0;
    int32_t freezeJoints = 0;
    const skeletonJointRef_s* first = reinterpret_cast<const skeletonJointRef_s*>(inst->jointList.base.get());
    const skeletonJointRef_s* last = reinterpret_cast<const skeletonJointRef_s*>(inst->jointList.top.get());
    for (const skeletonJointRef_s* entry = first; entry < last; ++entry) {
      switch (entry->type) {
        case kSkeletonJointLimitsOffset2:
        case kSkeletonJointSet:
        case kSkeletonJointLimitsOffset:
          ++runtimeJoints;
          break;
        case kSkeletonJointKeepRotation:
          ++keepRotationJoints;
          break;
        case kSkeletonJointFreeze:
          ++freezeJoints;
          break;
        default:
          break;
      }
    }
    ds::dsList2ConstructX(&build->jointRuntimeList, sizeof(skeletonBuildJoint_s), runtimeJoints, 1);
    ds::dsList2ConstructX(&build->keepRotation, sizeof(skeletonBuildKeepRotation_s), keepRotationJoints, 1);
    ds::dsList2ConstructX(&build->freezeJoint, sizeof(skeletonBuildFreezeJoint_s), freezeJoints, 1);
    if (keepRotationJoints != 0) {
      skeletonBuildKeepRotation_s* keep = reinterpret_cast<skeletonBuildKeepRotation_s*>(build->keepRotation.base.get());
      skeletonBuildKeepRotation_s* end = reinterpret_cast<skeletonBuildKeepRotation_s*>(build->keepRotation.top.get());
      for (; keep < end; ++keep) {
        ml::mlQuatIdentity(&keep->applyQuat);
        ml::mlQuatIdentity(&keep->lastQuat);
      }
    }
  }
  for (skeletonLookAtBuild_s& lookAt : build->lookAt) {
    lookAt.isValid = 0;
  }
  build->skeleton = inst;
  build->avatar = avatar;
  build->blendToAnim = 0;
  build->rotSpeedScale = 1.0f;
}
DETIP_NATIVE(sub_82282FB8, skeletonBuildConstruct);

// skeletonBuildSetEnabledEffects(build, effects): the joint map of the effects the skeleton has among those asked for
// (none without any), its newly enabled effects marked for a rotation reset.
void skeletonBuildSetEnabledEffects(skeletonBuild_s* build, uint32_t effects) {
  skeletonInst_s* inst = build->skeleton;
  const skeletonJointMap_s* map = build->activeJointMap;
  const uint32_t enabled = inst->validEffects & effects;
  const uint32_t current = map != nullptr ? map->effectsMask : 0;
  if (enabled == 0) {
    build->activeJointMap = nullptr;
    return;
  }
  if (map != nullptr && current == enabled) {
    return;
  }
  build->activeJointMap = skeletonInstCreateJointMap(inst, enabled);
  build->resetCurrentRot = enabled & ~current;
}
DETIP_NATIVE(sub_82283120, skeletonBuildSetEnabledEffects);

// skeletonBuild_Serialise(stream, build): the build's pointers and settings, its look ats and body turn, and the blocks
// of its three joint lists. resetCurrentRot and blendToAnim leave the stream's success as it was. Returns 1.
int32_t skeletonBuild_Serialise(serialiseStream_s* stream, skeletonBuild_s* build) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonBuild_s));
  RWPointer(stream, &build->skeleton, "skeleton");
  RWPointer(stream, &build->avatar, "avatar");
  RWPointer(stream, &build->activeJointMap, "activeJointMap");
  RWIntLeaveSuccess(stream, &build->resetCurrentRot, "resetCurrentRot");
  RWBool(stream, &build->resetAnimation, "resetAnimation");
  RWFloat(stream, &build->updateSecs, "updateSecs");
  RWFloat(stream, &build->rotSpeedScale, "rotSpeedScale");
  RWIntLeaveSuccess(stream, &build->blendToAnim, "blendToAnim");
  stream->isSerialisingLoop = 1;
  for (skeletonLookAtBuild_s& lookAt : build->lookAt) {
    RWStructure(stream, &lookAt, "lookAt", static_cast<uint32_t>(kLookAtBuildNodeType), 1, skeletonLookAtBuild_Serialise);
  }
  stream->isSerialisingLoop = 0;
  RWStructure(stream, &build->bodyTurn, "bodyTurn", static_cast<uint32_t>(kBodyTurnNodeType), 1, skeletonBuildBodyTurn_Serialise);
  SerialiseList(stream, &build->jointRuntimeList, "jointRuntimeList", kBuildJointNodeType, skeletonBuildJoint_Serialise);
  SerialiseList(stream, &build->keepRotation, "keepRotation", kKeepRotationNodeType, skeletonBuildKeepRotation_Serialise);
  SerialiseList(stream, &build->freezeJoint, "freezeJoint", kFreezeJointNodeType, skeletonBuildFreezeJoint_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82283198, skeletonBuild_Serialise);

// skeletonBuildJoint_Serialise(stream, joint): its joint asset pointer and current rotation. Returns 1.
int32_t skeletonBuildJoint_Serialise(serialiseStream_s* stream, skeletonBuildJoint_s* joint) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonBuildJoint_s));
  RWPointer(stream, &joint->jointAsset, "jointAsset");
  RWStructure(stream, &joint->currentRot, "currentRot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  return 1;
}
DETIP_NATIVE(sub_822836A8, skeletonBuildJoint_Serialise);

// skeletonBuildFreezeJoint_Serialise(stream, freeze): its joint asset pointer, the frozen matrix and whether it has
// started. Returns 1.
int32_t skeletonBuildFreezeJoint_Serialise(serialiseStream_s* stream, skeletonBuildFreezeJoint_s* freeze) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonBuildFreezeJoint_s));
  RWPointer(stream, &freeze->jointFreezeAsset, "jointFreezeAsset");
  RWStructure(stream, &freeze->freezeMtx, "freezeMtx", kMtxNodeType, 1, ml::mlMtx_Serialise);
  RWBool(stream, &freeze->start, "start");
  return 1;
}
DETIP_NATIVE(sub_82283790, skeletonBuildFreezeJoint_Serialise);

// skeletonBuildKeepRotation_Serialise(stream, keep): the rotation applied and the last one. Returns 1.
int32_t skeletonBuildKeepRotation_Serialise(serialiseStream_s* stream, skeletonBuildKeepRotation_s* keep) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonBuildKeepRotation_s));
  RWStructure(stream, &keep->applyQuat, "applyQuat", kQuatNodeType, 1, ml::mlQuat_Serialise);
  RWStructure(stream, &keep->lastQuat, "lastQuat", kQuatNodeType, 1, ml::mlQuat_Serialise);
  return 1;
}
DETIP_NATIVE(sub_822838B8, skeletonBuildKeepRotation_Serialise);

// skeletonBuildBodyTurn_Serialise(stream, bodyTurn): its position. Returns 1.
int32_t skeletonBuildBodyTurn_Serialise(serialiseStream_s* stream, skeletonBuildBodyTurn_s* bodyTurn) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonBuildBodyTurn_s));
  RWStructure(stream, &bodyTurn->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_822839D8, skeletonBuildBodyTurn_Serialise);

}  // namespace detip::native::skeleton
