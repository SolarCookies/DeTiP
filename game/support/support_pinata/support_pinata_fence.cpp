// support_pinata_fence, native: fences pushing a waypoint out of their way.

#include <cstdint>

#include "core/native.h"
#include "game/garden/garden_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::support {

// supportPinataFencePushOutWp(garden, pos, edge): pos snapped to the edge of its square on the garden's grid, the
// garden's width as the grid's width and its half width as the offset (supportPinataSurfaceSnapEdgePosition). Nonzero
// when it was moved.
uint32_t supportPinataFencePushOutWp(const garden::gardenMain_s* garden, ml::mlVec* pos, uint32_t edge) {
  const float width = static_cast<float>(garden->gardenWidth);
  const float offset = static_cast<float>(garden->gardenHalfWidth);
  return supportPinataSurfaceSnapEdgePosition(pos, edge, width, offset);
}
DETIP_NATIVE(sub_825A0130, supportPinataFencePushOutWp);

}  // namespace detip::native::support
