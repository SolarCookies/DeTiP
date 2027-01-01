// gl_string_support, native: numbers to and from text.

#include "game/gl/gl_string/gl_string.h"

#include "core/native.h"

namespace detip::native::gl {

// glStringSupportCatInt(val, dest): writes val in decimal at dest, keeping dest terminated after every character. Retail
// takes the value first and dest second, and no size.
//
// The original writes the digits lowest first, then means to append them reversed from a stack buffer the optimiser
// removed, so on the guest it copies one byte per digit from below its caller's stack (the last always a 0 it stored
// there). No host frame stands for those bytes: natively the digits are kept in the buffer they were meant for and
// appended from it, so the result is val in decimal, as the callers' native versions already assume. Like the guest,
// INT_MIN stays negative after the sign is taken off, its digits coming from negative remainders.
void glStringSupportCatInt(int32_t val, char* dest) {
  char reversed[16];
  if (val < 0) {
    *dest++ = '-';
    *dest = 0;
    val = static_cast<int32_t>(0u - static_cast<uint32_t>(val));
  }
  if (val == 0) {
    return;
  }
  int digits = 0;
  do {
    const int32_t quotient = val / 10;
    reversed[digits] = static_cast<char>(val - quotient * 10 + '0');
    ++digits;
    val = quotient;
  } while (val != 0);
  for (; digits > 0; --digits) {
    *dest++ = reversed[digits - 1];
    *dest = 0;
  }
}
DETIP_NATIVE(sub_82226D18, glStringSupportCatInt);

// glStringSupportIntToChar(dest, maxBufferSize, value): appends value as eight lower case hex digits to the string at
// dest. Retail always writes base 16 and all eight digits; maxBufferSize is not read. (Proposed: the beta's
// glStringSupportIntToChar sits at this place in the file.)
void glStringSupportIntToChar(char* dest, [[maybe_unused]] uint32_t maxBufferSize, uint32_t value) {
  char* out = dest;
  while (*out != 0) {
    ++out;
  }
  for (int shift = 28; shift >= 0; shift -= 4) {
    const uint32_t nibble = (value >> shift) & 0xF;
    *out++ = static_cast<char>(nibble < 10 ? nibble + '0' : nibble + 'a' - 10);
  }
  *out = 0;
}
DETIP_NATIVE(sub_82226DC8, glStringSupportIntToChar);

// glStringSupportCharToHex(string, maxBufferSize): the hex number at the start of string, read for at most
// maxBufferSize characters; it stops at the end of the string or the first character that is not a hex digit.
uint32_t glStringSupportCharToHex(const char* string, int32_t maxBufferSize) {
  uint32_t value = 0;
  for (int32_t index = 0; index < maxBufferSize; ++index) {
    const int c = static_cast<signed char>(string[index]);
    int digit;
    if (c == 0) {
      return value;
    }
    if (c >= '0' && c <= '9') {
      digit = c - '0';
    } else if (c >= 'A' && c <= 'F') {
      digit = c - 'A' + 10;
    } else if (c >= 'a' && c <= 'f') {
      digit = c - 'a' + 10;
    } else {
      return value;
    }
    value = (value << 4) | static_cast<uint32_t>(digit);
  }
  return value;
}
DETIP_NATIVE(sub_82226E38, glStringSupportCharToHex);

}  // namespace detip::native::gl
