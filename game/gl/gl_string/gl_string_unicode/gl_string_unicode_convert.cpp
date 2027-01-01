// gl_string_unicode_convert, native: between narrow and wide strings, and wide string formatting.

#include <cstdarg>

#include "game/gl/gl_string/gl_string.h"
#include "game/gl/gl_string/gl_string_pending.h"
#include "core/native.h"

namespace detip::native::gl {

// glStringUnicodeConvertAnsi2Unicode(dest, src, bufferSize): src widened into dest, each byte sign extended, at most
// bufferSize characters. dest is terminated only when src is shorter than bufferSize.
void glStringUnicodeConvertAnsi2Unicode(char16_t* dest, const char* src, uint32_t bufferSize) {
  uint32_t length = 0;
  while (src[length] != 0) {
    ++length;
  }
  for (uint32_t index = 0; index < length && index < bufferSize; ++index) {
    dest[index] = static_cast<char16_t>(static_cast<int16_t>(static_cast<signed char>(src[index])));
  }
  if (length < bufferSize) {
    dest[length] = 0;
  }
}
DETIP_NATIVE(sub_82226EB8, glStringUnicodeConvertAnsi2Unicode);

// glStringUnicodeConvertUnicode2Ansi(dest, src, bufferSize): src narrowed into dest, each character to its low byte,
// at most bufferSize characters. dest is terminated only when src is shorter than bufferSize.
void glStringUnicodeConvertUnicode2Ansi(char* dest, const char16_t* src, uint32_t bufferSize) {
  const uint32_t length = static_cast<uint32_t>(xapi::lstrlenW(src));
  for (uint32_t index = 0; index < length && index < bufferSize; ++index) {
    dest[index] = static_cast<char>(static_cast<uint8_t>(src[index]));
  }
  if (length < bufferSize) {
    dest[length] = 0;
  }
}
DETIP_NATIVE(sub_82226F28, glStringUnicodeConvertUnicode2Ansi);

// glStringUnicodePrintf(dest, count, format, ...): swprintf into dest of count characters, truncating. Returns the
// characters written, or count - 1 when the text was cut (dest is then terminated at its last character). The guest
// builds its va_list over the caller's home area; here it is the host's own.
int32_t glStringUnicodePrintf(char16_t* dest, uint32_t count, const char16_t* format, ...) {
  va_list args;
  va_start(args, format);
  const int32_t written = libcmt::_vsnwprintf_s(dest, count, count - 1, format, args);
  va_end(args);
  if (written != -1) {
    return written;
  }
  dest[count - 1] = 0;
  return static_cast<int32_t>(count - 1);
}
DETIP_NATIVE(sub_82226F90, glStringUnicodePrintf);

}  // namespace detip::native::gl
