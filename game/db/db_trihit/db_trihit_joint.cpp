// db_trihit_joint, native: triangle hit tests of a model part that moves with a joint.

#include "game/db/db.h"

#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/db/db_pending.h"
#include "game/db/db_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

// dbTriHitJointRelocate(part, offset): the primitive array of the part relocated: its data pointer moved by offset
// when it is set (dbTriHitPrimArrayRelocate inlined).
void dbTriHitJointRelocate(dbTriHitJoint_s* part, ptrdiff_t offset) {
  if (part->prims.prims == nullptr) {
    return;
  }
  RelocateBy(part->prims.prims, offset);
}
DETIP_NATIVE(sub_821FD6C0, dbTriHitJointRelocate);

// meCalculateJointMatrices(joints, joint, mtx, invMtx, outMtx, outInvMtx): the part's matrices with its joint: outMtx
// the joint's matrix times mtx, outInvMtx invMtx times the joint's inverse. Without joints the matrices are copied.
void meCalculateJointMatrices(const anim::animPose_s* joints, uint32_t joint, const mlMtx44* mtx, const mlMtx44* invMtx, mlMtx44* outMtx, mlMtx44* outInvMtx) {
  if (joints != nullptr) {
    const mlMtx44* jointMtx = PoseJointMtx(joints, static_cast<int32_t>(joint));
    d3dx::D3DXMatrixInverse(outInvMtx, nullptr, jointMtx);
    d3dx::D3DXMatrixMultiply(outInvMtx, invMtx, outInvMtx);
    d3dx::D3DXMatrixMultiply(outMtx, jointMtx, mtx);
    return;
  }
  *outInvMtx = *invMtx;
  *outMtx = *mtx;
}
DETIP_NATIVE(sub_821FD6E0, meCalculateJointMatrices);

// dbTriHitJointTestStaticSphere(part, mtx, invMtx, joints, groups, verts, centre, radius, mask, flags, hits): the
// sphere moved into the joint part's space (its radius scaled by the length of the inverse's first row) and tested
// against the part's primitives.
int32_t dbTriHitJointTestStaticSphere(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits) {
  mlMtx44 inv;
  mlMtx44 world;
  meCalculateJointMatrices(joints, part->joint, mtx, invMtx, &world, &inv);
  const mlVec local = TransformPoint(*centre, inv);
  return dbTriHitPrimArrayTestStaticSphere(&part->prims, &world, groups, verts, &local, Length(Row(inv, 0)) * radius, mask, flags, hits);
}
DETIP_NATIVE(sub_821FDC40, dbTriHitJointTestStaticSphere);

// dbTriHitJointTestMovingPoint(part, mtx, invMtx, joints, groups, verts, start, end, mask, flags, result): the segment
// moved into the joint part's space and tested against its primitives; on a hit end is moved back to the hit, in the
// world, and the hit result (when given) made at it. Retail quirk: the time the primitive test starts from is never
// set (the test writes it before anything reads it, so it starts at 0 here).
int32_t dbTriHitJointTestMovingPoint(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* result) {
  float time = 0.0f;
  mlMtx44 world;
  mlMtx44 inv;
  mlVec normal;
  meCalculateJointMatrices(joints, part->joint, mtx, invMtx, &world, &inv);
  const mlVec localStart = TransformPoint(*start, inv);
  mlVec dir = TransformPoint(*end, inv) - localStart;
  const dbTriHitPrim_s* prim = dbTriHitPrimArrayTestMovingPoint(&part->prims, groups, verts, &localStart, &dir, &normal, mask, flags, &time);
  if (prim == nullptr) {
    return 0;
  }
  const mlVec hitPoint = localStart + dir;
  *end = TransformPoint(hitPoint, world);
  if (result != nullptr) {
    dbTriHitBanjoCubes_meMakeHitResult(result, prim, &world, verts, &hitPoint, &normal, 0.0f);
  }
  return 1;
}
DETIP_NATIVE(sub_821FD788, dbTriHitJointTestMovingPoint);

// dbTriHitJointTestMovingSphere(part, mtx, invMtx, joints, groups, verts, start, end, radius, mask, flags, result): the
// swept sphere moved into the joint part's space (its radius scaled by the length of the inverse's first row) and
// tested against the part's primitives. On a hit end is moved back to the sphere's centre at the hit, in the world, and
// the hit result (when given) made at the contact, the centre pushed back by the radius along the normal.
int32_t dbTriHitJointTestMovingSphere(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* result) {
  float time = 0.0f;
  mlMtx44 world;
  mlMtx44 inv;
  mlVec normal;
  meCalculateJointMatrices(joints, part->joint, mtx, invMtx, &world, &inv);
  const mlVec localStart = TransformPoint(*start, inv);
  mlVec dir = TransformPoint(*end, inv) - localStart;
  const float scaled = Length(Row(inv, 0)) * radius;
  const dbTriHitPrim_s* prim = dbTriHitPrimArrayTestMovingSphere(&part->prims, groups, verts, &localStart, &dir, scaled, &normal, mask, flags, &time);
  if (prim == nullptr) {
    return 0;
  }
  const mlVec centre = localStart + dir;
  *end = TransformPoint(centre, world);
  if (result != nullptr) {
    // The contact is the centre pushed back by the scaled radius, which the original still holds in f1.
    dbTriHitBanjoCubes_meMakeHitResult(result, prim, &world, verts, &centre, &normal, scaled);
  }
  return 1;
}
DETIP_NATIVE(sub_821FD9D0, dbTriHitJointTestMovingSphere);

}  // namespace detip::native::db
