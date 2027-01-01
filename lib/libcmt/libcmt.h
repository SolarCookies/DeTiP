#pragma once

// libcmt, native: the guest's C runtime calls the game makes by name (the Xbox 360 libcmt), with the guest's argument
// types: sizes are 32 bit words, wide strings are char16_t, a va_list is the host's. Each one does what the
// original did, on the host's C runtime. operator_new is in lib/bsdiffwrapper/bspatch.cpp (the native allocator).
//
// The secure string calls keep their contract: a count of kTruncate (_TRUNCATE) copies what fits and cuts the rest; any
// other count that does not fit empties the destination and returns ERANGE, where the guest would have stopped in its
// invalid parameter handler.

#include <cstdarg>
#include <cstdint>

namespace detip::native::libcmt {

// _TRUNCATE as a 32 bit count.
inline constexpr uint32_t kTruncate = 0xFFFFFFFFu;

void* operator_new(uint32_t size);
void operator_delete(void* block);

int strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);
int wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

int sprintf_s(char* dst, uint32_t size, const char* format, ...);
int _snprintf_s(char* dst, uint32_t size, uint32_t count, const char* format, ...);
int _vsnprintf_s(char* dst, uint32_t size, uint32_t count, const char* format, std::va_list args);
int _vsnwprintf_s(char16_t* dst, uint32_t size, uint32_t count, const char16_t* format, std::va_list args);
int sscanf_s(const char* text, const char* format, ...);
int swscanf_s(const char16_t* text, const char16_t* format, ...);

char* strchr(char* text, int ch);
char* strstr(char* text, const char* find);
const char* strstr(const char* text, const char* find);
char16_t* wcschr(char16_t* text, char16_t ch);
const char16_t* wcsstr(const char16_t* text, const char16_t* find);
int wcscmp(const char16_t* a, const char16_t* b);
int wcsncmp(const char16_t* a, const char16_t* b, uint32_t count);
int wcscoll(const char16_t* a, const char16_t* b);
int wcsicoll(const char16_t* a, const char16_t* b);
int lstrlenW(const char16_t* text);
int atol(const char* text);
int wtol(const char16_t* text);

double exp(double value);
double log(double value);
int rand();

}  // namespace detip::native::libcmt
