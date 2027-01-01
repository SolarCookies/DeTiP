// scene_pinata_target, native: the targets of the pinata garden (what animals go to: a land circle, a path, a perch),
// held through counted handles of the target workspace's handle workspace, and saved and loaded. It also holds the
// unoccupied position search near a source point the targets and animals pick their spots with.

#include "game/scene/scene_pinata_target.h"

#include "game/astar/astar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The handle a handle field holds released through the workspace (dsHandleCompare) and the field cleared.
void ReleaseHandle(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleCompare(targets->handleWorkspace, &handle);
  *field = handle;
}

// The handle a handle field holds deleted through the workspace (dsHandleDelete): its unit loses the object at once.
void DeleteHandle(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* field) {
  ds::dsHandleUnit_s* handle = *field;
  ds::dsHandleDelete(targets->handleWorkspace, &handle);
  *field = handle;
}

// The target block given back to the target page list (dsPageListRemove, inlined): one more free block, its in use
// word cleared and its queue node put at the front of the free queue.
void FreeTargetBlock(scenePinataTargetWorkspace_s* targets, scenePinataTargetUnion_s* target) {
  ds::dsPageList_s& list = targets->targetList;
  ds::dsLinkedQueueNode_s* const node = ds::PageListFreeNode(target);
  ++list.numFreeBlocks;
  target->target.owner = nullptr;
  if (list.freeListSentinel.last == nullptr) {
    list.freeListSentinel.last = node;
  }
  node->next = list.freeListSentinel.first;
  list.freeListSentinel.first = node;
}

}  // namespace

// scenePinataTargetGroupHandleCopy(targets, src, dst): *dst made to hold the handle *src holds: the old one released,
// the new one counted (a null source releases without copying).
void scenePinataTargetGroupHandleCopy(scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* src, scenePinataTargetHandle_s* dst) {
  ds::dsHandleUnit_s* const handle = *src;
  ds::dsHandleUnit_s* const old = *dst;
  if (handle == old) {
    return;
  }
  if (old != nullptr) {
    ReleaseHandle(targets, dst);
  }
  if (handle != nullptr) {
    ++handle->refCount;
    *dst = handle;
  }
}
DETIP_NATIVE(sub_82547BF8, scenePinataTargetGroupHandleCopy);

// scenePinataTargetRemove(targets, handle): the target the handle holds deleted with its handle and given back to the
// target page list.
void scenePinataTargetRemove(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handle) {
  ds::dsHandleUnit_s* const held = *handle;
  if (held == nullptr) {
    return;
  }
  scenePinataTargetUnion_s* const target = static_cast<scenePinataTargetUnion_s*>(held->object.get());
  if (target == nullptr) {
    return;
  }
  DeleteHandle(targets, handle);
  FreeTargetBlock(targets, target);
}
DETIP_NATIVE(sub_82548730, scenePinataTargetRemove);

namespace {

// The vertex path branch types and directions the availability tests know.
constexpr int32_t kBranchTypeCrowded = 5;  // a crowded path: an avatar of size 1 takes 2 places, of size 2 takes 4
constexpr int32_t kDirectionAny = 5;
constexpr int32_t kNoPath = -1;

// The room a crowded path's branch is taken to have when its free count is its maximum.
constexpr int32_t kRoomWhenEmpty = 4;

// The state of the branch of the vertex path node a path target stands on (its index already checked).
avatar::avatarVertexPathBranch_s* PathBranch(const scenePinataTargetUnion_s* target, int32_t index) {
  avatar::avatarInst_s* const avatar = target->target.owner;
  const db::dbVertexPathNode_s* const node = &avatar::avatarInstGetVertexPathData(avatar)->vertexNodeList[index];
  return avatar::avatarInstGetVertexPathBranch(avatar, node->pathId);
}

// The perch of a perch target, null when its avatar has no perch list. Retail quirk: the original then reads the
// perch's fields at guest address 0, which hold 0; the callers read a null perch's fields as 0.
const avatar::avatarVertexPathPerch_s* Perch(const scenePinataTargetUnion_s* target, int32_t index) {
  const ds::dsList_s* const perches = avatar::avatarInstGetPerchList(target->target.owner);
  if (perches == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(perches->base + static_cast<int32_t>(perches->blockSize) * index);
}

// A perch's occupant and disabled word, 0 for a null perch (see Perch).
avatar::avatarInst_s* PerchOccupant(const avatar::avatarVertexPathPerch_s* perch) {
  return perch != nullptr ? avatar::avatarVertexPathPerchGetOccupiedBy(perch) : nullptr;
}

int32_t PerchIsDisabled(const avatar::avatarVertexPathPerch_s* perch) {
  return perch != nullptr ? avatar::avatarVertexPathPerchGetIsDisabled(perch) : 0;
}

// The target a handle holds. Retail quirk: for an empty handle the original carries on with target 0 and reads its
// internal type at guest address 0x18, which holds 0; TypeInternal gives that.
const scenePinataTargetUnion_s* HeldTarget(const scenePinataTargetHandle_s* handle) {
  const ds::dsHandleUnit_s* const held = *handle;
  return held != nullptr ? static_cast<const scenePinataTargetUnion_s*>(held->object.get()) : nullptr;
}

int32_t TypeInternal(const scenePinataTargetUnion_s* target) {
  return target != nullptr ? target->target.typeInternal : kScenePinataTargetLandCircle;
}

}  // namespace

// scenePinataTargetIsAvailableEx(target, size): whether an avatar of the size can use the target: big enough (its size
// at least size), not disabled, and for a path with room for it (a crowded path takes 2 for size 1 and 4 for size 2;
// the room is the branch's free count unless that is its maximum, then 4); a perch must be free.
int32_t scenePinataTargetIsAvailableEx(const scenePinataTargetUnion_s* target, int32_t size) {
  if (target->target.size < size) {
    return 0;
  }
  if (scenePinataTargetIsDisabledEx(target) != 0) {
    return 0;
  }
  const int32_t kind = target->target.typeInternal;
  if (kind == kScenePinataTargetPathNode) {
    const int32_t index = target->nodeIndex;
    if (index == kNoPath) {
      return 0;
    }
    const avatar::avatarVertexPathBranch_s* const branch = PathBranch(target, index);
    int32_t needed = 1;
    if (avatar::avatarVertexPathBranchGetType(branch) == kBranchTypeCrowded && size != 0) {
      if (size == 1) {
        needed = 2;
      } else if (size == 2) {
        needed = 4;
      }
    }
    const int32_t freeCount = avatar::avatarVertexPathBranchGetFreeCount(branch);
    const int32_t room = freeCount != avatar::avatarVertexPathBranchGetMaxFreeCount(branch) ? freeCount : kRoomWhenEmpty;
    return room < needed ? 0 : 1;
  }
  if (kind == kScenePinataTargetPerch) {
    const int32_t index = target->perch.perchIndex;
    if (index < 0) {
      return 1;
    }
    return PerchOccupant(Perch(target, index)) != nullptr ? 0 : 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82548B18, scenePinataTargetIsAvailableEx);

// scenePinataTargetGetFirstOccupant(handle) (name proposed): the first avatar on the held target: the first occupant
// of a path's branch, a perch's occupant, else null.
avatar::avatarInst_s* scenePinataTargetGetFirstOccupant(const scenePinataTargetHandle_s* handle) {
  const scenePinataTargetUnion_s* const target = HeldTarget(handle);
  const int32_t kind = TypeInternal(target);
  if (kind == kScenePinataTargetPathNode) {
    const int32_t index = target->nodeIndex;
    if (index == kNoPath) {
      return nullptr;
    }
    const ds::dsList_s* const occupants = avatar::avatarVertexPathBranchGetOccupiedList(PathBranch(target, index));
    if (occupants == nullptr || !(static_cast<int32_t>(occupants->listSize) > 0)) {
      return nullptr;
    }
    return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(occupants->base.get());
  }
  if (kind == kScenePinataTargetPerch) {
    const int32_t index = target->perch.perchIndex;
    if (index < 0) {
      return nullptr;
    }
    return PerchOccupant(Perch(target, index));
  }
  return nullptr;
}
DETIP_NATIVE(sub_82548C60, scenePinataTargetGetFirstOccupant);

// scenePinataTargetGetRoom(handle) (name proposed): what the held target has room for: 1 for a land circle, a path's
// branch's free count, 1 for a free perch, else 0.
int32_t scenePinataTargetGetRoom(const scenePinataTargetHandle_s* handle) {
  const scenePinataTargetUnion_s* const target = HeldTarget(handle);
  const uint32_t kind = static_cast<uint32_t>(TypeInternal(target));
  if (kind < static_cast<uint32_t>(kScenePinataTargetPathNode)) {
    return 1;
  }
  if (kind == static_cast<uint32_t>(kScenePinataTargetPathNode)) {
    const int32_t index = target->nodeIndex;
    if (index == kNoPath) {
      return 0;
    }
    return avatar::avatarVertexPathBranchGetFreeCount(PathBranch(target, index));
  }
  if (kind >= 3) {
    return 0;
  }
  const int32_t index = target->perch.perchIndex;
  if (index < 0) {
    return 0;
  }
  return PerchOccupant(Perch(target, index)) == nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82548D30, scenePinataTargetGetRoom);

// scenePinataTargetIsPathDirectionValid(handle, dir): whether a path target can be used in direction dir: its branch's
// direction must be any (5) or the one dir gives for its type (types 2 and 4: 1 unless dir is 2; type 11: 0; others: 1
// when dir is 2). Land circles, perches and empty handles are not.
int32_t scenePinataTargetIsPathDirectionValid(const scenePinataTargetHandle_s* handle, int32_t dir) {
  const ds::dsHandleUnit_s* const held = *handle;
  if (held == nullptr) {
    return 0;
  }
  const scenePinataTargetUnion_s* const target = static_cast<const scenePinataTargetUnion_s*>(held->object.get());
  if (target == nullptr || target->target.typeInternal != kScenePinataTargetPathNode) {
    return 0;
  }
  const int32_t index = target->nodeIndex;
  if (index == kNoPath) {
    return 0;
  }
  const avatar::avatarVertexPathBranch_s* const branch = PathBranch(target, index);
  const int32_t direction = avatar::avatarVertexPathBranchGetCurrentDirection(branch);
  int32_t allowed = 0;
  switch (static_cast<uint32_t>(avatar::avatarVertexPathBranchGetType(branch))) {
    case 2:
    case 4:
      allowed = dir != 2 ? 1 : 0;
      break;
    case 11:
      allowed = 0;
      break;
    default:
      allowed = dir == 2 ? 1 : 0;
      break;
  }
  return direction == allowed || direction == kDirectionAny ? 1 : 0;
}
DETIP_NATIVE(sub_82548DE8, scenePinataTargetIsPathDirectionValid);

// scenePinataTargetIsDisabledEx(target): whether the target is disabled: its path's branch or its perch says so, or
// else its group is not enabled. Retail quirk: a path without a node and a perch of an avatar without perches read
// their flag at guest address 0, which holds 0.
int32_t scenePinataTargetIsDisabledEx(const scenePinataTargetUnion_s* target) {
  const int32_t kind = target->target.typeInternal;
  if (kind == kScenePinataTargetPathNode) {
    const int32_t index = target->nodeIndex;
    if (index != kNoPath && avatar::avatarVertexPathBranchGetIsDisabled(PathBranch(target, index)) != 0) {
      return 1;
    }
  } else if (kind == kScenePinataTargetPerch) {
    if (PerchIsDisabled(Perch(target, target->perch.perchIndex)) != 0) {
      return 1;
    }
  }
  return target->target.group->isEnabled == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82548EF0, scenePinataTargetIsDisabledEx);

// scenePinataTargetTypeFilter(type, filter): whether a target type passes one of the sixteen filters (a mask test or
// one exact type each; filter 0 passes everything, an unknown one nothing).
uint32_t scenePinataTargetTypeFilter(uint32_t type, uint32_t filter) {
  switch (filter) {
    case 0:
      return 1;
    case 1:
      return type & 0xC3;
    case 2:
      return type & 0xCFF8;
    case 3:
    case 8:
      return type & 0x2;
    case 4:
      return type & 0x82;
    case 5:
      return type == 64 ? 1 : 0;
    case 6:
      return type == 16 ? 1 : 0;
    case 7:
      return type == 1 ? 1 : 0;
    case 9:
      return type == 1024 ? 1 : 0;
    case 10:
      return type & 0x80;
    case 11:
      return type == 8192 ? 1 : 0;
    case 12:
      return type == 16384 ? 1 : 0;
    case 13:
      return type == 32768 ? 1 : 0;
    case 14:
      return type & 0x50;
    case 15:
      return type == 8 ? 1 : 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82548FB0, scenePinataTargetTypeFilter);

// scenePinataTargetUnion_Serialise(stream, target): the target, then what its internal type adds: a land circle's
// radius, a path node's index, or a perch's locator and perch index. Returns 1.
int32_t scenePinataTargetUnion_Serialise(serialise::serialiseStream_s* stream, scenePinataTargetUnion_s* target) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTargetUnion_s));
  scenePinataTarget_Serialise(stream, &target->target);
  const int32_t type = target->target.typeInternal;
  if (type == kScenePinataTargetLandCircle) {
    RWFloat(stream, &target->radius, "radius");
  } else if (type == kScenePinataTargetPathNode) {
    RWInt(stream, &target->nodeIndex, "nodeIndex");
  } else if (type == kScenePinataTargetPerch) {
    RWPointer(stream, &target->perch.locator, "locator");
    RWInt(stream, &target->perch.perchIndex, "perchIndex");
  }
  return 1;
}
DETIP_NATIVE(sub_82549110, scenePinataTargetUnion_Serialise);

// scenePinataTarget_Serialise(stream, target): its owner and group pointers, its position and its four type words,
// whose results the stream does not keep. Returns 1.
int32_t scenePinataTarget_Serialise(serialise::serialiseStream_s* stream, scenePinataTarget_s* target) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTarget_s));
  RWPointer(stream, &target->owner, "owner");
  RWPointer(stream, &target->group, "group");
  RWStructure(stream, &target->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWIntLeaveSuccess(stream, &target->type, "type");
  RWIntLeaveSuccess(stream, &target->typeInternal, "typeInternal");
  RWIntLeaveSuccess(stream, &target->size, "size");
  RWIntLeaveSuccess(stream, &target->positionType, "positionType");
  return 1;
}
DETIP_NATIVE(sub_82549290, scenePinataTarget_Serialise);

namespace {

// The grab flags of sceneAStarListGrabUnoccupiedNodes this search sets: 0x40 asks for the costly only grab (flag 0x20)
// instead of the cheap only one (flag 0x01); a cheap only grab that finds nothing is not tried again.
constexpr uint32_t kGrabCheapOnly = 0x01;
constexpr uint32_t kGrabCostlyOnly = 0x20;
constexpr uint32_t kGrabCostlyRequest = 0x40;

constexpr float kJitterRange = 15.2f;  // 0x82161994
constexpr float kJitterHalf = 7.6f;    // 0x82161990

// A position component moved by a random amount in -7.6..7.6 (the seed stepped once).
float Jitter(float value) {
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  return value + unit * kJitterRange - kJitterHalf;
}

}  // namespace

// sceneAStarGetUnoccupiedPositionWithinRadiusSource(aStarWorkspace, position, source, radiusMin, radiusMax, region,
// ownRegion, out, flags, tag, freeSpaceRadius, surfaceTable, jitter, closest): a free A* node between the radii of
// source written to out (the node nearest source when closest is set, else a random one, moved up to 7.6 along x and
// z when jitter is set), then put on the floor. A costly only grab (flag 0x40) that finds nothing falls back to the
// plain one unless flag 0x01 is set. Returns meGetFloorPosition's result, 0 when no node is free.
int32_t sceneAStarGetUnoccupiedPositionWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t jitter, uint32_t closest) {
  const uint32_t firstFlags = (flags & kGrabCostlyRequest) != 0 ? flags | kGrabCostlyOnly : flags | kGrabCheapOnly;
  astar::aStarNodeList_s* list = sceneAStarListGrabUnoccupiedNodes(aStarWorkspace, nullptr, position, source, radiusMin, radiusMax, region, ownRegion, firstFlags, tag, freeSpaceRadius, surfaceTable);
  if (list == nullptr) {
    if ((flags & kGrabCheapOnly) != 0) {
      return 0;
    }
    list = sceneAStarListGrabUnoccupiedNodes(aStarWorkspace, nullptr, position, source, radiusMin, radiusMax, region, ownRegion, flags, tag, freeSpaceRadius, surfaceTable);
    if (list == nullptr) {
      return 0;
    }
  }
  const uint16_t* entry = nullptr;
  if (closest != 0) {
    entry = support::supportAStarNodeListGetClosestUnitToPoint(list, source);
  } else {
    const uint16_t count = list->nodeList.listSize;
    const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
    const int32_t index = ml::fpu::ConvertToInt32TowardZero(unit * static_cast<float>(static_cast<int32_t>(count)));
    entry = reinterpret_cast<const uint16_t*>(list->nodeList.base.get()) + index;
  }
  const astar::aStarData_s* const data = list->data;
  const uint32_t node = static_cast<uint32_t>(*entry) >> astar::kNodeListUnitNodeShift;
  const astar::aStarNodeData_s* const nodeData = reinterpret_cast<const astar::aStarNodeData_s*>(data->nodes + node * data->nodeStride);
  *out = nodeData->position;
  if (jitter != 0) {
    out->x = Jitter(out->x);
    out->z = Jitter(out->z);
  }
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
  return meGetFloorPosition(aStarWorkspace, out);
}
DETIP_NATIVE(sub_8225C438, sceneAStarGetUnoccupiedPositionWithinRadiusSource);

// The target page list's block size: a target with the largest of its kinds' fields.
uint32_t scenePinataTargetSize() {
  return static_cast<uint32_t>(sizeof(scenePinataTargetUnion_s));
}

}  // namespace detip::native::scene
