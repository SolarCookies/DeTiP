#pragma once

// part_offset, native: where the parts of an object lie that follow its base in one allocation.

#include <cstdint>

namespace detip::native {

// The offset of a part that follows `size` bytes of its base: the size rounded up to the part's alignment. In 32 bit
// pointer mode the original's sizes are already aligned, so each part sits at the original's offset.
template <typename Part>
constexpr uint32_t PartOffset(uint32_t size) {
  constexpr uint32_t align = static_cast<uint32_t>(alignof(Part));
  return (size + align - 1) & ~(align - 1);
}

}  // namespace detip::native
