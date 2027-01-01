// support_pinata_entrance, native: the garden entrances (the gates pinatas come in by): their path object in the scene's
// A* paths, the handles of the avatars using them, their messages and their save data.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_region.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The volume mask bit of an avatar that takes part in the A* paths.
constexpr uint32_t kAvatarBlocksPaths = 0x200000;

// What the entrance's path object is inserted with.
constexpr uint32_t kPathObjectFlags = 64;
constexpr uint32_t kPathObjectFlightModel = 0;
constexpr uint32_t kPathObjectSurfaces = 1;
constexpr uint32_t kPathObjectOccupancy = 2;
constexpr uint32_t kPathObjectVolumeMask = 0x200000;
constexpr uint32_t kPathObjectRepresentation = 3;

// The path object's flags the entrance switches: 0x20 and 0x40 cleared, 0x20 set when it stops blocking, 0x40 once a
// blocking footprint is updated.
constexpr uint32_t kPathObjectSwitchMask = 0xFFFFFF9Fu;
constexpr uint32_t kPathObjectRemoveOnly = 0x20;
constexpr uint32_t kPathObjectChanged = 0x40;
constexpr uint32_t kPathObjectStructureId = 11017;

// Message 160: an avatar removed from the scene, the entrance's user that left.
constexpr uint32_t kMsgEntranceUserLeft = 160;

struct MsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

constexpr int32_t kSceneStateActive = 1;

// The handles of the scene's targets.
ds::dsHandleWorkspace_s* TargetHandles(app::appScene_s* scene) {
  return scene->game->targets.handleWorkspace;
}

// A handle of an in use entry let go through the targets' handles (dsHandleCompare), the entry's field cleared.
void ReleaseEntryHandle(ds::dsHandleWorkspace_s* handles, supportPinataEntranceEntry_s* entry) {
  ds::dsHandleUnit_s* handle = entry->target;
  ds::dsHandleCompare(handles, &handle);
  entry->target = handle;
}

}  // namespace

// supportPinataEntranceOnSceneInsert(entrance, scene): an entrance that is no decoy and takes part in the paths has its
// footprint inserted as a path object of the scene, and its target group updated.
void supportPinataEntranceOnSceneInsert(supportPinataEntrance_s* entrance, app::appScene_s* scene) {
  avatar::avatarInst_s* const avatar = entrance->avatar;
  if (supportPinataObjIsDecoy(avatar) != 0) {
    return;
  }
  const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
  const ml::mlVec pos = cylinder.base;
  const float halfX = std::fabs(cylinder.radius * avatar->scale.z);
  const float halfZ = std::fabs((cylinder.above - cylinder.below) * avatar->scale.y);
  if ((avatar->_volume.allUnitsMask & kAvatarBlocksPaths) == 0) {
    return;
  }
  float radius = 0.0f;
  const db::dbModel_s* const model = avatar->_model.model;
  const db::dbExtent_s* const bounds = model != nullptr ? model->runtime->unit5.get() : nullptr;
  if (bounds != nullptr) {
    radius = std::fabs(avatar->_model.scale.z * bounds->boundingSphereRadius * avatar->scale.z);
  }
  entrance->pathObject = scene::scenePathObjectInsert(&scene->pathobject, avatar, kPathObjectFlags, kPathObjectFlightModel, kPathObjectSurfaces, kPathObjectOccupancy, kPathObjectVolumeMask, kPathObjectRepresentation, &pos, halfX, halfZ, radius, scene::sceneMainPinataAStarPathObjectNodeListPreRelease, scene::sceneMainPinataAStarPathObjectNodeListUpdated);
  scene::scenePinataTargetHandle_s group = *pinataavatar::pinataavatarInstGetTargetGroup(avatar);
  supportPinataTargetUpdateGroup(&scene->game->targets, &group, 1);
}
DETIP_NATIVE(sub_82576E08, supportPinataEntranceOnSceneInsert);

// supportPinataEntranceOnSceneEnd(entrance): every handle of the avatars using the entrance let go (the original
// inlines dsHandleCompare on the targets' handles).
void supportPinataEntranceOnSceneEnd(supportPinataEntrance_s* entrance) {
  app::appScene_s* const scene = entrance->avatar->scene;
  if (scene == nullptr) {
    return;
  }
  uint8_t* const end = entrance->inUse.top;
  ds::dsHandleWorkspace_s* const handles = TargetHandles(scene);
  for (uint8_t* entry = entrance->inUse.base; entry < end; entry += sizeof(supportPinataEntranceEntry_s)) {
    ReleaseEntryHandle(handles, reinterpret_cast<supportPinataEntranceEntry_s*>(entry));
  }
}
DETIP_NATIVE(sub_82576F30, supportPinataEntranceOnSceneEnd);

// supportPinataEntranceMessage(entrance, msg): on a user leaving (message 160, the user at +4), its handles let go and
// taken off the in use list.
void supportPinataEntranceMessage(supportPinataEntrance_s* entrance, const obj::objMsg_s* msg) {
  if (msg->id != kMsgEntranceUserLeft) {
    return;
  }
  const avatar::avatarInst_s* const user = reinterpret_cast<const MsgAvatar_s*>(msg)->avatar;
  ds::dsList2_s* const list = &entrance->inUse;
  uint8_t* entry = list->base;
  uint8_t* end = list->top;
  ds::dsHandleWorkspace_s* const handles = TargetHandles(entrance->avatar->scene);
  while (entry < end) {
    supportPinataEntranceEntry_s* const unit = reinterpret_cast<supportPinataEntranceEntry_s*>(entry);
    if (user == unit->user) {
      ReleaseEntryHandle(handles, unit);
      unit->user = nullptr;
      ds::dsList2RemoveBlockQuick(list, entry);
      end = list->top;
      continue;  // the last block moved into this one
    }
    entry += sizeof(supportPinataEntranceEntry_s);
  }
}
DETIP_NATIVE(sub_82576FC8, supportPinataEntranceMessage);

// supportPinataEntranceInUseEntryHandleRemove(entrance, handle, user): the in use entry of the handle and user let go
// and removed.
void supportPinataEntranceInUseEntryHandleRemove(supportPinataEntrance_s* entrance, const scene::scenePinataTargetHandle_s* handle, avatar::avatarInst_s* user) {
  ds::dsList2_s* const list = &entrance->inUse;
  uint8_t* entry = list->base;
  uint8_t* const end = list->top;
  ds::dsHandleWorkspace_s* const handles = TargetHandles(entrance->avatar->scene);
  if (entry == nullptr || entry >= end) {
    return;
  }
  const ds::dsHandleUnit_s* const target = *handle;
  for (uint32_t index = 0; entry < end; entry += sizeof(supportPinataEntranceEntry_s), ++index) {
    supportPinataEntranceEntry_s* const unit = reinterpret_cast<supportPinataEntranceEntry_s*>(entry);
    if (unit->target == target && user == unit->user) {
      ReleaseEntryHandle(handles, unit);
      ds::dsList2RemoveBlockQuick(list, list->base + static_cast<uint32_t>(list->blockSize) * index);
      return;
    }
  }
}
DETIP_NATIVE(sub_82577050, supportPinataEntranceInUseEntryHandleRemove);

// supportPinataEntranceAffectAStar(entrance, blocking): the entrance's path object switched to blocking (or back) and
// its footprint updated; a blocking one is also marked changed (bit 0x40).
void supportPinataEntranceAffectAStar(supportPinataEntrance_s* entrance, uint32_t blocking) {
  scene::scenePathObject_s* const pathObject = entrance->pathObject;
  if (pathObject == nullptr) {
    return;
  }
  avatar::avatarInst_s* const avatar = entrance->avatar;
  const uint32_t flags = pathObject->flags;
  if (blocking != 0) {
    pathObject->flags = flags & kPathObjectSwitchMask;
  } else {
    pathObject->flags = (flags & kPathObjectSwitchMask) | kPathObjectRemoveOnly;
  }
  const avatar::avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
  const ml::mlVec pos = cylinder.base;
  const float halfX = std::fabs(avatar->scale.z * cylinder.radius);
  const float halfZ = std::fabs((cylinder.above - cylinder.below) * avatar->scale.y);
  avatar::avatarPathObjectTickEx(pathObject, &pos, halfX, halfZ);
  if (blocking != 0) {
    pathObject->flags |= kPathObjectChanged;
  }
}
DETIP_NATIVE(sub_82577108, supportPinataEntranceAffectAStar);

// supportPinataEntrance_Serialise(stream, entrance): the avatar, the handles in use and the path object; a read makes
// the path object anew in the active scene's path objects. Returns 1.
int32_t supportPinataEntrance_Serialise(serialise::serialiseStream_s* stream, supportPinataEntrance_s* entrance) {
  app::appScene_s* const active = appSceneGetSceneInState(kSceneStateActive);
  scene::scenePathObjectWorkspace_s* const paths = active != nullptr ? &active->pathobject : nullptr;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataEntrance_s)));
  serialise::RWPointer(stream, &entrance->avatar, "avatar");
  ds::dsList2_s* const list = &entrance->inUse;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(supportPinataEntranceEntry_s)), "inUse"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    supportPinataEntranceEntry_s* const entry = reinterpret_cast<supportPinataEntranceEntry_s*>(block);
    ds::dsHandleRefSerialise(stream, &entry->target);
    serialise::RWPointer(stream, &entry->user, "inUseUser");
  }
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kPathObjectStructureId, "pathObject", 1);
    if (node == nullptr) {
      return 1;
    }
    scene::scenePathObject_s* const pathObject = static_cast<scene::scenePathObject_s*>(ds::dsPageListInsert(&paths->pathObjectList));
    gl::glMemClear1(pathObject, 0, static_cast<uint32_t>(sizeof(scene::scenePathObject_s)));
    pathObject->pathObjectWorkspace = paths;
    serialise::serialiseStreamReadBeginStructureX2(stream, node, pathObject, "pathObject", kPathObjectStructureId);
    entrance->pathObject = pathObject;
    scene::scenePathObject_Serialise(stream, pathObject);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (scene::scenePathObject_s* const pathObject = entrance->pathObject; pathObject != nullptr) {
    serialise::serialiseStreamWriteBeginStructureX(stream, pathObject, "pathObject", kPathObjectStructureId, 1);
    scene::scenePathObject_Serialise(stream, pathObject);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  return 1;
}
DETIP_NATIVE(sub_825771D0, supportPinataEntrance_Serialise);

}  // namespace detip::native::support
