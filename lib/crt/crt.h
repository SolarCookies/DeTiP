#pragma once

// crt, native: the guest C runtime functions native code needs the guest's own answers from (the XDK's libcmt for
// PowerPC, decompiled in stage 1 sdk/libcmt/). The host runtime is no stand in for these: its qsort and bsearch may
// order or pick equal elements differently, and its tolower and character classes follow the host locale.

#include <cstdint>

namespace detip::native::crt {

// The comparison qsort and bsearch take: below 0, 0 or above 0 as a orders before, with or after b.
using CompareFunc = int32_t (*)(const void* a, const void* b);

// The class bits of a wide table entry (wctype_t masks), as iswctype tests them.
inline constexpr uint16_t kUpper = 0x1;
inline constexpr uint16_t kLower = 0x2;
inline constexpr uint16_t kDigit = 0x4;
inline constexpr uint16_t kSpace = 0x8;
inline constexpr uint16_t kPunct = 0x10;
inline constexpr uint16_t kControl = 0x20;
inline constexpr uint16_t kBlank = 0x40;
inline constexpr uint16_t kHex = 0x80;

void qsort(void* base, uint32_t count, uint32_t width, CompareFunc compare);
void* bsearch(const void* key, const void* base, uint32_t count, uint32_t width, CompareFunc compare);
int32_t tolower(int32_t c);
int32_t iswctype(char16_t c, uint16_t mask);
int32_t iswdigit(char16_t c);
int32_t iswspace(char16_t c);

}  // namespace detip::native::crt

// Stage 1 keeps the C runtime in namespace libcmt, and native modules written before this one call it by that name.
namespace detip::native::libcmt {

using crt::bsearch;
using crt::CompareFunc;
using crt::iswctype;
using crt::iswdigit;
using crt::iswspace;
using crt::qsort;
using crt::tolower;

}  // namespace detip::native::libcmt
