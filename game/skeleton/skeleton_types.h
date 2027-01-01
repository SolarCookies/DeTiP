#pragma once

// skeleton, native (stage 2): the structures of the game's skeleton layer (stage 1 game/skeleton/skeleton_types.h
// and the layouts its files name) on host data: skeleton instances shared per asset, their runtime joints, the per
// actor build state, joint maps and look at limits, and the effect assets they are built from.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h),
// so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The joints and the build's list
// blocks have no beta names in stage 1's types header; theirs are proposed, from the serialisers' member names where
// there are some. This is the game's skeleton layer; the anim library's skeleton is lib/skeleton, in the
// same namespace.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/anim/anim_types.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::skeleton {

// skeletonLookAt_s: a look at joint's limits.
struct skeletonLookAt_s {
  float yawLimitMin;  // radians
  float yawLimitMax;
  float maxDistanceSqr;
  uint32_t exists;
  uint32_t invertLookAt;
};

// skeletonJointCommon_s: what every runtime joint starts with. A keep rotation or freeze joint is only this.
struct skeletonJointCommon_s {
  uint32_t jointId;      // the skeleton's joint (low 16 bits)
  uint32_t jointUID;     // its index in the build's list of its kind
  uint32_t effectsMask;  // dbSkeletonEffect_e
};

// skeletonJointSet_s (name proposed): a joint whose rotation is eased towards a target.
struct skeletonJointSet_s {
  skeletonJointCommon_s common;
  ml::mlRot_s target;
};

// skeletonJointLimitsOffset_s: a joint turned towards a look at or body turn target within limits, about an offset
// frame. Named by the rotation channel each limit clamps in the callback (mlRot_s order: pitch, yaw, roll); stage 1's
// constants give the two the other way round.
struct skeletonJointLimitsOffset_s {
  skeletonJointCommon_s common;
  uint32_t yawLimited;    // yawMin and yawMax apply
  uint32_t pitchLimited;  // pitchMin and pitchMax apply
  float yawMin;
  float yawMax;
  float pitchMin;
  float pitchMax;
  float turnGain;         // turn speed per radian left to turn
  float maxTurnSpeed;     // radians a second
  ml::mlMtx44 offsetMtx;
  ml::mlMtx44 invOffsetMtx;
};

// The memory a skeleton instance's joint container hands its first joints from.
inline constexpr uint32_t kSkeletonJointMemoryUnit = 688;

// skeletonJointRef_s type: the effect a joint has.
inline constexpr uint32_t kSkeletonJointLimitsOffset2 = 1;  // a limits joint without an offset
inline constexpr uint32_t kSkeletonJointSet = 2;
inline constexpr uint32_t kSkeletonLookAt = 3;               // an effect entry only: look at limits, no joint
inline constexpr uint32_t kSkeletonJointLimitsOffset = 4;
inline constexpr uint32_t kSkeletonJointKeepRotation = 5;
inline constexpr uint32_t kSkeletonJointFreeze = 6;

// dbSkeletonEffect_e bits the joints test.
inline constexpr uint32_t kSkeletonEffectLookAts = 0xF;     // the four look ats
inline constexpr uint32_t kSkeletonEffectBodyTurn = 0x10;
inline constexpr uint32_t kSkeletonEffectFreeze = 0x20;

// skeletonJointRef_s: one entry of skeletonInst_s jointList.
struct skeletonJointRef_s {
  uint32_t type;
  Ptr<skeletonJointCommon_s> joint;
};

// skeletonJointMap_s: an animJointMap_s of the joints with some effects.
struct skeletonJointMap_s {
  anim::animJointMap_s jointMap;
  uint32_t effectsMask;
};

// skeletonInst_s: a skeleton asset's joints and joint maps, shared by the actors using it. A block of the skeleton
// manager's page list, whose first word is nonzero while it is in use.
struct skeletonInst_s {
  uint8_t skeletonAssetId[8];          // assetId_s
  int32_t refCount;
  uint32_t validEffects;               // every effect a joint has
  ds::dsMemoryContainer_s jointMemory;  // the joints
  ds::dsList2_s jointList;             // of skeletonJointRef_s
  ds::dsList2_s jointMapList;          // of skeletonJointMap_s
  skeletonLookAt_s lookAt[4];
};

// skeletonLookAtBuild_s: an actor's look at target.
struct skeletonLookAtBuild_s {
  ml::mlVec lookAtPos;
  ml::mlVec lookAtPosLocal;  // in the avatar's frame
  uint32_t isValid;
};

// skeletonBuildBodyTurn_s: where an actor's body turns to.
struct skeletonBuildBodyTurn_s {
  ml::mlVec position;
};

// skeletonBuildJoint_s: the runtime state of a limits or set joint.
struct skeletonBuildJoint_s {
  Ptr<skeletonJointCommon_s> jointAsset;
  ml::mlRot_s currentRot;
};

// skeletonBuildKeepRotation_s: the rotation a keep rotation joint applies and the last one it gave.
struct skeletonBuildKeepRotation_s {
  ml::mlQuat applyQuat;
  ml::mlQuat lastQuat;
};

// skeletonBuildFreezeJoint_s: a freeze joint's frozen matrix.
struct skeletonBuildFreezeJoint_s {
  Ptr<skeletonJointCommon_s> jointFreezeAsset;
  ml::mlMtx44 freezeMtx;
  uint32_t start;  // the effect is starting or blending back: the matrix is being taken
};

// skeletonBuild_s: an actor's skeleton state.
struct skeletonBuild_s {
  Ptr<skeletonInst_s> skeleton;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<skeletonJointMap_s> activeJointMap;
  uint32_t resetCurrentRot;            // dbSkeletonEffect_e
  uint32_t resetAnimation;
  float updateSecs;
  float rotSpeedScale;
  uint32_t blendToAnim;                // dbSkeletonEffect_e
  skeletonLookAtBuild_s lookAt[4];
  skeletonBuildBodyTurn_s bodyTurn;
  ds::dsList2_s jointRuntimeList;      // of skeletonBuildJoint_s
  ds::dsList2_s keepRotation;          // of skeletonBuildKeepRotation_s
  ds::dsList2_s freezeJoint;           // of skeletonBuildFreezeJoint_s
};

// A skeleton asset (aid_skeleton_<name>), the data assetManOpen gives for it: what the game layers over an actor's
// joints, which skeletonInstConstruct builds a skeleton instance from. Built by the skeleton loader
// (assets/loaders/skeleton.cpp) from content/skeleton/<name>.json, written by the installer's skeleton converter
// (docs/native_install.md 10.4): the json's "entries" in order, each its "type" (dbSkeletonType_e by name without
// "dbSkeleton_") and its extra's members by name. Every name is the beta PDB's; the end entry (dbSkeleton_Null) is the
// end of the vector.

// dbSkeletonType_e: an entry's type. The runtime joints' skeletonJointRef_s type takes the same numbers.
enum class dbSkeletonType_e : uint32_t {
  dbSkeleton_Null = 0,
  dbSkeleton_JointLimits = 1,
  dbSkeleton_JointSet = 2,
  dbSkeleton_LookAtRange = 3,
  dbSkeleton_JointLimitsOffset = 4,
  dbSkeleton_JointKeepRotation = 5,
  dbSkeleton_JointFreeze = 6,
};

// A joint's id in an entry (jointRef): the low 16 bits, signed, index the model's joint map (dbModelGetJointRemap).

// dbSkeletonExtra_JointLimits_s: a joint turned towards a look at or body turn target within limits (degrees, the
// minimums as positive angles).
struct dbSkeletonExtra_JointLimits_s {
  int32_t jointRef;
  int32_t enableYaw;      // yawLimitMin and yawLimitMax apply
  float yawLimitMin;
  float yawLimitMax;
  int32_t enablePitch;    // pitchLimitMin and pitchLimitMax apply
  float pitchLimitMin;
  float pitchLimitMax;
  float rotAcceleration;  // the turn speed per radian left to turn
  float rotMaxSpeed;
  uint32_t effectsMask;   // dbSkeletonEffect_e
};

// dbSkeletonExtra_JointLimitsOffset_s::dbSkeletonExtra_JointLimitsOffsetRot_s: the offset frame's rotation in degrees.
struct dbSkeletonExtra_JointLimitsOffsetRot_s {
  float yaw;    // the json's offsetYaw
  float pitch;  // offsetPitch
  float roll;   // offsetRoll
};

// dbSkeletonExtra_JointLimitsOffset_s: a limits joint about an offset frame.
struct dbSkeletonExtra_JointLimitsOffset_s {
  int32_t jointRef;
  int32_t enableYaw;
  float yawLimitMin;
  float yawLimitMax;
  int32_t enablePitch;
  float pitchLimitMin;
  float pitchLimitMax;
  dbSkeletonExtra_JointLimitsOffsetRot_s offset;
  float rotAcceleration;
  float rotMaxSpeed;
  uint32_t effectsMask;
};

// dbSkeletonExtra_JointSet_s: a joint eased towards a set rotation (degrees as stored; the instance keeps them as they are).
struct dbSkeletonExtra_JointSet_s {
  int32_t jointRef;
  float pitchR;
  float yawR;
  float rollR;
  uint32_t effectsMask;
};

// dbSkeletonExtra_LookAtRange_s: one of the instance's four look ats.
struct dbSkeletonExtra_LookAtRange_s {
  int32_t head;          // which look at, 0 to 3
  int32_t invertLookAt;
  float yawLimitMin;     // degrees
  float yawLimitMax;
  float maxDistance;
};

// dbSkeletonExtra_JointKeepRotation_s and dbSkeletonExtra_JointFreeze_s: a joint whose rotation is kept or frozen.
struct dbSkeletonExtra_JointKeepRotation_s {
  int32_t jointRef;
};
struct dbSkeletonExtra_JointFreeze_s {
  int32_t jointRef;
};

// One entry: its type and its type's extra (the member the type names).
struct dbSkeletonEntry_s {
  dbSkeletonType_e type;
  union {
    dbSkeletonExtra_JointLimits_s jointLimits;
    dbSkeletonExtra_JointSet_s jointSet;
    dbSkeletonExtra_LookAtRange_s lookAtRange;
    dbSkeletonExtra_JointLimitsOffset_s jointLimitsOffset;
    dbSkeletonExtra_JointKeepRotation_s jointKeepRotation;
    dbSkeletonExtra_JointFreeze_s jointFreeze;
  };
};

// dbSkeleton_s: the asset's entries in order.
struct dbSkeleton_s {
  std::vector<dbSkeletonEntry_s> entries;
};

static_assert(sizeof(skeletonLookAt_s) == 0x14 && sizeof(skeletonJointCommon_s) == 12 && sizeof(skeletonJointSet_s) == 24 && sizeof(skeletonJointLimitsOffset_s) == 172);
static_assert(sizeof(skeletonLookAtBuild_s) == 28 && sizeof(skeletonBuildKeepRotation_s) == 32);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/skeleton/skeleton_types.h and the files that read the rest).
static_assert(sizeof(skeletonJointRef_s) == 8 && sizeof(skeletonJointMap_s) == 0x10 && sizeof(skeletonBuild_s) == 0xD8);
static_assert(offsetof(skeletonInst_s, jointMemory) == 0x10 && offsetof(skeletonInst_s, jointList) == 0x30 && offsetof(skeletonInst_s, lookAt) == 0x58);
static_assert(sizeof(skeletonBuildJoint_s) == 16 && sizeof(skeletonBuildFreezeJoint_s) == 72 && offsetof(skeletonBuild_s, jointRuntimeList) == 0x9C);
#endif

}  // namespace detip::native::skeleton
