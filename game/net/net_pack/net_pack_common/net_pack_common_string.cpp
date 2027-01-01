// net_pack_common_string, native: strings for the network. A string goes as its length (in the bits its maximum length
// takes), then, when it is not empty, its smallest character and its range of characters (8 bits each, 16 for
// unicode), then each character less the smallest in the bits the range takes.

#include <algorithm>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/net/net_support.h"
#include "ml/ml_net.h"

namespace detip::native::net {

namespace {

constexpr uint32_t kAsciiBits = 8;
constexpr uint32_t kAsciiLimit = 0xFF;
constexpr uint32_t kUnicodeBits = 16;
constexpr uint32_t kUnicodeLimit = 0xFFFF;

// What the stats functions find in a string.
struct CharStats {
  uint32_t actualLength;
  uint32_t min;
  uint32_t max;
  uint32_t range;
  uint32_t sizeInBits;
  uint32_t bitMask;
};

// The length, the smallest character and the range written. Returns the length, 0 when nothing more follows.
uint32_t HeaderTo(uint32_t maxLength, uint8_t* buffer, uint32_t* extraOffset, const CharStats& stats, uint32_t charBits, uint32_t charLimit) {
  const uint32_t lengthBits = BitsFor(maxLength);
  const uint32_t offset = *extraOffset;
  const uint32_t length = std::min(stats.actualLength, maxLength);
  StagedWord staged;
  staged.Store(0, ShiftLeftWord(length, 32u - lengthBits));
  ml::mlNetCompressBlob(staged.bytes, 0u, buffer, offset, lengthBits);
  const uint32_t minAt = *extraOffset + lengthBits;
  *extraOffset = minAt;
  if (stats.actualLength == 0) {
    return 0;
  }
  ml::mlNetCompressIntTo(buffer, stats.min, 0u, charLimit, minAt, charLimit, charBits);
  const uint32_t rangeAt = *extraOffset + charBits;
  *extraOffset = rangeAt;
  ml::mlNetCompressIntTo(buffer, stats.range, 0u, charLimit, rangeAt, charLimit, charBits);
  *extraOffset += charBits;
  return stats.actualLength;
}

// One character written, clamped into min..max (unsigned) and sent less min.
void CharTo(uint32_t c, uint32_t min, uint32_t max, uint32_t bits, uint8_t* buffer, uint32_t* extraOffset) {
  const uint32_t offset = *extraOffset;
  if (c < min) {
    c = min;
  } else if (c > max) {
    c = max;
  }
  StagedWord staged;
  staged.Store(0, ShiftLeftWord(c - min, 32u - bits));
  ml::mlNetCompressBlob(staged.bytes, 0u, buffer, offset, bits);
  *extraOffset += bits;
}

// The length, the smallest character and the range read. Returns the length; an empty string reads nothing more.
uint32_t HeaderFrom(uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset, uint32_t* min, uint32_t* range, uint32_t charBits, uint32_t charLimit) {
  const uint32_t lengthBits = BitsFor(maxLength);
  uint32_t length = 0;
  ml::mlNetDecompressInt(buffer, &length, 0u, maxLength, *extraOffset, MaskOfBits(lengthBits), lengthBits);
  const uint32_t minAt = *extraOffset + lengthBits;
  *extraOffset = minAt;
  if (length == 0) {
    return 0;
  }
  ml::mlNetDecompressInt(buffer, min, 0u, charLimit, minAt, charLimit, charBits);
  const uint32_t rangeAt = *extraOffset + charBits;
  *extraOffset = rangeAt;
  ml::mlNetDecompressInt(buffer, range, 0u, charLimit, rangeAt, charLimit, charBits);
  *extraOffset += charBits;
  return length;
}

// The characters read: the first length of maxLength from the stream, the rest 0. A character read is kept for the
// next one's minimum, as the original reads each into the slot that held the smallest.
template <typename Store>
void CharsFrom(uint32_t length, uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset, uint32_t min, uint32_t range, Store store) {
  const uint32_t bits = BitsFor(range);
  const uint32_t mask = MaskOfBits(bits);
  if (maxLength == 0) {
    return;
  }
  uint32_t c = min;
  for (uint32_t i = 0; i < maxLength; ++i) {
    if (i < length) {
      ml::mlNetDecompressInt(buffer, &c, min, range, *extraOffset, mask, bits);
      *extraOffset += bits;
      store(i, c);
    } else {
      store(i, 0u);
    }
  }
}

}  // namespace

// netPackCommonStringTo(string, maxLength, buffer, extraOffset): string written at *extraOffset, which moves past it.
// The length sent is the one the stats found (0 without a terminator within maxLength), cut to maxLength.
void netPackCommonStringTo(const char* string, uint32_t maxLength, uint8_t* buffer, uint32_t* extraOffset) {
  CharStats stats;
  meNetPackCommonStringToCharStats(string, maxLength, &stats.actualLength, &stats.min, &stats.max, &stats.range, &stats.sizeInBits, &stats.bitMask);
  const uint32_t length = HeaderTo(maxLength, buffer, extraOffset, stats, kAsciiBits, kAsciiLimit);
  if (length == 0) {
    return;
  }
  const uint32_t min = stats.min;
  const uint32_t max = min + stats.range;
  for (uint32_t i = 0; i < length; ++i) {
    const uint32_t c = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(string[i])));
    CharTo(c, min, max, stats.sizeInBits, buffer, extraOffset);
  }
}
DETIP_NATIVE(sub_8224DE30, netPackCommonStringTo);

// netPackCommonStringFrom(string, maxLength, buffer, extraOffset): a string read from *extraOffset, which moves past
// it, into maxLength bytes: its characters, then zeros to maxLength (just a terminator when it is empty).
void netPackCommonStringFrom(char* string, uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset) {
  uint32_t min = 0;
  uint32_t range = 0;
  const uint32_t length = HeaderFrom(maxLength, buffer, extraOffset, &min, &range, kAsciiBits, kAsciiLimit);
  if (length == 0) {
    string[0] = 0;
    return;
  }
  CharsFrom(length, maxLength, buffer, extraOffset, min, range, [string](uint32_t i, uint32_t c) { string[i] = static_cast<char>(c); });
}
DETIP_NATIVE(sub_8224DF98, netPackCommonStringFrom);

// netPackCommonStringUnicodeTo(string, maxLength, buffer, extraOffset): a unicode string written, as
// netPackCommonStringTo with 16 bit characters.
void netPackCommonStringUnicodeTo(const char16_t* string, uint32_t maxLength, uint8_t* buffer, uint32_t* extraOffset) {
  CharStats stats;
  meNetPackCommonStringUnicodeToCharStats(string, maxLength, &stats.actualLength, &stats.min, &stats.max, &stats.range, &stats.sizeInBits, &stats.bitMask);
  const uint32_t length = HeaderTo(maxLength, buffer, extraOffset, stats, kUnicodeBits, kUnicodeLimit);
  if (length == 0) {
    return;
  }
  const uint32_t min = stats.min;
  const uint32_t max = min + stats.range;
  for (uint32_t i = 0; i < length; ++i) {
    CharTo(string[i], min, max, stats.sizeInBits, buffer, extraOffset);
  }
}
DETIP_NATIVE(sub_8224E110, netPackCommonStringUnicodeTo);

// netPackCommonStringUnicodeFrom(string, maxLength, buffer, extraOffset): a unicode string read, as
// netPackCommonStringFrom with 16 bit characters.
void netPackCommonStringUnicodeFrom(char16_t* string, uint32_t maxLength, const uint8_t* buffer, uint32_t* extraOffset) {
  uint32_t min = 0;
  uint32_t range = 0;
  const uint32_t length = HeaderFrom(maxLength, buffer, extraOffset, &min, &range, kUnicodeBits, kUnicodeLimit);
  if (length == 0) {
    string[0] = 0;
    return;
  }
  CharsFrom(length, maxLength, buffer, extraOffset, min, range, [string](uint32_t i, uint32_t c) { string[i] = static_cast<char16_t>(c); });
}
DETIP_NATIVE(sub_8224E278, netPackCommonStringUnicodeFrom);

// netPackCommonStringUnicodeGetSize(string, maxLength): the bits netPackCommonStringUnicodeTo takes for string: the
// length, and for a string that is not empty 32 for the smallest character and the range, and the characters.
uint32_t netPackCommonStringUnicodeGetSize(const char16_t* string, uint32_t maxLength) {
  CharStats stats;
  meNetPackCommonStringUnicodeToCharStats(string, maxLength, &stats.actualLength, &stats.min, &stats.max, &stats.range, &stats.sizeInBits, &stats.bitMask);
  uint32_t size = BitsFor(maxLength);
  if (stats.actualLength != 0) {
    size = stats.actualLength * stats.sizeInBits + size + 32u;
  }
  return size;
}
DETIP_NATIVE(sub_8224E3F8, netPackCommonStringUnicodeGetSize);

namespace {

// The stats of a string of characters widened as `widen` does.
template <typename Char, typename Widen>
void Stats(const Char* string, uint32_t length, uint32_t* actualLength, uint32_t* min, uint32_t* max, uint32_t* range, uint32_t* sizeInBits, uint32_t* bitMask, Widen widen) {
  *max = 0u;
  *actualLength = 0u;
  *min = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < length; ++i) {
    const uint32_t c = widen(string[i]);
    if (c == 0) {
      *actualLength = i;
      break;
    }
    *min = std::min(*min, c);
    *max = std::max(*max, c);
  }
  const uint32_t span = *max - *min + 1u;
  *range = span;
  const uint32_t bits = BitsFor(span);
  *sizeInBits = bits;
  *bitMask = MaskOfBits(bits);
}

}  // namespace

// meNetPackCommonStringToCharStats(string, length, actualLength, min, max, range, sizeInBits, bitMask): the string's
// length up to its terminator (left 0 when there is none within length), its smallest and largest characters (signed
// characters compared unsigned), the range between them (one more than their difference), its bits and their mask.
void meNetPackCommonStringToCharStats(const char* string, uint32_t length, uint32_t* actualLength, uint32_t* min, uint32_t* max, uint32_t* range, uint32_t* sizeInBits, uint32_t* bitMask) {
  Stats(string, length, actualLength, min, max, range, sizeInBits, bitMask, [](char c) { return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(c))); });
}
DETIP_NATIVE(sub_8224E460, meNetPackCommonStringToCharStats);

// meNetPackCommonStringUnicodeToCharStats(string, length, actualLength, min, max, range, sizeInBits, bitMask): the
// stats of a unicode string, as meNetPackCommonStringToCharStats.
void meNetPackCommonStringUnicodeToCharStats(const char16_t* string, uint32_t length, uint32_t* actualLength, uint32_t* min, uint32_t* max, uint32_t* range, uint32_t* sizeInBits, uint32_t* bitMask) {
  Stats(string, length, actualLength, min, max, range, sizeInBits, bitMask, [](char16_t c) { return static_cast<uint32_t>(c); });
}
DETIP_NATIVE(sub_8224E520, meNetPackCommonStringUnicodeToCharStats);

}  // namespace detip::native::net
