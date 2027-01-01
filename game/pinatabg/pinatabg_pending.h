#pragma once

// pinatabg, native: what the pinata background calls that has no native version yet, declared with the guest symbol
// each stands for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::scene {

struct sceneObjDrawParams_s;
struct sceneObjDrawView_s;

// The draw params' pass (+4) and view (+16) (as in avatar_pending.h). Read inline.
uint32_t sceneObjDrawParamsGetPass(const sceneObjDrawParams_s* params);
const sceneObjDrawView_s* sceneObjDrawParamsGetView(const sceneObjDrawParams_s* params);

}  // namespace detip::native::scene

namespace detip::native::diggablesurface {

// diggableSurfaceDraw(surface, background, pass, a, device, view) (sub_822F2150): the ground drawn for the pass
// (diggablesurface_render.cpp).
void diggableSurfaceDraw(diggablesurfaceInst_s* surface, avatar::avatarInst_s* background, uint32_t pass, uint32_t a, gpu::D3DDevice* device, const scene::sceneObjDrawView_s* view);

}  // namespace detip::native::diggablesurface

