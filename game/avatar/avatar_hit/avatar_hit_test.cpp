// avatar_hit_test, native: testing points and spheres, static, moving and in a frustum, against an avatar: first
// against its proximity sphere (the culls), then against its model's triangle hit units or its volume list (poles and
// boxes), making a hit result for each volume hit.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list.h"
#include "game/hit/hit_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_isect.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

constexpr float kNormalBias = std::bit_cast<float>(0x3727C5ACu);      // 0x821613DC, 1e-5
constexpr float kAxisBias = std::bit_cast<float>(0x00800000u);        // 0x821614E8, FLT_MIN
constexpr float kStillStep = std::bit_cast<float>(0x3A83126Fu);       // 0x8204A4A0, 0.001: the x step of a move of length 0
constexpr float kGrabPush = std::bit_cast<float>(0x3A83126Fu);        // 0x8204A4A0: how far a grab's hit sits back along the normal
constexpr float kSteepNormalY = std::bit_cast<float>(0xBF333333u);    // 0x820CC440, -0.7

// A hit result's sphere: kind 1, made at size 20 and then set to 40 as the original does.
constexpr uint8_t kResultSphereSizeFirst = 20;
constexpr uint8_t kResultSphereSize = 40;

// A kind of avatar (_pinata.tagClass) whose steep normals from below a box's top lose their y.
constexpr int32_t kKindFlattened = 13;

// The surfaces a volume's switch has on in the avatar's model. The original reads them through a null model too (from
// low guest memory); natively that is no surfaces.
uint32_t SwitchMask(const avatarInst_s* inst, const avatarVolumeListUnit_s* volume) {
  const model::modelInst_s* model = inst->_model.draw;
  return model != nullptr ? gl::glModelGetSwitchSurfaces(model, volume->switchId) : 0u;
}

const void* ModelJointHits(const avatarInst_s* inst) {
  const model::modelInst_s* model = inst->_model.draw;
  return model != nullptr ? gl::glModelGetJointHits(model) : nullptr;
}

const anim::animPose_s* ModelJoints(const avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

// The avatar's volume list, first and one past the last.
avatarVolumeListUnit_s* VolumesBegin(const avatarInst_s* inst) {
  return reinterpret_cast<avatarVolumeListUnit_s*>(inst->_volume.volumeList.base.get());
}

avatarVolumeListUnit_s* VolumesEnd(const avatarInst_s* inst) {
  return reinterpret_cast<avatarVolumeListUnit_s*>(inst->_volume.volumeList.top.get());
}

const avatarVolumePole_s* Pole(const avatarVolumeListUnit_s* volume) {
  return static_cast<const avatarVolumePole_s*>(volume->data.get());
}

const avatarVolumeBox_s* Box(const avatarVolumeListUnit_s* volume) {
  return static_cast<const avatarVolumeBox_s*>(volume->data.get());
}

// A box's three unit axes, as the intersection functions take them.
const float* BoxAxes(const avatarVolumeBox_s* box) {
  return &box->xAxis.x;
}

hit::HitResult_s* InsertHit(Ptr<ds::dsList_s>* hits) {
  return static_cast<hit::HitResult_s*>(ds::dsListInsert(hits));
}

// The segment cut at a hit: end moved to start + dir * time, and dir to the new end less start.
void ClipSegment(const mlVec* start, mlVec* end, mlVec* dir, float time) {
  *end = *start + *dir * time;
  *dir = *end - *start;
}

}  // namespace

// avatarHitTestCullStaticSphere(inst, pos, radius): true when the sphere lies wholly outside the avatar's proximity
// sphere.
int32_t avatarHitTestCullStaticSphere(avatarInst_s* inst, const mlVec* pos, float radius) {
  mlVec centre;
  avatarPosGet(inst, &centre);
  const float reach = inst->_extent.proximitySphereRadius + radius;
  return DistanceSq(centre, *pos) > reach * reach ? 1 : 0;
}
DETIP_NATIVE(sub_821E4D20, avatarHitTestCullStaticSphere);

// avatarHitTestCullMovingSphere(inst, start, dir, radius): true when the line through start along dir passes outside
// the avatar's proximity sphere grown by radius (the squared cross product over the squared length of dir).
int32_t avatarHitTestCullMovingSphere(avatarInst_s* inst, const mlVec* start, const mlVec* dir, float radius) {
  mlVec centre;
  avatarPosGet(inst, &centre);
  const float reach = inst->_extent.proximitySphereRadius + radius;
  const float crossSqr = LengthSq(Cross(*start - centre, *dir));
  return crossSqr * (1.0f / (LengthSq(*dir) + kAxisBias)) < reach * reach ? 0 : 1;
}
DETIP_NATIVE(sub_821E4C50, avatarHitTestCullMovingSphere);

// avatarHitTestCullMovingPoint(inst, start, end): true when the point of the segment nearest the avatar's position
// lies outside its proximity sphere. A segment of length 0 is taken along x.
int32_t avatarHitTestCullMovingPoint(avatarInst_s* inst, const mlVec* start, const mlVec* end) {
  mlVec way = *end - *start;
  if (way.x == 0.0f && way.y == 0.0f && way.z == 0.0f) {
    way.x = kStillStep;
  }
  const float length = Length(way);
  way *= ml::mlFastInvSqrt(LengthSq(way));
  mlVec centre;
  avatarPosGet(inst, &centre);
  const float along = std::min(std::max(0.0f, Dot(centre - *start, way)), length);
  const float proximity = inst->_extent.proximitySphereRadius;
  return DistanceSq(*start + way * along, centre) <= proximity * proximity ? 0 : 1;
}
DETIP_NATIVE(sub_821E4B10, avatarHitTestCullMovingPoint);

// meMakeHitResult(result, position, push, centre, volume, radius): a hit at position pushed back by push along the
// normal from centre, the hit sphere (centre, radius), and the volume's surface, flags and label.
void meMakeHitResult(hit::HitResult_s* result, const mlVec* position, float push, const mlVec* centre, const avatarVolumeListUnit_s* volume, float radius) {
  const mlVec from = *position - *centre;
  result->normal = from * (1.0f / (Length(from) + kNormalBias));
  result->point = *position - result->normal * push;
  result->primitive.head.size = kResultSphereSizeFirst;
  result->primitive.head.type = prim::kPrimTypeSphere;
  result->primitive.head.valid = 1;
  result->primitive.sphere.centre = *centre;
  result->primitive.head.size = kResultSphereSize;
  result->primitive.sphere.radius = radius;
  result->surfaceFlags = volume->surfaceFlags;
  result->surfaceType = volume->surfaceType;
  result->surfaceMask = volume->surfaceMask;
  result->triggerId = 0;
  result->label = static_cast<uint16_t>(volume->switchId);
  result->ref = nullptr;
  result->isValid = 1;
}
DETIP_NATIVE(sub_821E4DA8, meMakeHitResult);

// _avatarHitTestStaticSphereVol(inst, pos, radius, mask, hits): a hit result appended to hits for every volume of a
// surface in mask the sphere touches; true when there was one.
int32_t _avatarHitTestStaticSphereVol(avatarInst_s* inst, const mlVec* pos, float radius, uint32_t mask, Ptr<ds::dsList_s>* hits) {
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  if (surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullStaticSphere(inst, pos, radius) != 0) {
    return 0;
  }
  avatarVolumeListUnit_s* end = VolumesEnd(inst);
  int32_t found = 0;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < end; ++volume) {
    if ((SwitchMask(inst, volume) & surfaces & volume->surfaceMask) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    hit::HitResult_s* result = nullptr;
    float shapeRadius = 0.0f;
    if (volume->type == kVolumeListPole) {
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      const float reach = pole->radius + radius;
      if (DistanceSq(*pos, pole->centre) > reach * reach) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      if (ml::intrStaticSphereOBB(pos, radius, &box->centre, &box->extents, BoxAxes(box)) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = Length(box->extents);
    } else {
      continue;
    }
    meMakeHitResult(result, pos, 1.0f, shape, volume, shapeRadius);
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_821E47D0, _avatarHitTestStaticSphereVol);

// avatarHitTestFrustumVol(inst, frustum, mask, excludeMask, hits): nothing when the avatar has a surface in
// excludeMask; else a hit result appended to hits for every volume of a surface in mask inside the frustum, once the
// avatar's proximity sphere is in it. True when there was one.
int32_t avatarHitTestFrustumVol(avatarInst_s* inst, const ml::mlFrustum_s* frustum, uint32_t mask, uint32_t excludeMask, Ptr<ds::dsList_s>* hits) {
  const uint32_t hitMask = inst->_hit.hitMask;
  if ((hitMask & excludeMask) != 0) {
    return 0;
  }
  const uint32_t surfaces = hitMask & mask;
  if (surfaces == 0) {
    return 0;
  }
  const float proximity = inst->_extent.proximitySphereRadius;
  mlVec centre;
  avatarPosGet(inst, &centre);
  uint8_t plane = 0;
  if (!ml::mlSphereInFrustum(frustum, &centre, proximity, &plane)) {
    return 0;
  }
  uint8_t boxPlane = 0;
  avatarVolumeListUnit_s* end = VolumesEnd(inst);
  int32_t found = 0;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < end; ++volume) {
    if ((SwitchMask(inst, volume) & volume->surfaceMask & surfaces) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    hit::HitResult_s* result = nullptr;
    float shapeRadius = 0.0f;
    if (volume->type == kVolumeListPole) {
      plane = 0;
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      if (!ml::mlSphereInFrustum(frustum, &pole->centre, pole->radius, &plane)) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      boxPlane = 0;
      if (intersect::intrStaticFrustumOBBInexact(frustum, &box->centre, &box->extents, BoxAxes(box), &boxPlane) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = Length(box->extents);
    } else {
      continue;
    }
    meMakeHitResult(result, shape, 1.0f, shape, volume, shapeRadius);
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_821E4978, avatarHitTestFrustumVol);

// avatarHitTestMovingSphereVolGrab(inst, start, end, radius, mask, hits): a hit result appended to hits for every volume
// of a surface in mask the sphere moving from start to end touches, at end pushed back by radius; true when there was
// one. The time each volume test is given starts at 1 and is kept from one test to the next.
int32_t avatarHitTestMovingSphereVolGrab(avatarInst_s* inst, const mlVec* start, const mlVec* end, float radius, uint32_t mask, Ptr<ds::dsList_s>* hits) {
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  avatarVolumeListUnit_s* first = VolumesBegin(inst);
  avatarVolumeListUnit_s* last = VolumesEnd(inst);
  float time = 1.0f;
  mlVec dir = *end - *start;
  if (last == first || surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingSphere(inst, start, &dir, radius) != 0) {
    return 0;
  }
  avatarVolumeListUnit_s* stop = VolumesEnd(inst);
  int32_t found = 0;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < stop; ++volume) {
    if ((SwitchMask(inst, volume) & surfaces & volume->surfaceMask) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    hit::HitResult_s* result = nullptr;
    float shapeRadius = 0.0f;
    if (volume->type == kVolumeListPole) {
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      if (ml::mlIntersectMovingSphereWithSphere(start, radius, &dir, &pole->centre, pole->radius, &time) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      if (ml::mlIntersectMovingSphereWithBox(start, &dir, radius, &box->centre, BoxAxes(box), &box->extents, &time) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = Length(box->extents);
    } else {
      continue;
    }
    meMakeHitResult(result, end, radius, shape, volume, shapeRadius);
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_821E4170, avatarHitTestMovingSphereVolGrab);

// _avatarHitTestMovingPointVolGrab(inst, start, end, mask, hits): as the moving sphere grab for a point, each hit at
// end pushed back by 0.001.
int32_t _avatarHitTestMovingPointVolGrab(avatarInst_s* inst, const mlVec* start, const mlVec* end, uint32_t mask, Ptr<ds::dsList_s>* hits) {
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  avatarVolumeListUnit_s* first = VolumesBegin(inst);
  avatarVolumeListUnit_s* last = VolumesEnd(inst);
  float time = 1.0f;
  mlVec dir = *end - *start;
  if (last == first || surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingPoint(inst, start, end) != 0) {
    return 0;
  }
  avatarVolumeListUnit_s* stop = VolumesEnd(inst);
  int32_t found = 0;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < stop; ++volume) {
    if ((SwitchMask(inst, volume) & surfaces & volume->surfaceMask) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    hit::HitResult_s* result = nullptr;
    float shapeRadius = 0.0f;
    if (volume->type == kVolumeListPole) {
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      if (ml::mlIntersectMovingPointWithStaticSphereTime(start, &dir, &pole->centre, pole->radius, &time) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      if (mlIntersectMovingPointWithCapsule(start, &dir, &box->centre, BoxAxes(box), &box->extents, &time) == 0) {
        continue;
      }
      result = InsertHit(hits);
      shapeRadius = Length(box->extents);
    } else {
      continue;
    }
    meMakeHitResult(result, end, kGrabPush, shape, volume, shapeRadius);
    found = 1;
  }
  return found;
}
DETIP_NATIVE(sub_821E45F8, _avatarHitTestMovingPointVolGrab);

// _avatarHitTestMovingPoint(inst, start, end, mask, flags, out): the segment tested against the model's triangle hit
// units (dbTriHitTestMovingPoint, in the avatar's basis with its joints); the hit result copied to out. True on a hit.
int32_t _avatarHitTestMovingPoint(avatarInst_s* inst, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* out) {
  const db::dbTriHit_s* triHits = avatarHitGetTriHits(inst);
  if (triHits == nullptr) {
    return 0;
  }
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  if (surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingPoint(inst, start, end) != 0) {
    return 0;
  }
  hit::HitResult_s local;
  const void* jointHits = ModelJointHits(inst);
  const anim::animPose_s* joints = ModelJoints(inst);
  // The original also leaves the avatar in the unused argument's register.
  if (db::dbTriHitTestMovingPoint(triHits, &inst->_mtx.basis, &inst->_mtx.invBasis, joints, static_cast<const uint8_t*>(jointHits), start, end, surfaces, flags, 0u, &local) == 0) {
    return 0;
  }
  if (out != &local) {
    *out = local;
  }
  return 1;
}
DETIP_NATIVE(sub_821E3A80, _avatarHitTestMovingPoint);

// _avatarHitTestMovingSphere(inst, start, dir, radius, mask, flags, out): as _avatarHitTestMovingPoint for a sphere.
int32_t _avatarHitTestMovingSphere(avatarInst_s* inst, const mlVec* start, mlVec* dir, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* out) {
  const db::dbTriHit_s* triHits = avatarHitGetTriHits(inst);
  if (triHits == nullptr) {
    return 0;
  }
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  if (surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingSphere(inst, start, dir, radius) != 0) {
    return 0;
  }
  hit::HitResult_s local;
  const void* jointHits = ModelJointHits(inst);
  const anim::animPose_s* joints = ModelJoints(inst);
  if (db::dbTriHitTestMovingSphere(triHits, &inst->_mtx.basis, &inst->_mtx.invBasis, joints, static_cast<const uint8_t*>(jointHits), start, dir, radius, surfaces, flags, 0u, &local) == 0) {
    return 0;
  }
  if (out != &local) {
    *out = local;
  }
  return 1;
}
DETIP_NATIVE(sub_821E3CE0, _avatarHitTestMovingSphere);

// _avatarHitTestStaticSphere(inst, pos, radius, mask, ignoreMask, results): the sphere tested against every triangle hit
// unit of the model by its type's static sphere test, which gets the ignore mask and the results list; true when one
// hit. (Stage 1 passes both as words; natively the list is a pointer, as the scene's hit test hands it over.)
int32_t _avatarHitTestStaticSphere(avatarInst_s* inst, const mlVec* pos, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* results) {
  const db::dbTriHit_s* triHits = avatarHitGetTriHits(inst);
  if (triHits == nullptr) {
    return 0;
  }
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  if (surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullStaticSphere(inst, pos, radius) != 0) {
    return 0;
  }
  const void* jointHits = ModelJointHits(inst);
  const anim::animPose_s* joints = ModelJoints(inst);
  int32_t found = 0;
  const db::dbTriHitUnit_s* unit = reinterpret_cast<const db::dbTriHitUnit_s*>(reinterpret_cast<const uint8_t*>(triHits) + sizeof(db::dbTriHit_s));
  for (int32_t i = 0; i < static_cast<int32_t>(triHits->numUnits); ++i) {
    const db::dbTriHitStaticSphereFunc test = db::dbTriHitGetStaticSphereTest(unit->type);
    if (test != nullptr && test(unit, &inst->_mtx.basis, &inst->_mtx.invBasis, joints, jointHits, triHits->posArray.positions, pos, radius, surfaces, ignoreMask, results) != 0) {
      found = 1;
    }
    unit = reinterpret_cast<const db::dbTriHitUnit_s*>(reinterpret_cast<const uint8_t*>(unit) + unit->size);
  }
  return found;
}
DETIP_NATIVE(sub_821E3B90, _avatarHitTestStaticSphere);

// _avatarHitTestMovingPointVol(inst, start, end, mask, result): the nearest volume of a surface in mask on the
// segment: each hit cuts the segment short (end moves back to it), so the last one is the nearest; its hit result, at
// end pushed back by 0.001, goes to result. True on a hit.
int32_t _avatarHitTestMovingPointVol(avatarInst_s* inst, const mlVec* start, mlVec* end, uint32_t mask, hit::HitResult_s* result) {
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  avatarVolumeListUnit_s* first = VolumesBegin(inst);
  avatarVolumeListUnit_s* last = VolumesEnd(inst);
  float time = 1.0f;
  mlVec dir = *end - *start;
  if (last == first || surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingPoint(inst, start, end) != 0) {
    return 0;
  }
  avatarVolumeListUnit_s* stop = VolumesEnd(inst);
  const mlVec* hitShape = nullptr;
  const avatarVolumeListUnit_s* hitVolume = nullptr;
  float hitRadius = 0.0f;
  int32_t found = 0;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < stop; ++volume) {
    if ((SwitchMask(inst, volume) & surfaces & volume->surfaceMask) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    if (volume->type == kVolumeListPole) {
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      if (ml::mlIntersectMovingPointWithStaticSphereTime(start, &dir, &pole->centre, pole->radius, &time) == 0) {
        continue;
      }
      ClipSegment(start, end, &dir, time);
      hitRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      if (mlIntersectMovingPointWithCapsule(start, &dir, &box->centre, BoxAxes(box), &box->extents, &time) == 0) {
        continue;
      }
      ClipSegment(start, end, &dir, time);
      hitRadius = Length(box->extents);
    } else {
      continue;
    }
    hitShape = shape;
    hitVolume = volume;
    time = 1.0f;
    found = 1;
  }
  if (found != 0) {
    meMakeHitResult(result, end, kGrabPush, hitShape, hitVolume, hitRadius);
  }
  return found;
}
DETIP_NATIVE(sub_821E4340, _avatarHitTestMovingPointVol);

// _avatarHitTestMovingSphereVol(inst, start, end, radius, mask, result): as _avatarHitTestMovingPointVol for a sphere,
// its hit at end pushed back by radius. When the last box hit had the sphere's lower half at or above the box's top,
// the normal is straight up; when the avatar is of kind 13 and a box was hit from below, a normal steeper than -0.7 in y
// loses its y and is normalised.
int32_t _avatarHitTestMovingSphereVol(avatarInst_s* inst, const mlVec* start, mlVec* end, float radius, uint32_t mask, hit::HitResult_s* result) {
  const uint32_t surfaces = inst->_hit.hitMask & mask;
  avatarVolumeListUnit_s* first = VolumesBegin(inst);
  avatarVolumeListUnit_s* last = VolumesEnd(inst);
  float time = 1.0f;
  mlVec dir = *end - *start;
  if (last == first || surfaces == 0) {
    return 0;
  }
  if (avatarHitTestCullMovingSphere(inst, start, &dir, radius) != 0) {
    return 0;
  }
  avatarVolumeListUnit_s* stop = VolumesEnd(inst);
  const mlVec* hitShape = nullptr;
  const avatarVolumeListUnit_s* hitVolume = nullptr;
  float hitRadius = 0.0f;
  int32_t found = 0;
  bool onTop = false;
  bool fromBelow = false;
  for (avatarVolumeListUnit_s* volume = VolumesBegin(inst); volume < stop; ++volume) {
    if ((SwitchMask(inst, volume) & surfaces & volume->surfaceMask) == 0) {
      continue;
    }
    const mlVec* shape = nullptr;
    if (volume->type == kVolumeListPole) {
      const avatarVolumePole_s* pole = Pole(volume);
      shape = &pole->centre;
      if (ml::mlIntersectMovingSphereWithSphere(start, radius, &dir, &pole->centre, pole->radius, &time) == 0) {
        continue;
      }
      onTop = false;
      ClipSegment(start, end, &dir, time);
      hitRadius = pole->radius;
    } else if (volume->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = Box(volume);
      shape = &box->centre;
      if (ml::mlIntersectMovingSphereWithBox(start, &dir, radius, &box->centre, BoxAxes(box), &box->extents, &time) == 0) {
        continue;
      }
      ClipSegment(start, end, &dir, time);
      const float bottom = start->y - radius * 0.5f;
      const float top = box->extents.y + box->centre.y;
      hitRadius = Length(box->extents);
      if (!(bottom < top)) {
        onTop = true;
      } else if (static_cast<int32_t>(inst->_pinata.tagClass) == kKindFlattened) {
        fromBelow = true;
      }
    } else {
      continue;
    }
    hitShape = shape;
    hitVolume = volume;
    time = 1.0f;
    found = 1;
  }
  if (found == 0) {
    return 0;
  }
  meMakeHitResult(result, end, radius, hitShape, hitVolume, hitRadius);
  if (onTop) {
    result->normal = {0.0f, 1.0f, 0.0f};
    return found;
  }
  if (fromBelow && result->normal.y < kSteepNormalY) {
    result->normal.y = 0.0f;
    ml::mlVecMeNormalize(&result->normal);
  }
  return found;
}
DETIP_NATIVE(sub_821E3E08, _avatarHitTestMovingSphereVol);

}  // namespace detip::native::avatar
