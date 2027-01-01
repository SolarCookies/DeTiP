// gl_string_unicode, native: tests and clean ups on wide (UTF-16) strings.

#include "game/gl/gl_string/gl_string.h"

#include "game/gl/gl_string/gl_string_pending.h"
#include "core/native.h"

namespace detip::native::gl {

// glStringUnicodeIsAllWhitespace(str): 1 when every character of str is white space (an empty string counts), else 0.
int32_t glStringUnicodeIsAllWhitespace(const char16_t* str) {
  const int32_t length = xapi::lstrlenW(str);
  for (int32_t index = 0; index < length; ++index) {
    if (libcmt::iswspace(str[index]) == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82227010, glStringUnicodeIsAllWhitespace);

// glStringUnicodeReplaceFunnyBracketsWithSpaces(str, length): every '<', '>', '[', ']', '{' and '}' among the first
// length characters of str becomes a space.
void glStringUnicodeReplaceFunnyBracketsWithSpaces(char16_t* str, uint32_t length) {
  for (uint32_t index = 0; str[index] != 0; ++index) {
    if (index >= length) {
      return;
    }
    switch (str[index]) {
      case u'<':
      case u'>':
      case u'[':
      case u']':
      case u'{':
      case u'}':
        str[index] = u' ';
        break;
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_82227070, glStringUnicodeReplaceFunnyBracketsWithSpaces);

}  // namespace detip::native::gl
