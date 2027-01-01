// skeleton_inst, native: a skeleton asset's runtime joints (built from its effect list), its look at limits and the
// joint maps of the effect combinations actors enable, shared by every actor using the skeleton.

#include <cstring>

#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "game/skeleton/skeleton_pending.h"
#include "lib/skeleton/skeleton_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::skeleton {

namespace {

constexpr uint32_t kLimitsJointSize = sizeof(skeletonJointLimitsOffset_s);
constexpr uint32_t kSetJointSize = sizeof(skeletonJointSet_s);
constexpr uint32_t kSmallJointSize = sizeof(skeletonJointCommon_s);
constexpr uint32_t kNoJoint = 255;

// The skeleton data asset that goes with a skeleton effect asset: the same aid with type 4 in its top 7 bits. An
// assetId_s keeps the guest's byte order: its first byte holds the top bits.
constexpr uint64_t kAidTypeMask = 0x01FFFFFFFFFFFFFFull;
constexpr uint64_t kSkeletonDataType = 1ull << 59;

uint64_t LoadAid(const uint8_t* aid) {
  uint64_t value = 0;
  for (uint32_t i = 0; i < 8; ++i) {
    value = (value << 8) | aid[i];
  }
  return value;
}

void StoreAid(uint8_t* aid, uint64_t value) {
  for (uint32_t i = 0; i < 8; ++i) {
    aid[7 - i] = static_cast<uint8_t>(value >> (i * 8));
  }
}

// A joint from the instance's joint memory, not cleared, byte aligned.
template <typename Joint>
Joint* AllocJoint(skeletonInst_s* inst, uint32_t size) {
  return static_cast<Joint*>(ds::dsMemoryContainerAlloc(&inst->jointMemory, size, 0, 1));
}

// The joint maps or joints of an instance's lists, as a range.
template <typename Block>
struct ListRange {
  Block* first;
  Block* last;

  Block* begin() const { return first; }
  Block* end() const { return last; }
};

template <typename Block>
ListRange<Block> Blocks(const ds::dsList2_s& list) {
  return {reinterpret_cast<Block*>(list.base.get()), reinterpret_cast<Block*>(list.top.get())};
}

}  // namespace

// skeletonInstConstruct(inst, aid): the skeleton of a skeleton asset (dbSkeleton_s): its joint memory and lists, then
// its joints from the asset's entries in two passes (limits joints with the body turn effect first, then the rest and
// the look at ranges), each taking the next joint id of its kind. The joints index the skeleton data, the model of the
// same aid with type 4, by its joint map. Set, keep rotation and freeze joints the model has no joint for are left out
// (the keep rotation and freeze ones still take their memory, in both passes). The original inlines
// dsMemoryContainerConstruct (after clearing the container) and dsList2Insert, and stepped the entries by their sizeOf
// up to the Null entry; the record's entries end where the asset's did.
void skeletonInstConstruct(skeletonInst_s* inst, const uint8_t* aid) {
  ds::dsMemoryContainerConstruct(&inst->jointMemory, kSkeletonJointMemoryUnit);
  ds::dsList2ConstructX(&inst->jointList, sizeof(skeletonJointRef_s), 4, 0);
  ds::dsList2ConstructX(&inst->jointMapList, sizeof(skeletonJointMap_s), 0, 0);
  uint8_t dataAid[8];
  StoreAid(dataAid, (LoadAid(aid) & kAidTypeMask) | kSkeletonDataType);
  const db::dbModel_s* skeletonData = static_cast<const db::dbModel_s*>(asset::assetManOpen_821D1CD0(dataAid));
  inst->refCount = 1;
  for (skeletonLookAt_s& lookAt : inst->lookAt) {
    lookAt.exists = 0;
  }
  const dbSkeleton_s* skeleton = static_cast<const dbSkeleton_s*>(asset::assetManOpen_821D1CD0(aid));
  if (inst->skeletonAssetId != aid) {
    std::memcpy(inst->skeletonAssetId, aid, sizeof(inst->skeletonAssetId));
  }
  uint32_t jointUID = 0;
  uint32_t keepRotationJoints = 0;
  uint32_t freezeJoints = 0;
  for (uint32_t pass = 0; pass < 2 && skeleton != nullptr; ++pass) {
    const bool first = pass == 0;
    for (const dbSkeletonEntry_s& entry : skeleton->entries) {
      const uint32_t type = static_cast<uint32_t>(entry.type);
      skeletonJointCommon_s* joint = nullptr;
      bool add = false;
      switch (entry.type) {
        case dbSkeletonType_e::dbSkeleton_JointLimits:
        case dbSkeletonType_e::dbSkeleton_JointLimitsOffset: {
          const bool offset = entry.type == dbSkeletonType_e::dbSkeleton_JointLimitsOffset;
          const uint32_t assetEffects = offset ? entry.jointLimitsOffset.effectsMask : entry.jointLimits.effectsMask;
          const bool bodyTurn = (assetEffects & kSkeletonEffectBodyTurn) != 0;
          if (bodyTurn != first) {
            break;
          }
          skeletonJointLimitsOffset_s* limits = AllocJoint<skeletonJointLimitsOffset_s>(inst, kLimitsJointSize);
          joint = &limits->common;
          const uint32_t made = offset ? skeletonJointLimitsOffsetInit(limits, &entry.jointLimitsOffset, skeletonData, jointUID) : skeletonJointLimitsOffsetInit2(limits, &entry.jointLimits, skeletonData, jointUID);
          if (made == 0) {
            break;
          }
          ++jointUID;
          add = true;
          break;
        }
        case dbSkeletonType_e::dbSkeleton_JointSet: {
          if (first) {
            break;
          }
          skeletonJointSet_s* set = AllocJoint<skeletonJointSet_s>(inst, kSetJointSize);
          joint = &set->common;
          const dbSkeletonExtra_JointSet_s& asset = entry.jointSet;
          const uint32_t index = skeletonDataJointIndex(skeletonData, asset.jointRef) & 0xFF;
          if (index == kNoJoint) {
            break;
          }
          set->common.jointUID = jointUID;
          ++jointUID;
          set->common.jointId = index;
          set->common.effectsMask = asset.effectsMask;
          set->target = {asset.pitchR, asset.yawR, asset.rollR};
          add = true;
          break;
        }
        case dbSkeletonType_e::dbSkeleton_LookAtRange: {
          if (first) {
            break;
          }
          const dbSkeletonExtra_LookAtRange_s& asset = entry.lookAtRange;
          skeletonLookAt_s& lookAt = inst->lookAt[asset.head];
          lookAt.yawLimitMin = asset.yawLimitMin * ml::kDegreesToRadians;
          lookAt.yawLimitMax = asset.yawLimitMax * ml::kDegreesToRadians;
          const float distance = asset.maxDistance;
          lookAt.maxDistanceSqr = distance * distance;
          lookAt.invertLookAt = static_cast<uint32_t>(asset.invertLookAt);
          lookAt.exists = 1;
          break;
        }
        case dbSkeletonType_e::dbSkeleton_JointKeepRotation:
        case dbSkeletonType_e::dbSkeleton_JointFreeze: {
          joint = AllocJoint<skeletonJointCommon_s>(inst, kSmallJointSize);
          if (first) {
            break;
          }
          const bool keep = entry.type == dbSkeletonType_e::dbSkeleton_JointKeepRotation;
          const uint32_t index = skeletonDataJointIndex(skeletonData, keep ? entry.jointKeepRotation.jointRef : entry.jointFreeze.jointRef) & 0xFF;
          if (index == kNoJoint) {
            break;
          }
          if (keep) {
            joint->jointUID = keepRotationJoints;
            ++keepRotationJoints;
            joint->effectsMask = 0;
          } else {
            joint->jointUID = freezeJoints;
            ++freezeJoints;
            joint->effectsMask = kSkeletonEffectFreeze;
          }
          joint->jointId = index;
          add = true;
          break;
        }
        default:
          break;
      }
      if (add) {
        skeletonJointRef_s* ref = static_cast<skeletonJointRef_s*>(ds::dsList2Insert(&inst->jointList));
        ref->type = type;
        ref->joint = joint;
        inst->validEffects |= joint->effectsMask;
      }
    }
  }
  asset::assetManCloseData(skeleton);
  asset::assetManCloseData(skeletonData);
}
DETIP_NATIVE(sub_82283AA0, skeletonInstConstruct);

// skeletonInstDestruct(inst): the joint memory, the joint maps and both lists freed. The original inlines
// dsList2Destruct.
void skeletonInstDestruct(skeletonInst_s* inst) {
  ds::dsMemoryContainerDestruct(&inst->jointMemory);
  for (skeletonJointMap_s& map : Blocks<skeletonJointMap_s>(inst->jointMapList)) {
    anim::animJointMapFree(&map.jointMap);
  }
  ds::dsList2Destruct(&inst->jointMapList);
  ds::dsList2Destruct(&inst->jointList);
  inst->validEffects = 0;
  inst->refCount = -1;
}
DETIP_NATIVE(sub_82283F80, skeletonInstDestruct);

// skeletonInstCreateJointMap(inst, effects): the joint map of exactly these effects, made on first use with the joints
// that have any of them, each with its effect type's callback (the joint as its user data). The original inlines
// dsList2Insert.
skeletonJointMap_s* skeletonInstCreateJointMap(skeletonInst_s* inst, uint32_t effects) {
  for (skeletonJointMap_s& map : Blocks<skeletonJointMap_s>(inst->jointMapList)) {
    if (static_cast<int32_t>(map.effectsMask) == static_cast<int32_t>(effects)) {
      return &map;
    }
  }
  skeletonJointMap_s* map = static_cast<skeletonJointMap_s*>(ds::dsList2Insert(&inst->jointMapList));
  map->jointMap.indices = nullptr;
  map->jointMap.callbacks = nullptr;
  map->jointMap.userdata = nullptr;
  map->effectsMask = effects;
  for (const skeletonJointRef_s& entry : Blocks<const skeletonJointRef_s>(inst->jointList)) {
    skeletonJointCommon_s* joint = entry.joint;
    if ((joint->effectsMask & effects) == 0) {
      continue;
    }
    skeletonJointCallback callback = nullptr;
    switch (entry.type) {
      case kSkeletonJointLimitsOffset2:
      case kSkeletonJointLimitsOffset:
        callback = skeletonJointLimitsOffsetCallback;
        break;
      case kSkeletonJointSet:
        callback = skeletonJointSetCallback;
        break;
      case kSkeletonJointKeepRotation:
        continue;
      case kSkeletonJointFreeze:
        callback = skeletonJointFreezeCallback;
        break;
      default:
        break;
    }
    anim::meCreateSpaceInListsForFirstTime(&map->jointMap, joint->jointId & 0xFFFF, callback, joint);
  }
  return map;
}
DETIP_NATIVE(sub_82284070, skeletonInstCreateJointMap);

// skeletonJointEffectRef_Serialise(stream, ref): the joint pointer. Returns 1.
int32_t skeletonJointEffectRef_Serialise(serialise::serialiseStream_s* stream, skeletonJointRef_s* ref) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonJointRef_s));
  RWPointer(stream, &ref->joint, "jointEffectData");
  return 1;
}
DETIP_NATIVE(sub_822841F8, skeletonJointEffectRef_Serialise);

// skeletonJointMap_Serialise(stream, map): only the effects mask, its result not kept. Returns 1.
int32_t skeletonJointMap_Serialise(serialise::serialiseStream_s* stream, skeletonJointMap_s* map) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(skeletonJointMap_s));
  RWIntLeaveSuccess(stream, &map->effectsMask, "effectsMask");
  return 1;
}
DETIP_NATIVE(sub_82284250, skeletonJointMap_Serialise);

}  // namespace detip::native::skeleton
