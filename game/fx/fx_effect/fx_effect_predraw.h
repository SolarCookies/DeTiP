#pragma once

// fx effects, native: the perturbation effects' pass set ups (wave 4), and the general set up they call
// (fx_effect_perturbation_draw.cpp).

#include <cstdint>

#include "game/fx/fx_types.h"

namespace detip::native::fx {

// effectPerturbation::preDrawSetup(this, device) (fx_effect_perturbation.cpp) and
// effectPerturbationEmitter::preDrawSetup(this, device) (fx_effect_perturbationemitter.cpp).
void effectPerturbation__preDrawSetup(effectPerturbation* self, gpu::D3DDevice* device);
void effectPerturbationEmitter__preDrawSetup(effectPerturbationEmitter* self, gpu::D3DDevice* device);

// effectPerturbation::generalSetup(isEmitter, device) (sub_82217778): the game's device set up for the flat effects'
// draws (fx_effect_perturbation_draw.cpp).
void effectPerturbation__generalSetup(uint32_t isEmitter, gpu::D3DDevice* device);

// The effect list a perturbation emitter's effects are in.
inline constexpr uint32_t kEffectListPerturbationEmitter = 25;

}  // namespace detip::native::fx
