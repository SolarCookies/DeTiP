#pragma once

// Decoding a Xenos vertex element to floats on the host (docs/native_install.md 2.3), the same arithmetic as the old
// game's native renderer (stage 1 native/scene/mesh_cache.cpp, DecodeElement): each 32 bit word of the vertex read big
// endian (the 8in32 swap the vertex fetch does), the components taken from its low bits up, unsigned and signed
// normalised, integers, 16 bit halves and 32 bit floats widened to float exactly. The installer keeps the raw
// components, before the fetch's swizzle, so every technique's swizzle can be applied from the one decode.

#include <cstdint>

#include "install/xenos/shader.h"

namespace detip::install::xenos {

// The raw components of one element of one vertex (`vertex` its first byte, big endian as stored): FormatComponents
// of them in `out`, the rest left as (0, 0, 0, 1).
void DecodeRaw(const VertexFetch& fetch, const uint8_t* vertex, float out[4]);

// The element as a shader reads it: the raw components through a swizzle (3 bits each: 0 to 3 a component, 4 zero,
// 5 one).
void ApplySwizzle(const float raw[4], uint16_t swizzle, float out[4]);

}  // namespace detip::install::xenos
