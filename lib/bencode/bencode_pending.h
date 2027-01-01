#pragma once

// bencode, native: what the native BEncode builder calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when the debug library and the XDK's string helpers go native.

#include <cstdint>

namespace detip::native::debug {

// RaiseAssertPrivate(message, file, line) (sub_82A74E58): reports a failed assert. The BEncode library was built
// unoptimised, so its asserts run in retail too.
void RaiseAssertPrivate(const char* message, const char* file, int32_t line);

}  // namespace detip::native::debug

namespace detip::native::xdk {

// StringCbPrintfA(dest, size, format, ...) (sub_82712E18): strsafe's printf into size bytes, always terminated; an
// HRESULT.
int32_t StringCbPrintfA(char* dest, uint32_t size, const char* format, ...);

}  // namespace detip::native::xdk
