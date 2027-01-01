// libcmt, native: the guest's C runtime calls (libcmt.h), on the host's. On Windows the wide calls go through its C
// runtime's wchar_t forms, which are 16 bit there as the guest's were; elsewhere they and the formatting are our own
// (libcmt_portable.h).

#include "lib/libcmt/libcmt.h"

#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <limits>

#include "core/native_alloc.h"
#include "lib/libcmt/libcmt_portable.h"

#if defined(_WIN32)
static_assert(sizeof(wchar_t) == sizeof(char16_t), "the wide C runtime calls need a 16 bit wchar_t");
#endif

namespace detip::native::libcmt {

namespace {

// strncpy_s's answer for a copy cut short (STRUNCATE).
constexpr int kTruncated = 80;

// The characters of text before its terminator, looking at no more than limit of them.
template <typename Char>
size_t Length(const Char* text, size_t limit) {
  size_t length = 0;
  while (length < limit && text[length] != 0) {
    ++length;
  }
  return length;
}

// strncpy_s and wcsncpy_s: at most count characters of src (all of them for kTruncate) into dst, terminated. What does
// not fit: cut for kTruncate (STRUNCATE), otherwise dst emptied and ERANGE.
template <typename Char>
int CopySecure(Char* dst, uint32_t size, const Char* src, uint32_t count) {
  if (dst == nullptr || size == 0) {
    return EINVAL;
  }
  if (src == nullptr) {
    dst[0] = 0;
    return EINVAL;
  }
  const size_t length = Length(src, count == kTruncate ? std::numeric_limits<size_t>::max() : count);
  if (length >= size) {
    if (count == kTruncate) {
      std::memcpy(dst, src, (size - 1) * sizeof(Char));
      dst[size - 1] = 0;
      return kTruncated;
    }
    dst[0] = 0;
    return ERANGE;
  }
  std::memcpy(dst, src, length * sizeof(Char));
  dst[length] = 0;
  return 0;
}

// strncat_s and wcsncat_s: as CopySecure, after what dst already holds.
template <typename Char>
int AppendSecure(Char* dst, uint32_t size, const Char* src, uint32_t count) {
  if (dst == nullptr || size == 0) {
    return EINVAL;
  }
  const size_t used = Length(dst, size);
  if (used == size) {
    dst[0] = 0;
    return EINVAL;  // dst was not terminated within its size
  }
  const int result = CopySecure(dst + used, static_cast<uint32_t>(size - used), src, count);
  if (result == ERANGE || result == EINVAL) {
    dst[0] = 0;
  }
  return result;
}

// A count for the secure formatting calls: kTruncate is Windows' _TRUNCATE, the largest size_t.
size_t Count(uint32_t count) {
  return count == kTruncate ? std::numeric_limits<size_t>::max() : static_cast<size_t>(count);
}

// The host's calls: Windows' own, and ours elsewhere.
namespace host {

#if defined(_WIN32)

wchar_t* Wide(char16_t* text) {
  return reinterpret_cast<wchar_t*>(text);
}

const wchar_t* Wide(const char16_t* text) {
  return reinterpret_cast<const wchar_t*>(text);
}

const char16_t* Text(const wchar_t* text) {
  return reinterpret_cast<const char16_t*>(text);
}

int Format(char* dst, size_t size, const char* format, std::va_list args) {
  return std::vsnprintf(dst, size, format, args);
}

int FormatSecure(char* dst, size_t size, size_t count, const char* format, std::va_list args) {
  return ::_vsnprintf_s(dst, size, count, format, args);
}

int FormatSecure(char16_t* dst, size_t size, size_t count, const char16_t* format, std::va_list args) {
  return ::_vsnwprintf_s(Wide(dst), size, count, Wide(format), args);
}

int Scan(const char* text, const char* format, std::va_list args) {
  return ::vsscanf_s(text, format, args);
}

int Scan(const char16_t* text, const char16_t* format, std::va_list args) {
  return ::vswscanf_s(Wide(text), Wide(format), args);
}

size_t Length(const char16_t* text) {
  return std::wcslen(Wide(text));
}

const char16_t* Find(const char16_t* text, char16_t ch) {
  return Text(std::wcschr(Wide(text), static_cast<wchar_t>(ch)));
}

const char16_t* FindText(const char16_t* text, const char16_t* find) {
  return Text(std::wcsstr(Wide(text), Wide(find)));
}

int Compare(const char16_t* a, const char16_t* b) {
  return std::wcscmp(Wide(a), Wide(b));
}

int Compare(const char16_t* a, const char16_t* b, size_t count) {
  return std::wcsncmp(Wide(a), Wide(b), count);
}

int Collate(const char16_t* a, const char16_t* b) {
  return std::wcscoll(Wide(a), Wide(b));
}

int CollateNoCase(const char16_t* a, const char16_t* b) {
  return ::_wcsicoll(Wide(a), Wide(b));
}

long ToLong(const char16_t* text) {
  return std::wcstol(Wide(text), nullptr, 10);
}

#else

using portable::Compare;
using portable::Find;
using portable::FindText;
using portable::Format;
using portable::FormatSecure;
using portable::Length;
using portable::Scan;
using portable::ToLong;

int Scan(const char* text, const char* format, std::va_list args) {
  return std::vsscanf(text, format, args);
}

// The program never leaves the C locale, which compares by the characters' numbers.
int Collate(const char16_t* a, const char16_t* b) {
  return Compare(a, b);
}

int CollateNoCase(const char16_t* a, const char16_t* b) {
  return portable::CompareNoCase(a, b);
}

#endif

}  // namespace host

}  // namespace

void operator_delete(void* block) {
  Free(block);
}

int strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count) {
  return CopySecure(dst, size, src, count);
}

int strncat_s(char* dst, uint32_t size, const char* src, uint32_t count) {
  return AppendSecure(dst, size, src, count);
}

int wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count) {
  return CopySecure(dst, size, src, count);
}

int wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count) {
  return AppendSecure(dst, size, src, count);
}

int sprintf_s(char* dst, uint32_t size, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const int written = host::Format(dst, size, format, args);
  va_end(args);
  if (written < 0 || static_cast<uint32_t>(written) >= size) {
    if (dst != nullptr && size != 0) {
      dst[0] = 0;
    }
    return -1;
  }
  return written;
}

int _snprintf_s(char* dst, uint32_t size, uint32_t count, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const int written = host::FormatSecure(dst, size, Count(count), format, args);
  va_end(args);
  return written;
}

int _vsnprintf_s(char* dst, uint32_t size, uint32_t count, const char* format, std::va_list args) {
  return host::FormatSecure(dst, size, Count(count), format, args);
}

int _vsnwprintf_s(char16_t* dst, uint32_t size, uint32_t count, const char16_t* format, std::va_list args) {
  return host::FormatSecure(dst, size, Count(count), format, args);
}

int sscanf_s(const char* text, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const int read = host::Scan(text, format, args);
  va_end(args);
  return read;
}

int swscanf_s(const char16_t* text, const char16_t* format, ...) {
  va_list args;
  va_start(args, format);
  const int read = host::Scan(text, format, args);
  va_end(args);
  return read;
}

char* strchr(char* text, int ch) {
  return std::strchr(text, ch);
}

char* strstr(char* text, const char* find) {
  return std::strstr(text, find);
}

const char* strstr(const char* text, const char* find) {
  return std::strstr(text, find);
}

char16_t* wcschr(char16_t* text, char16_t ch) {
  return const_cast<char16_t*>(host::Find(text, ch));
}

const char16_t* wcsstr(const char16_t* text, const char16_t* find) {
  return host::FindText(text, find);
}

int wcscmp(const char16_t* a, const char16_t* b) {
  return host::Compare(a, b);
}

int wcsncmp(const char16_t* a, const char16_t* b, uint32_t count) {
  return host::Compare(a, b, count);
}

int wcscoll(const char16_t* a, const char16_t* b) {
  return host::Collate(a, b);
}

int wcsicoll(const char16_t* a, const char16_t* b) {
  return host::CollateNoCase(a, b);
}

int lstrlenW(const char16_t* text) {
  return text == nullptr ? 0 : static_cast<int>(host::Length(text));
}

int atol(const char* text) {
  return static_cast<int>(std::atol(text));
}

int wtol(const char16_t* text) {
  return static_cast<int>(host::ToLong(text));
}

double exp(double value) {
  return std::exp(value);
}

double log(double value) {
  return std::log(value);
}

// rand() (sub_82AE0A28): the C runtime's generator, one per thread: the thread's seed (its per thread data's +20,
// 1 for a new thread) times 214013 plus 2531011, and bits 16 to 30 of the result. Natively the generator is our own
// rather than the host C library's: Microsoft's runtime keeps a seed per thread with this very sequence, but glibc and
// Apple's keep one for the whole process with another, so on those the render job thread and the game thread would
// share one sequence and interleave by timing (docs/native_threading.md 4.2). No native code seeds it (srand).
int rand() {
  thread_local uint32_t seed = 1;
  seed = seed * 214013u + 2531011u;
  return static_cast<int>((seed >> 16) & 0x7FFFu);
}

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// The same lstrlenW under the namespace most of the game's modules declare it in (their pending headers).
int32_t lstrlenW(const char16_t* text) {
  return libcmt::lstrlenW(text);
}

}  // namespace detip::native::xapi
