// gl_txt_it, native: iterating over the lines of a text file held in memory.

#include "core/native.h"
#include "game/gl/gl.h"

namespace detip::native::gl {

namespace {

constexpr char kComment = '#';

// strncpy_s(dest, 256, src, count) as the guest CRT copies: at most count characters, then terminated.
void CopyLine(char* dest, const char* src, uint32_t count) {
  uint32_t length = 0;
  while (length < count && length + 1 < 256 && src[length] != 0) {
    dest[length] = src[length];
    ++length;
  }
  dest[length] = 0;
}

}  // namespace

// glTxtItNext(it): the next line of the file in it->lineBuffer, without its line feed, or null at the end of the file.
// Lines that start with '#', are empty or hold only white space and control characters are skipped.
char* glTxtItNext(glTxtIt_s* it) {
  char* const lineBuffer = it->lineBuffer;
  for (;;) {
    const char* const start = it->ptr;
    const char* const file = it->txtFile;
    const int32_t fileSize = static_cast<int32_t>(it->fileSize);
    if (static_cast<int32_t>(start - file) >= fileSize) {
      return nullptr;
    }
    if (*start != 0) {
      for (;;) {
        const char* const position = it->ptr;
        if (*position == '\n') {
          break;
        }
        if (static_cast<int32_t>(position - file) >= fileSize) {
          return nullptr;
        }
        it->ptr = position + 1;
        if (position[1] == 0) {
          break;
        }
      }
    }
    const uint32_t length = static_cast<uint32_t>(it->ptr - start);
    CopyLine(lineBuffer, start, length);
    it->lineBuffer[length] = 0;
    if (*it->ptr == '\n' && static_cast<int32_t>(length) > 0) {
      it->lineBuffer[length - 1] = 0;
    }
    const char* const next = it->ptr + 1;
    const char first = it->lineBuffer[0];
    it->ptr = next;
    if (first == kComment) {
      continue;
    }
    const char* scan = start;
    if (start < next) {
      while (static_cast<signed char>(*scan) <= ' ') {
        ++scan;
        if (scan >= static_cast<const char*>(it->ptr)) {
          break;
        }
      }
    }
    if (scan != next && start != nullptr) {
      return lineBuffer;
    }
  }
}
DETIP_NATIVE(sub_82227A00, glTxtItNext);

}  // namespace detip::native::gl
