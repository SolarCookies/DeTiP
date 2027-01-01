#pragma once

// diggablesurface, native: what the surface's last functions (wave 4) call that has no native version yet and no other
// header of this module declares. Declared only, with the guest symbol each stands for.

#include <cstdint>

#include "game/diggablesurface/diggablesurface_types.h"
#include "ml/ml_types.h"

namespace detip::native::gs {

struct gsState_s;  // a graphics state

// The graphics state's display aspect (gsState_s +14748). Read inline.
float gsStateGetAspect(const gsState_s* gs);

}  // namespace detip::native::gs

namespace detip::native::diggablesurface {

// diggableSurfaceDrawProjectedDecalImpl(surface, view, projection, a, texture, e, f, g, ground, h, i, b, c, d)
// (sub_822F4F28, no stage 1 version): the projected decal drawn onto the ground through the view and projection. The
// caller passes 0 for e to i but the ground point.
void diggableSurfaceDrawProjectedDecalImpl(diggablesurfaceInst_s* surface, const ml::mlMtx44* view, const ml::mlMtx44* projection, uint32_t a, db::dbTexture_s* texture, uint32_t e, uint32_t f, uint32_t g, const ml::mlVec* ground, uint32_t h, uint32_t i, uint32_t b, uint32_t c, uint32_t d);

}  // namespace detip::native::diggablesurface
