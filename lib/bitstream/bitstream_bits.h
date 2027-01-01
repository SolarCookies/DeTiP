#pragma once

// bitstream, native: reading the codec's byte streams as the guest does: big endian words and half words, bit fields
// from the low bits of a word up, the shifts with the guest's slw and srw edge (a count of 32 to 63 gives 0), and the
// saturating adds of the VMX decoders.

#include <cstdint>

namespace detip::native::bitstream {

inline uint32_t LoadBig32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

inline int16_t LoadBig16(const uint8_t* p) {
  return static_cast<int16_t>(static_cast<uint16_t>((p[0] << 8) | p[1]));
}

// slw and srw.
inline uint32_t ShiftLeftWord(uint32_t value, uint32_t count) {
  return (count & 0x20) != 0 ? 0u : value << (count & 0x1F);
}

inline uint32_t ShiftRightWord(uint32_t value, uint32_t count) {
  return (count & 0x20) != 0 ? 0u : value >> (count & 0x1F);
}

// A stream address as the guest splits it: the word it is in and the bit offset of its byte in that word.
inline const uint8_t* WordOf(const uint8_t* address) {
  return address - (reinterpret_cast<uintptr_t>(address) & 3);
}

inline uint32_t BitOffsetOf(const uint8_t* address) {
  return static_cast<uint32_t>((reinterpret_cast<uintptr_t>(address) & 3) << 3);
}

// The bit field at bit offset (0 to 31) of the word at word: the word shifted down, the next word's bits above it.
inline uint32_t ReadField(const uint8_t* word, uint32_t offset, uint32_t mask) {
  const uint32_t high = ShiftLeftWord(LoadBig32(word + 4) << 1, 31 - offset);
  const uint32_t low = ShiftRightWord(LoadBig32(word), offset);
  return (high | low) & mask;
}

// 32 bits of the 16 byte window at word (its four big endian words, the first lowest) from bit position (0 to 127),
// zeros past the window: lane 0 of the VMX decoders' window shifted right by vsro and vsr.
inline uint32_t WindowBits(const uint8_t* word, uint32_t position) {
  const uint32_t index = position >> 5;
  const uint32_t shift = position & 31;
  const uint64_t low = LoadBig32(word + index * 4);
  const uint64_t high = index < 3 ? LoadBig32(word + index * 4 + 4) : 0u;
  return static_cast<uint32_t>(((high << 32) | low) >> shift);
}

// The mask the VMX decoders build for a bit count: 1 shifted left by it in 128 bits (vslo and vsl), less 1 in its low
// word, which is all ones from 32 bits up.
inline uint32_t CountMask(uint32_t count) {
  const uint32_t bits = count & 127;
  return bits < 32 ? (1u << bits) - 1 : 0xFFFFFFFFu;
}

// vaddsbs, vaddubs and vaddsws on one lane.
inline uint8_t AddSaturateSignedByte(uint8_t a, uint8_t b) {
  const int32_t sum = static_cast<int8_t>(a) + static_cast<int8_t>(b);
  return static_cast<uint8_t>(static_cast<int8_t>(sum > 127 ? 127 : (sum < -128 ? -128 : sum)));
}

inline uint8_t AddSaturateUnsignedByte(uint8_t a, uint8_t b) {
  const uint32_t sum = static_cast<uint32_t>(a) + b;
  return static_cast<uint8_t>(sum > 255 ? 255 : sum);
}

inline int32_t AddSaturateWord(int32_t a, int32_t b) {
  const int64_t sum = static_cast<int64_t>(a) + b;
  return static_cast<int32_t>(sum > INT32_MAX ? INT32_MAX : (sum < INT32_MIN ? INT32_MIN : sum));
}

}  // namespace detip::native::bitstream
