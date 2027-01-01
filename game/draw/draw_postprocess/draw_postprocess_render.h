#pragma once

// The post process passes' draws, native (draw_postprocess_render.cpp): the records of the kDofFog and kExposureBloom
// passes, made where the console's job 5 and videoMainFinishTiling drew them.

#include "game/draw/draw_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::rendermanager {

struct rendermanagerGlobalState_s;

}  // namespace detip::native::rendermanager

namespace detip::native::post {

// Whether the frame's 3D part ends with the depth of field and the fog (the scene's third and fourth depth of field
// parameters set) rather than the plain copy of the scene.
bool postDepthOfFieldIsOn();

// The light pools, depth of field, fog, haze and darkness tint of a captured state, into the command buffer the device
// records into (its pass kDofFog).
void postDofFogComposite(gpu::D3DDevice* device, const rendermanager::rendermanagerGlobalState_s* state);

// The exposure, bloom and colour curve of a scene's post parameters (appScene_s::postParams), into the open frame.
void postExposureBloomComposite(const draw::postParamsCopy_s* params);

}  // namespace detip::native::post
