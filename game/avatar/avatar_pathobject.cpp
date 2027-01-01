// avatar_pathobject, native: the scene path object an avatar keeps for the path finder: registered and ticked with the
// avatar's cylinder, and serialised with it.

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_pagelist.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// The node type the path object is saved as.
constexpr uint32_t kPathObjectNodeType = 11017;

constexpr float kEpsilon = std::bit_cast<float>(0x3A83126Fu);   // 0x8204A4A0, 0.001

// The A* graph types that take objects.
constexpr int32_t kPathTypeObjects = 1;
constexpr int32_t kPathTypeObjectsPP = 3;

// scenePathObject_s.occupancyModel: a cylinder, or the avatar's volume records.
constexpr uint32_t kOccupancyCylinder = 1;
constexpr uint32_t kOccupancyVolumes = 2;

// The representation whose cylinder marks every node it covers as occupied.
constexpr uint32_t kRepresentationOccupyAll = 2;

// The avatar's partition flag that follows its path object's solid flag.
constexpr uint32_t kAvatarFlagSolid = 16;

// The cylinder given: kind 4 (a cylinder), its size 32 and valid.
constexpr uint8_t kPrimCylinderSize = 32;

// Runs a path object's callback with the scene, its node list and its representation.
void CallPathCallback(scene::scenePathObjectCallback callback, app::appScene_s* scene, const scene::scenePathObject_s* pathObject) {
  callback(scene, pathObject->nodeList, pathObject->representation);
}

// Whether the shape is the one of the last tick, within 0.001: the position, the radius and the height (the length
// of the last shape's axis).
bool SameAsPrevious(const scene::scenePathObject_s* pathObject, const mlVec* pos, float radius, float height) {
  const prim::PrimCylinder_s& previous = pathObject->previousCylinder;
  if (!ml::mlVecIsNearlyEqual(&previous.base, pos, kEpsilon)) {
    return false;
  }
  const float previousRadius = previous.radius;
  if (previousRadius < radius - kEpsilon || previousRadius > radius + kEpsilon) {
    return false;
  }
  const float length = Length(previous.axis);
  return !(length < height - kEpsilon) && !(length > height + kEpsilon);
}

// The path object put into the scene's path, by its occupancy model, between its callbacks.
void InsertIntoPath(scene::scenePathObject_s* pathObject, const mlVec* pos, float radius) {
  app::appScene_s* scene = pathObject->pathObjectWorkspace->scene;
  scene::sceneAStar_s* path = app::appSceneGetAStar(scene);
  const astar::aStarData_s* data = scene::sceneAStarGetData(path);
  if (data == nullptr) {
    return;
  }
  const scene::scenePathObjectCallback onRemove = pathObject->nodeListPreRelease;
  if (onRemove != nullptr && pathObject->nodeList != nullptr) {
    CallPathCallback(onRemove, scene, pathObject);
  }
  const int32_t pathType = static_cast<int32_t>(data->type);
  if (pathType == kPathTypeObjects || pathType == kPathTypeObjectsPP) {
    const uint32_t type = pathObject->occupancyModel;
    if (type == kOccupancyCylinder) {
      const uint32_t representation = pathObject->representation;
      scene::sceneAStarListUpdateFromCylinder(path, &pathObject->nodeList, static_cast<int32_t>(representation), pos, radius, representation == kRepresentationOccupyAll ? 1u : 0u);
    } else if (type == kOccupancyVolumes) {
      avatarInst_s* avatar = pathObject->avatar;
      const uint32_t mask = pathObject->volumeMask;
      model::modelInst_s* draw = avatar->_model.draw;
      const anim::animPose_s* joints = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
      const avatarVolumeUnit_s* volume = avatarVolumeGetFirstVolumeUnitMatching(avatar, mask, 0, 0xFFFFFFFFu, 1);
      if (volume != nullptr) {
        scene::sceneAStarListUpdateFromAvatarVolumeList(path, avatar, &pathObject->nodeList, static_cast<int32_t>(pathObject->representation), &avatar->_mtx.basis, joints, pos, radius, reinterpret_cast<const db::dbModelVolume_s*>(volume), mask);
      }
    }
  }
  const scene::scenePathObjectCallback onUpdate = pathObject->nodeListUpdated;
  if (onUpdate != nullptr && pathObject->nodeList != nullptr) {
    CallPathCallback(onUpdate, pathObject->pathObjectWorkspace->scene, pathObject);
  }
}

}  // namespace

// avatarPathObjectTick(inst): the avatar's path object ticked at its cylinder's base with its scaled radius and height.
void avatarPathObjectTick(avatarInst_s* inst) {
  scene::scenePathObject_s* pathObject = inst->_pathObject.pathObject;
  if (pathObject == nullptr) {
    return;
  }
  const avatarExtentCylinder_s& extent = inst->_extent.animatedCylinder;
  const float height = extent.above - extent.below;
  mlVec pos = extent.base;
  const float radius = inst->scale.z * extent.radius;
  const float tall = height * inst->scale.y;
  avatarPathObjectTickEx(pathObject, &pos, std::fabs(radius), std::fabs(tall));
}
DETIP_NATIVE(sub_821EB970, avatarPathObjectTick);

// avatarPathObject_Serialise(stream, pathObject): the avatar's path object as a registered structure of its own; a
// read makes a new one in the scene's path object pages when the stream has one. Always 1.
int32_t avatarPathObject_Serialise(serialiseStream_s* stream, avatarPathObject_s* pathObject) {
  avatarInst_s* inst = reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(pathObject) - offsetof(avatarInst_s, _pathObject));
  scene::scenePathObjectSystem_s* system = app::appSceneGetPathObjects(inst->scene);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarPathObject_s)));
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kPathObjectNodeType, "pathObject", 1);
    if (node == nullptr) {
      return 1;
    }
    scene::scenePathObject_s* object = static_cast<scene::scenePathObject_s*>(ds::dsPageListInsert(&system->pathObjectList));
    std::memset(object, 0, sizeof(scene::scenePathObject_s));
    object->pathObjectWorkspace = system;
    serialise::serialiseStreamReadBeginStructureX2(stream, node, object, "pathObject", kPathObjectNodeType);
    pathObject->pathObject = object;
    scene::scenePathObject_Serialise(stream, object);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  scene::scenePathObject_s* object = pathObject->pathObject;
  if (object == nullptr) {
    return 1;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, object, "pathObject", kPathObjectNodeType, 1);
  scene::scenePathObject_Serialise(stream, object);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821EBAE8, avatarPathObject_Serialise);

// avatarPathObjectTickEx(pathObject, pos, radius, height): the path object's shape set to a cylinder at pos, and put
// (back) into the scene's path when it is enabled, has a radius and has moved since the last tick (when it keeps the
// last one). A remove only object just leaves the path. The avatar's solid flag follows the object's while the avatar
// is not being deleted, and the avoid list is emptied.
void avatarPathObjectTickEx(scene::scenePathObject_s* pathObject, const mlVec* pos, float radius, float height) {
  const uint32_t flags = pathObject->flags;
  bool update = (flags & scene::kPathObjectFlagDisabled) == 0;
  if (!(radius > 0.0f)) {
    update = false;
  }
  if ((flags & scene::kPathObjectFlagKeepPrevious) != 0 && SameAsPrevious(pathObject, pos, radius, height)) {
    update = false;
  }
  prim::PrimCylinder_s& shape = pathObject->cylinder;
  shape.head.type = prim::kPrimTypeCylinder;
  shape.head.size = kPrimCylinderSize;
  shape.head.valid = 1;
  shape.base = *pos;
  shape.axis = {0.0f, height, 0.0f};
  shape.radius = radius;
  if (update) {
    if ((pathObject->flags & scene::kPathObjectFlagRemoveOnly) != 0) {
      if (pathObject->nodeList != nullptr) {
        const scene::scenePathObjectCallback onRemove = pathObject->nodeListPreRelease;
        if (onRemove != nullptr) {
          CallPathCallback(onRemove, pathObject->pathObjectWorkspace->scene, pathObject);
        }
        scene::sceneAStarListRelease(&pathObject->nodeList, static_cast<int32_t>(pathObject->representation));
      }
    } else {
      InsertIntoPath(pathObject, pos, radius);
    }
  }
  avatarInst_s* avatar = pathObject->avatar;
  if (avatar->deleteListNode.prevPtr == nullptr) {
    uint32_t& avatarFlags = avatar->_partition.instance.listMask;
    const bool solid = (pathObject->flags & scene::kPathObjectFlagSolid) != 0;
    avatarFlags = solid ? (avatarFlags | kAvatarFlagSolid) : (avatarFlags & ~kAvatarFlagSolid);
  }
  if ((pathObject->flags & scene::kPathObjectFlagKeepPrevious) != 0) {
    pathObject->previousCylinder = shape;
  }
  pathObject->avoidList.top = pathObject->avoidList.base;
  pathObject->avoidList.listSize = 0;
}
DETIP_NATIVE(sub_822686F8, avatarPathObjectTickEx);

// avatarPathObjectRegister(inst, flags, unused5, unused6, occupancyModel, volumeMask, representation, onUnregister,
// onRegister): the avatar's path object, inserted in the scene's path object system the first time (flight model 0,
// affected by surface 1), at its cylinder's base with its scaled radius and height and the model's scaled bounding
// sphere radius when it has extents. Returns the path object.
scene::scenePathObject_s* avatarPathObjectRegister(avatarInst_s* inst, uint32_t flags, uint32_t unused5, uint32_t unused6, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, scene::scenePathObjectCallback onUnregister, scene::scenePathObjectCallback onRegister) {
  const avatarExtentCylinder_s& extent = inst->_extent.animatedCylinder;
  const float height = extent.above - extent.below;
  const float radius = extent.radius * inst->scale.z;
  mlVec pos = extent.base;
  const float tall = height * inst->scale.y;
  float modelRadius = 0.0f;
  const db::dbModel_s* model = inst->_model.model;
  const db::dbExtent_s* bounds = model != nullptr ? db::dbModelGetExtent(model) : nullptr;
  if (bounds != nullptr) {
    modelRadius = std::fabs((inst->_model.scale.z * bounds->boundingSphereRadius) * inst->scale.z);
  }
  if (inst->_pathObject.pathObject == nullptr) {
    inst->_pathObject.pathObject = scene::scenePathObjectInsert(app::appSceneGetPathObjects(inst->scene), inst, flags, 0, 1, occupancyModel, volumeMask, representation, &pos, std::fabs(radius), std::fabs(tall), modelRadius, onUnregister, onRegister);
  }
  return inst->_pathObject.pathObject;
}
DETIP_NATIVE(sub_821EB9E8, avatarPathObjectRegister);

}  // namespace detip::native::avatar
