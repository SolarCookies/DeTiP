#pragma once

// net, native: what the net module's files share: the PowerPC word shifts, the bits a value takes, and the staging of
// host words as the big endian words the bit stream copies (ml/ml_net.h).

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/net/net_types.h"
#include "ml/ml_net.h"

namespace detip::native::net {

// slw and srw: only the low six bits of the amount count, and 32 to 63 shift everything out.
inline uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) ? 0 : value << (amount & 0x1F);
}

inline uint32_t ShiftRightWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) ? 0 : value >> (amount & 0x1F);
}

// The bits a value takes, 32 less its leading zeros (cntlzw, subfic 32).
inline uint32_t BitsFor(uint32_t value) {
  return 32u - static_cast<uint32_t>(std::countl_zero(value));
}

// The mask of the low `bits` bits: all ones for 32 bits or more.
inline uint32_t MaskOfBits(uint32_t bits) {
  return bits >= 32 ? 0xFFFFFFFFu : (1u << bits) - 1u;
}

// Up to `kWords` host words staged as big endian bytes for the bit copy, with the three bytes of slack it reads and
// rewrites past the last one.
template <uint32_t kWords>
struct StagedWords {
  uint8_t bytes[kWords * 4 + 4] = {};

  void Store(uint32_t index, uint32_t word) {
    bytes[index * 4 + 0] = static_cast<uint8_t>(word >> 24);
    bytes[index * 4 + 1] = static_cast<uint8_t>(word >> 16);
    bytes[index * 4 + 2] = static_cast<uint8_t>(word >> 8);
    bytes[index * 4 + 3] = static_cast<uint8_t>(word);
  }

  uint32_t Load(uint32_t index) const {
    return (uint32_t{bytes[index * 4]} << 24) | (uint32_t{bytes[index * 4 + 1]} << 16) | (uint32_t{bytes[index * 4 + 2]} << 8) | uint32_t{bytes[index * 4 + 3]};
  }
};

// One staged word.
using StagedWord = StagedWords<1>;

// A host word read from or written to data that may not be aligned (callers pass fields of packed records).
inline uint32_t LoadDataWord(const void* data, uint32_t index = 0) {
  uint32_t word;
  std::memcpy(&word, static_cast<const uint8_t*>(data) + index * 4, sizeof(word));
  return word;
}

inline void StoreDataWord(void* data, uint32_t word, uint32_t index = 0) {
  std::memcpy(static_cast<uint8_t*>(data) + index * 4, &word, sizeof(word));
}

// The most words a binary entry is staged in (the largest binary entry of the retail tables is 64 bits).
inline constexpr uint32_t kBinaryWords = 8;

// A binary entry written: the top `bits` bits of data's words, in order, at bit of buffer.
inline void BinaryTo(const void* data, uint8_t* buffer, uint32_t bit, uint32_t bits) {
  StagedWords<kBinaryWords> staged;
  const uint32_t words = (bits + 31u) / 32u;
  for (uint32_t i = 0; i < words && i < kBinaryWords; ++i) {
    staged.Store(i, LoadDataWord(data, i));
  }
  ml::mlNetCompressBlob(staged.bytes, 0u, buffer, bit, bits);
}

// A binary entry read: `bits` bits at bit of buffer copied over the top of data's words, the rest of them kept.
inline void BinaryFrom(const uint8_t* buffer, uint32_t bit, void* data, uint32_t bits) {
  StagedWords<kBinaryWords> staged;
  const uint32_t words = (bits + 31u) / 32u;
  for (uint32_t i = 0; i < words && i < kBinaryWords; ++i) {
    staged.Store(i, LoadDataWord(data, i));
  }
  ml::mlNetCompressBlob(buffer, bit, staged.bytes, 0u, bits);
  for (uint32_t i = 0; i < words && i < kBinaryWords; ++i) {
    StoreDataWord(data, staged.Load(i), i);
  }
}

// The bits of a pack, and of its first entry.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t EntryBits(const netPackInst_s* pack, uint32_t index = 0) {
  return pack->firstEntry[index].sizeInBits;
}

}  // namespace detip::native::net
