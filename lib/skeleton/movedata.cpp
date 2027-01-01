// movedata, native: a skeleton's root motion (its relative and absolute move data) and how two animations' move data
// blend.

#include "lib/skeleton/skeleton.h"

#include "math/math_quat.h"
#include "ml/ml_fpu.h"
#include "ml/ml_quat.h"
#include "core/native.h"

namespace detip::native::skeleton {

using ml::mlQuat;
namespace fpu = ml::fpu;

namespace {

// The channels the blends run over: rx to z (the scale is never blended), with the quaternion path starting at the
// translation.
constexpr float skeletonMoveData::* kChannels[] = {&skeletonMoveData::rx, &skeletonMoveData::ry, &skeletonMoveData::rz, &skeletonMoveData::x, &skeletonMoveData::y, &skeletonMoveData::z};
constexpr uint32_t kLastChannel = 6;
constexpr uint32_t kFirstTranslationChannel = 3;

// A move data record's rotation as a quaternion (rx, ry, rz, rw).
void LoadQuat(const skeletonMoveData* move, mlQuat* q) {
  q->x = move->rx;
  q->y = move->ry;
  q->z = move->rz;
  q->w = move->rw;
}

// result's rotation becomes the quaternion q, flagged as one.
void StoreQuat(const mlQuat* q, skeletonMoveData* result) {
  result->quat = 1;
  result->rx = q->x;
  result->ry = q->y;
  result->rz = q->z;
  result->rw = q->w;
}

bool HasQuat(const skeletonMoveData* move) {
  return move != nullptr && move->quat != 0;
}

// The two rotations a quaternion blend starts from: each move's, identity for a missing one.
void LoadQuats(const skeletonMoveData* firstMove, const skeletonMoveData* secondMove, mlQuat* first, mlQuat* second) {
  ml::mlQuatIdentity(first);
  ml::mlQuatIdentity(second);
  if (firstMove != nullptr) {
    LoadQuat(firstMove, first);
  }
  if (secondMove != nullptr) {
    LoadQuat(secondMove, second);
  }
}

}  // namespace

// skeletonSetMoveMask(skel, mask): both move data records drive the channels in mask.
void skeletonSetMoveMask(skeleton* skel, uint16_t mask) {
  skel->relativeMoveBuffer.mask = mask;
  skel->absoluteMoveBuffer.mask = mask;
}
DETIP_NATIVE(sub_82933FD8, skeletonSetMoveMask);

// skeletonGetMoveDataRelativeBuffer(skel, out): *out is the relative move data.
void skeletonGetMoveDataRelativeBuffer(skeleton* skel, skeletonMoveData** out) {
  *out = &skel->relativeMoveBuffer;
}
DETIP_NATIVE(sub_82933FE8, skeletonGetMoveDataRelativeBuffer);

// skeletonGetMoveDataAbsoluteBuffer(skel, out): *out is the absolute move data.
void skeletonGetMoveDataAbsoluteBuffer(skeleton* skel, skeletonMoveData** out) {
  *out = &skel->absoluteMoveBuffer;
}
DETIP_NATIVE(sub_82933FF8, skeletonGetMoveDataAbsoluteBuffer);

// skeletonGetMoveDataTranslationRelative(skel, x, y, z): the relative move data's translation.
void skeletonGetMoveDataTranslationRelative(const skeleton* skel, float* x, float* y, float* z) {
  *x = skel->relativeMoveBuffer.x;
  *y = skel->relativeMoveBuffer.y;
  *z = skel->relativeMoveBuffer.z;
}
DETIP_NATIVE(sub_82934008, skeletonGetMoveDataTranslationRelative);

// skeletonGetMoveDataTranslationAbsolute(skel, x, y, z): the absolute move data's translation (proposed name).
void skeletonGetMoveDataTranslationAbsolute(const skeleton* skel, float* x, float* y, float* z) {
  *x = skel->absoluteMoveBuffer.x;
  *y = skel->absoluteMoveBuffer.y;
  *z = skel->absoluteMoveBuffer.z;
}
DETIP_NATIVE(sub_82934028, skeletonGetMoveDataTranslationAbsolute);

// skeletonGetMoveDataRotationAbsolute(skel, x, y, z): the absolute move data's rx, ry and rz (proposed name).
void skeletonGetMoveDataRotationAbsolute(const skeleton* skel, float* x, float* y, float* z) {
  *x = skel->absoluteMoveBuffer.rx;
  *y = skel->absoluteMoveBuffer.ry;
  *z = skel->absoluteMoveBuffer.rz;
}
DETIP_NATIVE(sub_82934048, skeletonGetMoveDataRotationAbsolute);

// skeletonBlendMoveData(firstMove, secondMove, blendValue, resultMove): firstMove * (1 - blendValue) + secondMove *
// blendValue, a missing move counting as zero. When either rotation is a quaternion the rotations are slerped from
// identity for a missing one, and only the translation channels are blended linearly. The mask is the low bytes of
// both masks ored together; nothing but the quat flag is written without either move.
void skeletonBlendMoveData(const skeletonMoveData* firstMove, const skeletonMoveData* secondMove, float blendValue, skeletonMoveData* resultMove) {
  const float inverse = 1.0f - blendValue;
  uint32_t channel;
  if (HasQuat(firstMove) || HasQuat(secondMove)) {
    mlQuat first;
    mlQuat second;
    mlQuat blended;
    LoadQuats(firstMove, secondMove, &first, &second);
    math::mathQuatSlerp(&first, &second, &blended, blendValue);
    StoreQuat(&blended, resultMove);
    channel = kFirstTranslationChannel;
  } else {
    resultMove->quat = 0;
    channel = 0;
  }
  if (firstMove != nullptr) {
    if (secondMove != nullptr) {
      for (; channel < kLastChannel; ++channel) {
        resultMove->*kChannels[channel] = fpu::MulAdd(firstMove->*kChannels[channel], inverse, secondMove->*kChannels[channel] * blendValue);
      }
      resultMove->mask = static_cast<uint16_t>((firstMove->mask & 0xFF) | (secondMove->mask & 0xFF));
    } else {
      for (; channel < kLastChannel; ++channel) {
        resultMove->*kChannels[channel] = firstMove->*kChannels[channel] * inverse;
      }
      resultMove->mask = firstMove->mask;
    }
  } else if (secondMove != nullptr) {
    for (; channel < kLastChannel; ++channel) {
      resultMove->*kChannels[channel] = secondMove->*kChannels[channel] * blendValue;
    }
    resultMove->mask = secondMove->mask;
  }
}
DETIP_NATIVE(sub_82934068, skeletonBlendMoveData);

// skeletonBlendConcatMoveData(firstMove, secondMove, blendValue, resultMove): firstMove + secondMove * blendValue, a
// missing move counting as zero. When either rotation is a quaternion, the result's rotation is the slerp by
// blendValue from firstMove's rotation to firstMove's times secondMove's (identity for a missing one), and only the
// translation channels are added. The mask is the low bytes of both masks ored together.
void skeletonBlendConcatMoveData(const skeletonMoveData* firstMove, const skeletonMoveData* secondMove, float blendValue, skeletonMoveData* resultMove) {
  uint32_t channel;
  if (HasQuat(firstMove) || HasQuat(secondMove)) {
    mlQuat first;
    mlQuat second;
    mlQuat blended;
    LoadQuats(firstMove, secondMove, &first, &second);
    math::mathQuatMul(&first, &second, &second);
    math::mathQuatSlerp(&first, &second, &blended, blendValue);
    StoreQuat(&blended, resultMove);
    channel = kFirstTranslationChannel;
  } else {
    resultMove->quat = 0;
    channel = 0;
  }
  if (firstMove != nullptr) {
    if (secondMove != nullptr) {
      for (; channel < kLastChannel; ++channel) {
        resultMove->*kChannels[channel] = fpu::MulAdd(secondMove->*kChannels[channel], blendValue, firstMove->*kChannels[channel]);
      }
      resultMove->mask = static_cast<uint16_t>((firstMove->mask & 0xFF) | (secondMove->mask & 0xFF));
    } else {
      for (; channel < kLastChannel; ++channel) {
        resultMove->*kChannels[channel] = firstMove->*kChannels[channel];
      }
      resultMove->mask = firstMove->mask;
    }
  } else if (secondMove != nullptr) {
    for (; channel < kLastChannel; ++channel) {
      resultMove->*kChannels[channel] = secondMove->*kChannels[channel] * blendValue;
    }
    resultMove->mask = secondMove->mask;
  }
}
DETIP_NATIVE(sub_82934248, skeletonBlendConcatMoveData);

// skeletonInitMoveData(skel, isQuat): both move data records at rest (no rotation or translation, unit scale and w)
// and driving nothing, their rotation a quaternion when isQuat is set.
void skeletonInitMoveData(skeleton* skel, uint8_t isQuat) {
  skeletonMoveData& relative = skel->relativeMoveBuffer;
  skeletonMoveData& absolute = skel->absoluteMoveBuffer;
  relative.quat = isQuat;
  absolute.quat = isQuat;
  relative.mask = 0;
  absolute.mask = 0;
  absolute.rx = 0.0f;
  absolute.ry = 0.0f;
  absolute.rz = 0.0f;
  absolute.rw = 1.0f;
  absolute.x = 0.0f;
  absolute.y = 0.0f;
  absolute.z = 0.0f;
  absolute.sx = 1.0f;
  absolute.sy = 1.0f;
  absolute.sz = 1.0f;
  relative.rx = 0.0f;
  relative.ry = 0.0f;
  relative.rz = 0.0f;
  relative.rw = 1.0f;
  relative.x = 0.0f;
  relative.y = 0.0f;
  relative.z = 0.0f;
  relative.sx = 1.0f;
  relative.sy = 1.0f;
  relative.sz = 1.0f;
}
DETIP_NATIVE(sub_82934418, skeletonInitMoveData);

}  // namespace detip::native::skeleton
