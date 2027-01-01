// db_volume_sphere, native: sphere volumes of a model: moving them to the world and testing spheres against them.

#include "game/db/db.h"

#include <cmath>

#include "core/native.h"
#include "game/db/db_pending.h"
#include "game/db/db_support.h"
#include "game/ds/ds_list.h"
#include "game/hit/hit.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

constexpr uint8_t kPrimSphereHeadSize = 20;
constexpr uint8_t kPrimSphereSize = 40;

const dbVolumeSphere_s* Sphere(const dbModelVolume_s* volume) {
  return reinterpret_cast<const dbVolumeSphere_s*>(volume);
}

// What a flagged pose (one with no matrix buffer) reads its joint matrix from: guest address 0 in the original, whose
// memory holds zeros.
constexpr mlMtx44 kGuestAddressZero{};

// The locals of the moving tests: the segment's start in the volume's space (the hit there afterwards, or the contact
// point), the direction, the volume's centre and the time.
struct MovingLocals {
  float time;
  mlVec local;
  mlVec dir;
  mlVec centre;
};

// The moving point test both callers share: the segment moved by toLocal and tested against the volume's sphere
// (moved by joints); on a hit end is moved back to the hit in the world (by mtx), the locals' start holding the hit in
// the sphere's space. The sphere's radius, or 0 for no hit. Retail quirk: the time the test starts from is never set
// (the test writes it before anything reads it, so it starts at 0 here).
float MovingPointHit(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, MovingLocals& locals) {
  locals.time = 0.0f;
  locals.local = TransformPoint(*start, *toLocal);
  const mlVec localEnd = TransformPoint(*end, *toLocal);
  const float radius = meSphereTransform(volume, nullptr, joints, &locals.centre);
  if (radius == 0.0f) {
    return 0.0f;
  }
  locals.dir = localEnd - locals.local;
  if (ml::mlIntersectMovingPointWithStaticSphereTime(&locals.local, &locals.dir, &locals.centre, radius, &locals.time) == 0 || locals.time <= 0.0f) {
    return 0.0f;
  }
  locals.local += locals.dir * locals.time;
  *end = TransformPoint(locals.local, *mtx);
  return radius;
}

// A moving sphere hit: the sphere's radius in the volume's space, and where its middle was at the hit.
struct SphereHit {
  float radius;  // the volume sphere's, 0 for no hit
  float scaled;  // the moving sphere's, scaled into the volume's space
  mlVec centre;
};

// The moving sphere test both callers share: as MovingPointHit, the moving sphere's radius scaled by the length of
// toLocal's first row.
SphereHit MovingSphereHit(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, float radius, MovingLocals& locals) {
  locals.time = 0.0f;
  locals.local = TransformPoint(*start, *toLocal);
  const mlVec localEnd = TransformPoint(*end, *toLocal);
  const float scaled = Length(Row(*toLocal, 0)) * radius;
  const float sphereRadius = meSphereTransform(volume, nullptr, joints, &locals.centre);
  if (sphereRadius == 0.0f) {
    return {};
  }
  locals.dir = localEnd - locals.local;
  if (ml::mlIntersectMovingSphereWithSphere(&locals.local, scaled, &locals.dir, &locals.centre, sphereRadius, &locals.time) == 0 || locals.time <= 0.0f) {
    return {};
  }
  const mlVec centre = locals.local + locals.dir * locals.time;
  *end = TransformPoint(centre, *mtx);
  return {sphereRadius, scaled, centre};
}

// The point of contact a moving sphere hit result is made at, in the locals' start: from where the moving sphere's
// middle was toward the volume's centre, by the moving sphere's share of the two radii.
void ContactPoint(const SphereHit& hit, MovingLocals& locals) {
  locals.dir = locals.centre - hit.centre;
  locals.local = hit.centre + locals.dir * (hit.scaled / (hit.radius + hit.scaled));
}

}  // namespace

// meSphereTransform(volume, mtx, joints, centre): the centre moved to the world; returns the radius as the distance a
// point one radius along x from it moves to.
float meSphereTransform(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* centre) {
  const dbVolumeSphere_s* sphere = Sphere(volume);
  dbVolumeUnitTransform(volume, mtx, joints, &sphere->centre, centre);
  mlVec side{sphere->unit.radius + sphere->centre.x, sphere->centre.y, sphere->centre.z};
  dbVolumeUnitTransform(volume, mtx, joints, &side, &side);
  return Distance(*centre, side);
}
DETIP_NATIVE(sub_82200210, meSphereTransform);

// dbVolumeSphere_meMakeHitResult(result, volume, mtx, position, centre, radius): a hit result at position with the
// normal from the centre, the sphere it hit, moved by mtx (hitResultTransform), then the volume's ids and material.
void dbVolumeSphere_meMakeHitResult(hit::HitResult_s* result, const dbModelVolume_s* volume, const mlMtx44* mtx, const mlVec* position, const mlVec* centre, float radius) {
  result->point = *position;
  result->normal = (*position - *centre) * (1.0f / radius);
  prim::PrimSphere_s& sphere = result->primitive.sphere;
  sphere.head.size = kPrimSphereHeadSize;
  sphere.head.type = prim::kPrimTypeSphere;
  sphere.head.valid = 1;
  sphere.centre = *centre;
  sphere.head.size = kPrimSphereSize;
  sphere.radius = radius;
  hit::hitResultTransform(result, mtx);
  result->surfaceFlags = volume->surfaceFlags;
  result->surfaceType = volume->surfaceType;
  result->surfaceMask = volume->surfaceMask;
  result->triggerId = 0;
  const uint32_t material = volume->type == kVolumeTypeWithMaterial ? Sphere(volume)->material : 0xFFFFFFFFu;
  result->partId = static_cast<int32_t>(material);
  hit::hitResultSetRef(result, volume);
  result->isValid = 1;
  result->label = volume->switchId;
}
DETIP_NATIVE(sub_822002A8, dbVolumeSphere_meMakeHitResult);

// dbVolumeSphereTestStaticSphere(volume, mtx, toLocal, joints, position, radius, hits): true when a sphere at position
// (moved by toLocal, its radius scaled by the length of the first row) overlaps the volume; a hit result is appended to
// *hits when given. A volume of radius 0 never overlaps.
bool dbVolumeSphereTestStaticSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* position, float radius, Ptr<ds::dsList_s>* hits) {
  const mlVec local = TransformPoint(*position, *toLocal);
  mlVec centre;
  const float sphereRadius = meSphereTransform(volume, nullptr, joints, &centre);
  if (sphereRadius == 0.0f) {
    return false;
  }
  const float reach = Length(Row(*toLocal, 0)) * radius + sphereRadius;
  if (DistanceSq(local, centre) > reach * reach) {
    return false;
  }
  if (hits != nullptr) {
    hit::HitResult_s* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hits));
    dbVolumeSphere_meMakeHitResult(result, volume, mtx, &local, &centre, sphereRadius);
  }
  return true;
}
DETIP_NATIVE(sub_822003D0, dbVolumeSphereTestStaticSphere);

// dbVolumeSphereTransformToPrimSphere(volume, mtx, joints, sphere): the volume moved to the world as a PrimSphere.
void dbVolumeSphereTransformToPrimSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, prim::PrimSphere_s* sphere) {
  mlVec centre;
  const float radius = meSphereTransform(volume, mtx, joints, &centre);
  sphere->head.type = prim::kPrimTypeSphere;
  sphere->head.size = sizeof(prim::PrimSphere_s);
  sphere->head.valid = 1;
  sphere->centre = centre;
  sphere->radius = radius;
}
DETIP_NATIVE(sub_82200548, dbVolumeSphereTransformToPrimSphere);

// dbVolumeUnitTransform(unit, mtx, joints, point, out): the point moved by the unit's joint (when it has one and the
// pose has a matrix buffer; a pose without one reads its matrix at guest address 0, zeros, as the original does) and
// then by mtx when given. A joint result that is not finite is replaced by the point itself.
void dbVolumeUnitTransform(const dbModelVolume_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, const mlVec* point, mlVec* out) {
  const int32_t joint = unit->joint;
  bool moved = false;
  if (joint != -1 && joints != nullptr) {
    const mlMtx44* jointMtx = &kGuestAddressZero;
    if (joints->noMtxBuffer == 0) {
      jointMtx = PoseJointMtx(joints, joint);
    }
    *out = TransformPoint(*point, *jointMtx);
    moved = ml::mlVecIsFinite(out);
  }
  if (!moved) {
    *out = *point;
  }
  if (mtx != nullptr) {
    *out = TransformPoint(*out, *mtx);
  }
}
DETIP_NATIVE(sub_822005A8, dbVolumeUnitTransform);

// avatarVolumeFindUnit(avatar, volumes, mask, unused, id) (IDA: dbVolumeSphereTransform; it is avatar volume code):
// the first volume of the chunk list with a surface in mask and the id (-1 for any) whose joint's surfaces, in the
// avatar's model, share one with mask. Null when none. The volume's halfword at +2 is read as the joint here.
const dbModelVolume_s* avatarVolumeFindUnit(const avatar::avatarInst_s* avatar, const void* volumes, uint32_t mask, [[maybe_unused]] uint32_t unused, uint32_t id) {
  const dbModelVolume_s* volume = debug::dbFindChunk(volumes, mask, 0, id);
  if (volume == nullptr) {
    return nullptr;
  }
  do {
    const int32_t joint = static_cast<int16_t>(volume->switchId);
    if ((avatar::avatarInstGetModelJointSurfaceMask(avatar, joint) & mask) != 0) {
      return volume;
    }
    volume = debug::dbFindChunk(volume, mask, 0, id);
  } while (volume != nullptr);
  return nullptr;
}
DETIP_NATIVE(sub_821EEB00, avatarVolumeFindUnit);

// dbVolumeSphereTestMovingPoint(volume, mtx, toLocal, joints, start, end, result): the segment against the volume's
// sphere; on a hit end is moved back to it and the hit result made at it when given. 1 on a hit.
int32_t dbVolumeSphereTestMovingPoint(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, hit::HitResult_s* result) {
  MovingLocals locals;
  const float radius = MovingPointHit(volume, mtx, toLocal, joints, start, end, locals);
  if (radius == 0.0f) {
    return 0;
  }
  if (result != nullptr) {
    dbVolumeSphere_meMakeHitResult(result, volume, mtx, &locals.local, &locals.centre, radius);
  }
  return 1;
}
DETIP_NATIVE(sub_821FF858, dbVolumeSphereTestMovingPoint);

// dbVolumeSphereTestMovingPointGrab(volume, mtx, toLocal, joints, start, end, hits): as dbVolumeSphereTestMovingPoint,
// the hit result appended to hits when given and pushed out (hitResultPushOutFudge).
int32_t dbVolumeSphereTestMovingPointGrab(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, Ptr<ds::dsList_s>* hits) {
  MovingLocals locals;
  const float radius = MovingPointHit(volume, mtx, toLocal, joints, start, end, locals);
  if (radius == 0.0f) {
    return 0;
  }
  if (hits != nullptr) {
    hit::HitResult_s* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hits));
    dbVolumeSphere_meMakeHitResult(result, volume, mtx, &locals.local, &locals.centre, radius);
    hit::hitResultPushOutFudge(result, end);
  }
  return 1;
}
DETIP_NATIVE(sub_821FFA80, dbVolumeSphereTestMovingPointGrab);

// dbVolumeSphereTestMovingSphere(volume, mtx, toLocal, joints, start, end, radius, result): the moving sphere against
// the volume's sphere; on a hit end is moved back to it and, when given, the hit result made at the point of contact.
// 1 on a hit.
int32_t dbVolumeSphereTestMovingSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, float radius, hit::HitResult_s* result) {
  MovingLocals locals;
  const SphereHit contact = MovingSphereHit(volume, mtx, toLocal, joints, start, end, radius, locals);
  if (contact.radius == 0.0f) {
    return 0;
  }
  if (result != nullptr) {
    ContactPoint(contact, locals);
    dbVolumeSphere_meMakeHitResult(result, volume, mtx, &locals.local, &locals.centre, contact.radius);
  }
  return 1;
}
DETIP_NATIVE(sub_821FFCC0, dbVolumeSphereTestMovingSphere);

// dbVolumeSphereTestMovingSphereGrab(volume, mtx, toLocal, joints, start, end, radius, hits): as
// dbVolumeSphereTestMovingSphere, the hit result appended to hits when given and pushed out (hitResultPushOutFudge).
int32_t dbVolumeSphereTestMovingSphereGrab(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, float radius, Ptr<ds::dsList_s>* hits) {
  MovingLocals locals;
  const SphereHit contact = MovingSphereHit(volume, mtx, toLocal, joints, start, end, radius, locals);
  if (contact.radius == 0.0f) {
    return 0;
  }
  if (hits != nullptr) {
    hit::HitResult_s* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hits));
    ContactPoint(contact, locals);
    dbVolumeSphere_meMakeHitResult(result, volume, mtx, &locals.local, &locals.centre, contact.radius);
    hit::hitResultPushOutFudge(result, end);
  }
  return 1;
}
DETIP_NATIVE(sub_821FFF50, dbVolumeSphereTestMovingSphereGrab);

}  // namespace detip::native::db
