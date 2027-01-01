// cache, native: the bitstream codec's frame cache: decoded frames kept between decodes so a frame is decoded once. Its
// size and layout here; its decoders (ComputeInterpBits, DecompressFrameLo, CacheFetch) are math/math_keys.cpp's.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/bitstream/bitstream.h"
#include "math/math_keys.h"

namespace detip::native::bitstream {

namespace {

constexpr uint32_t kGuard = 0x12345678;  // written after the bit counts

uint32_t Align4(uint32_t x) {
  return (x + 3) & 0xFFFFFFFCu;
}

// The bytes of one cache line: every float of a frame, rounded up to 0x80.
uint32_t LineSize(uint32_t floats) {
  return ((floats << 2) + 127) & 0xFFFFFF80u;
}

// The bytes of the per float interpolation bits, rounded down to words.
uint32_t InterpBitBytes(uint32_t floats) {
  return static_cast<uint32_t>(static_cast<int32_t>(floats + 31) >> 3) & 0xFFFFFFFCu;
}

}  // namespace

// bitstreamGetCacheSize(header): the bytes of a frame cache for header: (the line size + 33) four times over (the header
// and four lines), the interpolation bits, the line of each frame and the index output (one per key index), each part
// word aligned.
uint32_t bitstreamGetCacheSize(const BitstreamHeader* header) {
  const uint32_t floats = static_cast<uint32_t>(header->numChannels) * header->numComponents;
  const uint32_t keys = math::mathKeysCountIndices(header);
  const uint32_t lines = (LineSize(floats) + 33) << 2;
  return Align4(keys) + lines + InterpBitBytes(floats) + Align4(header->numFrames);
}
DETIP_NATIVE(sub_8292C3C8, bitstreamGetCacheSize);

// bitstreamInitCache(cache, header, interpMode): lays the cache out for header (four lines from kCacheHeaderBytes in,
// the line of each frame, the interpolation bits, the index output and a guard word), empties it (no frame cached,
// every frame on line 255) and decodes the four lines' constant parts (ComputeInterpBits).
void bitstreamInitCache(BitstreamCache* cache, const BitstreamHeader* header, uint32_t interpMode) {
  const uint32_t floats = static_cast<uint32_t>(header->numComponents) * header->numChannels;
  const uint32_t outputSize = floats << 2;
  const uint32_t frameBytes = Align4(header->numFrames);
  const uint32_t lineSize = LineSize(floats);
  const uint32_t keys = math::mathKeysCountIndices(header);
  uint8_t* const lines = reinterpret_cast<uint8_t*>(cache) + kCacheHeaderBytes;
  cache->cache = reinterpret_cast<float*>(lines);
  uint8_t* const location = lines + (lineSize << 2);
  cache->cacheLocation = location;
  const uint32_t interpBitBytes = InterpBitBytes(floats);
  uint8_t* const interpBits = location + frameBytes;
  cache->cachedInterpBits = reinterpret_cast<uint32_t*>(interpBits);
  uint8_t* const bitCount = interpBits + interpBitBytes;
  const uint32_t keyBytes = Align4(keys);
  cache->cachebitCount = bitCount;
  const uint32_t guard = kGuard;
  std::memcpy(bitCount + keyBytes, &guard, sizeof(guard));
  cache->outputbuffersize = outputSize;
  cache->interpmode = interpMode;
  cache->cacheLineSize = lineSize;
  cache->numComponentsPerChannel = header->numComponents;
  std::memset(cache->cachedInterpBits, 0, interpBitBytes);
  for (uint32_t k = 0; k < 4; ++k) {
    cache->cachedFrame[k] = -1;
    cache->cachedLineAge[k] = 0;
  }
  for (uint32_t frame = 0; frame < header->numFrames; ++frame) {
    cache->cacheLocation[frame] = 255;
  }
  math::ComputeInterpBits(header->numChannels, cache, keyBytes, interpBitBytes, header);
}
DETIP_NATIVE(sub_8292C448, bitstreamInitCache);

}  // namespace detip::native::bitstream
