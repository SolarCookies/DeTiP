#pragma once

// fx, native: the effects' and the next generation particles' draws (wave 4): the vampire's drops, an emitter's draw
// state, an emitter group's draw, an emitter's draw and its sprite batches, and the triangle and model particles. On the
// console they drew inline on the main device; natively the particles add their draws to the main device's open effects
// record (game/render/render_effects.h, docs/native_renderer.md 3.9), each draw with the whole state the device held.

#include <cstdint>

#include "game/fx/fx_types.h"

namespace detip::native::fx {

// fx_effect/fx_effect_pinata/fx_effect_pinata_vampire.cpp: the drawing slot of its vtable.
void effectPinataVampire__draw(effectPinataVampire* self);

// fx_nextgen/fx_nextgen_dynamics.cpp
uint32_t* fxNextGenTriangleTypeActive();  // native only: g_fxTriangleTypeActive (0x82C37054)
void fxNextGenEmitterBeginState(fxNextGenEmitter_s* emitter);

// fx_nextgen/fx_nextgen_emitter/fx_nextgen_emitter_opcode.cpp: view is the camera index the emitters are drawn for.
uint32_t fxEmitterGroupDraw(fxNextGenEmitterGroup_s* group, uint32_t view);
uint32_t fxNextGenEmitterDraw(fxNextGenEmitter_s* emitter, uint32_t view);

// fx_nextgen/fx_nextgen_particle/fx_nextgen_particle_draw.cpp
void fxNextGenDrawSprites(fxNextGenEmitter_s* emitter, uint32_t oriented);
void fxNextGenDrawLitSprites(fxNextGenEmitter_s* emitter, uint32_t oriented);
void fxNextGenDrawTriangleParticle(fxNextGenParticle_s* particle);
void fxNextGenDrawModelParticle(fxNextGenParticle_s* particle, uint32_t view);

}  // namespace detip::native::fx
