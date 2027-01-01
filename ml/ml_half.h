#pragma once

// ml_half, native: IEEE half precision floats, as the console's vpkd3d128 packs a float pair into D3DDECLTYPE_FLOAT16_2
// (the CPU written vertices of the effects that use it) and the GPU reads them back. Rounded to the nearest, ties to
// even; numbers too large become infinity, NaN stays NaN, numbers too small for a normal half become subnormal or zero.

#include <bit>
#include <cstdint>

namespace detip::native::ml {

inline uint16_t mlFloatToHalf(float value) {
  const uint32_t bits = std::bit_cast<uint32_t>(value);
  const uint32_t sign = (bits >> 16) & 0x8000u;
  const uint32_t magnitude = bits & 0x7FFFFFFFu;
  if (magnitude >= 0x7F800000u) {
    return static_cast<uint16_t>(sign | 0x7C00u | (magnitude > 0x7F800000u ? 0x200u : 0u));
  }
  if (magnitude >= 0x477FF000u) {
    return static_cast<uint16_t>(sign | 0x7C00u);
  }
  if (magnitude < 0x38800000u) {
    // A subnormal half (or zero): the float's mantissa with its hidden bit, shifted down and rounded.
    if (magnitude < 0x33000000u) {
      return static_cast<uint16_t>(sign);
    }
    const uint32_t exponent = magnitude >> 23;
    const uint32_t mantissa = (magnitude & 0x7FFFFFu) | 0x800000u;
    const uint32_t shift = 126u - exponent;
    const uint32_t half = mantissa >> shift;
    const uint32_t rest = mantissa & ((1u << shift) - 1u);
    const uint32_t middle = 1u << (shift - 1u);
    const uint32_t rounded = half + ((rest > middle || (rest == middle && (half & 1u) != 0)) ? 1u : 0u);
    return static_cast<uint16_t>(sign | rounded);
  }
  const uint32_t rebased = magnitude - 0x38000000u;
  const uint32_t half = rebased >> 13;
  const uint32_t rest = rebased & 0x1FFFu;
  const uint32_t rounded = half + ((rest > 0x1000u || (rest == 0x1000u && (half & 1u) != 0)) ? 1u : 0u);
  return static_cast<uint16_t>(sign | rounded);
}

inline float mlHalfToFloat(uint16_t value) {
  const uint32_t sign = static_cast<uint32_t>(value & 0x8000u) << 16;
  const uint32_t exponent = (value >> 10) & 0x1Fu;
  const uint32_t mantissa = value & 0x3FFu;
  if (exponent == 0) {
    // Zero or subnormal: mantissa times 2^-24.
    const float magnitude = static_cast<float>(mantissa) * (1.0f / 16777216.0f);
    return sign != 0 ? -magnitude : magnitude;
  }
  if (exponent == 0x1Fu) {
    return std::bit_cast<float>(sign | 0x7F800000u | (mantissa << 13));
  }
  return std::bit_cast<float>(sign | ((exponent + 112u) << 23) | (mantissa << 13));
}

}  // namespace detip::native::ml
