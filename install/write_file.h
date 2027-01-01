#pragma once

// Writing the install's files. Every one is written beside its place under the name with .part behind it and then renamed, so a
// file in place is always whole; a run that was stopped leaves only .part files, which the next one removes (install.cpp).

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace detip::install {

// Writes `bytes` to `target`, making its folder when there is none. False, with what failed and the system's reason in `why`,
// when it could not.
bool WriteFileInPlace(const std::filesystem::path& target, std::span<const uint8_t> bytes, std::string* why);

}  // namespace detip::install
