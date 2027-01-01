// libcmt_portable_check: the portable C runtime text calls (lib/libcmt/libcmt_portable.h), which every system but Windows
// runs on, against Windows' own: each format the game uses, and the rules they stand on, printed by both into buffers of
// every size up to the text's, and the wide string calls on the same strings. Windows only. Exits 1 on a difference.

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

#include "lib/libcmt/libcmt_portable.h"

namespace portable = detip::native::libcmt::portable;

namespace {

constexpr size_t kRoom = 128;
constexpr size_t kTruncate = static_cast<size_t>(-1);

int failures = 0;
int checks = 0;

void Report(bool same, const char* what, const std::string& detail) {
  ++checks;
  if (!same) {
    ++failures;
    std::printf("  differs: %s %s\n", what, detail.c_str());
  }
}

std::string Shown(const char* text) {
  return text;
}

std::string Shown(const char16_t* text) {
  std::string shown;
  for (; *text; ++text) shown.push_back(*text < 0x80 ? static_cast<char>(*text) : '~');
  return shown;
}

int WindowsFormat(char* dst, size_t size, size_t count, const char* format, std::va_list args) {
  return _vsnprintf_s(dst, size, count, format, args);
}

int WindowsFormat(char16_t* dst, size_t size, size_t count, const char16_t* format, std::va_list args) {
  return _vsnwprintf_s(reinterpret_cast<wchar_t*>(dst), size, count, reinterpret_cast<const wchar_t*>(format), args);
}

template <typename Char>
void CheckAt(size_t size, size_t count, const Char* format, std::va_list args) {
  Char theirs[kRoom] = {};
  Char ours[kRoom] = {};
  std::va_list copy;
  va_copy(copy, args);
  const int expected = WindowsFormat(theirs, size, count, format, args);
  const int got = portable::FormatSecure(ours, size, count, format, copy);
  va_end(copy);
  const bool same = expected == got && std::char_traits<Char>::compare(theirs, ours, size) == 0;
  Report(same, "format", Shown(format) + " size " + std::to_string(size) + ": Windows " + std::to_string(expected) + " \"" + Shown(theirs) + "\", ours " + std::to_string(got) + " \"" + Shown(ours) + "\"");
}

// The format into a roomy buffer, cut by a small count, and cut by the buffer's size.
template <typename Char>
void Check(const Char* format, ...) {
  for (const auto [size, count] : {std::pair{kRoom, kRoom - 1}, {kRoom, kTruncate}, {kRoom, size_t{3}}, {size_t{4}, kTruncate}, {size_t{1}, kTruncate}}) {
    std::va_list args;
    va_start(args, format);
    CheckAt(size, count, format, args);
    va_end(args);
  }
}

int Sign(int value) {
  return (value > 0) - (value < 0);
}

void CheckStrings() {
  const char16_t* const texts[] = {u"", u"a", u"A", u"abc", u"ABC", u"abd", u"Whirlm", u"whirlm 2", u"\u00E9clair", u"\u3042", u"12", u"-7x"};
  const auto wide = [](const char16_t* text) { return reinterpret_cast<const wchar_t*>(text); };
  for (const char16_t* a : texts) {
    Report(portable::Length(a) == std::wcslen(wide(a)), "length", Shown(a));
    Report(portable::ToLong(a) == std::wcstol(wide(a), nullptr, 10), "number", Shown(a));
    for (const char16_t ch : {u'l', u'2', u'\0'}) Report(portable::Find(a, ch) == reinterpret_cast<const char16_t*>(std::wcschr(wide(a), static_cast<wchar_t>(ch))), "find", Shown(a));
    for (const char16_t* b : texts) {
      const std::string pair = Shown(a) + " and " + Shown(b);
      Report(Sign(portable::Compare(a, b)) == Sign(std::wcscmp(wide(a), wide(b))), "compare", pair);
      Report(Sign(portable::Compare(a, b, 2)) == Sign(std::wcsncmp(wide(a), wide(b), 2)), "compare two of", pair);
      Report(Sign(portable::Compare(a, b)) == Sign(std::wcscoll(wide(a), wide(b))), "collate", pair);
      Report(Sign(portable::CompareNoCase(a, b)) == Sign(_wcsicoll(wide(a), wide(b))), "collate without case", pair);
      Report(portable::FindText(a, b) == reinterpret_cast<const char16_t*>(std::wcsstr(wide(a), wide(b))), "find text", pair);
    }
  }
}

int Scan(const char16_t* text, const char16_t* format, ...) {
  std::va_list args;
  va_start(args, format);
  const int read = portable::Scan(text, format, args);
  va_end(args);
  return read;
}

void CheckScan() {
  int slot = 0;
  Report(Scan(u"17", u"%d", &slot) == 1 && slot == 17, "scan", "17");
  Report(Scan(u"Garden", u"%d", &slot) == 0 && slot == 17, "scan", "Garden");
}

}  // namespace

int main() {
  const char* const narrow = "Whirlm";
  const char16_t* const wide = u"Horstachio";
  // The game's wide formats.
  Check(u"%d", -42);
  Check(u"%i", 7);
  Check(u"%u", 4000000000u);
  Check(u"%02d:%02u", 5, 9u);
  Check(u"%s %s", wide, wide);
  Check(u"%ls %d", wide, 3);
  Check(u"* '%hs__%hs' *", narrow, narrow);
  Check(u"Cash: %d. Contents: %d x %S.", 100, 2, narrow);
  Check(u"%I64d", -5000000000ll);
  Check(u"%.0f%%", 49.5);
  Check(u"%.2f %0.1f %0.3f", 1.005, -0.05, 1234567.875);
  Check(u"%c%c", u'\u00E9', u'x');
  Check(u"dbtexture://%s", u"\u3042\u3044");
  // Its narrow ones, the wide text in them included.
  Check("%s_%08x", narrow, 0xBEEFu);
  Check("%S", wide);
  Check("Attempting to send: %S (%d bytes).", wide, 12);
  Check("%-12s|%12s|", narrow, narrow);
  Check("%.3s|%.*s|%*d", narrow, 2, narrow, -6, 42);
  Check("%5.1f|%-8.3f|%+d|% d|%#x|%05d", 3.14159, 2.5, 5, 6, 255, -42);
  Check("%e %g %G", 12345.678, 0.0001, 1e20);
  Check("%I64u %llx %lld", 18000000000000000000ull, 0x123456789ABCDEFull, -1ll);
  Check("%lu %ld %hd %hu", 4000000000u, -3, 70000, 70000);
  Check("%s", static_cast<const char*>(nullptr));
  Check("%.3s", static_cast<const char*>(nullptr));
  Check("%p", reinterpret_cast<void*>(0x12345678ull));
  Check("%X %o", 48879u, 8u);
  Check("plain");
  CheckStrings();
  CheckScan();
  std::printf("libcmt_portable_check: %d of %d checks agree with Windows\n", checks - failures, checks);
  return failures == 0 ? 0 : 1;
}
