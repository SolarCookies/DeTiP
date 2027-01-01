// gl_string, native: comparing, searching and copying C strings, with case folding and wildcards.

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"

namespace detip::native::gl {

namespace {

constexpr uint32_t kStaticBufferBytes = 2048;  // glStringGetStaticBuffer's
constexpr const char* kStripChars = "_";   // what glStringStripChars removes (0x82113610; the beta passed it in)
constexpr int kWildcardStar = '*';
constexpr int32_t kStringTableSize = 2258;  // the table glStringIndexOfStringI searches (the beta passed it as argc)

uint8_t Byte(const char* string, size_t index) {
  return static_cast<uint8_t>(string[index]);
}

// glStringCompareI's folding: a printable character loses bit 5 (lower case to upper), a control character or space
// stays as it is.
uint8_t FoldPrintable(uint8_t c) {
  return c > 32 ? static_cast<uint8_t>(c & 0xDF) : c;
}

// strncpy_s(dest, destSize, src, count) as the guest CRT copies: at most count characters, then terminated.
void CopyMax(char* dest, size_t destSize, const char* src, size_t count) {
  size_t length = 0;
  while (length < count && length + 1 < destSize && src[length] != 0) {
    dest[length] = src[length];
    ++length;
  }
  dest[length] = 0;
}

}  // namespace

// glStringCompareI(str1, str2): strcmp ignoring case: the difference of the first folded bytes that differ, else 0.
int32_t glStringCompareI(const char* str1, const char* str2) {
  for (;; ++str1, ++str2) {
    const uint8_t a = FoldPrintable(static_cast<uint8_t>(*str1));
    const uint8_t b = FoldPrintable(static_cast<uint8_t>(*str2));
    if (a != b) {
      return a - b;
    }
    if (a == 0) {
      return 0;
    }
  }
}
DETIP_NATIVE(sub_822271E0, glStringCompareI);

// glStringCompareIMaxLen(str1, str2, maxLen): glStringCompareI over at most maxLen bytes. Every byte loses bit 5 here,
// control characters too.
int32_t glStringCompareIMaxLen(const char* str1, const char* str2, uint32_t maxLen) {
  if (maxLen == 0) {
    return 0;
  }
  for (;; ++str1, ++str2) {
    const uint8_t a = static_cast<uint8_t>(*str1) & 0xDF;
    const uint8_t b = static_cast<uint8_t>(*str2) & 0xDF;
    if (a != b) {
      return a - b;
    }
    if (a == 0 || --maxLen == 0) {
      return 0;
    }
  }
}
DETIP_NATIVE(sub_82227250, glStringCompareIMaxLen);

// glStringCompareWithExtendedWildcards(str1, str2): 0 when str1 matches the pattern str2, in which each '*' stands for
// any run of characters. The literal runs are matched case sensitively; returns -1 (or a strcmp difference) otherwise.
int32_t glStringCompareWithExtendedWildcards(const char* str1, const char* str2) {
  const char* const text = str1;
  const char* const pattern = str2;
  const char* const star = std::strchr(pattern, kWildcardStar);
  if (star == nullptr) {
    return glStringCompare(pattern, text);
  }
  const size_t prefix = static_cast<size_t>(star - pattern);
  if (std::strncmp(pattern, text, prefix) != 0) {
    return -1;
  }
  const char* const rest = star + 1;
  const char* const tail = text + prefix;
  const char* const next = std::strchr(rest, kWildcardStar);
  if (next != nullptr) {
    // The literal run between this '*' and the next, found anywhere in what is left of the text.
    char run[256];
    CopyMax(run, sizeof(run), rest, static_cast<size_t>(next - rest));
    const char* const found = std::strstr(tail, run);
    if (found == nullptr) {
      return -1;
    }
    return glStringCompareWithExtendedWildcards(found, rest);
  }
  if (std::strlen(rest) == 0) {
    return 0;
  }
  const char* const found = std::strstr(tail, rest);
  if (found == nullptr) {
    return -1;
  }
  return glStringCompare(found, rest);
}
DETIP_NATIVE(sub_822272B0, glStringCompareWithExtendedWildcards);

// glStringCompareMaxLengthWildCards(str1, str2, str1Length, str2Length, wildCard): 0 when the first str1Length bytes of
// str1 match the first str2Length bytes of the pattern str2, in which wildCard stands for any run. Case is ignored.
// Each side of a wildcard is matched by recursion and the results added, so any nonzero result is a mismatch. As on the
// guest, the wildcard's offset is taken from strchr's result even when there is none (then it is never used).
int32_t glStringCompareMaxLengthWildCards(const char* str1, const char* str2, uint32_t str1Length, uint32_t str2Length, int32_t wildCard) {
  const char* const text = str1;
  const char* const pattern = str2;
  const char* const wild = std::strchr(pattern, static_cast<char>(wildCard));
  const uint32_t prefix = wild != nullptr ? static_cast<uint32_t>(wild - pattern) : 0;
  if (str2Length <= 1 || str1Length <= 1) {
    const uint8_t wildChar = static_cast<uint8_t>(wildCard);
    // A short side matches anything when the pattern starts with the wildcard (glStringCompareIMaxLen of one byte).
    if ((Byte(pattern, 0) & 0xDF) == (wildChar & 0xDF)) {
      return 0;
    }
  }
  if (wild == nullptr || prefix >= str2Length) {
    if (str1Length != str2Length) {
      return -1;
    }
    return glStringCompareIMaxLen(text, pattern, str1Length);
  }
  if (prefix < str2Length - 1) {
    // Text after the wildcard: matched against the last place it occurs, the part before it against the head.
    const char* const after = wild + 1;
    const char* const found = glStringSearchForLastString(text, after);
    if (found == nullptr) {
      return -1;
    }
    const uint32_t offset = static_cast<uint32_t>(found - text);
    const int32_t head = glStringCompareMaxLengthWildCards(text, pattern, offset, prefix + 1, wildCard);
    const uint32_t afterLength = static_cast<uint32_t>(std::strlen(after));
    return glStringCompareMaxLengthWildCards(found, after, str1Length - offset, afterLength, wildCard) + head;
  }
  // The wildcard ends the pattern: the head is matched as it is, the rest of the text against the wildcard alone.
  const int32_t head = glStringCompareMaxLengthWildCards(text, pattern, prefix, prefix, wildCard);
  const char* const tail = text + prefix;
  return glStringCompareMaxLengthWildCards(tail, wild, static_cast<uint32_t>(std::strlen(tail)), 1u, wildCard) + head;
}
DETIP_NATIVE(sub_822273C0, glStringCompareMaxLengthWildCards);

// glStringDupe(dstPtr, src): *dstPtr becomes a copy of src in a new glMemAlloc block (one byte more than it needs, as on
// the guest).
void glStringDupe(Ptr<char>* dstPtr, const char* src) {
  const uint32_t size = static_cast<uint32_t>(std::strlen(src)) + 1;
  char* const copy = static_cast<char*>(glMemAlloc(size + 1));
  *dstPtr = copy;
  CopyMax(copy, size, src, size - 1);
}
DETIP_NATIVE(sub_82227598, glStringDupe);

// glStringIndexOfStringI(argc, argv, string): the index of string in the 2258 entry table argv, ignoring case, or -1.
// argc is not read: retail folded the table's size in.
int32_t glStringIndexOfStringI([[maybe_unused]] uint32_t argc, const char* const* argv, const char* string) {
  for (int32_t index = 0; index < kStringTableSize; ++index) {
    if (glStringCompareI(argv[index], string) == 0) {
      return index;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_822275F8, glStringIndexOfStringI);

// glStringIndexOfStringSorted(argc, argv, string): the index of string in the sorted table argv of argc entries, by
// binary search, or -1 (also for an empty string).
int32_t glStringIndexOfStringSorted(int32_t argc, const char* const* argv, const char* string) {
  if (string[0] == 0) {
    return -1;
  }
  int32_t low = 0;
  int32_t high = argc - 1;
  while (low <= high) {
    const int32_t middle = (low + high) >> 1;
    const int32_t order = glStringCompare(argv[middle], string);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return middle;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_82227658, glStringIndexOfStringSorted);

// glStringCompare(str1, str2): strcmp, the difference of the first unsigned bytes that differ.
int32_t glStringCompare(const char* str1, const char* str2) {
  for (;; ++str1, ++str2) {
    const uint8_t a = static_cast<uint8_t>(*str1);
    const uint8_t b = static_cast<uint8_t>(*str2);
    if (a != b) {
      return a - b;
    }
    if (a == 0) {
      return 0;
    }
  }
}
DETIP_NATIVE(sub_822276D0, glStringCompare);

// glStringSearchForLastString(str1, str2): the last place str2 occurs in str1, ignoring case, or null.
const char* glStringSearchForLastString(const char* str1, const char* str2) {
  const uint32_t searchLength = static_cast<uint32_t>(std::strlen(str2));
  for (int32_t position = static_cast<int32_t>(static_cast<uint32_t>(std::strlen(str1)) - searchLength); position >= 0; --position) {
    const char* const candidate = str1 + position;
    if (glStringCompareIMaxLen(candidate, str2, searchLength) == 0) {
      return candidate;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82227730, glStringSearchForLastString);

// glStringStripChars(str): removes every '_' from str in place.
void glStringStripChars(char* str) {
  const int32_t count = static_cast<int32_t>(std::strlen(kStripChars));
  for (int32_t index = 0; index < count; ++index) {
    const char strip = kStripChars[index];
    int write = 0;
    int skipped = 0;
    while (str[write + skipped] != 0) {
      const char c = str[write + skipped];
      if (c == strip) {
        ++skipped;
      } else {
        str[write] = c;
        ++write;
      }
    }
    str[write] = 0;
  }
}
DETIP_NATIVE(sub_822277D8, glStringStripChars);

char* glStringGetStaticBuffer() {
  static char buffer[kStaticBufferBytes] = {};
  return buffer;
}

}  // namespace detip::native::gl
