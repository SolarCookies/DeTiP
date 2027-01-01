#pragma once

// gl_string, native: what the native wide string functions call that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when the C runtime and the XAPI string functions go
// native.

#include <cstdarg>
#include <cstdint>

#include "lib/crt/crt.h"  // libcmt::iswspace

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null.
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::libcmt {

// _vsnwprintf_s(dest, sizeOfBuffer, count, format, args) (sub_82AE05C8): the guest CRT's wide printf into dest, at most
// count characters (_TRUNCATE is sizeOfBuffer - 1 here); the characters written, or -1 when the text was cut.
int32_t _vsnwprintf_s(char16_t* dest, uint32_t sizeOfBuffer, uint32_t count, const char16_t* format, va_list args);

}  // namespace detip::native::libcmt
