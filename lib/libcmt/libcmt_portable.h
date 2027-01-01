#pragma once

// The parts of the guest's C runtime (libcmt.h) that Windows' runtime gives as the guest's did and other systems' do not:
// printf with Microsoft's rules for text, in which "%s" is text of the format's own kind, "%S" of the other, "%hs" always
// narrow and "%ls" always wide, and the wide string calls on 16 bit characters, where other systems' wchar_t has 32.
//
// libcmt.cpp uses them everywhere but on Windows, whose own functions tests/libcmt_portable_check.cpp holds them against.
// Text of the other kind is converted a character at a time: a wide character that does not fit a byte becomes '?'.

#include <cstdarg>
#include <cstddef>
#include <cstdint>

namespace detip::native::libcmt::portable {

// The text formatted into dst: at most size - 1 characters and the terminator. The length of the whole text, which is size
// or more when it was cut; -1 for a format it does not know.
int Format(char* dst, size_t size, const char* format, std::va_list args);
int Format(char16_t* dst, size_t size, const char16_t* format, std::va_list args);

// _vsnprintf_s and _vsnwprintf_s: at most count characters, -1 when the text was cut.
int FormatSecure(char* dst, size_t size, size_t count, const char* format, std::va_list args);
int FormatSecure(char16_t* dst, size_t size, size_t count, const char16_t* format, std::va_list args);

// swscanf for formats and text of plain ASCII, reading numbers only.
int Scan(const char16_t* text, const char16_t* format, std::va_list args);

size_t Length(const char16_t* text);
const char16_t* Find(const char16_t* text, char16_t ch);
const char16_t* FindText(const char16_t* text, const char16_t* find);
// In the order of the characters' numbers, as the C locale compares; CompareNoCase takes A to Z as a to z.
int Compare(const char16_t* a, const char16_t* b);
int Compare(const char16_t* a, const char16_t* b, size_t count);
int CompareNoCase(const char16_t* a, const char16_t* b);
long ToLong(const char16_t* text);

}  // namespace detip::native::libcmt::portable
