// hit_result_list, native: a list of hit results (a ds::dsList_s of HitResult_s) a sphere is pushed out of.

#include "game/hit/hit.h"

#include <bit>

#include "game/hit/hit_pending.h"
#include "game/prim/prim.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_rsqrt.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::hit {

namespace {

constexpr mlVec kOrigin = {0.0f, 0.0f, 0.0f};                        // 0x820EB760, mlVecConstOrigin
constexpr float kPushOutFudge = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0: 0.001

const HitResult_s* First(const ds::dsList_s* list) {
  return reinterpret_cast<const HitResult_s*>(list->base.get());
}

const HitResult_s* End(const ds::dsList_s* list) {
  return reinterpret_cast<const HitResult_s*>(list->top.get());
}

// The first hit, in list order, the move from where the sphere started to where it was pushed meets: the move scaled
// down to it each time one is met, until one is met at once (time 0). A triangle by
// mlIntersectMovingSphereWithTriangle, a sphere by sweeping the centre against it grown by the radius (a hit before
// time 0 is ignored); other primitives are skipped. time is the original's frame word, shared by every test.
void ClampMove(const HitResult_s* first, const HitResult_s* end, const mlVec* centre, float radius, mlVec* move, float* time) {
  mlVec normal;
  for (const HitResult_s* hit = first; hit < end; ++hit) {
    const prim::PrimUnion_u& primitive = hit->primitive;
    const uint8_t kind = primitive.head.type;
    if (kind == prim::kPrimTypeTri) {
      const mlVec* corners = primitive.tri.corner;
      if (ml::mlIntersectMovingSphereWithTriangle(&corners[0], &corners[1], &corners[2], centre, move, radius, &normal, time) == 0) {
        continue;
      }
    } else if (kind == prim::kPrimTypeSphere) {
      const float grown = primitive.sphere.radius + radius;
      if (intersect::intrSweepPointSphere(centre, move, &primitive.sphere.centre, grown, &kOrigin, 1.0f, time) == 0) {
        continue;
      }
      if (*time < 0.0f) {
        continue;
      }
    } else {
      continue;
    }
    const float t = *time;
    *move *= t;
    if (t == 0.0f) {
      return;
    }
  }
}

}  // namespace

// hitResultListPushOutStaticSphere(list, start, radius, out): the sphere at start pushed out of every hit result into
// out. When more than one pushed it, the move from start is clamped to the first hit it meets on the way (so it cannot
// pass through one to get out of another), and out is that move on from where it was pushed, plus 0.001 along the
// move's direction.
void hitResultListPushOutStaticSphere(const ds::dsList_s* list, const mlVec* start, float radius, mlVec* out) {
  *out = *start;
  const HitResult_s* end = End(list);
  const HitResult_s* first = First(list);
  if (!(first < end)) {
    return;
  }
  int32_t pushed = 0;
  for (const HitResult_s* hit = first; hit < end; ++hit) {
    pushed += static_cast<int32_t>(prim::primUnionPushOutSphere(&hit->primitive, out, radius));
  }
  if (pushed <= 1) {
    return;
  }
  mlVec move = *start - *out;
  float time = 0.0f;
  ClampMove(First(list), end, out, radius, &move, &time);
  const mlVec place = *out + move;
  *out = place;
  mlVec delta = place - *start;
  const float squared = LengthSq(delta);
  if (squared != 0.0f) {
    const float inverse = ml::mlFastInvSqrt(squared);
    delta *= inverse;
  }
  *out += delta * kPushOutFudge;
}
DETIP_NATIVE(sub_82227B20, hitResultListPushOutStaticSphere);

}  // namespace detip::native::hit
