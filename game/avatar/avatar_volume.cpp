// avatar_volume, native: an avatar's volumes: the model's volume records, matched by surface mask and switch, the
// runtime volume list the hit and deflect tests use, placed once a frame, and the bounding cylinder around them.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// The class of a pinata avatar (objInst_s.defId, objDefId_pinataavatar).
constexpr int32_t kDefIdPinataAvatar = 34;

// A cylinder as the callers get it: kind 4 (a cylinder), its size 32 and valid.
constexpr uint8_t kPrimCylinderSize = 32;

// The model's volume records, null without a model or volumes.
const db::dbModelVolumeList_s* Volumes(const avatarInst_s* inst) {
  const db::dbModel_s* model = inst->_model.model;
  return model != nullptr ? db::dbModelGetVolumeList(model) : nullptr;
}

// The first record, just past the count and cull radius.
const avatarVolumeUnit_s* FirstUnit(const db::dbModelVolumeList_s* volumes) {
  return reinterpret_cast<const avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(volumes));
}

// The record after this one, null after the last (a record of size 0).
const avatarVolumeUnit_s* NextUnit(const avatarVolumeUnit_s* unit) {
  const uint32_t step = unit->size;
  if (step == 0) {
    return nullptr;
  }
  return reinterpret_cast<const avatarVolumeUnit_s*>(reinterpret_cast<const uint8_t*>(unit) + step);
}

const avatarVolumeUnitSphere_s* AsSphere(const avatarVolumeUnit_s* unit) {
  return reinterpret_cast<const avatarVolumeUnitSphere_s*>(unit);
}

// The surfaces a switch of the avatar's model has on. The original reads them through a null model too (from low guest
// memory); natively that is no surfaces.
uint32_t SwitchSurfaces(const model::modelInst_s* model, int32_t index) {
  return model != nullptr ? gl::glModelGetSwitchSurfaces(model, index) : 0u;
}

// A component of a vector by its index.
float& Component(mlVec& v, uint32_t axis) {
  return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
}

float Component(const mlVec& v, uint32_t axis) {
  return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
}

// The list's top block taken (the caller made room).
avatarVolumeListUnit_s* PushItem(ds::dsList2_s* list) {
  uint8_t* item = list->top;
  list->top = item + list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  return reinterpret_cast<avatarVolumeListUnit_s*>(item);
}

// A new block at the list's top (dsList2Add, inlined): the allocation grown by its grow by count first when it is full.
avatarVolumeListUnit_s* AddItem(ds::dsList2_s* list) {
  if (list->top == list->max) {
    uint8_t* block = list->base;
    const uint32_t used = static_cast<uint32_t>(list->top.get() - block);
    const uint32_t size = static_cast<uint32_t>(static_cast<int32_t>(list->allocSize) * static_cast<int32_t>(list->blockSize)) + used;
    uint8_t* grown = static_cast<uint8_t*>(block != nullptr ? gl::glMemRealloc(block, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->top = grown + used;
    list->max = grown + size;
  }
  return PushItem(list);
}

// The model's bounding cylinder height or radius at the avatar's scales, as a size (its absolute value), 0 without
// extents.
float BoundsSize(const avatarInst_s* inst, const db::dbModel_s* model, bool radius) {
  if (model == nullptr) {
    return 0.0f;
  }
  const db::dbExtent_s* bounds = db::dbModelGetExtent(model);
  if (bounds == nullptr) {
    return 0.0f;
  }
  const float field = radius ? bounds->boundingCylinderRadius : bounds->boundingCylinderHeight;
  return std::fabs(field * inst->_model.scale.z * inst->scale.z);
}

// The upright cylinder a caller gets: at the centre, then (0, height, 0) and the radius.
void WriteCylinder(prim::PrimCylinder_s* out, const mlVec& base, float height, float radius) {
  out->head.type = prim::kPrimTypeCylinder;
  out->head.size = kPrimCylinderSize;
  out->head.valid = 1;
  out->base = base;
  out->axis = {0.0f, height, 0.0f};
  out->radius = radius;
}

// A box's centre and three axes from its extents and a matrix: each axis is a row of the matrix scaled by its extent.
void PlaceBox(avatarVolumeBox_s* box, const avatarVolume_s& volume, const mlMtx44& matrix) {
  box->centre = TransformPoint(volume.boxCentre, matrix);
  box->xAxis = Row(matrix, 0) * volume.boxExtents.x;
  box->yAxis = Row(matrix, 1) * volume.boxExtents.y;
  box->zAxis = Row(matrix, 2) * volume.boxExtents.z;
}

// A box's half extents from its axes' lengths, and its axes made unit length.
void NormaliseBox(avatarVolumeBox_s* box) {
  box->extents = {Length(box->xAxis), Length(box->yAxis), Length(box->zAxis)};
  box->xAxis *= 1.0f / box->extents.x;
  box->yAxis *= 1.0f / box->extents.y;
  box->zAxis *= 1.0f / box->extents.z;
}

// What the original reads where it takes a joint matrix from a pose it does not have (low guest memory, zeros).
const mlMtx44 kLowGuestMemory{};

// The matrix of a joint in a pose, after the pose's header; kLowGuestMemory when the pose has no matrices or there is
// no pose (the original computes an address in low guest memory for both).
const mlMtx44* JointMatrix(const anim::animPose_s* pose, int32_t joint) {
  if (pose == nullptr || pose->noMtxBuffer != 0) {
    return &kLowGuestMemory;
  }
  return reinterpret_cast<const mlMtx44*>(reinterpret_cast<const uint8_t*>(pose) + sizeof(anim::animPose_s)) + joint;
}

// The zero velocity of the capsule a point is swept against (0x820EB760).
const mlVec kStill{0.0f, 0.0f, 0.0f};

}  // namespace

// avatarVolumeConstruct(inst): the avatar's volume list built from its model's volume records, with every record's
// surfaces gathered. A pinata (class 34) also takes its first joint, and when it has more than one body sphere
// (surface 4) they are merged into one box at the end: a centre at their average and half extents grown to take in
// each (from what the fields held before). Retail quirk: a pinata with one body sphere still leaves it out of the list
// and grows the extents about a centre never set.
void avatarVolumeConstruct(avatarInst_s* inst) {
  const db::dbModelVolumeList_s* volumes = Volumes(inst);
  avatarVolume_s& volume = inst->_volume;
  volume.allUnitsMask = 0;
  volume.boxJoint = -1;
  if (volumes == nullptr) {
    return;
  }
  const bool pinata = static_cast<int32_t>(inst->objectInstance.defId) == kDefIdPinataAvatar;
  uint32_t count = 0;
  uint32_t spheres = 0;
  mlVec sum{};
  const avatarVolumeUnit_s* first = FirstUnit(volumes);
  for (const avatarVolumeUnit_s* unit = first; unit != nullptr; unit = NextUnit(unit)) {
    ++count;
    volume.allUnitsMask |= unit->surfaceMask;
    if (pinata) {
      const int32_t joint = unit->joint;
      if (joint != -1 && volume.boxJoint == -1) {
        volume.boxJoint = joint;
      }
      if ((unit->surfaceMask & kSurfaceMaskBodySphere) != 0) {
        ++spheres;
        const mlVec& centre = AsSphere(unit)->centre;
        sum += centre;
      }
    }
  }
  const bool merge = pinata && spheres > 1;
  uint32_t dataSize = count * static_cast<uint32_t>(sizeof(avatarVolumePole_s));
  if (merge) {
    const float inverse = 1.0f / static_cast<float>(spheres);
    volume.boxCentre = sum * inverse;
    count -= spheres;
    dataSize = count * static_cast<uint32_t>(sizeof(avatarVolumePole_s)) + static_cast<uint32_t>(sizeof(avatarVolumeBox_s));
    count += 1;
  }
  ds::dsList2ConstructX(&volume.volumeList, static_cast<int32_t>(sizeof(avatarVolumeListUnit_s)), static_cast<int32_t>(count), 0);
  uint8_t* data = static_cast<uint8_t*>(gl::glMemAllocCleared(dataSize));
  volume.volumeData = data;
  for (const avatarVolumeUnit_s* unit = first; unit != nullptr; unit = NextUnit(unit)) {
    if (pinata && unit->surfaceMask == kSurfaceMaskBodySphere) {
      const avatarVolumeUnitSphere_s* sphere = AsSphere(unit);
      const float radius = sphere->radius;
      for (uint32_t axis = 0; axis < 3; ++axis) {
        const float reach = std::fabs(Component(sphere->centre, axis) - Component(volume.boxCentre, axis)) + radius;
        const float extent = Component(volume.boxExtents, axis);
        Component(volume.boxExtents, axis) = std::max(reach, extent);
      }
      continue;
    }
    avatarVolumeListUnit_s* item = AddItem(&volume.volumeList);
    item->type = kVolumeListPole;
    item->surfaceType = unit->surfaceType;
    item->switchId = unit->switchId;
    item->surfaceMask = unit->surfaceMask;
    item->data = data;
    data += sizeof(avatarVolumePole_s);
    item->surfaceFlags = unit->surfaceFlags;
    item->unit = unit;
  }
  if (merge) {
    if (volume.volumeList.top == volume.volumeList.max) {
      ds::meRealloc(&volume.volumeList, volume.volumeList.allocSize);
    }
    avatarVolumeListUnit_s* item = PushItem(&volume.volumeList);
    item->type = kVolumeListBox;
    item->surfaceType = 0;
    item->switchId = 0;
    item->surfaceMask = kSurfaceMaskBodySphere;
    item->surfaceFlags = 0;
    item->data = data;
  }
  volume.lastTickUpdated = 0;
}
DETIP_NATIVE(sub_821EE698, avatarVolumeConstruct);

// avatarVolumeDestruct(inst): the volume list destructed, the volume data and bounding volume list freed.
void avatarVolumeDestruct(avatarInst_s* inst) {
  avatarVolume_s& volume = inst->_volume;
  ds::dsList2Destruct(&volume.volumeList);
  if (volume.volumeData != nullptr) {
    gl::glMemFree(volume.volumeData);
    volume.volumeData = nullptr;
  }
  if (volume.boundingVolumeList != nullptr) {
    gl::glMemFree(volume.boundingVolumeList);
    volume.boundingVolumeList = nullptr;
  }
}
DETIP_NATIVE(sub_821EE9E0, avatarVolumeDestruct);

// avatarVolumeGetFirstVolumeUnitMatching(inst, mask, unused, switchId, checkSwitch): the model's first sphere record with
// a surface in mask and switch switchId (-1 for any); with checkSwitch, its switch must have one of mask's surfaces on.
const avatarVolumeUnit_s* avatarVolumeGetFirstVolumeUnitMatching(avatarInst_s* inst, uint32_t mask, uint32_t unused, uint32_t switchId, uint32_t checkSwitch) {
  const db::dbModelVolumeList_s* volumes = Volumes(inst);
  if (volumes == nullptr) {
    return nullptr;
  }
  for (const avatarVolumeUnit_s* unit = FirstUnit(volumes); unit != nullptr; unit = NextUnit(unit)) {
    if ((unit->surfaceMask & mask) == 0 || unit->type != kVolumeUnitSphere) {
      continue;
    }
    const int16_t wanted = static_cast<int16_t>(switchId);
    const int16_t own = unit->switchId;
    if (wanted != -1 && own != wanted) {
      continue;
    }
    if (checkSwitch == 0) {
      return unit;
    }
    if ((SwitchSurfaces(inst->_model.draw, own) & mask) != 0) {
      return unit;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821EEA50, avatarVolumeGetFirstVolumeUnitMatching);

// avatarVolumeGetNumberOfVolumesWithMask(inst, mask): how many of the model's volume records have a surface in mask.
uint32_t avatarVolumeGetNumberOfVolumesWithMask(avatarInst_s* inst, uint32_t mask) {
  const db::dbModelVolumeList_s* volumes = Volumes(inst);
  uint32_t count = 0;
  if (volumes == nullptr) {
    return 0;
  }
  for (const avatarVolumeUnit_s* unit = FirstUnit(volumes); unit != nullptr; unit = NextUnit(unit)) {
    if ((unit->surfaceMask & mask) != 0) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_821EEB70, avatarVolumeGetNumberOfVolumesWithMask);

// avatarVolumeUpdate(inst): the avatar's volume list placed for the scene's frame, once a frame (every call without a
// scene): each pole through its record's transform, the box (the merged body spheres) from the first joint's matrix
// times the basis, or the basis alone without a joint, with its axes' lengths and unit axes.
void avatarVolumeUpdate(avatarInst_s* inst) {
  avatarVolume_s& volume = inst->_volume;
  app::appScene_s* scene = inst->scene;
  const uint32_t sceneFrame = scene != nullptr ? app::appSceneGetTick(scene) : 0u;
  const mlMtx44* basis = &inst->_mtx.basis;
  model::modelInst_s* model = inst->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  if (!(sceneFrame > volume.lastTickUpdated) && sceneFrame != 0) {
    return;
  }
  uint8_t* end = volume.volumeList.top;
  for (uint8_t* at = volume.volumeList.base; at < end; at += sizeof(avatarVolumeListUnit_s)) {
    avatarVolumeListUnit_s* item = reinterpret_cast<avatarVolumeListUnit_s*>(at);
    if (item->type == kVolumeListPole) {
      mlVec centre;
      avatarVolumePole_s* pole = static_cast<avatarVolumePole_s*>(item->data.get());
      const float radius = avatarVolumeUnitSphereTransform(item->unit, basis, pose, &centre);
      pole->centre = centre;
      pole->radius = radius;
      continue;
    }
    if (item->type != kVolumeListBox) {
      continue;
    }
    const int32_t joint = volume.boxJoint;
    avatarVolumeBox_s* box = static_cast<avatarVolumeBox_s*>(item->data.get());
    if (joint != -1) {
      // Retail quirk: an avatar without a model reads its pose's flag at guest address 8 (JointMatrix).
      const anim::animPose_s* jointPose = avatarModelGetPose(inst);
      mlMtx44 matrix;
      d3dx::D3DXMatrixMultiply(&matrix, JointMatrix(jointPose, joint), basis);
      PlaceBox(box, volume, matrix);
    } else {
      PlaceBox(box, volume, *basis);
    }
    NormaliseBox(box);
  }
  volume.lastTickUpdated = sceneFrame;
}
DETIP_NATIVE(sub_821EEBD0, avatarVolumeUpdate);

// avatarVolumeCalculateBoundingCylinderX(inst, out, mask, average, checkSwitch): an upright cylinder around the
// avatar's volume records of the mask (with checkSwitch, only those whose switch has a surface of the mask on), kept as
// prims in its bounding list: about their average centre (average) or its position, from the lowest to the highest
// point, as wide as the farthest. Without volumes it is the model's bounding size, and without matching ones a
// cylinder of that size too. Returns how many prims it took in.
uint32_t avatarVolumeCalculateBoundingCylinderX(avatarInst_s* inst, prim::PrimCylinder_s* out, uint32_t mask, int32_t average, int32_t checkSwitch) {
  mlVec pos;
  avatarPosGet(inst, &pos);
  const db::dbModel_s* params = inst->_model.model;
  const db::dbModelVolumeList_s* volumes = params != nullptr ? db::dbModelGetVolumeList(params) : nullptr;
  if (volumes == nullptr) {
    const float radius = BoundsSize(inst, params, true);
    const float height = BoundsSize(inst, params, false);
    WriteCylinder(out, pos, height, radius);
    return 0;
  }
  model::modelInst_s* model = inst->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  Ptr<ds::dsList_s>* listHolder = &inst->_volume.boundingVolumeList;
  const model::modelInst_s* drawModel = inst->_model.draw;
  const mlMtx44* basis = &inst->_mtx.basis;
  if (*listHolder == nullptr) {
    const uint32_t count = avatarVolumeGetNumberOfVolumesWithMask(inst, mask);
    *listHolder = ds::dsListAllocX(static_cast<int32_t>(sizeof(prim::PrimUnion_u)), static_cast<int32_t>(count));
  } else {
    ds::dsList_s* list = *listHolder;
    list->listSize = 0;
    list->top = list->base;
  }
  mlVec sum{};
  for (const avatarVolumeUnit_s* unit = FirstUnit(volumes); unit != nullptr; unit = NextUnit(unit)) {
    const bool switchedOn = checkSwitch == 0 || (SwitchSurfaces(drawModel, unit->switchId) & mask) != 0;
    if (!switchedOn || (unit->surfaceMask & mask) == 0) {
      continue;
    }
    if (unit->type == kVolumeUnitCylinder) {
      prim::PrimUnion_u* prim = static_cast<prim::PrimUnion_u*>(ds::dsListInsert(listHolder));
      db::dbVolumeCylinderTransformToVerticalPrimCylinder(reinterpret_cast<const db::dbModelVolume_s*>(unit), basis, pose, &prim->cylinder);
      sum.x += prim->cylinder.base.x;
      sum.z += prim->cylinder.base.z;
      sum.y = prim->cylinder.axis.y + prim->cylinder.base.y + sum.y;
    } else if (unit->type == kVolumeUnitSphere) {
      prim::PrimUnion_u* prim = static_cast<prim::PrimUnion_u*>(ds::dsListInsert(listHolder));
      db::dbVolumeSphereTransformToPrimSphere(reinterpret_cast<const db::dbModelVolume_s*>(unit), basis, pose, &prim->sphere);
      sum += prim->sphere.centre;
    }
  }
  ds::dsList_s* list = *listHolder;
  if (list->top == list->base) {
    params = inst->_model.model;
    const float radius = BoundsSize(inst, params, true);
    const float height = BoundsSize(inst, params, false);
    WriteCylinder(out, pos, height, radius);
    return 0;
  }
  float x;
  float y;
  float z;
  if (average != 0) {
    const uint32_t count = list->listSize;
    const float inverse = 1.0f / static_cast<float>(count);
    x = inverse * sum.x;
    y = inverse * sum.y;
    z = sum.z * inverse;
  } else {
    avatarPosGet(inst, &pos);
    z = pos.z;
    y = pos.y;
    x = pos.x;
  }
  float radius = 0.0f;
  float low = y;
  float high = y;
  list = *listHolder;
  uint8_t* end = list->top;
  for (uint8_t* at = list->base; at < end; at += sizeof(prim::PrimUnion_u)) {
    const prim::PrimUnion_u* prim = reinterpret_cast<const prim::PrimUnion_u*>(at);
    const uint8_t type = prim->head.type;
    if (type != prim::kPrimTypeSphere && type != prim::kPrimTypeCylinder) {
      continue;
    }
    const bool sphere = type == prim::kPrimTypeSphere;
    // A sphere's centre and a cylinder's base sit in the same place.
    const float dx = prim->sphere.centre.x - x;
    const float dz = prim->sphere.centre.z - z;
    const float across = sphere ? prim->sphere.radius : prim->cylinder.radius;
    const float reach = std::sqrt(dx * dx + dz * dz) + across;
    radius = std::max(radius, reach);
    if (sphere) {
      const float centre = prim->sphere.centre.y;
      const float bottom = centre - across;
      const float top = centre + across;
      low = std::min(low, bottom);
      high = std::max(top, high);
    } else {
      const float bottom = prim->cylinder.base.y;
      const float top = prim->cylinder.axis.y + bottom;
      low = std::min(low, bottom);
      high = std::max(top, high);
    }
  }
  WriteCylinder(out, {x, low, z}, high - low, radius);
  return (*listHolder)->listSize;
}
DETIP_NATIVE(sub_821EF100, avatarVolumeCalculateBoundingCylinderX);

// mlIntersectMovingPointWithCapsule(start, dir, centre, axes, extents, time) (IDA: avatarVolumeGetVolumeLabelSurfaceMasks;
// it is the maths library's, mapped here): the moving point against the box (a volume list's "capsule") at rest,
// within the move; true on a hit at a time of 0 or more.
int32_t mlIntersectMovingPointWithCapsule(const mlVec* start, const mlVec* dir, const mlVec* centre, const float* axes, const mlVec* extents, float* time) {
  constexpr float kFullScale = 1.0f;  // 0x8215C734
  if (intersect::intrSweepPointOBB(start, dir, centre, extents, axes, &kStill, static_cast<double>(kFullScale), time) == 0) {
    return 0;
  }
  return *time >= 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_822459C0, mlIntersectMovingPointWithCapsule);

}  // namespace detip::native::avatar
