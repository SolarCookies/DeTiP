#pragma once

// diggablesurface, native: the diggable surface's last functions (wave 4): its construction and destruction, the
// buffers and textures it hands the renderer, its projected decal and water constants, and the sand and snow brushes
// sent over the network. Their signatures match the declarations diggablesurface_pending.h and other modules already
// have.

#include <cstdint>

#include "game/diggablesurface/diggablesurface_types.h"

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::diggablesurface {

// diggablesurface_inst.cpp
void diggableSurfaceInstInit(diggablesurfaceInst_s* surface, const diggableSurfaceParams_s* params, garden::gardenMain_s* garden);
void diggablesurfaceInstDestructor(diggablesurfaceInst_s* surface);
void diggableSurfaceBuildFinBuffers(diggablesurfaceInst_s* surface);

}  // namespace detip::native::diggablesurface
