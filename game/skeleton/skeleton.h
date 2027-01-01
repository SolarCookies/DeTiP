#pragma once

// skeleton, native: the functions of the game's skeleton layer that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined. The joint callbacks have the anim library's
// skeletonJointCallback shape, so a joint map holds them as they are; their data is the actor's skeletonBuild_s.

#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/db/db.h"
#include "game/ds/ds_types.h"
#include "game/skeleton/skeleton_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::skeleton {

// skeleton_build.cpp
uint32_t meGetVariableNameHash(const char* name);
void skeletonBuildConstruct(skeletonBuild_s* build, skeletonInst_s* inst, avatar::avatarInst_s* avatar);
void skeletonBuildSetEnabledEffects(skeletonBuild_s* build, uint32_t effects);
int32_t skeletonBuild_Serialise(serialise::serialiseStream_s* stream, skeletonBuild_s* build);
int32_t skeletonBuildJoint_Serialise(serialise::serialiseStream_s* stream, skeletonBuildJoint_s* joint);
int32_t skeletonBuildFreezeJoint_Serialise(serialise::serialiseStream_s* stream, skeletonBuildFreezeJoint_s* freeze);
int32_t skeletonBuildKeepRotation_Serialise(serialise::serialiseStream_s* stream, skeletonBuildKeepRotation_s* keep);
int32_t skeletonBuildBodyTurn_Serialise(serialise::serialiseStream_s* stream, skeletonBuildBodyTurn_s* bodyTurn);

// skeleton_inst.cpp
void skeletonInstConstruct(skeletonInst_s* inst, const uint8_t* aid);
void skeletonInstDestruct(skeletonInst_s* inst);
skeletonJointMap_s* skeletonInstCreateJointMap(skeletonInst_s* inst, uint32_t effects);
int32_t skeletonJointEffectRef_Serialise(serialise::serialiseStream_s* stream, skeletonJointRef_s* ref);
int32_t skeletonJointMap_Serialise(serialise::serialiseStream_s* stream, skeletonJointMap_s* map);

// skeleton_lookat.cpp
uint32_t skeletonLookAtIsInRange(const skeletonInst_s* inst, uint32_t lookAt, const ml::mlVec* from, float yaw, const ml::mlVec* target);
uint32_t skeletonLookAtGetJointRot(const skeletonBuild_s* build, uint32_t effects, const ml::mlRot_s* baseRot, const ml::mlVec* jointPos, ml::mlRot_s* rot);
int32_t skeletonLookAtBuild_Serialise(serialise::serialiseStream_s* stream, skeletonLookAtBuild_s* lookAt);
int32_t skeletonLookAt_Serialise(serialise::serialiseStream_s* stream, skeletonLookAt_s* lookAt);

// skeleton_manager.cpp
skeletonInst_s* skeletonManagerOpenSkeleton(ds::dsPageList_s* list, const uint8_t* aid);

// skeleton_joint/skeleton_joint_freeze.cpp
void skeletonJointFreezeCallback(const ml::mlMtx44* parent, ml::mlMtx44* local, ml::mlMtx44* world, void* data, uint32_t joint, uint32_t index);

// skeleton_joint/skeleton_joint_keeprotation.cpp
void skeletonJointKeepRotationUpdate(skeletonBuild_s* build, anim::animCtrl_s* ctrl);

// skeleton_joint/skeleton_joint_limitsoffset.cpp
uint32_t skeletonJointLimitsOffsetInit(skeletonJointLimitsOffset_s* joint, const dbSkeletonExtra_JointLimitsOffset_s* asset, const db::dbModel_s* data, uint32_t jointUID);
uint32_t skeletonJointLimitsOffsetInit2(skeletonJointLimitsOffset_s* joint, const dbSkeletonExtra_JointLimits_s* asset, const db::dbModel_s* data, uint32_t jointUID);
void skeletonJointLimitsOffsetCallback(const ml::mlMtx44* parent, ml::mlMtx44* local, ml::mlMtx44* world, void* data, uint32_t joint, uint32_t index);

// skeleton_joint/skeleton_joint_set.cpp
void skeletonJointSetCallback(const ml::mlMtx44* parent, ml::mlMtx44* local, ml::mlMtx44* world, void* data, uint32_t joint, uint32_t index);

// The skeleton's joint index of a skeleton entry's jointRef, by the skeleton data's joint map: the model of the skeleton
// asset's aid (dbModelGetJointRemap, the console's runtime record +32), 255 without one. The console indexes the map with
// the low 16 bits taken signed.
inline uint32_t skeletonDataJointIndex(const db::dbModel_s* data, int32_t jointRef) {
  const uint8_t* remap = db::dbModelGetJointRemap(data);
  if (remap == nullptr) {
    return 255;
  }
  return remap[static_cast<int16_t>(static_cast<uint16_t>(jointRef))];
}

// The entry of a joint map's user data list at index: the joint asset the callback at index was mapped with.
template <typename Joint>
Joint* skeletonJointMapUserData(const skeletonJointMap_s* map, uint32_t index) {
  const ds::dsList_s* userdata = map->jointMap.userdata;
  return static_cast<Joint*>(reinterpret_cast<const Ptr<void>*>(userdata->base + userdata->blockSize * (index & 0xFFFF))->get());
}

}  // namespace detip::native::skeleton
