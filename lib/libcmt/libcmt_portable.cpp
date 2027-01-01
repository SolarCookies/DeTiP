// libcmt's portable text calls (libcmt_portable.h). Numbers are printed by the host's snprintf, one conversion at a time, so
// only the text conversions and the lengths ("%I64d") are read here.

#include "lib/libcmt/libcmt_portable.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

namespace detip::native::libcmt::portable {

namespace {

constexpr size_t kLongestNumber = 512;  // "%f" of the largest double has 316 characters
constexpr size_t kLongestSpec = 32;

// Characters written into a buffer of a size and counted past its end.
template <typename Char>
class Writer {
 public:
  Writer(Char* dst, size_t size) : dst_(dst), size_(size) {}

  void Put(Char c) {
    if (length_ + 1 < size_) dst_[length_] = c;
    ++length_;
  }
  void Fill(Char c, size_t count) {
    for (size_t i = 0; i < count; ++i) Put(c);
  }
  int End() {
    if (size_ != 0) dst_[std::min(length_, size_ - 1)] = 0;
    return static_cast<int>(length_);
  }

 private:
  Char* dst_;
  size_t size_;
  size_t length_ = 0;
};

// A character of either kind as one of the text being written.
template <typename Char, typename From>
Char Converted(From c) {
  const auto code = static_cast<std::make_unsigned_t<From>>(c);
  if constexpr (sizeof(Char) < sizeof(From)) {
    return code > 0xFF ? Char('?') : static_cast<Char>(code);
  } else {
    return static_cast<Char>(code);
  }
}

enum class Size { kNone, kHalf, kHalfHalf, kLong, kLongLong, kSize, kPointer, kMax, kWide };

struct Spec {
  bool left = false;
  char flags[8] = {};  // as written, for the host's printf
  int width = 0;
  int precision = -1;
  Size size = Size::kNone;
  char type = 0;
};

template <typename Char>
bool IsDigit(Char c) {
  return c >= '0' && c <= '9';
}

template <typename Char>
int ReadNumber(const Char*& at) {
  int number = 0;
  while (IsDigit(*at)) number = number * 10 + static_cast<int>(*at++ - '0');
  return number;
}

template <typename Char>
Size ReadSize(const Char*& at) {
  const auto take = [&at](int count, Size size) {
    at += count;
    return size;
  };
  switch (*at) {
    case 'h': return at[1] == 'h' ? take(2, Size::kHalfHalf) : take(1, Size::kHalf);
    case 'l': return at[1] == 'l' ? take(2, Size::kLongLong) : take(1, Size::kLong);
    case 'w': return take(1, Size::kWide);
    case 'z': return take(1, Size::kSize);
    case 't': return take(1, Size::kPointer);
    case 'j': return take(1, Size::kMax);
    case 'I':
      if (at[1] == '6' && at[2] == '4') return take(3, Size::kLongLong);
      if (at[1] == '3' && at[2] == '2') return take(3, Size::kNone);
      return take(1, Size::kSize);
    default: return Size::kNone;
  }
}

// Text padded to the width, at most the precision's characters of it.
template <typename Char, typename From>
void PutText(Writer<Char>& writer, const Spec& spec, const From* text, size_t length) {
  const size_t padding = static_cast<size_t>(spec.width) > length ? static_cast<size_t>(spec.width) - length : 0;
  if (!spec.left) writer.Fill(' ', padding);
  for (size_t i = 0; i < length; ++i) writer.Put(Converted<Char>(text[i]));
  if (spec.left) writer.Fill(' ', padding);
}

template <typename Char, typename From>
void PutString(Writer<Char>& writer, const Spec& spec, const From* text) {
  if (text == nullptr) {
    static constexpr char kNull[] = "(null)";
    PutText(writer, spec, kNull, std::min(std::strlen(kNull), spec.precision < 0 ? std::numeric_limits<size_t>::max() : static_cast<size_t>(spec.precision)));
    return;
  }
  size_t length = 0;
  while ((spec.precision < 0 || length < static_cast<size_t>(spec.precision)) && text[length] != 0) ++length;
  PutText(writer, spec, text, length);
}

// A number printed by the host with the conversion rebuilt around `length` ("ll" for the integers, all widened to it).
template <typename Char, typename Value>
void PutNumber(Writer<Char>& writer, const Spec& spec, const char* length, Value value) {
  char format[kLongestSpec];
  char number[kLongestNumber];
  if (spec.precision >= 0) {
    std::snprintf(format, sizeof(format), "%%%s*.*%s%c", spec.flags, length, spec.type);
  } else {
    std::snprintf(format, sizeof(format), "%%%s*%s%c", spec.flags, length, spec.type);
  }
  const int written = spec.precision >= 0 ? std::snprintf(number, sizeof(number), format, spec.width, spec.precision, value) : std::snprintf(number, sizeof(number), format, spec.width, value);
  for (int i = 0; i < written && i < static_cast<int>(sizeof(number)) - 1; ++i) writer.Put(static_cast<Char>(number[i]));
}

// The argument list handed down by reference: a va_list may be an array.
struct Arguments {
  std::va_list list;
};

long long SignedArgument(Arguments& args, Size size) {
  switch (size) {
    case Size::kHalf: return static_cast<short>(va_arg(args.list, int));
    case Size::kHalfHalf: return static_cast<signed char>(va_arg(args.list, int));
    case Size::kLongLong: return va_arg(args.list, long long);
    case Size::kSize: return va_arg(args.list, ptrdiff_t);
    case Size::kPointer: return va_arg(args.list, ptrdiff_t);
    case Size::kMax: return va_arg(args.list, intmax_t);
    default: return va_arg(args.list, int);  // Microsoft's long is an int
  }
}

unsigned long long UnsignedArgument(Arguments& args, Size size) {
  switch (size) {
    case Size::kHalf: return static_cast<unsigned short>(va_arg(args.list, int));
    case Size::kHalfHalf: return static_cast<unsigned char>(va_arg(args.list, int));
    case Size::kLongLong: return va_arg(args.list, unsigned long long);
    case Size::kSize: return va_arg(args.list, size_t);
    case Size::kPointer: return va_arg(args.list, size_t);
    case Size::kMax: return va_arg(args.list, uintmax_t);
    default: return va_arg(args.list, unsigned int);
  }
}

template <typename Char>
bool PutConversion(Writer<Char>& writer, Spec& spec, Arguments& args) {
  switch (spec.type) {
    case '%': writer.Put('%'); return true;
    case 'd':
    case 'i': PutNumber(writer, spec, "ll", SignedArgument(args, spec.size)); return true;
    case 'u':
    case 'o':
    case 'x':
    case 'X': PutNumber(writer, spec, "ll", UnsignedArgument(args, spec.size)); return true;
    case 'a':
    case 'A':
    case 'e':
    case 'E':
    case 'f':
    case 'F':
    case 'g':
    case 'G': PutNumber(writer, spec, "", va_arg(args.list, double)); return true;
    case 'p':
      spec.type = 'X';
      spec.precision = 16;
      PutNumber(writer, spec, "ll", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(va_arg(args.list, void*))));
      return true;
    case 'c':
    case 'C':
    case 's':
    case 'S': {
      const bool own = spec.type == 'c' || spec.type == 's';
      const bool wide = spec.size == Size::kHalf ? false : spec.size == Size::kLong || spec.size == Size::kWide ? true : own == (sizeof(Char) == sizeof(char16_t));
      if (spec.type == 'c' || spec.type == 'C') {
        const int c = va_arg(args.list, int);
        const char narrow = static_cast<char>(c);
        const char16_t unit = static_cast<char16_t>(c);
        wide ? PutText(writer, spec, &unit, 1) : PutText(writer, spec, &narrow, 1);
      } else if (wide) {
        PutString(writer, spec, va_arg(args.list, const char16_t*));
      } else {
        PutString(writer, spec, va_arg(args.list, const char*));
      }
      return true;
    }
    default: return false;
  }
}

template <typename Char>
int FormatText(Char* dst, size_t size, const Char* format, std::va_list list) {
  Arguments args;
  va_copy(args.list, list);
  Writer<Char> writer(dst, size);
  bool known = true;
  for (const Char* at = format; *at != 0 && known;) {
    if (*at != '%') {
      writer.Put(*at++);
      continue;
    }
    ++at;
    Spec spec;
    for (size_t flags = 0; *at == '-' || *at == '+' || *at == ' ' || *at == '#' || *at == '0'; ++at) {
      spec.left = spec.left || *at == '-';
      if (flags + 1 < sizeof(spec.flags)) spec.flags[flags++] = static_cast<char>(*at);
    }
    if (*at == '*') {
      ++at;
      spec.width = va_arg(args.list, int);
      if (spec.width < 0) {
        spec.left = true;
        spec.width = -spec.width;
        if (const size_t used = std::strlen(spec.flags); used + 1 < sizeof(spec.flags)) spec.flags[used] = '-';
      }
    } else {
      spec.width = ReadNumber(at);
    }
    if (*at == '.') {
      ++at;
      if (*at == '*') {
        ++at;
        spec.precision = va_arg(args.list, int);
      } else {
        spec.precision = ReadNumber(at);
      }
    }
    spec.size = ReadSize(at);
    spec.type = static_cast<char>(*at);
    known = *at != 0 && PutConversion(writer, spec, args);
    if (*at != 0) ++at;
  }
  va_end(args.list);
  const int length = writer.End();
  return known ? length : -1;
}

template <typename Char>
int FormatSecurely(Char* dst, size_t size, size_t count, const Char* format, std::va_list args) {
  if (dst == nullptr || size == 0) return -1;
  const size_t room = count < size ? count + 1 : size;
  const int length = FormatText(dst, room, format, args);
  return length < 0 || static_cast<size_t>(length) >= room ? -1 : length;
}

std::string Narrowed(const char16_t* text) {
  std::string narrow;
  for (; *text != 0; ++text) narrow.push_back(Converted<char>(*text));
  return narrow;
}

char16_t Lower(char16_t c) {
  return c >= u'A' && c <= u'Z' ? static_cast<char16_t>(c + (u'a' - u'A')) : c;
}

template <typename Fold>
int CompareBy(const char16_t* a, const char16_t* b, size_t count, Fold fold) {
  for (size_t i = 0; i < count; ++i) {
    const char16_t left = fold(a[i]);
    const char16_t right = fold(b[i]);
    if (left != right) return left < right ? -1 : 1;
    if (left == 0) break;
  }
  return 0;
}

}  // namespace

int Format(char* dst, size_t size, const char* format, std::va_list args) {
  return FormatText(dst, size, format, args);
}

int Format(char16_t* dst, size_t size, const char16_t* format, std::va_list args) {
  return FormatText(dst, size, format, args);
}

int FormatSecure(char* dst, size_t size, size_t count, const char* format, std::va_list args) {
  return FormatSecurely(dst, size, count, format, args);
}

int FormatSecure(char16_t* dst, size_t size, size_t count, const char16_t* format, std::va_list args) {
  return FormatSecurely(dst, size, count, format, args);
}

int Scan(const char16_t* text, const char16_t* format, std::va_list args) {
  return std::vsscanf(Narrowed(text).c_str(), Narrowed(format).c_str(), args);
}

size_t Length(const char16_t* text) {
  return std::char_traits<char16_t>::length(text);
}

const char16_t* Find(const char16_t* text, char16_t ch) {
  for (;; ++text) {
    if (*text == ch) return text;
    if (*text == 0) return nullptr;
  }
}

const char16_t* FindText(const char16_t* text, const char16_t* find) {
  const size_t at = std::u16string_view(text).find(find);
  return at == std::u16string_view::npos ? nullptr : text + at;
}

int Compare(const char16_t* a, const char16_t* b) {
  return Compare(a, b, std::numeric_limits<size_t>::max());
}

int Compare(const char16_t* a, const char16_t* b, size_t count) {
  return CompareBy(a, b, count, [](char16_t c) { return c; });
}

int CompareNoCase(const char16_t* a, const char16_t* b) {
  return CompareBy(a, b, std::numeric_limits<size_t>::max(), Lower);
}

long ToLong(const char16_t* text) {
  return std::strtol(Narrowed(text).c_str(), nullptr, 10);
}

}  // namespace detip::native::libcmt::portable
