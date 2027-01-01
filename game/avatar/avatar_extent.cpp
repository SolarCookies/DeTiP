// avatar_extent, native: how big an avatar is: its proximity sphere from the model's extents and the root joint's
// scale, the cylinder its animation sweeps, and bounding volumes for the world.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// The root joint entry of a model with none.
constexpr uint32_t kNoJoint = 255;

// The node types avatarExtent_Serialise gives the cylinder and its vectors.
constexpr uint32_t kNodeCylinder = 19;
constexpr uint32_t kNodeVec = ml::kTypeIdVec;

// The extents of the avatar's model, or null.
const db::dbExtent_s* ModelExtents(const avatarInst_s* inst) {
  const db::dbModel_s* model = inst->_model.model;
  return model != nullptr ? db::dbModelGetExtent(model) : nullptr;
}

// The avatar's overall scale: its model's z scale times its own.
float OverallScale(const avatarInst_s* inst) {
  return inst->_model.scale.z * inst->scale.z;
}

}  // namespace

// avatarExtentReset(inst): the extent from the model's extents scaled by the model's z scale: the cylinder's offset,
// its above and below (half the height each) and radius; the proximity scaler 1 and the proximity radius the larger
// of the bounding sphere and the model's proximity sphere, scaled. Without extents the radius is 0. The cache is
// invalidated.
void avatarExtentReset(avatarInst_s* inst) {
  avatarExtent_s& extent = inst->_extent;
  avatarExtentCylinder_s& cylinder = extent.animatedCylinder;
  const db::dbExtent_s* extents = ModelExtents(inst);
  if (extents != nullptr) {
    const float modelScale = inst->_model.scale.z;
    cylinder.offset = extents->boundingCylinderOffset;
    cylinder.offset.x = extents->boundingCylinderOffset.x * modelScale;
    cylinder.offset.y *= modelScale;
    cylinder.offset.z *= modelScale;
    cylinder.below = extents->boundingCylinderHeight * 0.5f * modelScale;
    cylinder.above = cylinder.below;
    cylinder.radius = extents->boundingCylinderRadius * modelScale;
  }
  extent.proximitySphereScaler = 1.0f;
  if (extents == nullptr) {
    extent.proximitySphereRadius = 0.0f;
    cylinder.cachedObjectSpace.isValid = 0;
    return;
  }
  const float scale = OverallScale(inst);
  const float sphere = extents->proximitySphereRadius;
  const float bounding = cylinder.boundingSphereRadius;
  cylinder.cachedObjectSpace.isValid = 0;
  const float model = std::fabs(sphere * scale);
  const float own = bounding * scale;
  extent.proximitySphereRadius = std::max(model, own);
}
DETIP_NATIVE(sub_821E2E08, avatarExtentReset);

// avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(inst): on the ticks the load balance key does not
// fall on, the cylinder's base taken from its cached object space base through the basis, and its offset from the
// avatar. 1 when it did.
int32_t avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(avatarInst_s* inst) {
  avatarExtentCylinder_s& cylinder = inst->_extent.animatedCylinder;
  const avatarExtentCache_s& cache = cylinder.cachedObjectSpace;
  if (cache.isValid == 0) {
    return 0;
  }
  const uint32_t counter = app::appSceneGetPinataSceneTick(inst->scene);
  if (((counter ^ cache.loadBalanceKey) & 3u) == 0) {
    return 0;
  }
  mlVec pos;
  avatarPosGet(inst, &pos);
  cylinder.base = TransformPoint(cache.base, inst->_mtx.basis);
  cylinder.offset = cylinder.base - pos;
  return 1;
}
DETIP_NATIVE(sub_821E2F00, avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData);

// avatarExtentUpdateAnimatedCylinder(inst, base, above, below, radius): the cylinder at base (its offset from the
// avatar too) with its sizes; the bounding sphere radius is sqrt(max(above, below)^2 + radius^2). The cache is
// invalidated.
void avatarExtentUpdateAnimatedCylinder(avatarInst_s* inst, const mlVec* base, float above, float below, float radius) {
  mlVec pos;
  avatarPosGet(inst, &pos);
  avatarExtentCylinder_s& cylinder = inst->_extent.animatedCylinder;
  const float larger = std::max(below, above);
  cylinder.base = *base;
  cylinder.offset = cylinder.base - pos;
  cylinder.above = above;
  cylinder.cachedObjectSpace.isValid = 0;
  cylinder.below = below;
  cylinder.radius = radius;
  cylinder.boundingSphereRadius = std::sqrt(larger * larger + radius * radius);
}
DETIP_NATIVE(sub_821E3028, avatarExtentUpdateAnimatedCylinder);

// avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, mask): the cylinder from the bounding cylinder of the
// avatar's volumes in mask, taken back to the avatar's scale (y for the heights, z for the radius). The original
// passes a sixth argument of 0 that avatarVolumeCalculateBoundingCylinderX does not take.
void avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatarInst_s* inst, uint32_t mask) {
  mlVec pos;
  avatarPosGet(inst, &pos);
  prim::PrimCylinder_s cylinder;
  avatarVolumeCalculateBoundingCylinderX(inst, &cylinder, mask, 1, 1);
  const float top = cylinder.axis.y + cylinder.base.y;
  const float below = cylinder.base.y - pos.y;
  const float radius = cylinder.radius / inst->scale.z;
  const float inverse = 1.0f / inst->scale.y;
  const float above = top - pos.y;
  avatarExtentUpdateAnimatedCylinder(inst, &cylinder.base, above * inverse, below * inverse, radius);
}
DETIP_NATIVE(sub_821E30F0, avatarExtentUpdateAnimatedCylinderFromVolumeMask);

// avatarExtentUpdateProximitySphereScale(inst): the proximity scaler from the root joint's pose matrix (the longest of
// its three rows), then the proximity radius as in avatarExtentReset times the scaler. Nothing without extents; the
// scaler stays as it is without a root joint or pose.
void avatarExtentUpdateProximitySphereScale(avatarInst_s* inst) {
  const db::dbExtent_s* extents = ModelExtents(inst);
  if (extents == nullptr) {
    return;
  }
  avatarExtent_s& extent = inst->_extent;
  const uint8_t* table = db::dbModelGetJointTable(inst->_model.model);
  const uint32_t root = (table != nullptr ? *table : kNoJoint) & 0xFFu;
  model::modelInst_s* draw = inst->_model.draw;
  if (root != kNoJoint && draw != nullptr) {
    const anim::animPose_s* pose = gl::glModelGetPose(draw);
    const mlMtx44* mtx = pose != nullptr ? reinterpret_cast<const mlMtx44*>(reinterpret_cast<const uint8_t*>(pose) + sizeof(anim::animPose_s)) + root : nullptr;
    if (mtx != nullptr) {
      extent.proximitySphereScaler = std::max({Length(Row(*mtx, 0)), Length(Row(*mtx, 1)), Length(Row(*mtx, 2))});
    }
  }
  const float scale = OverallScale(inst);
  const float sphere = extents->proximitySphereRadius;
  const float scaler = extent.proximitySphereScaler;
  const float bounding = extent.animatedCylinder.boundingSphereRadius;
  const float model = std::fabs(sphere * scale) * scaler;
  const float own = bounding * scale;
  extent.proximitySphereRadius = std::max(model, own);
}
DETIP_NATIVE(sub_821E3180, avatarExtentUpdateProximitySphereScale);

// avatarExtentGetApproxCentre(inst, centre): the avatar's position raised by half its scaled model height.
void avatarExtentGetApproxCentre(avatarInst_s* inst, mlVec* centre) {
  avatarPosGet(inst, centre);
  const db::dbExtent_s* extents = ModelExtents(inst);
  float height = 0.0f;
  if (extents != nullptr) {
    const float own = inst->scale.z;
    const float scale = inst->_model.scale.z * own;
    height = std::fabs(scale * extents->boundingCylinderHeight);
  }
  centre->y += height * 0.5f;
}
DETIP_NATIVE(sub_821E3308, avatarExtentGetApproxCentre);

// avatarExtentGetBoundingSphereRadius(inst, radius): the model's bounding sphere centre scaled (the original's name; it
// fills a vector), zero without extents.
void avatarExtentGetBoundingSphereRadius(avatarInst_s* inst, mlVec* radius) {
  const db::dbExtent_s* extents = ModelExtents(inst);
  if (extents == nullptr) {
    *radius = {};
    return;
  }
  *radius = extents->boundingSphereCentre * OverallScale(inst);
}
DETIP_NATIVE(sub_821E3380, avatarExtentGetBoundingSphereRadius);

// avatarExtentGetBoundingSphereTransformed(inst, centre, radius): the model's bounding sphere in the world: its centre
// through the basis and its radius scaled. Without extents: the avatar's position, radius 1, and 0 is returned.
int32_t avatarExtentGetBoundingSphereTransformed(avatarInst_s* inst, mlVec* centre, float* radius) {
  const db::dbExtent_s* extents = ModelExtents(inst);
  if (extents == nullptr) {
    avatarPosGet(inst, centre);
    *radius = 1.0f;
    return 0;
  }
  *centre = TransformPoint(extents->boundingSphereCentre, inst->_mtx.basis);
  const db::dbExtent_s* again = ModelExtents(inst);
  if (again == nullptr) {
    *radius = 0.0f;
    return 1;
  }
  const float scale = OverallScale(inst);
  *radius = std::fabs(scale * again->boundingSphereRadius);
  return 1;
}
DETIP_NATIVE(sub_821E3400, avatarExtentGetBoundingSphereTransformed);

// avatarExtentGetBoundingCylinderRadius(inst): the model's cylinder radius scaled, 0 without extents.
float avatarExtentGetBoundingCylinderRadius(avatarInst_s* inst) {
  const db::dbExtent_s* extents = ModelExtents(inst);
  if (extents == nullptr) {
    return 0.0f;
  }
  const float scale = OverallScale(inst);
  return std::fabs(scale * extents->boundingCylinderRadius);
}
DETIP_NATIVE(sub_821E3530, avatarExtentGetBoundingCylinderRadius);

// avatarExtentGetAnimatedCylinderRadiusAndPosition(inst, radius, pos): the animated cylinder's radius scaled and its
// base, the avatar's position plus the offset.
void avatarExtentGetAnimatedCylinderRadiusAndPosition(avatarInst_s* inst, float* radius, mlVec* pos) {
  const avatarExtentCylinder_s& cylinder = inst->_extent.animatedCylinder;
  avatarPosGet(inst, pos);
  *pos += cylinder.offset;
  *radius = std::fabs(inst->_model.scale.z * cylinder.radius * inst->scale.z);
}
DETIP_NATIVE(sub_821E3578, avatarExtentGetAnimatedCylinderRadiusAndPosition);

// avatarExtent_Serialise(stream, extent): the proximity sphere, then the animated cylinder as an unregistered structure
// (its base and offset vectors, each a registered structure cleared on a failed read, its radius, above, below and the
// bounding sphere radius); its cache is not saved. Always 1.
int32_t avatarExtent_Serialise(serialiseStream_s* stream, avatarExtent_s* extent) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarExtent_s)));
  serialise::RWFloat(stream, &extent->proximitySphereScaler, "proximitySphereScaler");
  serialise::RWFloat(stream, &extent->proximitySphereRadius, "proximitySphereRadius");
  avatarExtentCylinder_s* cylinder = &extent->animatedCylinder;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, cylinder, "animatedCylinder", kNodeCylinder, 0) == 0) {
    serialise::serialiseStreamRW_Failed(stream, cylinder, static_cast<uint32_t>(sizeof(avatarExtentCylinder_s)));
    return 1;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarExtentCylinder_s)));
  serialise::RWStructure(stream, &cylinder->base, "base", kNodeVec, 1, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &cylinder->offset, "offset", kNodeVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &cylinder->radius, "radius");
  serialise::RWFloat(stream, &cylinder->above, "above");
  serialise::RWFloat(stream, &cylinder->below, "below");
  serialise::RWFloat(stream, &cylinder->boundingSphereRadius, "boundingSphereRadius");
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821E3600, avatarExtent_Serialise);

}  // namespace detip::native::avatar
