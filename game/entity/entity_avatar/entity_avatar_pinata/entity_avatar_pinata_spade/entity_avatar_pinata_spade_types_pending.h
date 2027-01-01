#pragma once

// entity_avatar_pinata_spade, native: the structures of other modules a spade holds in place while those modules have
// no native version, laid out as far as the spade's files reach, with the guest sizes checked in 32 bit pointer mode.
// Each moves to its own module when that module goes native.

#include <cstddef>
#include <cstdint>

namespace detip::native::cursor {

// cursorAppearance_s (name proposed): a cursor tool's look, the 92 byte record of its appearance asset that
// cursorToolGetDefaultAppearance (822EE8F8) copies out. The spade keeps one as its blade: sixteen colour cells (the
// odd ones from +0, the even ones from +44, four bytes each), the seed hole's radius and the pond hole's reach. A raw
// asset record, so it holds no pointers and is the same in both pointer modes.
struct cursorAppearance_s {
  uint8_t oddCells[8][4];   // +0x00 the first is also the tool's own colour
  float seedHoleRadius;     // +0x20
  uint8_t unknown_24[4];    // +0x24
  uint32_t unknown_28;      // +0x28 cleared by the spade's blade
  uint8_t evenCells[8][4];  // +0x2C
  float pondHoleReach;      // +0x4C the pond hole's radius and growth
  uint8_t unknown_50[4];    // +0x50
  uint32_t unknown_54;      // +0x54 cleared by the spade's blade
  uint32_t unknown_58;      // +0x58 cleared by the spade's blade
};

static_assert(sizeof(cursorAppearance_s) == 92 && offsetof(cursorAppearance_s, evenCells) == 44 && offsetof(cursorAppearance_s, pondHoleReach) == 76);

}  // namespace detip::native::cursor
