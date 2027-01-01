#pragma once

// ruffian_tags, native: the tags of the ruffians, the ones the garden's ruffians controller brings.

#include <cstdint>

namespace detip::native::tags {

inline constexpr int32_t kFirstRuffian = 390;
inline constexpr int32_t kLastRuffian = 393;
inline constexpr int32_t kProfessorPester = 403;

// The four ruffians and Professor Pester.
constexpr bool IsRuffianTag(int32_t tag) {
  return (tag >= kFirstRuffian && tag <= kLastRuffian) || tag == kProfessorPester;
}

}  // namespace detip::native::tags
