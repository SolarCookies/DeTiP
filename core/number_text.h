#pragma once

// Numbers read from text: std::from_chars for every kind of number on every system. A Mac's C++ library reads only whole numbers
// that way before macOS 26 (the build targets an older one, CMakePresets.json), so there the C library reads the others. Both
// round correctly, so a text gives the same number everywhere. DETIP_NUMBERS_BY_C takes the Mac's way on another system, for a test.

#include <charconv>
#include <concepts>
#include <system_error>

#if defined(__APPLE__) || defined(DETIP_NUMBERS_BY_C)
#include <cmath>
#include <cstdlib>
#include <string>

#include <locale.h>
#if defined(__APPLE__)
#include <xlocale.h>
#endif

namespace detip::native::detail {

// strtod takes more than std::from_chars does: spaces and a plus before the number, and hexadecimal ones. It is given only the
// characters that can belong to a decimal one, and those in the C locale, where a point is a point.
template <std::floating_point Number>
std::from_chars_result NumberFromCharsByC(const char* first, const char* last, Number& value) {
  static const locale_t kPlain = newlocale(LC_ALL_MASK, "C", nullptr);
  const auto belongs = [](char c) { return (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || (c >= 'a' && c <= 'z' && c != 'x') || (c >= 'A' && c <= 'Z' && c != 'X'); };
  if (first == last || *first == '+') return {first, std::errc::invalid_argument};
  const char* end = first;
  while (end != last && belongs(*end)) ++end;
  const std::string text(first, end);
  char* stopped = nullptr;
  Number read;
  if constexpr (std::same_as<Number, float>) {
    read = strtof_l(text.c_str(), &stopped, kPlain);
  } else {
    read = strtod_l(text.c_str(), &stopped, kPlain);
  }
  const char* const after = first + (stopped - text.c_str());
  if (after == first) return {first, std::errc::invalid_argument};
  const bool isNamed = text.find_first_of("0123456789") == std::string::npos;  // inf or nan
  if (std::isinf(read) && !isNamed) return {after, std::errc::result_out_of_range};
  value = read;
  return {after, std::errc()};
}

}  // namespace detip::native::detail
#endif

namespace detip::native {

template <typename Number>
std::from_chars_result NumberFromChars(const char* first, const char* last, Number& value) {
#if defined(__APPLE__) || defined(DETIP_NUMBERS_BY_C)
  if constexpr (std::floating_point<Number>) {
    return detail::NumberFromCharsByC(first, last, value);
  } else {
    return std::from_chars(first, last, value);
  }
#else
  return std::from_chars(first, last, value);
#endif
}

}  // namespace detip::native
