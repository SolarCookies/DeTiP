#pragma once

// ml_interp, native: interpolation. Key tables looked up by bisection, the weather's hourly tables, timed blends
// between two values and the frame counters of particle animations.
//
// Stage 1 names the timed blend mlInterp_s and the frame counter mlFrameAnim_s; their layouts are the beta's
// mlFloatBlend_s and mlFloatPingPong_s field for field, so the native versions take those.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::ml {

// One key of a scalar table: the value at key. Keys rise through the table.
struct mlInterpKey_s {
  float key, value;
};

// One key of a four channel table.
struct mlInterpKey4_s {
  float key;
  float value[4];
};

static_assert(sizeof(mlInterpKey_s) == 8 && sizeof(mlInterpKey4_s) == 20);

// The direction and end behaviour flags of a frame counter (mlFloatPingPong_s::flags).
constexpr uint32_t kFrameAnimForward = 0x1;
constexpr uint32_t kFrameAnimBackward = 0x2;
constexpr uint32_t kFrameAnimPingPong = 0x4;  // turns round at either end
constexpr uint32_t kFrameAnimLoop = 0x8;      // wraps round at either end (without either, it stops there)

float mlInterpTable(float x, const mlInterpKey_s* table, int32_t count, int32_t wrap);
void mlInterpTable4(float x, const mlInterpKey4_s* table, int32_t channels, int32_t count, int32_t wrap, float* out);
void weatherHourlyTableLerp(const mlVec4* table, float t, uint32_t unused_a, uint32_t unused_b, float* x, float* y, float* z, float* w);
float mlInterpKeepInRange(const mlFloatBlend_s* interp, float value);
void mlInterpInit(mlFloatBlend_s* interp, float value, float min, float max, uint8_t wrap);
void mlInterpUpdate(mlFloatBlend_s* interp, float dt);
float mlFrameAnimUpdate(mlFloatPingPong_s* anim, float dt);
void mlFrameAnimClampRate(mlFloatPingPong_s* anim);

}  // namespace detip::native::ml
