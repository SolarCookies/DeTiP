// uncompressed, native: the anim library's UNCOMPRESSED codec, every frame's floats stored as they are and interpolated
// by the state's method, and its QUAT_UNCOMPRESSED sibling, whose joints the guest's VMX decoders work four floats at a
// time.
//
// The VMX decoders are written here on plain floats, lane for lane as the generated code does them: their dot products
// add the products in the order SSE4.1's dpps does ((lane 0 + lane 1) + (lane 2 + lane 3), a quaternion's w in lane 0
// and its x in lane 3, a lane left out adding +0), and a reciprocal square root is 1 / sqrt. The guest's VMX flush to
// zero mode has no counterpart: host code keeps denormals.

#include <cmath>
#include <cstring>

#include "lib/anim/anim.h"
#include "math/math_bits.h"
#include "core/native.h"

// Every multiply and add stays its own rounded operation, as the vector code does them.
#pragma clang fp contract(off)

namespace detip::native::anim {

using ml::mlQuat;

namespace {

// The guest's animStateGetInterpMethod, a folded getter of the state's interpMethod.
uint32_t InterpMethod(const animState* anim) {
  return anim->interpMethod;
}

// The floats of key frame frames[which].
const float* FrameData(const UncompressedStream* stream, const uint32_t* frames, uint32_t which) {
  return stream->frames + frames[which] * static_cast<uint32_t>(stream->floatsPerFrame);
}

// The VMX decoders' joint: 12 floats, the quaternion first, then the 4 floats from +4 and the 4 from +7 of the source
// joint (the two reads share the source's float 7). A source joint is stride floats.
constexpr uint32_t kJointFloats = 12;
constexpr uint32_t kJointMiddle = 4;
constexpr uint32_t kJointLast = 7;
constexpr uint32_t kJointOutputMiddle = 4;
constexpr uint32_t kJointOutputLast = 8;

// The Catmull-Rom basis the VMX decoder builds its weights from (0x82048180).
constexpr float kCatmullRomBasis[4] = {-2.5f, 1.5f, -2.0f, -0.5f};

// Four floats, a quaternion's in x, y, z, w order.
struct Vec4 {
  float v[4];
};

Vec4 Load(const float* source) {
  return {{source[0], source[1], source[2], source[3]}};
}

void Store(float* destination, const Vec4& value) {
  std::memcpy(destination, value.v, sizeof(value.v));
}

// dpps on four lanes given lane 0 first: (lane 0 + lane 1) + (lane 2 + lane 3) of the products.
float DotLanes(const float (&a)[4], const float (&b)[4]) {
  return (a[0] * b[0] + a[1] * b[1]) + (a[2] * b[2] + a[3] * b[3]);
}

// dpps 0xFF of two quaternions: w is lane 0, x lane 3.
float QuatDot(const Vec4& a, const Vec4& b) {
  return (a.v[3] * b.v[3] + a.v[2] * b.v[2]) + (a.v[1] * b.v[1] + a.v[0] * b.v[0]);
}

// dpps 0xEF of a quaternion with itself: x^2 + y^2 + z^2, w's lane adding +0.
float QuatDotXyz(const Vec4& q) {
  return (0.0f + q.v[2] * q.v[2]) + (q.v[1] * q.v[1] + q.v[0] * q.v[0]);
}

// vrsqrtefp as the generated code does it: 1 / sqrt(value).
float ReciprocalSqrt(float value) {
  return 1.0f / std::sqrt(value);
}

// A stored quaternion with its w rebuilt from x, y and z: sqrt(max(1 - (x^2 + y^2 + z^2), 0)), worked as w times its
// reciprocal square root, or w itself when it is 0. maxps keeps 0 for a NaN.
Vec4 WithRebuiltW(const Vec4& quat) {
  const float difference = 1.0f - QuatDotXyz(quat);
  const float square = difference > 0.0f ? difference : 0.0f;
  const float root = ReciprocalSqrt(square) * square;
  Vec4 result = quat;
  result.v[3] = square == 0.0f ? square : root;
  return result;
}

// The quaternion between from and to at t: (1 - t) * from + t * to, to taken negated when the two point apart (their
// dot product is 0 or less), normalised.
Vec4 QuatLerp(const Vec4& from, const Vec4& to, float t, float negT, float oneMinusT) {
  const bool apart = 0.0f >= QuatDot(from, to);
  const float factor = apart ? negT : t;
  Vec4 quat;
  for (int lane = 0; lane < 4; ++lane) {
    const float scaled = oneMinusT * from.v[lane];
    quat.v[lane] = factor * to.v[lane] + scaled;
  }
  const float inverse_length = ReciprocalSqrt(QuatDot(quat, quat));
  for (float& component : quat.v) {
    component *= inverse_length;
  }
  return quat;
}

// What the VMX decoders share: the position, the joints and the source's step in floats.
struct VmxJoints {
  float t;
  uint32_t count;
  uint32_t step;
};

VmxJoints BeginVmxJoints(float interpPosition, uint32_t numJoints, uint32_t stride) {
  VmxJoints joints;
  joints.t = interpPosition;
  joints.count = numJoints & 0xFFFF;
  joints.step = stride & 0xFFFF;
  return joints;
}

// The decompressor's scalar fallback, for a method none of the VMX decoders takes (the method is asked again at every
// step, as the original does). Per joint the quaternion's four floats are gathered for interpQuatNone or
// interpFromQuat, then each further channel is interpolated into the output slot the index names. The frame pointers
// a method does not use, and the second quaternion, are the original's stale frame words; here they start null and
// zero, and no method that reaches this reads them.
void QuatScalarJoints(const animState* anim, float interpPosition, const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, uint32_t channels, uint16_t numComponents) {
  constexpr uint32_t kQuatJointChannel = 224;  // interpFromQuat's joint channel: bits 5 to 7, every rotation axis
  constexpr uint32_t kQuatComponents = 4;      // a quaternion's floats, before the scalar channels
  constexpr uint32_t kQuatSkippedSlot = 6;     // after this channel the output skips a slot
  const uint32_t method = InterpMethod(anim);
  mlQuat second_buffer{};
  float* second = &second_buffer.x;
  const float* p0 = nullptr;
  const float* p1 = nullptr;
  const float* p2 = nullptr;
  const float* p3 = nullptr;
  if (method == kInterpCatmullRom) {
    p0 = FrameData(data, frames, 0);
    p3 = FrameData(data, frames, 3);
  }
  if (method == kInterpLinear || method == kInterpCatmullRom) {
    p2 = FrameData(data, frames, 2);
  }
  if (method <= kInterpCatmullRom) {
    p1 = FrameData(data, frames, 1);
  }
  if (channels == 0) {
    return;
  }
  uint16_t out_index = 0;
  float* record = outputBuffer;
  for (uint32_t joint = 0; joint < channels; joint = (joint + 1) & 0xFFFF, record += kJointFloats) {
    uint32_t component = 0;
    for (; component < kQuatComponents; component = (component + 1) & 0xFFFF) {
      const uint32_t step = InterpMethod(anim);
      if (step > kInterpCatmullRom) {
        continue;
      }
      if (step == kInterpCatmullRom) {
        ++p0;
        ++p3;
      }
      record[component] = *p1;
      if (step != kInterpNone) {
        second[component] = *p2;
        ++p2;
      }
      ++p1;
    }
    mlQuat* quat = reinterpret_cast<mlQuat*>(record);
    if (InterpMethod(anim) == kInterpNone) {
      interpQuatNone(quat);
    } else {
      interpFromQuat(quat, &second_buffer, interpPosition, kQuatJointChannel, &out_index);
    }
    out_index = static_cast<uint16_t>(kQuatComponents);
    for (; component < numComponents; component = (component + 1) & 0xFFFF) {
      const uint32_t step = InterpMethod(anim);
      if (step <= kInterpCatmullRom) {
        float value;
        if (step == kInterpCatmullRom) {
          value = interpCatmullrom(interpPosition, *p0, *p1, *p2, *p3);
          ++p0;
          ++p2;
          ++p3;
        } else if (step == kInterpLinear) {
          value = interpLinear(interpPosition, 0.0f, *p1, *p2, 0.0f);
          ++p2;
        } else {
          value = interpNone(interpPosition, 0.0f, *p1, 0.0f, 0.0f);
        }
        ++p1;
        record[out_index] = value;
      }
      out_index = static_cast<uint16_t>(out_index + 1);
      if (component == kQuatSkippedSlot) {
        out_index = static_cast<uint16_t>(out_index + 1);
      }
    }
  }
}

// The first count channels (or components) marked animated: every one, as the guest's decoders do, or natively those
// of the stream's animated bits when it has them (UncompressedStream), the others cleared, as the bitstream decoders
// leave a stream's unanimated channels.
void MarkAnimated(const UncompressedStream* stream, uint8_t* animatedBuffer, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    if (stream->animated == nullptr || math::mathBitTest(stream->animated, i) != 0) {
      math::mathBitSet(animatedBuffer, i);
    } else {
      math::mathBitClear(animatedBuffer, i);
    }
  }
}

}  // namespace

// animUncompressedDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannelsToDecompress, numComponentsPerChannel, workSpace): numChannels times numComponents floats, each
// interpolated between the frames the state's method uses, then marked animated (MarkAnimated). A state with an
// unknown method writes nothing.
// Stage 1 not verified yet.
void animUncompressedDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, [[maybe_unused]] const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, [[maybe_unused]] uint8_t* workSpace) {
  const UncompressedStream* stream = static_cast<const UncompressedStream*>(data);
  const uint32_t count = static_cast<uint32_t>(static_cast<int32_t>(numChannelsToDecompress) * static_cast<int32_t>(numComponentsPerChannel));
  const uint32_t method = InterpMethod(anim);
  const float* p0 = nullptr;
  const float* p1 = nullptr;
  const float* p2 = nullptr;
  const float* p3 = nullptr;
  if (method == kInterpCatmullRom) {
    p0 = FrameData(stream, frames, 0);
    p3 = FrameData(stream, frames, 3);
  }
  if (method == kInterpLinear || method == kInterpCatmullRom) {
    p2 = FrameData(stream, frames, 2);
  }
  if (method <= kInterpCatmullRom) {
    p1 = FrameData(stream, frames, 1);
  }
  const uint32_t interp = InterpMethod(anim);
  if (interp > kInterpCatmullRom) {
    return;
  }
  for (uint32_t i = 0; i < count; i = (i + 1) & 0xFFFF) {
    float value;
    if (interp == kInterpCatmullRom) {
      value = interpCatmullrom(interpPosition, p0[i], p1[i], p2[i], p3[i]);
    } else if (interp == kInterpLinear) {
      value = interpLinear(interpPosition, 0.0f, p1[i], p2[i], 0.0f);
    } else {
      value = interpNone(interpPosition, 0.0f, p1[i], 0.0f, 0.0f);
    }
    outputBuffer[i] = value;
  }
  MarkAnimated(stream, animatedBuffer, count);
}
DETIP_NATIVE(sub_82928648, animUncompressedDecompressor);

// animQuatUncompressedNoneVMX(data, outputBuffer, frames, numJoints, stride): the joints of frames[1] copied to the
// output's 12 float records (cleared first): each record's quaternion from the frame's x, y and z with its w rebuilt,
// then the frame's 4 floats from +4 and from +7 to the record's +4 and +8. The source moves on by stride floats a joint.
// Stage 1 not verified yet.
void animQuatUncompressedNoneVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, uint16_t numJoints, uint32_t stride) {
  const float* source = FrameData(data, frames, 1);
  std::memset(outputBuffer, 0, static_cast<size_t>(numJoints) * kJointFloats * sizeof(float));
  const uint32_t step = stride & 0xFFFF;
  float* record = outputBuffer;
  for (uint32_t joint = 0; joint < numJoints; ++joint, source += step, record += kJointFloats) {
    const Vec4 quat = Load(source);
    const Vec4 middle = Load(source + kJointMiddle);
    const Vec4 last = Load(source + kJointLast);
    Store(record + kJointOutputMiddle, middle);
    Store(record + kJointOutputLast, last);
    Store(record, WithRebuiltW(quat));
  }
}
DETIP_NATIVE(sub_82928868, animQuatUncompressedNoneVMX);

// animQuatUncompressedLinearVMX(data, outputBuffer, frames, position, numJoints, stride): the joints between frames[1]
// and frames[2] at the position: each quaternion (w rebuilt in both) lerped the short way and normalised, the floats
// from +4 and +7 lerped. The output (12 floats a joint) is cleared first.
// Stage 1 not verified yet.
void animQuatUncompressedLinearVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, float interpPosition, uint32_t numJoints, uint32_t stride) {
  const float* current = FrameData(data, frames, 1);
  const float* next = FrameData(data, frames, 2);
  const VmxJoints joints = BeginVmxJoints(interpPosition, numJoints, stride);
  std::memset(outputBuffer, 0, static_cast<size_t>(joints.count) * kJointFloats * sizeof(float));
  if (joints.count == 0) {
    return;
  }
  const float t = joints.t;
  const float negT = -t;
  const float oneMinusT = negT + 1.0f;
  float* record = outputBuffer;
  for (uint32_t joint = 0; joint < joints.count; ++joint) {
    const Vec4 quat0 = Load(current);
    const Vec4 quat1 = Load(next);
    const Vec4 middle0 = Load(current + kJointMiddle);
    const Vec4 last0 = Load(current + kJointLast);
    const Vec4 last1 = Load(next + kJointLast);
    const Vec4 middle1 = Load(next + kJointMiddle);
    current += joints.step;
    next += joints.step;
    Vec4 last;
    Vec4 middle;
    for (int lane = 0; lane < 4; ++lane) {
      last.v[lane] = t * (last1.v[lane] - last0.v[lane]) + last0.v[lane];
      middle.v[lane] = t * (middle1.v[lane] - middle0.v[lane]) + middle0.v[lane];
    }
    Store(record + kJointOutputLast, last);
    Store(record + kJointOutputMiddle, middle);
    Store(record, QuatLerp(WithRebuiltW(quat0), WithRebuiltW(quat1), t, negT, oneMinusT));
    record += kJointFloats;
  }
}
DETIP_NATIVE(sub_82928970, animQuatUncompressedLinearVMX);

// animQuatUncompressedCatmullRomVMX(data, outputBuffer, frames, position, numJoints, stride): the joints at the
// position between frames[1] and frames[2]: each quaternion lerped as the linear decoder does, the floats from +4 and
// +7 by the Catmull-Rom spline through frames[0] to frames[3], its four weights the dot products of (1, t, t^2, t^3)
// with the basis columns. The output (12 floats a joint) is cleared first.
// Stage 1 not verified yet.
void animQuatUncompressedCatmullRomVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, float interpPosition, uint32_t numJoints, uint32_t stride) {
  const float* before = FrameData(data, frames, 0);
  const float* current = FrameData(data, frames, 1);
  const float* next = FrameData(data, frames, 2);
  const float* after = FrameData(data, frames, 3);
  const VmxJoints joints = BeginVmxJoints(interpPosition, numJoints, stride);
  const float t = joints.t;
  const float t2 = t * t;
  const float t3 = t * t2;
  const float b0 = kCatmullRomBasis[0];
  const float b1 = kCatmullRomBasis[1];
  const float b2 = kCatmullRomBasis[2];
  const float b3 = kCatmullRomBasis[3];
  // The lanes, 0 first, as the setup's permutes leave them.
  const float powers[4] = {1.0f, t, t2, t3};
  const float column0[4] = {0.0f, b3, 1.0f, b3};
  const float column1[4] = {1.0f, 0.0f, b0, b1};
  const float column2[4] = {0.0f, -b3, -b2, -b1};
  const float column3[4] = {0.0f, 0.0f, b3, -b3};
  const float weight0 = DotLanes(powers, column0);
  const float weight1 = DotLanes(powers, column1);
  const float weight2 = DotLanes(powers, column2);
  const float weight3 = DotLanes(powers, column3);
  std::memset(outputBuffer, 0, static_cast<size_t>(joints.count) * kJointFloats * sizeof(float));
  if (joints.count == 0) {
    return;
  }
  const float negT = -t;
  const float oneMinusT = negT + 1.0f;
  float* record = outputBuffer;
  for (uint32_t joint = 0; joint < joints.count; ++joint) {
    const Vec4 quat1 = Load(current);
    const Vec4 quat2 = Load(next);
    const Vec4 last0 = Load(before + kJointLast);
    const Vec4 last1 = Load(current + kJointLast);
    const Vec4 middle0 = Load(before + kJointMiddle);
    const Vec4 last2 = Load(next + kJointLast);
    const Vec4 middle1 = Load(current + kJointMiddle);
    const Vec4 last3 = Load(after + kJointLast);
    const Vec4 middle2 = Load(next + kJointMiddle);
    const Vec4 middle3 = Load(after + kJointMiddle);
    before += joints.step;
    current += joints.step;
    next += joints.step;
    after += joints.step;
    Vec4 last;
    Vec4 middle;
    for (int lane = 0; lane < 4; ++lane) {
      float l = weight0 * last0.v[lane];
      float m = weight0 * middle0.v[lane];
      l += weight1 * last1.v[lane];
      m += weight1 * middle1.v[lane];
      l += weight2 * last2.v[lane];
      m += weight2 * middle2.v[lane];
      l += weight3 * last3.v[lane];
      m += weight3 * middle3.v[lane];
      last.v[lane] = l;
      middle.v[lane] = m;
    }
    Store(record + kJointOutputLast, last);
    Store(record + kJointOutputMiddle, middle);
    Store(record, QuatLerp(WithRebuiltW(quat1), WithRebuiltW(quat2), t, negT, oneMinusT));
    record += kJointFloats;
  }
}
DETIP_NATIVE(sub_82928B50, animQuatUncompressedCatmullRomVMX);

// animQuatUncompressedDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannels, numComponents, workSpace): the QUAT_UNCOMPRESSED codec: the first numChannels channels marked animated
// (MarkAnimated), then the joints decoded by the VMX decoder of the state's method (none, linear or Catmull-Rom), with
// numComponents floats a source joint. Any other method takes the scalar fallback.
// Stage 1 not verified yet.
void animQuatUncompressedDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, [[maybe_unused]] const uint8_t* lodMask, uint16_t numChannels, uint16_t numComponents, [[maybe_unused]] uint8_t* workSpace) {
  const UncompressedStream* stream = static_cast<const UncompressedStream*>(data);
  const uint32_t channels = numChannels;
  MarkAnimated(stream, animatedBuffer, channels);
  if (InterpMethod(anim) == kInterpNone) {
    animQuatUncompressedNoneVMX(stream, outputBuffer, frames, numChannels, numComponents);
  } else if (InterpMethod(anim) == kInterpLinear) {
    animQuatUncompressedLinearVMX(stream, outputBuffer, frames, interpPosition, numChannels, numComponents);
  } else if (InterpMethod(anim) == kInterpCatmullRom) {
    animQuatUncompressedCatmullRomVMX(stream, outputBuffer, frames, interpPosition, numChannels, numComponents);
  } else {
    QuatScalarJoints(anim, interpPosition, stream, outputBuffer, frames, channels, numComponents);
  }
}
DETIP_NATIVE(sub_82928E08, animQuatUncompressedDecompressor);

}  // namespace detip::native::anim
