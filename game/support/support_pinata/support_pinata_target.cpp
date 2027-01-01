// support_pinata_target, native: the targets pinatas walk, perch and fly to. A target's type is a bit (8, 16 and up), a
// path vertex's type a small number; these convert between the two and say which target types need the start of their
// path inside the garden or off solid ground, and find, add, update and remove the targets of a group.
//
// A group (scenePinataTargetGroupUnit_s) is held through a counted handle and keeps a handle per target in its target
// list; a target (scenePinataTargetUnion_s) holds its owner, position, type, size (what stage 1 calls its level), its
// position type (its state or direction) and, on a path, the index of its vertex path node.

#include <cstdint>

#include "core/native.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_target.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace world;

// supportPinataTargetGetTypeFromVertexPathType(vertexType): the target type bit of a path vertex type (1 to 9 give 8 to
// 2048, 11 and 12 give 0x4000 and 0x8000), 0 for none.
uint32_t supportPinataTargetGetTypeFromVertexPathType(uint32_t type) {
  switch (type) {
    case 1:
      return 8;
    case 2:
      return 16;
    case 3:
      return 32;
    case 4:
      return 64;
    case 5:
      return 128;
    case 6:
      return 256;
    case 7:
      return 512;
    case 8:
      return 1024;
    case 9:
      return 2048;
    case 11:
      return 0x4000;
    case 12:
      return 0x8000;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A3D40, supportPinataTargetGetTypeFromVertexPathType);

// supportPinataTargetGetVertexPathTypeFromTargetType(targetType): the path vertex type of a target type bit, the
// inverse of supportPinataTargetGetTypeFromVertexPathType, 0 for none.
uint32_t supportPinataTargetGetVertexPathTypeFromTargetType(uint32_t type) {
  switch (type) {
    case 8:
      return 1;
    case 16:
      return 2;
    case 32:
      return 3;
    case 64:
      return 4;
    case 128:
      return 5;
    case 256:
      return 6;
    case 512:
      return 7;
    case 1024:
      return 8;
    case 2048:
      return 9;
    case 0x4000:
      return 11;
    case 0x8000:
      return 12;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A3DF8, supportPinataTargetGetVertexPathTypeFromTargetType);

// supportPinataTargetTypeStartOfPathMustBeInGarden(targetType): the path to a target of this type must start inside
// the garden.
int32_t supportPinataTargetTypeStartOfPathMustBeInGarden(int32_t type) {
  switch (static_cast<uint32_t>(type)) {
    case 8:
    case 16:
    case 256:
    case 512:
    case 0x2000:
    case 0x8000:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A4258, supportPinataTargetTypeStartOfPathMustBeInGarden);

// supportPinataTargetTypeStartOfPathMustBeNoneSolid(targetType): the path to a target of this type must start off
// solid ground.
int32_t supportPinataTargetTypeStartOfPathMustBeNoneSolid(int32_t type) {
  switch (static_cast<uint32_t>(type)) {
    case 1:
    case 8:
    case 16:
    case 32:
    case 256:
    case 512:
    case 0x2000:
    case 0x8000:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825A4338, supportPinataTargetTypeStartOfPathMustBeNoneSolid);

namespace {

using Target = scene::scenePinataTargetUnion_s;
using Group = scene::scenePinataTargetGroupUnit_s;
using Entry = Ptr<ds::dsHandleUnit_s>;

constexpr int32_t kTypeClimb = 8;
constexpr int32_t kTypePerch = 1024;
constexpr int32_t kStateAny = 1;
constexpr int32_t kAvailable = 2;
constexpr uint32_t kMayaPerchId = 105;
constexpr float kFloatMax = 3.40282347e38f;  // 0x82161304, FLT_MAX

// The garden region a path start must lie in, and the surface it must not be (water).
constexpr uint32_t kGardenRegion = 3;
constexpr uint8_t kSurfaceWater = 21;

// The class that has no object type, and the object type of the classes that never take a target.
constexpr int32_t kClassAny = 46;
constexpr int32_t kObjTypeNoTarget = 1;

// The group update: the pinata class, the owners of a remote pinata that ask for no remote update, a grown up pinata,
// the body flag that shows the owner (+1053) and the message the group's users are told it is gone with.
constexpr uint32_t kClassPinata = 18;
constexpr int32_t kOwnerNoRemote1 = 8;
constexpr int32_t kOwnerNoRemote2 = 9;
constexpr uint32_t kMaturityAdult = 2;
constexpr uint32_t kBodyVisible = 13;
constexpr uint32_t kMsgTargetsGone = 513;

// The directions a path target is given: one way paths 2, loops 4.
constexpr int32_t kDirectionOneWay = 2;
constexpr int32_t kDirectionLoop = 4;

// The target behind an entry handle, null for a null handle.
Target* EntryTarget(const ds::dsHandleUnit_s* handle) {
  return handle != nullptr ? static_cast<Target*>(handle->object.get()) : nullptr;
}

// The group behind a group handle field.
Group* HandleGroup(const supportPinataTargetHandle_s* field) {
  const ds::dsHandleUnit_s* const handle = *field;
  return handle != nullptr ? static_cast<Group*>(handle->object.get()) : nullptr;
}

// The entries of a group (its target list's handles).
Entry* EntriesBegin(const Group* group) {
  return reinterpret_cast<Entry*>(group->targetList.base.get());
}

Entry* EntriesEnd(const Group* group) {
  return reinterpret_cast<Entry*>(group->targetList.top.get());
}

// The handle a finder hands back: the best entry's, or null.
supportPinataTargetHandle_s* FinderResult(supportPinataTargetHandle_s* out, const Entry* best) {
  *out = best != nullptr ? best->get() : nullptr;
  return out;
}

// A target's vertex path node (the node of its owner's vertex path).
const db::dbVertexPathNode_s& TargetNode(const Target* target) {
  return target->target.owner->_vertexPath.vertexPath->vertexNodeList[target->nodeIndex];
}

// A target's vertex path node's path id.
uint16_t TargetPathId(const Target* target) {
  return TargetNode(target).pathId;
}

// A block given back to a page list (dsPageListRemove, inlined).
void PoolFree(ds::dsPageList_s* pool, void* block) {
  FreePageListBlock(pool, block);
}

// The next group of a page list after iter's, past blocks of no owner and no type, as the finders step.
Group* NextGroup(ds::dsPageList_s* groups, ds::dsPageListIter_s* iter) {
  Group* page = nullptr;
  do {
    page = reinterpret_cast<Group*>(ds::dsPageListGetFirst(groups, iter));
  } while (page != nullptr && page->owner == nullptr && page->groupType == 0);
  return page;
}

}  // namespace

// supportPinataTargetRemoveAll(targets, group): every target of the group removed, its target list destructed, the
// group given back to the groups' page list and the group handle released (the handle's block freed at its last
// count). Retail quirk: a null entry handle reads its target from guest address 4; natively it is passed over.
void supportPinataTargetRemoveAll(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group) {
  Group* const unit = HandleGroup(group);
  if (unit == nullptr) {
    return;
  }
  Entry* const end = EntriesEnd(unit);
  for (Entry* entry = EntriesBegin(unit); entry < end; ++entry) {
    const Target* const target = EntryTarget(*entry);
    if (target != nullptr && target->target.group == unit) {
      scene::scenePinataTargetRemove(targets, entry);
    }
  }
  ds::dsList2Destruct(&unit->targetList);
  PoolFree(&targets->groupList, unit);
  ds::dsHandleUnit_s* const current = *group;
  ds::dsPageList_s* const pool = &targets->handleWorkspace->handleMemory;
  if (current == nullptr) {
    return;
  }
  current->object = nullptr;
  const int32_t count = current->refCount - 1;
  current->refCount = count;
  if (count == 0) {
    PoolFree(pool, current);
  }
  *group = nullptr;
}
DETIP_NATIVE(sub_82547AD8, supportPinataTargetRemoveAll);

// supportPinataTargetFindNearest(out, groups, avatar, level, range, exclude): the climb target (type 8) of the groups'
// pages nearest the avatar within range, of at least the level, not owned by `exclude` and available. A null entry is
// passed over (the original reads low guest memory and then skips it).
supportPinataTargetHandle_s* supportPinataTargetFindNearest(supportPinataTargetHandle_s* out, ds::dsPageList_s* groups, avatar::avatarInst_s* avatar, int32_t level, float range, const avatar::avatarInst_s* exclude) {
  float best = kFloatMax;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  ds::dsPageListIter_s iter{};
  Group* page = scene::scenePinataTargetGroupGetFirst(groups, &iter);
  const Entry* bestEntry = nullptr;
  if (page != nullptr) {
    const float rangeSquared = range * range;
    while (page != nullptr) {
      Entry* const end = EntriesEnd(page);
      for (Entry* entry = EntriesBegin(page); entry < end; ++entry) {
        const Target* const target = EntryTarget(*entry);
        if (target == nullptr || target->target.size < level || target->target.owner == exclude || target->target.type != kTypeClimb) {
          continue;
        }
        if (scene::scenePinataTargetIsAvailableEx(target, level) == 0) {
          continue;
        }
        const float distance = DistanceSq(pos, target->target.pos);
        if (!(distance > rangeSquared) && best > distance) {
          best = distance;
          bestEntry = entry;
        }
      }
      page = NextGroup(groups, &iter);
    }
  }
  return FinderResult(out, bestEntry);
}
DETIP_NATIVE(sub_825A3000, supportPinataTargetFindNearest);

// supportPinataTargetGetAllTargetsInGroup(targets, group, level, type): a new dsList2 of handles of the group's
// available (position type 2) targets of at least the level, of the type when one is given, not disabled; null (the
// list freed) when there are none.
ds::dsList2_s* supportPinataTargetGetAllTargetsInGroup(scene::scenePinataTargetWorkspace_s* targets, const supportPinataTargetHandle_s* group, int32_t level, int32_t type) {
  const Group* const unit = HandleGroup(group);
  if (unit == nullptr) {
    return nullptr;
  }
  const uint16_t capacity = unit->targetList.listSize;
  auto* const array = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(array, static_cast<int32_t>(sizeof(Entry)), capacity, 0);
  Entry* const end = EntriesEnd(unit);
  for (Entry* entry = EntriesBegin(unit); entry < end; ++entry) {
    ds::dsHandleUnit_s* const handle = *entry;
    const Target* const target = EntryTarget(handle);
    if (target == nullptr || target->target.size < level) {
      continue;
    }
    if (type != 0 && target->target.type != type) {
      continue;
    }
    if (scene::scenePinataTargetIsDisabledEx(target) != 0 || target->target.positionType != kAvailable) {
      continue;
    }
    auto* const slot = static_cast<Entry*>(ds::dsList2InsertAndClear(array));
    const Entry copy = handle;
    scene::scenePinataTargetGroupHandleCopy(targets, &copy, slot);
  }
  if (array->top == array->base) {
    ds::dsList2Destruct(array);
    gl::glMemFree(array);
    return nullptr;
  }
  return array;
}
DETIP_NATIVE(sub_825A31B8, supportPinataTargetGetAllTargetsInGroup);

// supportPinataTargetFindNearestInGroup(out, group, avatar, pos, level, type, anyAvailability, state): the group's
// target nearest the avatar (or `pos` without one) of at least the level, of the type when given, not disabled,
// available unless told otherwise, and in the state (1 for any).
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroup(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t level, int32_t type, uint32_t anyAvailability, int32_t state) {
  const Group* const unit = HandleGroup(group);
  float best = kFloatMax;
  if (unit == nullptr) {
    *out = nullptr;
    return out;
  }
  ml::mlVec place{};
  if (avatar != nullptr) {
    ml::mlVec at;
    avatar::avatarPosGet(avatar, &at);
    place = at;
  } else {
    place = *pos;
  }
  const Entry* bestEntry = nullptr;
  Entry* const end = EntriesEnd(unit);
  for (Entry* entry = EntriesBegin(unit); entry < end; ++entry) {
    const Target* const target = EntryTarget(*entry);
    if (target == nullptr || target->target.size < level) {
      continue;
    }
    if (type != 0 && target->target.type != type) {
      continue;
    }
    if (scene::scenePinataTargetIsDisabledEx(target) != 0) {
      continue;
    }
    if (anyAvailability == 0 && scene::scenePinataTargetIsAvailableEx(target, level) == 0) {
      continue;
    }
    if (target->target.positionType != state && state != kStateAny) {
      continue;
    }
    const float distance = DistanceSq(place, target->target.pos);
    if (distance < best) {
      best = distance;
      bestEntry = entry;
    }
  }
  return FinderResult(out, bestEntry);
}
DETIP_NATIVE(sub_825A3300, supportPinataTargetFindNearestInGroup);

// supportPinataTargetFindNearestInGroupWithPathId(out, group, avatar, unused, type, pathId, checkAvailable): the
// group's target of the type on a path with the id nearest the avatar (of any size from 0, available when asked).
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroupWithPathId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, [[maybe_unused]] uint32_t unused, int32_t type, int32_t pathId, uint32_t checkAvailable) {
  const Group* const unit = HandleGroup(group);
  float best = kFloatMax;
  ml::mlVec at;
  avatar::avatarPosGet(avatar, &at);
  if (unit == nullptr) {
    *out = nullptr;
    return out;
  }
  const Entry* bestEntry = nullptr;
  Entry* const end = EntriesEnd(unit);
  Entry* entry = EntriesBegin(unit);
  if (entry < end) {
    for (; entry < end; ++entry) {
      const Target* const target = EntryTarget(*entry);
      if (target == nullptr || target->target.size < 0 || target->target.type != type) {
        continue;
      }
      if (static_cast<int32_t>(TargetPathId(target)) != pathId) {
        continue;
      }
      if (checkAvailable != 0 && scene::scenePinataTargetIsAvailableEx(target, 0) == 0) {
        continue;
      }
      const float distance = DistanceSq(at, target->target.pos);
      if (distance < best) {
        best = distance;
        bestEntry = entry;
      }
    }
  }
  return FinderResult(out, bestEntry);
}
DETIP_NATIVE(sub_825A34F0, supportPinataTargetFindNearestInGroupWithPathId);

// supportPinataTargetFindNearestInGroupWithMayaPathId(out, group, avatar, ..., state): the group's perch target (type
// 1024) on a path whose maya id is 105, in the state, nearest the avatar.
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroupWithMayaPathId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, [[maybe_unused]] uint32_t d, int32_t state) {
  const Group* const unit = HandleGroup(group);
  float best = kFloatMax;
  ml::mlVec at;
  avatar::avatarPosGet(avatar, &at);
  if (unit == nullptr) {
    *out = nullptr;
    return out;
  }
  const Entry* bestEntry = nullptr;
  Entry* const end = EntriesEnd(unit);
  Entry* entry = EntriesBegin(unit);
  if (entry < end) {
    for (; entry < end; ++entry) {
      const Target* const target = EntryTarget(*entry);
      if (target == nullptr || target->target.size < 0 || target->target.type != kTypePerch) {
        continue;
      }
      const db::dbVertexPath_s* const paths = target->target.owner->_vertexPath.vertexPath;
      if (paths->vertexPathList[TargetPathId(target)].mayaPathId != kMayaPerchId) {
        continue;
      }
      if (target->target.positionType != state) {
        continue;
      }
      const float distance = DistanceSq(at, target->target.pos);
      if (distance < best) {
        best = distance;
        bestEntry = entry;
      }
    }
  }
  return FinderResult(out, bestEntry);
}
DETIP_NATIVE(sub_825A3698, supportPinataTargetFindNearestInGroupWithMayaPathId);

// supportPinataTargetFindNearestWithSameId(out, group, avatar, same, checkAvailable): the group's target nearest the
// avatar of the same type and path id as the target `same` holds, other than it (available when asked).
supportPinataTargetHandle_s* supportPinataTargetFindNearestWithSameId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, const supportPinataTargetHandle_s* same, uint32_t checkAvailable) {
  const Group* const unit = HandleGroup(group);
  float best = kFloatMax;
  if (unit == nullptr) {
    *out = nullptr;
    return out;
  }
  const Target* const sameTarget = EntryTarget(*same);
  const int32_t pathId = static_cast<int32_t>(TargetPathId(sameTarget));
  const int32_t type = sameTarget->target.type;
  ml::mlVec at;
  avatar::avatarPosGet(avatar, &at);
  const Entry* bestEntry = nullptr;
  Entry* const end = EntriesEnd(unit);
  Entry* entry = EntriesBegin(unit);
  if (entry < end) {
    for (; entry < end; ++entry) {
      ds::dsHandleUnit_s* const handle = *entry;
      const Target* const target = EntryTarget(handle);
      if (target == nullptr || target->target.type != type || static_cast<int32_t>(TargetPathId(target)) != pathId || handle == same->get()) {
        continue;
      }
      if (checkAvailable != 0 && scene::scenePinataTargetIsAvailableEx(target, 0) == 0) {
        continue;
      }
      const float distance = DistanceSq(at, target->target.pos);
      if (best > distance) {
        best = distance;
        bestEntry = entry;
      }
    }
  }
  return FinderResult(out, bestEntry);
}
DETIP_NATIVE(sub_825A3868, supportPinataTargetFindNearestWithSameId);

// supportPinataTargetCheckTargetsAreClear(scene, group): whether every free target (position type 2) of the group is
// placed well: a type that must start in the garden has its position and its A* node's position in the garden region
// and not on water (surface 21); a type that must start off solid ground is on a non solid spot. Retail quirk: without
// a handle the group is read from guest address 0; natively that stops the program.
uint32_t supportPinataTargetCheckTargetsAreClear(app::appScene_s* scene, const supportPinataTargetHandle_s* group) {
  const Group* const unit = HandleGroup(group);
  const scene::sceneAStarWorkspace_s* const astar = &scene->aStar;
  Entry* const end = EntriesEnd(unit);
  garden::gardenMain_s* const garden = PinataOf(scene)->garden;
  for (Entry* entry = EntriesBegin(unit); entry < end; ++entry) {
    const ds::dsHandleUnit_s* const handle = *entry;
    if (handle == nullptr) {
      continue;
    }
    const Target* const target = EntryTarget(handle);
    if (target == nullptr || target->target.positionType != kAvailable) {
      continue;
    }
    const int32_t type = target->target.type;
    const ml::mlVec* const pos = &target->target.pos;
    if (supportPinataTargetTypeStartOfPathMustBeInGarden(type) != 0) {
      app::appScene_s* const gardenScene = garden::gardenMainGetScene(garden);
      if (garden::gardenRegionContainsPosition(&gardenScene->region, pos, kGardenRegion) == 0) {
        return 0;
      }
      const int32_t node = scene::sceneAStarGetNodeFromPosition(astar, pos);
      const ml::mlVec local = NodeOf(astar->data, node)->position;
      if (garden::gardenRegionContainsPosition(&garden::gardenMainGetScene(garden)->region, &local, kGardenRegion) == 0) {
        return 0;
      }
      if (scene::sceneAStarGetSurfaceTypeAtPosition(&garden::gardenMainGetScene(garden)->aStar, &local) == kSurfaceWater) {
        return 0;
      }
    }
    if (supportPinataTargetTypeStartOfPathMustBeNoneSolid(type) != 0) {
      if (scene::sceneAStarIsPositionNoneSolid(astar, pos, nullptr) == 0) {
        return 0;
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_825A3BD0, supportPinataTargetCheckTargetsAreClear);

// supportPinataTargetFindTargetInArea(out, groups, type, level, min, max, unused, exclude, checkClass): the first
// target of the groups' pages inside the box (x and z from min up to below max) above the level, not owned by
// `exclude`, of the type and available; with checkClass its owner must have no lamps and a class that takes targets.
// A null entry is passed over (the original reads low guest memory).
supportPinataTargetHandle_s* supportPinataTargetFindTargetInArea(supportPinataTargetHandle_s* out, ds::dsPageList_s* groups, int32_t type, int32_t level, const ml::mlVec* min, const ml::mlVec* max, [[maybe_unused]] uint32_t unused, const avatar::avatarInst_s* exclude, uint32_t checkClass) {
  ds::dsPageListIter_s iter{};
  Group* page = scene::scenePinataTargetGroupGetFirst(groups, &iter);
  while (page != nullptr) {
    Entry* const end = EntriesEnd(page);
    Entry* entry = EntriesBegin(page);
    if (entry < end) {
      const float minX = min->x;
      for (; entry < end; ++entry) {
        const Target* const target = EntryTarget(*entry);
        if (target == nullptr) {
          continue;
        }
        if (target->target.pos.x < minX || !(target->target.pos.x < max->x)) {
          continue;
        }
        if (target->target.pos.z < min->z || !(target->target.pos.z < max->z)) {
          continue;
        }
        if (!(target->target.size > level)) {
          continue;
        }
        const avatar::avatarInst_s* const owner = target->target.owner;
        if (exclude != nullptr && owner == exclude) {
          continue;
        }
        if (checkClass != 0) {
          if (supportPinataTagGetNumberOfLamps(owner->_pinata.tag) != 0) {
            continue;
          }
          const int32_t kind = static_cast<int32_t>(owner->_pinata.tagClass);
          if (kind != kClassAny && supportPinataTagClassObjType(static_cast<uint32_t>(kind)) == kObjTypeNoTarget) {
            continue;
          }
        }
        if (target->target.type != type) {
          continue;
        }
        if (scene::scenePinataTargetIsAvailableEx(target, level) != 0) {
          *out = entry->get();
          return out;
        }
      }
    }
    page = NextGroup(groups, &iter);
  }
  *out = nullptr;
  return out;
}
DETIP_NATIVE(sub_825A4098, supportPinataTargetFindTargetInArea);

// supportPinataTargetUpdateGroup(targets, group, force): the group's enabled flag worked out again and its targets
// moved with their owner. A group whose handle lost it is released. The group is enabled unless its disable mask is
// set, its owner is a decoy, the owner is being carried, or (for an owner of class 0) the owner is grown up or its body
// is hidden; a group of type 1 (on its path's own nodes) is always enabled. When it stops being enabled, every avatar
// on the owner's deflect ignore list is told (message 513) and empty slots are dropped. The targets are then updated,
// unless not forced and the owner's matrix tick plus one is under the scene's ticks: a pinata owner (class 18) passes
// its target nodes, and for a remote one not owned by 8 or 9 asks for the remote update; the count the update gives
// back is kept for a local one.
void supportPinataTargetUpdateGroup(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group, uint32_t force) {
  ds::dsHandleUnit_s* const handle = *group;
  if (handle == nullptr) {
    return;
  }
  if (handle->object == nullptr) {
    ds::dsHandleUnit_s* field = handle;
    ds::dsHandleCompare(targets->handleWorkspace, &field);
    *group = field;
    return;
  }
  Group* const unit = static_cast<Group*>(handle->object.get());
  avatar::avatarInst_s* const owner = unit->owner;
  const int32_t wasEnabled = unit->isEnabled;
  const bool classZero = owner->_pinata.tagClass == 0;
  int32_t enabled = 0;
  if (unit->disableMask != 0 || supportPinataObjIsDecoy(owner) != 0) {
    enabled = 0;
  } else if (unit->groupType != 0) {
    enabled = 1;
  } else if (JuiceOf(owner)->pickup.pickedUpBy.id.id != 0) {
    enabled = 0;
  } else if (!classZero) {
    enabled = 1;
  } else if (static_cast<int32_t>(supportPinataObjGetMaturity(owner)) == static_cast<int32_t>(kMaturityAdult)) {
    enabled = 0;
  } else {
    enabled = BodyFlag(BodyOf(unit->owner), kBodyVisible) != 0 ? 1 : 0;
  }
  unit->isEnabled = enabled;
  if (wasEnabled != 0 && unit->isEnabled == 0 && classZero) {
    ds::dsList_s* const users = unit->owner->_deflect.ignoreList;
    if (users != nullptr) {
      auto* const first = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(users->base.get());
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgTargetsGone);
      for (auto* slot = first; slot < reinterpret_cast<Ptr<avatar::avatarInst_s>*>(users->top.get()); ++slot) {
        avatar::avatarInst_s* const user = *slot;
        if (user != nullptr) {
          SendMsg(user, msg);
        } else if (first == nullptr) {
          // Retail quirk: an empty slot is only dropped when the list's storage is null.
          ds::dsListRemoveBlockQuick(users, slot);
          --slot;
        }
      }
    }
  }
  Entry* const firstEntry = EntriesBegin(unit);
  Entry* const endEntry = EntriesEnd(unit);
  if (force == 0) {
    const avatar::avatarInst_s* const current = unit->owner;
    const app::appScene_s* const scene = current->scene;
    const uint32_t ticks = scene != nullptr ? scene->timer.elapsedTicks : 0u;
    if (current->_mtx.lastTickBuilt + 1u < ticks) {
      return;
    }
  }
  avatar::avatarInst_s* const updater = unit->owner;
  int32_t remote = 0;
  uint32_t count = 0;
  if (updater->_pinata.tagClass == kClassPinata) {
    int32_t* const nodes = entity::entityAvatarPinataGetTargetNodes(updater);
    if (!IsLocal(updater)) {
      const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(updater);
      if (juice == nullptr) {
        remote = 1;
      } else {
        const int32_t kind = juice->owner;
        if (kind != kOwnerNoRemote1 && kind != kOwnerNoRemote2) {
          remote = 1;
        }
      }
    }
    for (Entry* entry = firstEntry; entry < endEntry; ++entry) {
      avatar::avatarInst_s* const avatar = unit->owner;
      model::modelInst_s* const model = avatar->_model.draw;
      const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
      scene::scenePinataTargetGroupUpdate(targets, entry, &avatar->_mtx.basis, pose, nodes, &count, remote);
    }
    avatar::avatarInst_s* const current = unit->owner;
    if (!IsLocal(current)) {
      return;
    }
    *entity::entityAvatarPinataGetTargetNodeCount(current) = count;
    return;
  }
  for (Entry* entry = firstEntry; entry < endEntry; ++entry) {
    avatar::avatarInst_s* const avatar = unit->owner;
    model::modelInst_s* const model = avatar->_model.draw;
    const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    scene::scenePinataTargetGroupUpdate(targets, entry, &avatar->_mtx.basis, pose, nullptr, nullptr, 0);
  }
}
DETIP_NATIVE(sub_82547DF8, supportPinataTargetUpdateGroup);

// supportPinataTargetAddAll(scene, avatar, groupType, group): a target group made for the avatar (when it has any perch
// or path) with a target on each perch with no node, each entry point leading to no other tier, on tier 0 and not on a
// stork home or out of home path (direction 2), and each exit point leading to no other tier (direction 4). With a
// group type of 1 every such exit point gets one; otherwise only those on walk into home, fly into home, walk out of
// home and fly out of home paths.
void supportPinataTargetAddAll(app::appScene_s* scene, avatar::avatarInst_s* avatar, int32_t groupType, supportPinataTargetHandle_s* group) {
  scene::scenePinataTargetWorkspace_s* const manager = &PinataOf(scene)->targets;
  *group = nullptr;
  const ds::dsList_s* const perches = avatar->_vertexPath.perchList;
  const db::dbVertexPath_s* const paths = avatar->_vertexPath.vertexPath;
  const int32_t perchCount = perches != nullptr ? static_cast<int32_t>(perches->listSize) : 0;
  int32_t entryCount = 0;
  int32_t exitCount = 0;
  if (paths != nullptr) {
    entryCount = paths->entryPointNodeIdxListSize;
    exitCount = paths->exitPointNodeIdxListSize;
  }
  const int32_t total = perchCount + exitCount + entryCount;
  if (total > 0) {
    scene::scenePinataTargetGroupCreate(manager, group, avatar, groupType, total);
  }
  supportPinataTargetHandle_s groupHandle = nullptr;
  supportPinataTargetHandle_s made = nullptr;
  for (int32_t i = 0; i < perchCount; ++i) {
    const ds::dsList_s* const list = avatar->_vertexPath.perchList;
    const auto* const perch = reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(list->base.get() + static_cast<std::ptrdiff_t>(list->blockSize) * i);
    if (perch->node == -1) {
      groupHandle = *group;
      scene::scenePinataTargetCreatePerch(&made, manager, &groupHandle, i);
    }
  }
  if (paths == nullptr) {
    return;
  }
  const auto createPath = [&](int32_t node, int32_t direction) {
    groupHandle = *group;
    supportPinataTargetHandle_s* const out = scene::scenePinataTargetCreatePath(&made, manager, &groupHandle, node);
    const ds::dsHandleUnit_s* const handle = *out;
    if (handle == nullptr) {
      return;
    }
    Target* const target = static_cast<Target*>(handle->object.get());
    if (target != nullptr) {
      target->target.positionType = direction;
    }
  };
  for (int32_t i = 0; i < entryCount; ++i) {
    const int32_t node = paths->entryPointNodeIdxList[i];
    const db::dbVertexPathNode_s& point = paths->vertexNodeList[node];
    if (point.tierTransitionNodePtr != nullptr || point.tier != 0) {
      continue;
    }
    if (point.pathType >= db::kVertexPathTypeStorkHome && point.pathType <= db::kVertexPathTypeFlyOutOfHome) {
      continue;
    }
    createPath(node, kDirectionOneWay);
  }
  for (int32_t i = 0; i < exitCount; ++i) {
    const int32_t node = paths->exitPointNodeIdxList[i];
    const db::dbVertexPathNode_s& point = paths->vertexNodeList[node];
    const uint32_t type = point.pathType;
    if (point.tierTransitionNodePtr != nullptr) {
      continue;
    }
    if (groupType != 1) {
      // The original's jump table over type - 2 (0 to 11): types 2, 4, 12 and 13 take a target.
      const uint32_t kind = type - 2;
      if (kind > 11 || !(kind == 0 || kind == 2 || kind == 10 || kind == 11)) {
        continue;
      }
    }
    createPath(node, kDirectionLoop);
  }
}
DETIP_NATIVE(sub_825A2D90, supportPinataTargetAddAll);

// supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(out, from, group, previous, actor, a): the target nearest
// the actor of the same kind as the previous target on its path (supportPinataTargetFindNearestWithSameId). Without one
// the from avatar's exit points are followed from the previous target's path (its id and vertex path type) along their
// tier transitions to the last, and the nearest target in the group of that path's type and id is taken (available
// when a is set). Retail quirks: when a path id is not found among the exit points the last one looked at is used, and
// once a transition was followed a missing one loops for good, as in the original.
supportPinataTargetHandle_s* supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(supportPinataTargetHandle_s* out, avatar::avatarInst_s* from, const supportPinataTargetHandle_s* group, const supportPinataTargetHandle_s* previous, avatar::avatarInst_s* actor, uint32_t a) {
  supportPinataTargetHandle_s groupCopy = *group;
  const supportPinataTargetHandle_s previousCopy = *previous;
  supportPinataTargetHandle_s found = nullptr;
  supportPinataTargetFindNearestWithSameId(&found, &groupCopy, actor, &previousCopy, a);
  ds::dsHandleUnit_s* const nearest = found;
  if (nearest != nullptr) {
    *out = nearest;
    return out;
  }
  const db::dbVertexPath_s* const vertexPaths = gl::glModelGetDbVertexPath(from->_model.draw);
  const Target* const previousTarget = EntryTarget(*previous);
  int32_t pathId = static_cast<int32_t>(TargetPathId(previousTarget));
  uint32_t vertexType = supportPinataTargetGetVertexPathTypeFromTargetType(static_cast<uint32_t>(EntryTarget(*previous)->target.type));
  const int32_t count = vertexPaths->exitPointNodeIdxListSize;
  const db::dbVertexPathNode_s* point = nullptr;
  bool followed = false;
  for (;;) {
    bool matched = false;
    for (int32_t i = 0; i < count; ++i) {
      point = &vertexPaths->vertexNodeList[vertexPaths->exitPointNodeIdxList[i]];
      if (static_cast<int32_t>(point->pathId) == pathId && point->pathType == vertexType) {
        matched = true;
        break;
      }
    }
    if (matched) {
      if (const db::dbVertexPathNode_s* const next = point->tierTransitionNodePtr) {
        pathId = static_cast<int32_t>(next->pathId);
        followed = true;
        vertexType = next->pathType;
        continue;
      }
      pathId = -1;
    }
    if (!followed || pathId == -1) {
      break;
    }
  }
  if (point == nullptr) {
    *out = nearest;
    return out;
  }
  found = *group;
  const uint32_t type = supportPinataTargetGetTypeFromVertexPathType(point->pathType);
  return supportPinataTargetFindNearestInGroupWithPathId(out, &found, actor, 0, static_cast<int32_t>(type), static_cast<int32_t>(point->pathId), a);
}
DETIP_NATIVE(sub_825A3A40, supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor);

// supportPinataTargetUpdateGroup for the avatar, which knows the handle as a field of a pinata avatar. Native only.
void supportPinataTargetUpdateGroup(scene::scenePinataTargetWorkspace_s* targets, void* group, uint32_t force) {
  supportPinataTargetUpdateGroup(targets, static_cast<supportPinataTargetHandle_s*>(group), force);
}

}  // namespace detip::native::support
