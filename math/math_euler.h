#pragma once

// math_euler, native: Euler angles, after Ken Shoemake's generic routines (Graphics Gems IV). An order packs the first
// axis (bits 0 and 1), odd parity (0x4), a repeated first axis (0x8) and a rotating frame (0x10).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::math {

using ml::mlMtx44;
using ml::mlQuat;

void mathQuatToMtx(const mlQuat* q, mlMtx44* out);
void mathMtxToEuler(const mlMtx44* m, uint32_t order, float* x, float* y, float* z);
void mathEulerToQuat(uint32_t order, float ai, float aj, float ah, mlQuat* out);
void mathQuatToEuler(const mlQuat* q, uint32_t order, float* x, float* y, float* z);

}  // namespace detip::native::math
