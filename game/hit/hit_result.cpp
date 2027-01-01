// hit_result, native: a hit result pushed out along its normal and moved by a matrix.

#include "game/hit/hit.h"

#include <bit>

#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/ml/ml_serialise.h"
#include "game/prim/prim.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::hit {

namespace {

constexpr float kPushOutFudge = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0: 0.001

constexpr uint32_t kNodePrimUnion = 9053;  // PrimUnion_u

}  // namespace

// hitResultPushOutFudge(hit, position): the hit's point moved 0.001 out along its normal, and position (when given) by
// the same amount.
void hitResultPushOutFudge(HitResult_s* hit, mlVec* position) {
  hit->point += hit->normal * kPushOutFudge;
  if (position == nullptr) {
    return;
  }
  *position += hit->normal * kPushOutFudge;
}
DETIP_NATIVE(sub_82227E58, hitResultPushOutFudge);

// hitResultTransform(hit, mtx): the hit's point transformed by mtx, its normal rotated (mlMtxBasisMulVecRotOnly), and
// its primitive transformed when it holds a valid one.
void hitResultTransform(HitResult_s* hit, const mlMtx44* mtx) {
  hit->point = TransformPoint(hit->point, *mtx);
  ml::mlMtxBasisMulVecRotOnly(mtx, &hit->normal, &hit->normal);
  if (hit->primitive.head.valid != 0) {
    prim::primUnionTransform(&hit->primitive, mtx);
  }
}
DETIP_NATIVE(sub_82227D80, hitResultTransform);

// HitResult_Serialise(stream, hit): the hit's point and normal, its part id, surface flags, type and mask, label,
// whether it is valid, its trigger id, its primitive and its reference. The surface flags, type and mask leave the
// stream's success as it was; a point, normal or primitive that fails is cleared on reading. Returns 1.
int32_t HitResult_Serialise(serialise::serialiseStream_s* stream, HitResult_s* hit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(HitResult_s));
  RWStructure(stream, &hit->point, "point", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &hit->normal, "normal", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &hit->partId, "partId");
  RWShortLeaveSuccess(stream, &hit->surfaceFlags, "surfaceFlags");
  RWByteLeaveSuccess(stream, &hit->surfaceType, "surfaceType");
  RWIntLeaveSuccess(stream, &hit->surfaceMask, "surfaceMask");
  RWShort(stream, &hit->label, "label");
  RWByte(stream, &hit->isValid, "isValid");
  RWByte(stream, &hit->triggerId, "triggerId");
  RWStructure(stream, &hit->primitive, "primitive", kNodePrimUnion, 1, prim::PrimUnion_Serialise);
  // The record's address, which the guest saves and nothing reads back (the record a loaded hit was on is gone). The
  // save keeps the word, 0 natively; a read leaves the hit on no record.
  uint32_t refWord = 0;
  RWInt(stream, &refWord, "ref");
  if (stream->streamType == serialise::kStreamRead) {
    hit->ref = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_82227ED0, HitResult_Serialise);

// HitResult_s.ref set to what the hit was on (inline on the guest, in the primitive array's and the volume's hit tests).
void hitResultSetRef(HitResult_s* hit, const void* ref) {
  hit->ref = ref;
}

}  // namespace detip::native::hit
