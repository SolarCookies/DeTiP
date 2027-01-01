// interpolate, native: interpolating the bitstream frame cache's lines into the output, by how many frames the decode
// uses and whether the channels are quaternion records: the copy of a single frame, the linear and Catmull-Rom blends of
// plain floats, their quaternion versions (VMX in the original, lane by lane here) and the dispatch.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/bitstream/bitstream.h"
#include "lib/bitstream/bitstream_vector.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::bitstream {

namespace {

using ml::mlQuat;
namespace fpu = ml::fpu;

constexpr uint32_t kQuatMode = 1;

// The Catmull-Rom basis.
constexpr float kTwo = 2.0f;         // 0x82000AB4
constexpr float kHalf = 0.5f;        // 0x82000AB8
constexpr float kTwoAndHalf = 2.5f;  // 0x82048178
constexpr float kOneAndHalf = 1.5f;  // 0x8202EC80

// A quaternion record: the rotation at float 0, a vector at 4 and four floats at 8.
constexpr uint32_t kRecordMiddle = 4;
constexpr uint32_t kRecordLast = 8;
constexpr uint32_t kRecordLastFloats = 4;

// The first float of a frame's cached line.
const float* CachedLine(const BitstreamCache* cache, uint32_t frame) {
  return reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(cache->cache.get()) + cache->cacheLocation[frame] * cache->cacheLineSize);
}

bool MaskedOut(const BitstreamDecompressor* dec, uint32_t channel) {
  return dec->channelMask != nullptr && dec->channelMask[channel] == 0;
}

mlQuat LoadQuat(const float* p) {
  return {p[0], p[1], p[2], p[3]};
}

void StoreQuat(float* p, const mlQuat& v) {
  p[0] = v.x;
  p[1] = v.y;
  p[2] = v.z;
  p[3] = v.w;
}

// The Catmull-Rom weights of the four frames at t, each half of its cubic, worked in the generated code's vector steps
// (every lane alike).
struct CatmullRomWeights {
  float w0;
  float w1;
  float w2;
  float w3;
};

CatmullRomWeights MakeCatmullRomWeights(float t) {
  const float half = 0.5f;
  const float t2 = t * t;
  const float t3 = t * t2;
  const float negT = -t;
  const float negT3 = -((t * t2) - 0.0f);
  const float quadratic0 = t2 * 2.0f + negT;
  const float quadratic1 = -((5.0f * t2) - 2.0f);
  const float quadratic2 = t2 * 4.0f + t;
  CatmullRomWeights w;
  w.w3 = (t3 - t2) * half;
  w.w0 = (quadratic0 + negT3) * half;
  w.w1 = (t3 * 3.0f + quadratic1) * half;
  w.w2 = (t3 * -3.0f + quadratic2) * half;
  return w;
}

// One float of the Catmull-Rom spline through p0 to p3 at t, ((c3 t + c2) t + c1) t + p1 with the original's fused
// steps.
float CatmullRomFloat(float p0, float p1, float p2, float p3, float t) {
  const float halfP0 = p0 * kHalf;
  const float halfP3 = p3 * kHalf;
  const float c1 = fpu::MulSub(p2, kHalf, halfP0);
  const float c2 = fpu::NegMulSub(p1, kTwoAndHalf, p0) + fpu::MulSub(p2, kTwo, halfP3);
  const float c3 = fpu::MulSub(p1, kOneAndHalf, p2 * kOneAndHalf) + (halfP3 - halfP0);
  return fpu::MulAdd(fpu::MulAdd(fpu::MulAdd(c3, t, c2), t, c1), t, p1);
}

}  // namespace

// InterpolateNoneVMX(dec, frames, outputBuffer): the cached line of frames[1] copied to the output, then each channel the
// channel mask leaves out set to the default output.
void InterpolateNoneVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  const uint32_t recordFloats = cache->numComponentsPerChannel;
  std::memcpy(outputBuffer, CachedLine(cache, frames[1]), cache->outputbuffersize);
  for (uint32_t channel = 0; channel < dec->numChannels; ++channel) {
    if (MaskedOut(dec, channel)) {
      std::memcpy(outputBuffer + channel * recordFloats, dec->defaultOutput, recordFloats * sizeof(float));
    }
  }
}
DETIP_NATIVE(sub_82930038, InterpolateNoneVMX);

// InterpolateLinear(dec, frames, outputBuffer): each channel blended between the cached lines of frames[1] and frames[2]
// at the decoder's position, a + (b - a) * position fused; a channel the channel mask leaves out gets the default
// output.
void InterpolateLinear(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  const float* const first = CachedLine(cache, frames[1]);
  const float* const second = CachedLine(cache, frames[2]);
  const uint32_t components = cache->numComponentsPerChannel;
  for (uint32_t channel = 0, offset = 0; channel < dec->numChannels; ++channel, offset += components) {
    if (MaskedOut(dec, channel)) {
      std::memcpy(outputBuffer + offset, dec->defaultOutput, components * sizeof(float));
      continue;
    }
    for (uint32_t k = 0; k < components; ++k) {
      const float a = first[offset + k];
      const float b = second[offset + k];
      outputBuffer[offset + k] = fpu::MulAdd(b - a, dec->interpPosition, a);
    }
  }
}
DETIP_NATIVE(sub_829300D8, InterpolateLinear);

// InterpolateCatmullrom(dec, frames, outputBuffer): each channel the Catmull-Rom spline through the cached lines of
// frames[0] to frames[3] at the decoder's position; a channel the channel mask leaves out gets the default output.
void InterpolateCatmullrom(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  const float* const line0 = CachedLine(cache, frames[0]);
  const float* const line1 = CachedLine(cache, frames[1]);
  const float* const line2 = CachedLine(cache, frames[2]);
  const float* const line3 = CachedLine(cache, frames[3]);
  const uint32_t components = cache->numComponentsPerChannel;
  for (uint32_t channel = 0, offset = 0; channel < dec->numChannels; ++channel, offset += components) {
    if (MaskedOut(dec, channel)) {
      std::memcpy(outputBuffer + offset, dec->defaultOutput, components * sizeof(float));
      continue;
    }
    for (uint32_t k = 0; k < components; ++k) {
      const uint32_t at = offset + k;
      outputBuffer[at] = CatmullRomFloat(line0[at], line1[at], line2[at], line3[at], dec->interpPosition);
    }
  }
}
DETIP_NATIVE(sub_829301C0, InterpolateCatmullrom);

// InterpolateCatmullromQuatVMX(dec, frames, outputBuffer): the quaternion records at the decoder's position t, the
// output cleared first. Per channel the rotation is lerped from the cached line of frames[1] toward that of frames[2] the
// short way round and normalised, the vector at +16 follows the Catmull-Rom spline through the lines of frames[0] to
// frames[3] (the vector steps), and the four floats at +32 the same spline in scalar floats. Retail quirk: a channel the
// channel mask leaves out gets the default output's record over the output's first record, not its own.
void InterpolateCatmullromQuatVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  std::memset(outputBuffer, 0, cache->outputbuffersize);
  const float position = dec->interpPosition;
  const float* const line0 = CachedLine(cache, frames[0]);
  const float* const line1 = CachedLine(cache, frames[1]);
  const float* const line2 = CachedLine(cache, frames[2]);
  const float* const line3 = CachedLine(cache, frames[3]);
  const mlQuat t = vmx::Splat(position);
  for (uint32_t channel = 0; channel < dec->numChannels; ++channel) {
    if (MaskedOut(dec, channel)) {
      std::memcpy(outputBuffer, dec->defaultOutput, kJointFloats * sizeof(float));
      continue;
    }
    const uint32_t record = channel * kJointFloats;
    const mlQuat quat = XMQuaternionLerpV(LoadQuat(line1 + record), LoadQuat(line2 + record), t);
    const CatmullRomWeights w = MakeCatmullRomWeights(position);
    mlQuat middle = vmx::Mul(vmx::Splat(w.w0), LoadQuat(line0 + record + kRecordMiddle));
    middle = vmx::MulAdd(vmx::Splat(w.w1), LoadQuat(line1 + record + kRecordMiddle), middle);
    middle = vmx::MulAdd(vmx::Splat(w.w2), LoadQuat(line2 + record + kRecordMiddle), middle);
    middle = vmx::MulAdd(vmx::Splat(w.w3), LoadQuat(line3 + record + kRecordMiddle), middle);
    const mlQuat rotation = vmx::Normalize(quat);
    for (uint32_t k = 0; k < kRecordLastFloats; ++k) {
      const uint32_t at = record + kRecordLast + k;
      outputBuffer[at] = CatmullRomFloat(line0[at], line1[at], line2[at], line3[at], position);
    }
    StoreQuat(outputBuffer + record, rotation);
    StoreQuat(outputBuffer + record + kRecordMiddle, middle);
  }
}
DETIP_NATIVE(sub_82930340, InterpolateCatmullromQuatVMX);

// InterpolateLinearQuatVMX(dec, frames, outputBuffer): the quaternion records between the cached lines of frames[1] and
// frames[2] at the decoder's position t, the output cleared first: the rotation lerped the short way round and
// normalised, the vectors at +16 and +32 lerped as t (b - a) + a. Retail quirk as in InterpolateCatmullromQuatVMX for a
// channel the channel mask leaves out.
void InterpolateLinearQuatVMX(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  std::memset(outputBuffer, 0, cache->outputbuffersize);
  const float* const line1 = CachedLine(cache, frames[1]);
  const float* const line2 = CachedLine(cache, frames[2]);
  const mlQuat t = vmx::Splat(dec->interpPosition);
  for (uint32_t channel = 0; channel < dec->numChannels; ++channel) {
    if (MaskedOut(dec, channel)) {
      std::memcpy(outputBuffer, dec->defaultOutput, kJointFloats * sizeof(float));
      continue;
    }
    const uint32_t record = channel * kJointFloats;
    const mlQuat middle1 = LoadQuat(line1 + record + kRecordMiddle);
    const mlQuat last1 = LoadQuat(line1 + record + kRecordLast);
    const mlQuat quat = XMQuaternionLerpV(LoadQuat(line1 + record), LoadQuat(line2 + record), t);
    const mlQuat middle2 = LoadQuat(line2 + record + kRecordMiddle);
    const mlQuat last2 = LoadQuat(line2 + record + kRecordLast);
    StoreQuat(outputBuffer + record + kRecordMiddle, vmx::MulAdd(t, vmx::Sub(middle2, middle1), middle1));
    StoreQuat(outputBuffer + record + kRecordLast, vmx::MulAdd(t, vmx::Sub(last2, last1), last1));
    StoreQuat(outputBuffer + record, vmx::Normalize(quat));
  }
}
DETIP_NATIVE(sub_82930618, InterpolateLinearQuatVMX);

// Interpolate(dec, frames, outputBuffer): the interpolator for the decoder's frame mask (frame 1 alone, frames 1 and 2,
// else four) and the cache's mode (quaternion records or plain floats).
void Interpolate(const BitstreamDecompressor* dec, const uint32_t* frames, float* outputBuffer) {
  const BitstreamCache* const cache = dec->cacheheader;
  const uint8_t frameMask = dec->frameMask;
  if (frameMask == kFramesOne) {
    InterpolateNoneVMX(dec, frames, outputBuffer);
    return;
  }
  const bool quat = static_cast<int32_t>(cache->interpmode) == static_cast<int32_t>(kQuatMode);
  if (frameMask == kFramesTwo) {
    (quat ? InterpolateLinearQuatVMX : InterpolateLinear)(dec, frames, outputBuffer);
    return;
  }
  (quat ? InterpolateCatmullromQuatVMX : InterpolateCatmullrom)(dec, frames, outputBuffer);
}
DETIP_NATIVE(sub_829307D8, Interpolate);

}  // namespace detip::native::bitstream
