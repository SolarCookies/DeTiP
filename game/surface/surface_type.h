#pragma once

// surface_type, native: the names of the surface types (SurfaceType_e), as the footsteps, the effects and the debug
// text use them.

#include <cstdint>

namespace detip::native::surface {

const char* SurfaceType_EnumToString(uint32_t type);

}  // namespace detip::native::surface
