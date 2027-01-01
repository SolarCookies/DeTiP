#pragma once

// ml_net, native: network compression. Values packed into and out of a bit stream.
//
// A bit stream is a byte buffer read and written most significant bit first; a bit offset counts from the first bit of
// the buffer. The copy works on whole big endian words at byte offsets, so it reads and rewrites up to three bytes past
// the last bit it touches (it writes those back unchanged): a buffer needs three bytes of slack after its last byte.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ml {

void mlNetCompressBlob(const uint8_t* src, uint32_t src_bit, uint8_t* dst, uint32_t dst_bit, uint32_t count);
void mlNetDecompressFloat(const uint8_t* src, float* out, float min, float range, uint32_t bit, uint32_t steps, uint32_t bits);
void mlNetCompressFloatTo(uint8_t* dst, float value, float min, float range, uint32_t bit, uint32_t steps, uint32_t bits);
void mlNetDecompressInt(const uint8_t* src, uint32_t* out, uint32_t min, uint32_t range, uint32_t bit, uint32_t steps, uint32_t bits);
void mlNetCompressIntTo(uint8_t* dst, uint32_t value, uint32_t min, uint32_t range, uint32_t bit, uint32_t steps, uint32_t bits);
// The network vector checks over the scene's position type (game/ml/ml_net/ml_net.h): whether two positions pack the
// same, the bits mlNetVecCompressTo takes, and a type's tolerances worked out from its entries.
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);
uint32_t mlNetVecCompressedBits(const mlVec* v, const mlVec* origin, float toleranceX, float toleranceY, float toleranceZ, const app::appScene_s* scene);
void mlNetVecTypeSetTolerance(uint32_t index);
void mlNetVecOutsideDeadZone(const mlVec* v, const mlVec* origin, uint32_t* outside_x, uint32_t* outside_y, uint32_t* outside_z);

}  // namespace detip::native::ml
