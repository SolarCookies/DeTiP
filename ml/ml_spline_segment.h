#pragma once

// ml_spline_segment, native: finding the segment of a key table a spline parameter falls in.

#include <cstdint>

namespace detip::native::ml {

float mlSplineGetSegment(uint32_t count, float t, uint16_t* prev, uint16_t* segment, uint16_t* next, uint16_t* after, int32_t looped);

}  // namespace detip::native::ml
