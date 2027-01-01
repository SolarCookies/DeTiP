// interpolate, native: interpolating animation channels between key frames (none, linear, Catmull-Rom, quaternions
// with an implied w), and finding the frames and the position between them for the clock's time.
//
// The guest's scalar interpolators take their values as doubles in f1 to f5; every caller passes floats, so these take
// floats, and each double operation rounded to float is the float operation on them.

#include "lib/anim/anim.h"

#include "lib/playback/playback.h"
#include "math/math_quat.h"
#include "math/math_scalar.h"
#include "math/math_scalar_b4.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::anim {

using ml::mlQuat;
namespace fpu = ml::fpu;

namespace {

constexpr float kHalf = 0.5f;        // 0x82000AB8
constexpr float kTwo = 2.0f;         // 0x82000AB4
constexpr float kOneAndHalf = 1.5f;  // 0x8202EC80
constexpr float kTwoAndHalf = 2.5f;  // 0x82048178

// The components a quaternion channel takes in the output.
constexpr uint16_t kQuatComponents = 4;

// fcfid then frsp of a word: exact in double, rounded once to float.
float IntToFloat(int32_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// w of a unit quaternion from x, y and z: sqrt(1 - (x^2 + y^2 + z^2)), or 0 when that is not above 0.
float WFromSquare(float length_sq) {
  const float w_sq = 1.0f - length_sq;
  if (w_sq > 0.0f) {
    return math::mathSqrt(w_sq);
  }
  return 0.0f;
}

float ImpliedW(float x, float y, float z) {
  return WFromSquare(x * x + y * y + z * z);
}

}  // namespace

// interpNone(position, value0, value1, value2, value3): value1.
// Stage 1 not verified yet.
float interpNone([[maybe_unused]] float position, [[maybe_unused]] float value0, float value1, [[maybe_unused]] float value2, [[maybe_unused]] float value3) {
  return value1;
}
DETIP_NATIVE(sub_82927ED8, interpNone);

// interpQuatNone(outputBuffer): the quaternion's w made non negative.
// Stage 1 not verified yet.
void interpQuatNone(mlQuat* outputBuffer) {
  const float w = outputBuffer->w;
  if (w < 0.0f) {
    outputBuffer->w = -w;
  }
}
DETIP_NATIVE(sub_82927EE0, interpQuatNone);

// interpLinear(position, value0, value1, value2, value3): value1 + (value2 - value1) * position.
float interpLinear(float position, [[maybe_unused]] float value0, float value1, float value2, [[maybe_unused]] float value3) {
  const float delta = value2 - value1;
  return value1 + delta * position;
}
DETIP_NATIVE(sub_82927F00, interpLinear);

// interpCatmullrom(position, value0, value1, value2, value3): the Catmull-Rom spline through the four values at
// position between value1 and value2, in Horner form.
// Stage 1 not verified yet.
float interpCatmullrom(float position, float value0, float value1, float value2, float value3) {
  const float half3 = value3 * kHalf;
  const float half0 = value0 * kHalf;
  const float scaled2 = value2 * kOneAndHalf;
  const float a = value0 - value1 * kTwoAndHalf;
  const float b = value2 * kTwo - half3;
  const float c = half3 - half0;
  const float d = value1 * kOneAndHalf - scaled2;
  const float linear = value2 * kHalf - half0;
  const float quadratic = a + b;
  const float cubic = d + c;
  const float t2 = quadratic + cubic * position;
  const float t1 = linear + t2 * position;
  return value1 + t1 * position;
}
DETIP_NATIVE(sub_82927F10, interpCatmullrom);

// interpNullFromQuat(outputBuffer, secondBuffer, position, jointChannel, outIndex): fills in the quaternion's w from
// its x, y and z; *outIndex is 4.
// Stage 1 not verified yet.
void interpNullFromQuat(mlQuat* outputBuffer, [[maybe_unused]] const mlQuat* secondBuffer, [[maybe_unused]] float position, [[maybe_unused]] uint32_t jointChannel, uint16_t* outIndex) {
  outputBuffer->w = ImpliedW(outputBuffer->x, outputBuffer->y, outputBuffer->z);
  *outIndex = kQuatComponents;
}
DETIP_NATIVE(sub_82927F68, interpNullFromQuat);

// interpFromQuat(outputBuffer, secondBuffer, position, jointChannel, outIndex): the quaternion of a joint channel:
// identity w (1) for a channel without rotation (bits 5 to 7), the implied w when all three rotation bits (2 to 4) are
// set, else the slerp by position from outputBuffer's to secondBuffer's rotation, both with implied w. *outIndex is 4.
void interpFromQuat(mlQuat* outputBuffer, const mlQuat* secondBuffer, float position, uint32_t jointChannel, uint16_t* outIndex) {
  const uint32_t channel = jointChannel & 0xFF;
  if ((channel & 0xE0) == 0) {
    outputBuffer->w = 1.0f;
  } else if ((channel & 0x1C) == 0x1C) {
    outputBuffer->w = ImpliedW(outputBuffer->x, outputBuffer->y, outputBuffer->z);
  } else {
    mlQuat first;
    mlQuat second;
    first.x = outputBuffer->x;
    first.y = outputBuffer->y;
    first.z = outputBuffer->z;
    first.w = ImpliedW(first.x, first.y, first.z);
    second.x = secondBuffer->x;
    second.y = secondBuffer->y;
    second.z = secondBuffer->z;
    second.w = ImpliedW(second.x, second.y, second.z);
    math::mathQuatSlerp(&first, &second, outputBuffer, position);
  }
  *outIndex = kQuatComponents;
}
DETIP_NATIVE(sub_82927FE8, interpFromQuat);

// interpCalculateInterpolationFrames(anim, interpPosition, frames, type): the key frames around the clock's position
// and the position between them, for the joints (type 0) or the move data. With a runtime frameskip the frame step is
// scaled and the frames are multiplied back to source frames, at most the last one. frames[1] is the key before the
// position, frames[2] the one after (wrapping to the first, or holding the last, by the play mode) and, for Catmull-Rom,
// frames[0] and frames[3] the ones beyond. A remainder of the frame count against the frameskip shortens the last
// segment. A frameskip that rounds to 0 traps, as the original's divide check does.
void interpCalculateInterpolationFrames(const animState* anim, float* interpPosition, uint32_t* frames, int32_t type) {
  const uint32_t count = type == 0 ? animGetNumFrames(anim) : animGetNumMoves(anim);
  const playback::playback* time = &anim->time;
  frames[3] = 0;
  frames[2] = 0;
  frames[1] = 0;
  frames[0] = 0;
  float frame_step = anim->header->inverseFrameSkip;
  if (playback::playbackGetRuntimeFrameskip(time) != 0) {
    const uint16_t frameskip = playback::playbackGetRuntimeFrameskip(time);
    const float recip = math::mathRecip(IntToFloat(static_cast<int32_t>(frameskip) + 1));
    frame_step *= recip;
  }
  const uint32_t frames_count = count & 0xFFFF;
  const uint32_t last_frame = frames_count - 1;
  const float last = IntToFloat(static_cast<int32_t>(last_frame));
  const double rounded = math::mathCeil(static_cast<double>(last * frame_step + 1.0f));
  const uint16_t keys = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(rounded));
  uint32_t hold = static_cast<uint32_t>(keys) - 1;
  const uint32_t last_key = hold & 0xFFFF;
  if (last_key == 0) {
    *interpPosition = 0.0f;
    return;
  }
  const float skip = math::mathRecip(frame_step);
  const uint16_t step = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(skip + kHalf)));
  if (step == 0) {
    __builtin_trap();  // twi: the division by zero
  }
  const int32_t quotient = static_cast<int32_t>(last_frame) / static_cast<int32_t>(step);
  const uint32_t remainder = (last_frame - static_cast<uint32_t>(quotient) * step) & 0xFFFF;
  const float position = playback::playbackGetPosition(time);
  const float scaled = position * last;
  *interpPosition = scaled;
  const float last_segment = IntToFloat(static_cast<int32_t>(frames_count - remainder - 1));
  const float key_position = scaled * frame_step;
  if (scaled > last_segment) {
    frames[1] = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(key_position));
    const float segment = IntToFloat(static_cast<int32_t>(remainder));
    *interpPosition -= last_segment;
    const float recip = math::mathRecip(segment);
    *interpPosition *= recip;
  } else {
    *interpPosition = key_position;
    const uint16_t key = static_cast<uint16_t>(fpu::ConvertToInt64TowardZero(key_position));
    frames[1] = key;
    const float key_float = static_cast<float>(static_cast<double>(static_cast<int64_t>(key)));
    *interpPosition -= key_float;
  }
  uint32_t before_first;
  if (playback::playbackGetPlayMode(time) != 0) {
    before_first = 0;
  } else {
    before_first = (last_key + 0xFFFF) & 0xFFFF;
    hold = 1;
  }
  const uint32_t method = anim->interpMethod;
  if (method == kInterpLinear) {
    const uint32_t key = frames[1];
    frames[2] = key == last_key ? (hold & 0xFFFF) : key + 1;
  } else if (method == kInterpCatmullRom) {
    const uint32_t key = frames[1];
    frames[0] = key != 0 ? key - 1 : (before_first & 0xFFFF);
    const uint32_t next = key == last_key ? (hold & 0xFFFF) : key + 1;
    frames[2] = next;
    frames[3] = next == last_key ? (hold & 0xFFFF) : next + 1;
  }
  if (playback::playbackGetRuntimeFrameskip(time) != 0) {
    for (uint32_t i = 0; i < 4; ++i) {
      const uint16_t frameskip = playback::playbackGetRuntimeFrameskip(time);
      frames[i] *= static_cast<uint32_t>(frameskip) + 1;
      uint32_t frame = frames[i];
      const double limit = math::mathCeil(static_cast<double>(anim->header->inverseFrameSkip * last));
      if (static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(limit)) < frame) {
        const double again = math::mathCeil(static_cast<double>(anim->header->inverseFrameSkip * last));
        frame = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(again));
      }
      frames[i] = frame;
    }
  }
}
DETIP_NATIVE(sub_82928130, interpCalculateInterpolationFrames);

}  // namespace detip::native::anim
