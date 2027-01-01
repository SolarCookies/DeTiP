#pragma once

// debug_number, native: numbers in the text of the debug options.

#include <charconv>
#include <string_view>
#include <system_error>

#include "core/number_text.h"

namespace detip::native::debug {

// The whole text read as a number; false when it is not one.
template <typename T>
bool ReadNumber(std::string_view text, T& value) {
  const std::from_chars_result read = NumberFromChars(text.data(), text.data() + text.size(), value);
  return read.ec == std::errc() && read.ptr == text.data() + text.size();
}

}  // namespace detip::native::debug
