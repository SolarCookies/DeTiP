#pragma once

// Xenos byte order: a block's bytes copied and swapped by its format's endian field (1 swaps 16 bit halves, 2 swaps 32
// bit words, 3 swaps the 16 bit halves of 32 bit words; 0 copies). SSSE3 shuffles do 16 bytes at a time on x64.

#include <bit>
#include <cstdint>
#include <cstring>

#if defined(_M_X64) || defined(__x86_64__)
#include <tmmintrin.h>
#define DETIP_INSTALL_SWAP_SSSE3 1
#endif

namespace detip::install::xenos {

inline void CopySwapped(uint8_t* dst, const uint8_t* src, uint32_t bytes, uint32_t endian) {
  if (endian < 1 || endian > 3) {
    std::memmove(dst, src, bytes);
    return;
  }
  uint32_t i = 0;
#if DETIP_INSTALL_SWAP_SSSE3
  alignas(16) static constexpr uint8_t kShuffles[3][16] = {
      {1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14},
      {3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12},
      {2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13},
  };
  const __m128i shuffle = _mm_load_si128(reinterpret_cast<const __m128i*>(kShuffles[endian - 1]));
  for (; i + 16 <= bytes; i += 16) {
    const __m128i block = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i), _mm_shuffle_epi8(block, shuffle));
  }
#endif
  if (endian == 1) {
    for (; i + 2 <= bytes; i += 2) {
      uint16_t v;
      std::memcpy(&v, src + i, 2);
      v = uint16_t(v << 8 | v >> 8);
      std::memcpy(dst + i, &v, 2);
    }
  } else {
    for (; i + 4 <= bytes; i += 4) {
      uint32_t v;
      std::memcpy(&v, src + i, 4);
      v = endian == 2 ? std::byteswap(v) : std::rotl(v, 16);
      std::memcpy(dst + i, &v, 4);
    }
  }
  std::memmove(dst + i, src + i, bytes - i);
}

}  // namespace detip::install::xenos
