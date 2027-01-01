// scene_pinata_target_group, native: groups of targets (a handle per target in a list), created and walked, their
// targets registered and unregistered, saved and loaded, and a target's position brought up to date from what it
// stands on.

#include "game/scene/scene_pinata_target.h"

#include <algorithm>
#include <cmath>

#include "game/astar/astar_types.h"
#include "game/avatar/avatar_message_support.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The blocks a group's target list grows by.
constexpr int32_t kTargetListGrowBy = 4;

// A new handle on `held` from the workspace's handles, counted once.
ds::dsHandleUnit_s* NewHandle(scenePinataTargetWorkspace_s* targets, void* held) {
  ds::dsHandleUnit_s* const handle = static_cast<ds::dsHandleUnit_s*>(ds::dsPageListInsert(&targets->handleWorkspace->handleMemory));
  handle->object = held;
  handle->refCount = 1;
  return handle;
}

// The object a handle field holds, null for an empty handle.
void* HeldObject(const scenePinataTargetHandle_s* field) {
  const ds::dsHandleUnit_s* const held = *field;
  return held != nullptr ? held->object.get() : nullptr;
}

// The scene's target workspace (the pinata workspace's +2004). The original tests it for null, which it never is.
scenePinataTargetWorkspace_s* SceneTargets(app::appScene_s* scene) {
  return &scene->game->targets;
}

}  // namespace

// scenePinataTargetGroupCreate(targets, handleOut, owner, groupType, allocSize): a new group (cleared) from the group
// page list with its owner and type, enabled, and its target list (made with allocSize, then growing by 4), and
// *handleOut a new handle on it; the handle.
ds::dsHandleUnit_s* scenePinataTargetGroupCreate(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handleOut, avatar::avatarInst_s* owner, int32_t groupType, int32_t allocSize) {
  scenePinataTargetGroupUnit_s* const group = static_cast<scenePinataTargetGroupUnit_s*>(ds::dsPageListInsert(&targets->groupList));
  gl::glMemClear1(group, 0, sizeof(scenePinataTargetGroupUnit_s));
  group->owner = owner;
  group->groupType = groupType;
  group->isEnabled = 1;
  ds::dsList2ConstructX(&group->targetList, sizeof(scenePinataTargetHandle_s), allocSize, 0);
  group->targetList.allocSize = kTargetListGrowBy;
  ds::dsHandleUnit_s* const handle = NewHandle(targets, group);
  *handleOut = handle;
  return handle;
}
DETIP_NATIVE(sub_82547578, scenePinataTargetGroupCreate);

// scenePinataTargetGroupRegisterTarget(targets, group, target): a new handle on the target added to the group's list;
// the list slot.
scenePinataTargetHandle_s* scenePinataTargetGroupRegisterTarget(scenePinataTargetWorkspace_s* targets, scenePinataTargetGroupUnit_s* group, scenePinataTargetUnion_s* target) {
  scenePinataTargetHandle_s* const slot = static_cast<scenePinataTargetHandle_s*>(ds::dsList2Insert(&group->targetList));
  *slot = NewHandle(targets, target);
  return slot;
}
DETIP_NATIVE(sub_82547C50, scenePinataTargetGroupRegisterTarget);

// scenePinataTargetGroupUnregisterTarget(targets, groupHandle, targetHandle): the target's handle taken out of the
// group's list; a target that belongs to the group is removed too. Retail quirk: an empty target handle reads its
// group at guest address 4, which holds 0, so it is only taken out of the list.
void scenePinataTargetGroupUnregisterTarget(scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, const scenePinataTargetHandle_s* targetHandle) {
  scenePinataTargetGroupUnit_s* const group = static_cast<scenePinataTargetGroupUnit_s*>(HeldObject(groupHandle));
  if (group == nullptr) {
    return;
  }
  ds::dsHandleUnit_s* const handle = *targetHandle;
  scenePinataTargetHandle_s* const end = reinterpret_cast<scenePinataTargetHandle_s*>(group->targetList.top.get());
  for (scenePinataTargetHandle_s* slot = reinterpret_cast<scenePinataTargetHandle_s*>(group->targetList.base.get()); slot < end; ++slot) {
    if (slot->get() != handle) {
      continue;
    }
    const scenePinataTargetUnion_s* const target = handle != nullptr ? static_cast<const scenePinataTargetUnion_s*>(handle->object.get()) : nullptr;
    if (target != nullptr && group == target->target.group) {
      scenePinataTargetRemove(targets, slot);
    }
    ds::dsList2RemoveBlockQuick(&group->targetList, slot);
    return;
  }
}
DETIP_NATIVE(sub_82547CB0, scenePinataTargetGroupUnregisterTarget);

// scenePinataTargetGroupGetFirst(list, iter): the iterator set on the page list's first unit, before its first block,
// and the first group that holds something (an owner or a type); null when there is none.
scenePinataTargetGroupUnit_s* scenePinataTargetGroupGetFirst(ds::dsPageList_s* list, ds::dsPageListIter_s* iter) {
  ds::dsMemoryContainerUnit_s* const unit = &list->memoryContainer.firstUnit;
  iter->unit = unit;
  uint8_t* const current = unit->base;
  iter->data = current;
  if (current == nullptr || !(current < unit->top.get())) {
    return nullptr;
  }
  iter->data = current - list->blockSize;
  scenePinataTargetGroupUnit_s* group = reinterpret_cast<scenePinataTargetGroupUnit_s*>(ds::dsPageListGetFirst(list, iter));
  while (group != nullptr && group->owner == nullptr && group->groupType == 0) {
    group = reinterpret_cast<scenePinataTargetGroupUnit_s*>(ds::dsPageListGetFirst(list, iter));
  }
  return group;
}
DETIP_NATIVE(sub_82547D58, scenePinataTargetGroupGetFirst);

// scenePinataTargetSerialise(stream, handle, group, scene): one target behind a handle saved or loaded. A read makes a
// cleared target and a new handle (counted once) for it; a write only saves a target of the group. The handle's
// address is saved for the pointers to it. Returns 1.
int32_t scenePinataTargetSerialise(serialise::serialiseStream_s* stream, scenePinataTargetHandle_s* handle, const scenePinataTargetGroupUnit_s* group, app::appScene_s* scene) {
  using namespace serialise;
  constexpr uint32_t kNodeTarget = static_cast<uint32_t>(-26522);
  scenePinataTargetWorkspace_s* const targets = SceneTargets(scene);
  const bool reading = stream->streamType == kStreamRead;
  scenePinataTargetUnion_s* target = nullptr;
  if (reading) {
    target = static_cast<scenePinataTargetUnion_s*>(ds::dsPageListInsert(&targets->targetList));
    gl::glMemClear1(target, 0, sizeof(scenePinataTargetUnion_s));
  } else {
    if (handle->get() == nullptr) {
      return 1;
    }
    // Retail quirk: a handle that holds nothing reads the group at guest address 4, which holds 0: nothing is saved.
    target = static_cast<scenePinataTargetUnion_s*>(HeldObject(handle));
    if (target == nullptr || target->target.group != group) {
      return 1;
    }
  }
  RWStructure(stream, target, "name", kNodeTarget, 1, scenePinataTargetUnion_Serialise);
  if (reading) {
    *handle = NewHandle(targets, target);
  }
  serialiseStreamRW_AddressX(stream, handle->get(), "targetHandle");
  return 1;
}
DETIP_NATIVE(sub_825479B8, scenePinataTargetSerialise);

namespace {

constexpr uint32_t kNodeGroup = static_cast<uint32_t>(-26521);

// The free spot search of the group update: how far from the node it looks, the flags it grabs with, the surface it
// takes as solid and the target types it moves.
constexpr float kOneCost = 1.0f;      // 1.0, every surface's cost
constexpr float kSpotRadius = 48.0f;  // 0x82161844
constexpr float kMinHeight = 20.0f;   // 0x8215C718
constexpr uint32_t kSpotFlags = 0x40;
constexpr uint32_t kSpotSolidSurface = 21;
constexpr int32_t kRegionGarden = 3;  // the garden's home region
constexpr int32_t kGroupTypeOnPath = 1;
constexpr int32_t kPositionNearNode = 2;

// The target types whose node is moved to a free spot near it, and the one kept above the ground by its owner's reach.
constexpr int32_t kTargetTypeNearA = 16;
constexpr uint32_t kTargetTypeNearB = 0x8000;
constexpr int32_t kTargetTypeNearC = 8;
constexpr int32_t kTargetTypeAboveGround = 0x2000;

// The node's position in the graph.
const ml::mlVec* NodePos(const sceneAStarWorkspace_s* aStar, int32_t node) {
  const astar::aStarData_s* const data = aStar->data;
  return reinterpret_cast<const ml::mlVec*>(data->nodes + static_cast<int32_t>(data->nodeStride) * node);
}

// The garden's home region in the owner's scene, null when it lists none.
const sceneRegion_s* GardenRegionOf(app::appScene_s* scene) {
  const ds::dsList2_s& regions = garden::gardenMainGetScene(scene->game->garden)->region.regionList;
  const uint8_t* const end = regions.top;
  for (const uint8_t* region = regions.base; region < end; region += regions.blockSize) {
    if (static_cast<int32_t>(sceneRegionGetKind(reinterpret_cast<const sceneRegion_s*>(region))) == kRegionGarden) {
      return reinterpret_cast<const sceneRegion_s*>(region);
    }
  }
  return nullptr;
}

// The target moved to a free spot within 48 of its node (searching from the garden's home region when its type must
// start there), unless its group keeps to the path. Returns false when the target takes the path's own position.
bool MoveNearNode(scenePinataTargetUnion_s* target, sceneAStarWorkspace_s* aStar, app::appScene_s* scene, int32_t node) {
  astar::aStarSurfaceTable_s surfaces;
  for (float& cost : surfaces.costs) {
    cost = kOneCost;
  }
  surfaces.transitionCost = 0.0f;
  surfaces.transitionMask = nullptr;
  surfaces.costs[kSpotSolidSurface] = 0.0f;
  const sceneRegion_s* region = nullptr;
  if (support::supportPinataTargetTypeStartOfPathMustBeInGarden(target->target.type) != 0) {
    region = GardenRegionOf(scene);
  }
  const ml::mlVec source = *NodePos(aStar, node);
  ml::mlVec spot;
  const int32_t found = sceneAStarGetUnoccupiedPositionWithinRadiusSource(aStar, nullptr, &source, 0.0f, kSpotRadius, region, nullptr, &spot, kSpotFlags, 0, 0.0f, &surfaces, 0, 1);
  ds::dsBitArray_s* const allocated = surfaces.transitionMask;
  if (allocated != nullptr) {
    gl::glMemFree(allocated);
    surfaces.transitionMask = nullptr;
  }
  if (found == 0 || target->target.group->groupType == kGroupTypeOnPath) {
    return false;
  }
  target->target.pos = spot;
  return true;
}

}  // namespace

// scenePinataTargetGroupSerialiseX(stream, handle, scene, name): one group saved or loaded with its targets. A read
// finds the group's node first (none: nothing to load) and makes a cleared group with a new handle on it; a write
// saves the group the handle holds (none: nothing to save). The handle's address is saved for the pointers to it.
// Returns 0 when the scene has no target workspace, else 1.
int32_t scenePinataTargetGroupSerialiseX(serialise::serialiseStream_s* stream, scenePinataTargetHandle_s* handle, app::appScene_s* scene, const char* name) {
  using namespace serialise;
  scenePinataTargetWorkspace_s* const targets = SceneTargets(scene);
  const bool reading = stream->streamType == kStreamRead;
  if (targets == nullptr) {
    return 0;
  }
  scenePinataTargetGroupUnit_s* group = nullptr;
  if (reading) {
    if (serialiseStreamReadFindStructureNodeX(stream, kNodeGroup, name, 1) == nullptr) {
      return 1;
    }
    group = static_cast<scenePinataTargetGroupUnit_s*>(ds::dsPageListInsert(&targets->groupList));
    gl::glMemClear1(group, 0, sizeof(scenePinataTargetGroupUnit_s));
  } else {
    if (handle->get() == nullptr) {
      return 1;
    }
    group = static_cast<scenePinataTargetGroupUnit_s*>(HeldObject(handle));
  }
  if (serialiseStreamRW_BeginStructureX(stream, group, name, kNodeGroup, 1) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTargetGroupUnit_s));
    RWPointer(stream, &group->owner, "owner");
    RWIntLeaveSuccess(stream, &group->groupType, "groupType");
    RWBool(stream, &group->isEnabled, "isEnabled");
    ds::dsList2_s* const list = &group->targetList;
    for (uint8_t* slot = ds::dsList2SerialiseInitX(stream, list, sizeof(scenePinataTargetHandle_s), "targetList"); slot != nullptr; slot = ds::dsList2SerialiseLoopX(stream, list, slot)) {
      scenePinataTargetSerialise(stream, reinterpret_cast<scenePinataTargetHandle_s*>(slot), group, scene);
    }
    RWByte(stream, &group->disableMask, "disableMask");
    scenePinataTargetGroupSphere_s* const sphere = &group->boundingSphere;
    if (serialiseStreamRW_BeginStructureX(stream, sphere, "boundingSphere", kNodeSubStructure, 0) != 0) {
      serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataTargetGroupSphere_s));
      RWStructure(stream, &sphere->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
      RWFloat(stream, &sphere->radius, "radius");
      serialiseStreamRW_EndStructureX2(stream);
    } else {
      serialiseStreamRW_Failed(stream, sphere, sizeof(scenePinataTargetGroupSphere_s));
    }
    serialiseStreamRW_EndStructureX2(stream);
  }
  if (reading) {
    *handle = NewHandle(targets, group);
  }
  serialiseStreamRW_AddressX(stream, handle->get(), "groupHandle");
  return 1;
}
DETIP_NATIVE(sub_825475F8, scenePinataTargetGroupSerialiseX);

// scenePinataTargetGroupUpdate(targets, handle, basis, pose, nodes, count, replay): the position of the target behind
// a handle brought up to date (a handle that holds nothing is released). A perch takes its locator's position. A path
// node target of a near type is put on a free spot near its node: the node is looked up from its position, or taken
// from `nodes` when replaying; a local owner's node is appended to `nodes` (`count` counts them). Every other path node
// target, or one whose spot was not found, takes the path's node position, kept 20 and the owner's reach above the
// ground for the above ground type. The basis and pose are not read.
void scenePinataTargetGroupUpdate(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handle, [[maybe_unused]] const ml::mlMtx44* basis, [[maybe_unused]] const anim::animPose_s* pose, int32_t* nodes, uint32_t* count, int32_t replay) {
  scenePinataTargetUnion_s* const target = static_cast<scenePinataTargetUnion_s*>(HeldObject(handle));
  if (target == nullptr) {
    ds::dsHandleUnit_s* released = *handle;
    ds::dsHandleCompare(targets->handleWorkspace, &released);
    *handle = released;
    return;
  }
  const int32_t type = target->target.typeInternal;
  if (type != kScenePinataTargetPathNode) {
    // Natively a perch can be without its locator: a mod may have changed the model since the save.
    if (type == kScenePinataTargetPerch && target->perch.locator != nullptr) {
      avatar::avatarModelLocatorGetPosition(target->target.owner, target->perch.locator, &target->target.pos);
    }
    return;
  }
  float reach = 0.0f;
  const int32_t targetType = target->target.type;
  if (target->target.positionType == kPositionNearNode && (targetType == kTargetTypeNearA || static_cast<uint32_t>(targetType) == kTargetTypeNearB || targetType == kTargetTypeNearC)) {
    const avatar::avatarVertexPathNode_s* const pathNode = avatar::avatarVertexPathGetNodePosPtr(target->target.owner, target->nodeIndex);
    app::appScene_s* const scene = avatar::avatarInstGetScene(target->target.owner);
    sceneAStarWorkspace_s* const aStar = &scene->aStar;
    int32_t node = 0;
    if (replay != 0) {
      const uint32_t index = *count;
      node = nodes[index];
      *count = index + 1;
    } else {
      node = sceneAStarGetNodeFromPosition(aStar, avatar::avatarVertexPathNodeGetPosition(pathNode));
    }
    if (nodes != nullptr && avatar::IsLocal(target->target.owner)) {
      nodes[*count] = node;
      ++*count;
    }
    if (node != -1 && replay == 0) {
      if (MoveNearNode(target, aStar, scene, node)) {
        return;
      }
    } else if (replay != 0) {
      // A replayed node is taken as it is, even -1.
      target->target.pos = *NodePos(aStar, node);
      return;
    }
  }
  target->target.pos = *avatar::avatarVertexPathNodeGetPosition(avatar::avatarVertexPathGetNodePosPtr(target->target.owner, target->nodeIndex));
  if (target->target.type != kTargetTypeAboveGround) {
    return;
  }
  avatar::avatarInst_s* const owner = target->target.owner;
  const db::dbModel_s* const model = avatar::avatarInstGetDbModel(owner);
  if (model != nullptr) {
    const db::dbExtent_s* const volume = model->runtime->unit5;
    if (volume != nullptr) {
      const float scaled = avatar::avatarInstGetModelScaleVec(owner)->z * avatar::avatarInstGetScale(owner)->z;
      reach = std::fabs(scaled * volume->boundingSphereRadius);
    }
  }
  const float atLeastReach = std::max(reach, target->target.pos.y);
  target->target.pos.y = std::max(atLeastReach, kMinHeight);
}
DETIP_NATIVE(sub_825487B8, scenePinataTargetGroupUpdate);

// The group page list's block size.
uint32_t scenePinataTargetGroupSize() {
  return static_cast<uint32_t>(sizeof(scenePinataTargetGroupUnit_s));
}

}  // namespace detip::native::scene
