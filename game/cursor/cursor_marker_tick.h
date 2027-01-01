#pragma once

// cursor_marker_tick, native: what the marker's tick file (cursor_marker_tick.cpp) keeps that the marker's other files
// read. The tick, init and kill themselves are declared in cursor_marker.h.

#include <cstdint>

namespace detip::native::cursor {

// The colour a quarter of the way from a marker's first colour to its second (red, green and blue), which
// cursorMarkerInit works out for every marker made and the placement tint reads (the guest's three bytes at
// 0x83DBD5D8, shared by all markers). Native only.
const uint8_t* cursorMarkerGetQuarterColour();

}  // namespace detip::native::cursor
