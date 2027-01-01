#pragma once

// gl_string, native: numbers to and from text, and tests, clean ups and conversions on wide (UTF-16) strings. Guest
// strings are byte strings (char); wide ones are char16_t.
//
// glStringSupportCatInt (sub_82226D18) copies bytes from the guest stack below its caller's frame after its digits
// (stage 1 game/gl/gl_string/gl_string_support.cpp); natively it appends the digits it meant to.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::gl {

// gl_string.cpp
// The scratch text buffer other modules format into (0x83E9ECB0, 2048 bytes). The guest reads the global in place; the
// accessor is native only.
char* glStringGetStaticBuffer();

int32_t glStringCompareI(const char* str1, const char* str2);
int32_t glStringCompareIMaxLen(const char* str1, const char* str2, uint32_t maxLen);
int32_t glStringCompareWithExtendedWildcards(const char* str1, const char* str2);
int32_t glStringCompareMaxLengthWildCards(const char* str1, const char* str2, uint32_t str1Length, uint32_t str2Length, int32_t wildCard);
void glStringDupe(Ptr<char>* dstPtr, const char* src);
int32_t glStringIndexOfStringI(uint32_t argc, const char* const* argv, const char* string);
int32_t glStringIndexOfStringSorted(int32_t argc, const char* const* argv, const char* string);
int32_t glStringCompare(const char* str1, const char* str2);
const char* glStringSearchForLastString(const char* str1, const char* str2);
void glStringStripChars(char* str);

// gl_string_support.cpp
void glStringSupportCatInt(int32_t val, char* dest);

void glStringSupportIntToChar(char* dest, uint32_t maxBufferSize, uint32_t value);
uint32_t glStringSupportCharToHex(const char* string, int32_t maxBufferSize);

int32_t glStringUnicodeIsAllWhitespace(const char16_t* str);
void glStringUnicodeReplaceFunnyBracketsWithSpaces(char16_t* str, uint32_t length);

void glStringUnicodeConvertAnsi2Unicode(char16_t* dest, const char* src, uint32_t bufferSize);
void glStringUnicodeConvertUnicode2Ansi(char* dest, const char16_t* src, uint32_t bufferSize);
int32_t glStringUnicodePrintf(char16_t* dest, uint32_t count, const char16_t* format, ...);

}  // namespace detip::native::gl
