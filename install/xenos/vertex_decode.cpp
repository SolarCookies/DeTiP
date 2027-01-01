#include "install/xenos/vertex_decode.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace detip::install::xenos {

namespace {

uint32_t Word(const uint8_t* at) { return (uint32_t(at[0]) << 24) | (uint32_t(at[1]) << 16) | (uint32_t(at[2]) << 8) | at[3]; }

float HalfToFloat(uint16_t h) {
  const uint32_t sign = uint32_t(h >> 15) << 31;
  const uint32_t exponent = (h >> 10) & 0x1F;
  const uint32_t mantissa = h & 0x3FF;
  uint32_t bits;
  if (exponent == 0) {
    if (mantissa == 0) {
      bits = sign;
    } else {
      const float value = std::ldexp(float(mantissa), -24);
      std::memcpy(&bits, &value, 4);
      bits |= sign;
    }
  } else if (exponent == 31) {
    bits = sign | 0x7F800000 | (mantissa << 13);
  } else {
    bits = sign | ((exponent + 112) << 23) | (mantissa << 13);
  }
  float out;
  std::memcpy(&out, &bits, 4);
  return out;
}

float Unpack(uint32_t value, uint32_t bits, bool is_signed, bool is_integer) {
  if (is_signed) {
    const int32_t shift = 32 - int32_t(bits);
    const int32_t v = int32_t(value << shift) >> shift;
    return is_integer ? float(v) : std::max(float(v) / float((1u << (bits - 1)) - 1), -1.0f);
  }
  return is_integer ? float(value) : float(value) / float((bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1));
}

float AsFloat(uint32_t w) {
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}

}  // namespace

void DecodeRaw(const VertexFetch& e, const uint8_t* vertex, float out[4]) {
  out[0] = 0.0f;
  out[1] = 0.0f;
  out[2] = 0.0f;
  out[3] = 1.0f;
  switch (e.format) {
    case 6: {  // 8_8_8_8
      const uint32_t w = Word(vertex);
      for (int i = 0; i < 4; ++i) out[i] = Unpack((w >> (i * 8)) & 0xFF, 8, e.is_signed, e.is_integer);
      break;
    }
    case 7: {  // 2_10_10_10
      const uint32_t w = Word(vertex);
      for (int i = 0; i < 3; ++i) out[i] = Unpack((w >> (i * 10)) & 0x3FF, 10, e.is_signed, e.is_integer);
      out[3] = Unpack(w >> 30, 2, e.is_signed, e.is_integer);
      break;
    }
    case 25:    // 16_16
    case 26: {  // 16_16_16_16
      const int words = e.format == 26 ? 2 : 1;
      for (int i = 0; i < words * 2; ++i) out[i] = Unpack((Word(vertex + (i / 2) * 4) >> ((i & 1) * 16)) & 0xFFFF, 16, e.is_signed, e.is_integer);
      break;
    }
    case 31:    // 16_16_FLOAT
    case 32: {  // 16_16_16_16_FLOAT
      const int words = e.format == 32 ? 2 : 1;
      for (int i = 0; i < words * 2; ++i) out[i] = HalfToFloat(uint16_t(Word(vertex + (i / 2) * 4) >> ((i & 1) * 16)));
      break;
    }
    case 33:
    case 34:
    case 35:
      for (uint32_t i = 0; i < FormatComponents(e.format); ++i) out[i] = Unpack(Word(vertex + i * 4), 32, e.is_signed, e.is_integer);
      break;
    case 36:
    case 37:
    case 38:
    case 57:
      for (uint32_t i = 0; i < FormatComponents(e.format); ++i) out[i] = AsFloat(Word(vertex + i * 4));
      break;
    default:
      break;
  }
}

void ApplySwizzle(const float raw[4], uint16_t swizzle, float out[4]) {
  for (int i = 0; i < 4; ++i) {
    const uint32_t select = (swizzle >> (i * 3)) & 7;
    out[i] = select < 4 ? raw[select] : select == 5 ? 1.0f : 0.0f;
  }
}

}  // namespace detip::install::xenos
