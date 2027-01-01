#pragma once

// A file's bytes as the text they are, for the readers that take characters (JSON's: the standard library has none for bytes,
// and libc++ refuses them).

#include <cstdint>
#include <span>
#include <string_view>

namespace detip::native {

inline std::string_view TextOf(std::span<const uint8_t> bytes) { return {reinterpret_cast<const char*>(bytes.data()), bytes.size()}; }

}  // namespace detip::native
