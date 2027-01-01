#pragma once

// fx_nextgen, native: what the native next generation particle code shares (stage 1 game/fx/fx_nextgen/
// fx_nextgen_support.h and fx_nextgen_fields.h): an asset id's tests, and the small patterns its functions inline: the
// emitter's orientation matrix applied to a vector, an emitter found by its slot handle, a value moved toward its
// target, a dead particle put back on the free list.
//
// An opcode stream is asset data, given by the fx loaders as fxNextGenOpCode_s records (fx_opcode_types.h); the readers
// switch on a record's opcode and read its structure's members. An asset id inside a record stays 8 raw bytes.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "game/asset/asset_aid.h"
#include "game/fx/fx_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

using asset::AidIsSet;

inline uint32_t AidType(const uint8_t* aid) {
  return static_cast<uint32_t>(aid[0] >> 1);
}

// A vector put through the emitter's orientation matrix (row major, the fourth row its translation).
inline void TransformByEmitterMatrix(const fxNextGenEmitter_s* emitter, ml::mlVec* vec) {
  *vec = TransformPoint(*vec, emitter->matrix);
}

// The emitter in a slot handle: the list in bits 8 to 15, the slot in bits 0 to 7.
inline fxNextGenEmitter_s* EmitterInSlot(const fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFF;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFF;
  return workspace->lists[list]->slots[slot];
}

// A value moved towards its target at its rate for dt, as the particle fades and the size inline it: the rate is kept
// while the gap is at least a step (else zeroed), and the value steps towards the target or lands on it (each choice an
// fsel, which takes its second value for a NaN).
inline void ApproachTarget(float* value, const float* target, float* rate, float dt) {
  const float goal = *target;
  const float gap = goal - *value;
  const float speed = *rate;
  const float step = speed * dt;
  const float beyond = std::fabs(gap) - step;
  *rate = beyond >= 0.0f ? speed : 0.0f;
  const float current = *value;
  const float stride = beyond >= 0.0f ? step : 0.0f;
  const float toward = goal >= current ? stride : -stride;
  *value = beyond >= 0.0f ? toward + current : goal;
}

// The index of a particle in its emitter.
inline int32_t ParticleIndex(fxNextGenEmitter_s* emitter, const fxNextGenParticle_s* particle) {
  return static_cast<int32_t>(particle - EmitterParticle(emitter, 0));
}

// A dead particle put back at the head of its emitter's free list.
inline void FreeParticle(fxNextGenEmitter_s* emitter, fxNextGenParticle_s* particle) {
  const int32_t index = ParticleIndex(emitter, particle);
  particle->state = emitter->freeList;
  const uint16_t live = emitter->liveCount;
  emitter->freeList = static_cast<uint16_t>(index);
  emitter->liveCount = static_cast<uint16_t>(live - 1);
}

// The scene the emitter's workspace belongs to.
inline app::appScene_s* EmitterScene(const fxNextGenEmitter_s* emitter) {
  return emitter->workspace->scene;
}

}  // namespace detip::native::fx
