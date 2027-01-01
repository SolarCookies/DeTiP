// movedata, native: an animation's root motion: its move data records, the range the motion wraps by, the relative
// rotation between two frames, and each frame's step of the skeleton's move data.

#include <bit>

#include "lib/anim/anim.h"

#include "lib/skeleton/skeleton.h"
#include "math/math_euler.h"
#include "math/math_quat.h"
#include "math/math_scalar_b4.h"
#include "math/math_vec.h"
#include "ml/ml_fpu.h"
#include "ml/ml_quat.h"
#include "core/native.h"

namespace detip::native::anim {

using ml::mlQuat;
using ml::mlVec;
using skeleton::skeletonMoveData;
namespace fpu = ml::fpu;

namespace {

const movedataHeader* MoveData(const animState* anim) {
  return anim->header->moveDataPtr;
}

uint32_t Flag(uint8_t flag) {
  return flag != 0 ? 1u : 0u;
}

// q normalised in place when it has a length, else identity.
void NormalizeOrIdentity(mlQuat* q, float zero) {
  const float length_sq = math::mathQuatLengthSq(q);
  if (length_sq > zero) {
    math::mathQuatNormalize(q, q);
  } else {
    ml::mlQuatIdentity(q);
  }
}


constexpr uint32_t kInterpMethods = 3;  // none, linear and Catmull-Rom; the move data has no keys for the rest
constexpr int32_t kMoveRecordInterpolation = 1;  // interpCalculateInterpolationFrames' type for the move data
constexpr uint32_t kEulerOrder = 0;

constexpr float kPi = std::bit_cast<float>(0x40490FDBu);       // 0x8216123C
constexpr float kMinusPi = std::bit_cast<float>(0xC0490FDBu);  // 0x821613D0
constexpr float kTwoPi = std::bit_cast<float>(0x40C90FDBu);    // 0x82161148

// The move mask bits skeletonSetMoveMask takes: the rotation axes, then the translation axes.
constexpr uint32_t kMaskRotateX = 1;
constexpr uint32_t kMaskRotateY = 2;
constexpr uint32_t kMaskRotateZ = 4;
constexpr uint32_t kMaskRotateW = 8;
constexpr uint32_t kMaskTranslateX = 16;
constexpr uint32_t kMaskTranslateY = 32;
constexpr uint32_t kMaskTranslateZ = 64;

// The posed skeleton's three move data floats, through one of the skeleton getters.
void SkeletonMoveFloats(const animState* anim, void (*getter)(const skeleton::skeleton*, float*, float*, float*), float* x, float* y, float* z) {
  skeleton::skeleton* skel;
  animGetSkeleton(anim, &skel);
  getter(skel, x, y, z);
}

// The quaternion of a move data record's four floats.
mlQuat LoadQuat(const float* values) {
  return {values[0], values[1], values[2], values[3]};
}

// The two key frame records the channels are read from, each advanced past every channel the move data has. With no
// interpolation the next one is a scratch record, which interpNone never reads.
struct MoveKeys {
  float (*interp)(float position, float value0, float value1, float value2, float value3);  // interpNone or interpLinear
  float position;
  const float* current;
  const float* next;
};

float Interpolate(const MoveKeys& keys, float current, float next) {
  return keys.interp(keys.position, 0.0f, current, next, 0.0f);
}

// A translation or scale channel at the position, or `absent` when the move data does not have it.
float Channel(MoveKeys& keys, uint8_t has, float absent) {
  if (has == 0) {
    return absent;
  }
  const float next = *keys.next;
  const float current = *keys.current;
  const float value = Interpolate(keys, current, next);
  ++keys.current;
  ++keys.next;
  return value;
}

// An Euler angle channel, 0 when the move data does not have it. When interpolating, the current key is first brought
// to within pi of the next, so the angle turns the short way.
float AngleChannel(MoveKeys& keys, uint8_t has, bool interpolates) {
  if (has == 0) {
    return 0.0f;
  }
  float current = *keys.current++;
  const float next = *keys.next++;
  if (interpolates) {
    while (current - next > kPi) {
      current -= kTwoPi;
    }
    while (current - next < kMinusPi) {
      current += kTwoPi;
    }
  }
  return Interpolate(keys, current, next);
}

// The interpolated translation and scale of the frame.
struct MoveChannels {
  float x, y, z;
  float sx, sy, sz;
};

MoveChannels TranslationAndScale(MoveKeys& keys, const movedataHeader* move) {
  MoveChannels channels;
  channels.x = Channel(keys, move->hasTranslateX, 0.0f);
  channels.y = Channel(keys, move->hasTranslateY, 0.0f);
  channels.z = Channel(keys, move->hasTranslateZ, 0.0f);
  channels.sx = Channel(keys, move->hasScaleX, 1.0f);
  channels.sy = Channel(keys, move->hasScaleY, 1.0f);
  channels.sz = Channel(keys, move->hasScaleZ, 1.0f);
  return channels;
}

// The relative translation and scale from the absolute ones of the last frame, which then take this frame's. After
// numWrap wraps the translation adds the move range that many times (playCount signed, mirrored on x).
void StoreTranslationAndScale(const animState* anim, skeletonMoveData& relative, skeletonMoveData& absolute, const MoveChannels& channels, uint16_t numWrap, uint8_t mirror, int32_t playCount) {
  float z;
  if (numWrap != 0) {
    const float rangeX = anim->moveRange.x;
    const float count = static_cast<float>(static_cast<double>(static_cast<int64_t>(playCount)));  // std, lfd, fcfid, frsp
    const float stepX = channels.x - absolute.x;
    relative.x = mirror != 0 ? fpu::NegMulSub(rangeX, count, stepX) : fpu::MulAdd(rangeX, count, stepX);
    relative.y = fpu::MulAdd(anim->moveRange.y, count, channels.y - absolute.y);
    z = fpu::MulAdd(anim->moveRange.z, count, channels.z - absolute.z);
  } else {
    relative.x = channels.x - absolute.x;
    relative.y = channels.y - absolute.y;
    z = channels.z - absolute.z;
  }
  relative.z = z;
  relative.sx = channels.sx / absolute.sx;
  relative.sy = channels.sy / absolute.sy;
  relative.sz = channels.sz / absolute.sz;
  absolute.x = channels.x;
  absolute.y = channels.y;
  absolute.z = channels.z;
  absolute.sx = channels.sx;
  absolute.sy = channels.sy;
  absolute.sz = channels.sz;
}

// The frame's rotation of a quaternion move data into *rotation: the current key's, slerped to the next when
// interpolating, identity without rotation axes; y and z negated when mirrored. The relative rotation goes to the
// relative buffer.
void QuatRotation(const animState* anim, const movedataHeader* move, const MoveKeys& keys, bool interpolates, skeletonMoveData& relative, const skeletonMoveData& absolute, uint16_t numWrap, uint8_t mirror, mlQuat* rotation) {
  if (move->hasRotateX == 0 && move->hasRotateY == 0 && move->hasRotateZ == 0) {
    ml::mlQuatIdentity(rotation);
  } else if (interpolates) {
    // The original also zeroes the rotation for a method past Catmull-Rom, which never gets here.
    const mlQuat from = LoadQuat(keys.current);
    const mlQuat to = LoadQuat(keys.next);
    math::mathQuatSlerp(&from, &to, rotation, keys.position);
  } else {
    *rotation = LoadQuat(keys.current);
  }
  if (mirror != 0) {
    const float y = rotation->y;
    const float z = rotation->z;
    rotation->y = -y;
    rotation->z = -z;
  }
  mlQuat previous;
  mlQuat range_rotation;
  mlQuat relative_rotation;
  math::mathQuatSet(&previous, absolute.rx, absolute.ry, absolute.rz, absolute.rw);
  const animMoveRange& range = anim->moveRange;
  math::mathQuatSet(&range_rotation, range.rx, range.ry, range.rz, range.rw);
  UpdateRelativeRotationMoveData(&relative_rotation, rotation, &previous, &range_rotation, numWrap, mirror);
  relative.rx = relative_rotation.x;
  relative.ry = relative_rotation.y;
  relative.rz = relative_rotation.z;
  relative.rw = relative_rotation.w;
}

// The skeleton's move mask: the rotation and translation axes the move data has (none without move data).
uint32_t MoveMask(const animState* anim) {
  const movedataHeader* move = anim->header->moveDataPtr;
  if (move == nullptr) {
    return 0;
  }
  uint32_t mask = move->hasRotateX != 0 ? kMaskRotateX : 0;
  mask |= move->hasRotateY != 0 ? kMaskRotateY : 0;
  mask |= move->hasRotateZ != 0 ? kMaskRotateZ : 0;
  mask |= move->hasRotateW != 0 ? kMaskRotateW : 0;
  mask |= move->hasTranslateX != 0 ? kMaskTranslateX : 0;
  mask |= move->hasTranslateY != 0 ? kMaskTranslateY : 0;
  mask |= move->hasTranslateZ != 0 ? kMaskTranslateZ : 0;
  return mask;
}

// The frame's step of the move data into the skeleton's relative buffer, the absolute buffer taking this frame's
// values. False for an interpolation method the move data has no keys for: then nothing is written, not even the mask.
bool UpdateMoves(animState* anim, skeleton::skeleton* skel) {
  skeletonMoveData* relative;
  skeletonMoveData* absolute;
  skeleton::skeletonGetMoveDataRelativeBuffer(skel, &relative);
  skeleton::skeletonGetMoveDataAbsoluteBuffer(skel, &absolute);
  const int32_t playCount = animGetPlayCount(anim);
  const uint32_t playMode = animGetPlayMode(anim);
  const uint32_t method = anim->interpMethod;  // animStateGetInterpMethod, folded: the state's word at +0xC0
  static_cast<void>(animGetPosition(anim));    // Retail quirk: called, its value unused
  const movedataHeader* move = anim->header->moveDataPtr;
  const float* data = move->data;
  const uint32_t recordSize = GetMoveDataRecordSize(anim);
  const uint8_t mirror = static_cast<uint8_t>(animGetMirrorMode(anim));
  uint16_t numWrap = 0;
  if (playMode == 0) {
    numWrap = static_cast<uint16_t>(playCount < 0 ? 0u - static_cast<uint32_t>(playCount) : static_cast<uint32_t>(playCount));
  }
  const uint8_t isQuat = move->isQuat;
  if (method >= kInterpMethods) {
    return false;
  }

  float position;
  uint32_t frames[4];
  interpCalculateInterpolationFrames(anim, &position, frames, kMoveRecordInterpolation);
  const bool interpolates = method != kInterpNone;
  const float scratch[9] = {};
  MoveKeys keys;
  keys.interp = interpolates ? interpLinear : interpNone;
  keys.next = interpolates ? data + frames[2] * recordSize : scratch;
  keys.current = data + frames[1] * recordSize;
  keys.position = position;
  MoveChannels channels = TranslationAndScale(keys, move);

  mlQuat rotation;
  if (isQuat != 0) {
    QuatRotation(anim, move, keys, interpolates, *relative, *absolute, numWrap, mirror, &rotation);
    if (mirror != 0) {
      channels.x = -channels.x;
    }
    StoreTranslationAndScale(anim, *relative, *absolute, channels, numWrap, mirror, playCount);
    absolute->rx = rotation.x;
    absolute->ry = rotation.y;
    absolute->rz = rotation.z;
    absolute->rw = rotation.w;
  } else {
    float rotX = AngleChannel(keys, move->hasRotateX, interpolates);
    float rotY = AngleChannel(keys, move->hasRotateY, interpolates);
    float rotZ = AngleChannel(keys, move->hasRotateZ, interpolates);
    if (mirror != 0) {
      rotY = -rotY;
      rotZ = -rotZ;
      channels.x = -channels.x;
    }
    mlQuat previous;
    mlQuat range_rotation;
    mlQuat relative_rotation;
    math::mathEulerToQuat(kEulerOrder, absolute->rx, absolute->ry, absolute->rz, &previous);
    math::mathEulerToQuat(kEulerOrder, rotX, rotY, rotZ, &rotation);
    const animMoveRange& range = anim->moveRange;
    math::mathEulerToQuat(kEulerOrder, range.rx, range.ry, range.rz, &range_rotation);
    UpdateRelativeRotationMoveData(&relative_rotation, &rotation, &previous, &range_rotation, numWrap, mirror);
    math::mathQuatToEuler(&relative_rotation, kEulerOrder, &relative->rx, &relative->ry, &relative->rz);
    StoreTranslationAndScale(anim, *relative, *absolute, channels, numWrap, mirror, playCount);
    absolute->rx = rotX;
    absolute->ry = rotY;
    absolute->rz = rotZ;
  }

  // The relative translation turned into the frame of this rotation: by its conjugate.
  mlVec translation;
  mlQuat inverse;
  math::mathVecSet(&translation, relative->x, relative->y, relative->z);
  math::mathQuatConjugate(&rotation, &inverse);
  math::mathQuatMultVec(&inverse, &translation, &translation);
  relative->x = translation.x;
  relative->y = translation.y;
  relative->z = translation.z;
  return true;
}

}  // namespace

// animGetNumMoves(anim): the move data records (one per frame), 0 without move data.
uint16_t animGetNumMoves(const animState* anim) {
  const animBase* header = anim->header;
  if (header->moveDataPtr == nullptr) {
    return 0;
  }
  return header->numFrames;
}
DETIP_NATIVE(sub_82926900, animGetNumMoves);

// animGetMoveDataTranslationBase(anim, transx, transy, transz): the move data's base translation.
void animGetMoveDataTranslationBase(const animState* anim, float* transx, float* transy, float* transz) {
  *transx = MoveData(anim)->baseTranslateX;
  *transy = MoveData(anim)->baseTranslateY;
  *transz = MoveData(anim)->baseTranslateZ;
}
DETIP_NATIVE(sub_82926920, animGetMoveDataTranslationBase);

// animGetMoveDataTranslationRelative(anim, transx, transy, transz): the posed skeleton's relative translation.
void animGetMoveDataTranslationRelative(const animState* anim, float* transx, float* transy, float* transz) {
  SkeletonMoveFloats(anim, skeleton::skeletonGetMoveDataTranslationRelative, transx, transy, transz);
}
DETIP_NATIVE(sub_82926950, animGetMoveDataTranslationRelative);

// animGetMoveDataTranslationAbsolute(anim, transx, transy, transz): the posed skeleton's absolute translation
// (proposed name).
void animGetMoveDataTranslationAbsolute(const animState* anim, float* transx, float* transy, float* transz) {
  SkeletonMoveFloats(anim, skeleton::skeletonGetMoveDataTranslationAbsolute, transx, transy, transz);
}
DETIP_NATIVE(sub_82926990, animGetMoveDataTranslationAbsolute);

// animGetMoveDataRotationAbsolute(anim, rotx, roty, rotz): the posed skeleton's absolute rotation x, y and z
// (proposed name).
void animGetMoveDataRotationAbsolute(const animState* anim, float* rotx, float* roty, float* rotz) {
  SkeletonMoveFloats(anim, skeleton::skeletonGetMoveDataRotationAbsolute, rotx, roty, rotz);
}
DETIP_NATIVE(sub_829269D0, animGetMoveDataRotationAbsolute);

// animGetMoveDataIsQuat(anim): the move data's rotation is a quaternion, 0 without move data.
uint8_t animGetMoveDataIsQuat(const animState* anim) {
  const movedataHeader* move = anim->header->moveDataPtr;
  if (move == nullptr) {
    return 0;
  }
  return move->isQuat;
}
DETIP_NATIVE(sub_82926A10, animGetMoveDataIsQuat);

// GetMoveDataRecordSize(anim): the floats of one move data record: one per scale and translation axis it has, then
// four for a quaternion with any rotation axis, else one per rotation axis.
uint32_t GetMoveDataRecordSize(const animState* anim) {
  const movedataHeader* move = MoveData(anim);
  uint32_t size = Flag(move->hasScaleZ) + Flag(move->hasScaleY) + Flag(move->hasScaleX) + Flag(move->hasTranslateZ) + Flag(move->hasTranslateY) + Flag(move->hasTranslateX);
  if (move->isQuat != 0) {
    if (move->hasRotateX != 0 || move->hasRotateY != 0 || move->hasRotateZ != 0) {
      size += 4;
    }
    return size;
  }
  return Flag(move->hasRotateZ) + Flag(move->hasRotateY) + Flag(move->hasRotateX) + size;
}
DETIP_NATIVE(sub_82926A30, GetMoveDataRecordSize);

// UpdateRelativeRotationMoveData(relativeRot, thisRotAbs, prevRotAbs, moveRange, numWrap, mirror): relativeRot
// becomes thisRotAbs times the inverse of prevRotAbs, normalised (identity for a zero result). After numWrap wraps the
// inverse is first multiplied by the move range's rotation (its y and z negated when mirrored) and normalised. A zero
// prevRotAbs leaves the inverse unset: the original then reads its stack as it was; here it reads zero.
void UpdateRelativeRotationMoveData(mlQuat* relativeRot, const mlQuat* thisRotAbs, const mlQuat* prevRotAbs, const mlQuat* moveRange, uint16_t numWrap, uint8_t mirror) {
  mlQuat wrap;
  mlQuat inverse_previous{};
  mlQuat previous;
  const float length_sq = math::mathQuatLengthSq(prevRotAbs);
  if (length_sq > 0.0f) {
    math::mathQuatNormalize(prevRotAbs, &previous);
    math::mathQuatConjugate(&previous, &inverse_previous);
  } else {
    ml::mlQuatIdentity(&previous);
  }
  if (numWrap != 0) {
    wrap.x = moveRange->x;
    float y = moveRange->y;
    float z = moveRange->z;
    if (mirror != 0) {
      y = -y;
      z = -z;
    }
    wrap.y = y;
    wrap.z = z;
    wrap.w = moveRange->w;
    NormalizeOrIdentity(&wrap, 0.0f);
    math::mathQuatMul(&inverse_previous, &wrap, &inverse_previous);
    math::mathQuatNormalize(&inverse_previous, &inverse_previous);
  }
  math::mathQuatMul(thisRotAbs, &inverse_previous, relativeRot);
  NormalizeOrIdentity(relativeRot, 0.0f);
}
DETIP_NATIVE(sub_82926B28, UpdateRelativeRotationMoveData);

// animInitMoveRange(anim): the move range is the move data's record at the last frame (the frame count less one,
// through inverseFrameSkip, rounded up), a missing translation or rotation axis 0 and w 1 unless the record holds a
// quaternion. Without move data or frames nothing is written. The record's offset is taken signed, so a last record of
// 0 reads the record before the data as the guest's wrapping address does.
void animInitMoveRange(animState* anim) {
  const animBase* header = anim->header;
  const movedataHeader* move = header->moveDataPtr;
  const uint16_t frames = move != nullptr ? header->numFrames : 0;
  if (frames == 0) {
    return;
  }
  const float* data = move->data;
  const float last_frame = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(frames) - 1));
  const float last_position = fpu::MulAdd(last_frame, move->inverseFrameSkip, 1.0f);
  const double rounded = math::mathCeil(static_cast<double>(last_position));
  const uint16_t last_record = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(rounded));
  const uint32_t record_size = GetMoveDataRecordSize(anim);
  const float* value = data + static_cast<int32_t>(record_size * (static_cast<uint32_t>(last_record) - 1));
  animMoveRange& range = anim->moveRange;
  range.x = move->hasTranslateX != 0 ? *value++ : 0.0f;
  range.y = move->hasTranslateY != 0 ? *value++ : 0.0f;
  range.z = move->hasTranslateZ != 0 ? *value++ : 0.0f;
  if (move->isQuat != 0) {
    if (move->hasRotateX != 0 || move->hasRotateY != 0 || move->hasRotateZ != 0) {
      range.rx = value[0];
      range.ry = value[1];
      range.rz = value[2];
      range.rw = value[3];
      return;
    }
    range.rx = 0.0f;
    range.ry = 0.0f;
    range.rz = 0.0f;
    range.rw = 1.0f;
    return;
  }
  range.rx = move->hasRotateX != 0 ? *value++ : 0.0f;
  range.ry = move->hasRotateY != 0 ? *value++ : 0.0f;
  range.rz = move->hasRotateZ != 0 ? *value : 0.0f;
  range.rw = 1.0f;
}
DETIP_NATIVE(sub_82927848, animInitMoveRange);

// animUpdateMoveData(anim): the frame's root motion. The move data is interpolated between the clock's two key frames
// (translation, scale and rotation, as Euler angles turning the short way or as a quaternion slerp), the skeleton's
// relative move data becomes the step from the last frame's absolute values (after the play count's wraps of the move
// range, the translation in the rotation's frame) and the absolute values take this frame's. Then the skeleton's move
// mask is set from the axes the move data has.
void animUpdateMoveData(animState* anim) {
  const animBase* header = anim->header;
  const uint16_t numMoves = header->moveDataPtr != nullptr ? header->numFrames : 0;
  skeleton::skeleton* skel;
  animGetSkeleton(anim, &skel);
  if (numMoves != 0 && !UpdateMoves(anim, skel)) {
    return;
  }
  skeleton::skeletonSetMoveMask(skel, static_cast<uint16_t>(MoveMask(anim)));
}
DETIP_NATIVE(sub_82926C48, animUpdateMoveData);

}  // namespace detip::native::anim
