// ml_net, native: network compression. Values packed into and out of a bit stream.

#include "ml/ml_net.h"

#include <algorithm>
#include <bit>

#include "core/big_endian.h"
#include "core/native.h"
#include "game/ml/ml_net/ml_net.h"
#include "ml/ml_fpu.h"

namespace detip::native::ml {

namespace {

constexpr float kDeadZoneLow = std::bit_cast<float>(0xBDCCCCCDu);   // 0x821614C8: -0.1
constexpr float kDeadZoneHigh = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1

// A value staged as one big endian word for the bit copy, with the three bytes of slack the copy reads and rewrites
// past it (the original keeps it in a stack slot with other locals after it).
struct StagedWord {
  uint8_t bytes[8] = {};
};

// srw and slw: a shift by 32 to 63 gives 0, only the low six bits of the amount count.
uint32_t ShiftRightWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) ? 0 : value >> (amount & 0x1F);
}

uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) ? 0 : value << (amount & 0x1F);
}

uint32_t LoadWord(const uint8_t* p) {
  return (uint32_t{p[0]} << 24) | (uint32_t{p[1]} << 16) | (uint32_t{p[2]} << 8) | uint32_t{p[3]};
}

// Merges the top bits of word under mask into the stream at to, shifted right by shift bits.
void MergeWord(uint8_t* to, uint32_t shift, uint32_t mask, uint32_t word) {
  StoreBig32(to, (LoadWord(to) & ~(mask >> shift)) | (word >> shift));
}

}  // namespace

// mlNetCompressBlob(src, src_bit, dst, dst_bit, count): copies count bits from src at bit src_bit to dst at bit
// dst_bit. A source that does not start on a byte first copies up to its next byte (all of count when count is 8 or
// less), then whole bytes follow, the last one partial.
void mlNetCompressBlob(const uint8_t* src, uint32_t src_bit, uint8_t* dst, uint32_t dst_bit, uint32_t count) {
  const uint8_t* from = src + (src_bit >> 3);
  uint8_t* to = dst + (dst_bit >> 3);
  const uint32_t src_shift = src_bit & 7;
  uint32_t dst_shift = dst_bit & 7;
  if (src_shift != 0) {
    const bool last = count <= 8;
    const uint32_t bits = last ? count : 8 - src_shift;
    const uint32_t mask = ~(0xFFFFFFFFu >> bits) >> src_shift;
    const uint32_t word = LoadWord(from) & mask;
    MergeWord(to, dst_shift, mask << src_shift, word << src_shift);
    count -= bits;
    if (last) {
      return;
    }
    src_bit += bits;
    dst_bit += bits;
    from = src + (src_bit >> 3);
    to = dst + (dst_bit >> 3);
    dst_shift = dst_bit & 7;
  }
  for (;;) {
    const bool last = count <= 8;
    const uint32_t bits = last ? count : 8;
    const uint32_t mask = ~(0xFFFFFFFFu >> bits);
    MergeWord(to, dst_shift, mask, LoadWord(from) & mask);
    ++from;
    ++to;
    count -= 8;
    if (last) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82247950, mlNetCompressBlob);

// stage 1 not verified yet
// mlNetDecompressFloat(src, out, min, range, bit, steps, bits) (name proposed): the inverse of mlNetCompressFloatTo.
// Reads bits bits at bit and maps them back to min + value / steps * range, kept inside min..min + range (a NaN
// becomes min + range).
void mlNetDecompressFloat(const uint8_t* src, float* out, float min, float range, uint32_t bit, uint32_t steps, uint32_t bits) {
  StagedWord word;
  mlNetCompressBlob(src, bit, word.bytes, 0, bits);
  const float max = min + range;
  const uint32_t value = ShiftRightWord(LoadWord(word.bytes), 32 - bits);
  const float fraction = static_cast<float>(value) / static_cast<float>(steps);
  const float scaled = min + fraction * range;
  *out = std::min(std::max(min, scaled), max);
}
DETIP_NATIVE(sub_82247A48, mlNetDecompressFloat);

// mlNetCompressFloatTo(dst, value, min, range, bit, steps, bits): value kept inside min..min + range (a NaN becomes
// min + range), scaled to 0..steps, truncated and written as bits bits at bit.
void mlNetCompressFloatTo(uint8_t* dst, float value, float min, float range, uint32_t bit, uint32_t steps, uint32_t bits) {
  const float max = min + range;
  const float clamped = std::min(std::max(min, value), max);
  const float scaled = (clamped - min) / range * static_cast<float>(steps);
  const uint32_t quantised = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(scaled));
  StagedWord word;
  StoreBig32(word.bytes, ShiftLeftWord(quantised, 32 - bits));
  mlNetCompressBlob(word.bytes, 0, dst, bit, bits);
}
DETIP_NATIVE(sub_82247AF0, mlNetCompressFloatTo);

// stage 1 not verified yet
// mlNetDecompressInt(src, out, min, range, bit, steps, bits) (name proposed): the inverse of mlNetCompressIntTo. Reads
// bits bits at bit, adds min and keeps the result inside min..min + range, unsigned. Callers pass steps, unused.
void mlNetDecompressInt(const uint8_t* src, uint32_t* out, uint32_t min, uint32_t range, uint32_t bit, [[maybe_unused]] uint32_t steps, uint32_t bits) {
  StagedWord word;
  mlNetCompressBlob(src, bit, word.bytes, 0, bits);
  const uint32_t max = min + range;
  const uint32_t value = ShiftRightWord(LoadWord(word.bytes), 32 - bits) + min;
  if (value < min) {
    *out = min;
  } else if (value > max) {
    *out = max;
  } else {
    *out = value;
  }
}
DETIP_NATIVE(sub_82247B70, mlNetDecompressInt);

// mlNetCompressIntTo(dst, value, min, range, bit, steps, bits): value kept inside min..min + range (unsigned), less min,
// written as bits bits at bit. Callers pass steps, unused.
void mlNetCompressIntTo(uint8_t* dst, uint32_t value, uint32_t min, uint32_t range, uint32_t bit, [[maybe_unused]] uint32_t steps, uint32_t bits) {
  const uint32_t max = min + range;
  uint32_t clamped = value;
  if (value < min) {
    clamped = min;
  } else if (value > max) {
    clamped = max;
  }
  StagedWord word;
  StoreBig32(word.bytes, ShiftLeftWord(clamped - min, 32 - bits));
  mlNetCompressBlob(word.bytes, 0, dst, bit, bits);
}
DETIP_NATIVE(sub_82247BF8, mlNetCompressIntTo);

// stage 1 not verified yet
// mlNetVecOutsideDeadZone(v, origin, outside_x, outside_y, outside_z) (name proposed): 1 for each component of v below
// -0.1 or above 0.1, else 0 (a NaN gives 0). origin is not used.
void mlNetVecOutsideDeadZone(const mlVec* v, [[maybe_unused]] const mlVec* origin, uint32_t* outside_x, uint32_t* outside_y, uint32_t* outside_z) {
  *outside_x = (v->x < kDeadZoneLow || v->x > kDeadZoneHigh) ? 1u : 0u;
  *outside_y = (v->y < kDeadZoneLow || v->y > kDeadZoneHigh) ? 1u : 0u;
  *outside_z = (v->z < kDeadZoneLow || v->z > kDeadZoneHigh) ? 1u : 0u;
}
DETIP_NATIVE(sub_82248D18, mlNetVecOutsideDeadZone);

namespace {

constexpr float kHorizontalSteps = 32768.0f;  // 1 << 15, for x and z
constexpr float kVerticalSteps = 8192.0f;     // 1 << 13, for y

constexpr mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin

// A network vector type's component (stage 1 reads the position type's entries as mlNetVecComponent_s): which extent
// the tolerance comes from by its mode (the entry's type): the int range's bits read as a float for 0, the u32 range's
// for 1, the float range for 2, the previous component's for any other.
float ComponentExtent(const net::netPackEntry_s& component, float previous) {
  const uint32_t mode = component.type;
  if (mode < 1) {
    return std::bit_cast<float>(component.range.intValue);
  }
  if (mode == 1) {
    return std::bit_cast<float>(component.range.u32Value);
  }
  if (mode < 3) {
    return component.range.floatValue;
  }
  return previous;
}

}  // namespace

// mlNetVecIsNear(a, b, scene) (name proposed): whether a - b is within the tolerance of the scene's position type on
// every axis. A NaN difference counts as near.
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene) {
  const mlNetPosType_s& type = mlNetPosGetData()->types[mlNetPosTypeIndex(scene)];
  const float dx = a->x - b->x;
  if (dx < -type.tolerance[0] || dx > type.tolerance[0]) {
    return 0;
  }
  const float dy = a->y - b->y;
  if (dy < -type.tolerance[1] || dy > type.tolerance[1]) {
    return 0;
  }
  const float dz = a->z - b->z;
  return (dz < -type.tolerance[2] || dz > type.tolerance[2]) ? 0 : 1;
}
DETIP_NATIVE(sub_822481E0, mlNetVecIsNear);

// mlNetVecCompressedBits(v, origin, toleranceX, toleranceY, toleranceZ, scene) (name proposed): the bits v takes when
// sent by mlNetVecCompressTo for the scene: the moved flags' bits, plus each component's bits where v is outside the
// -0.1..0.1 dead zone. Callers pass the origin and 0.1 three times, none of which is used.
uint32_t mlNetVecCompressedBits(const mlVec* v, [[maybe_unused]] const mlVec* origin, [[maybe_unused]] float toleranceX, [[maybe_unused]] float toleranceY, [[maybe_unused]] float toleranceZ, const app::appScene_s* scene) {
  const uint32_t index = mlNetPosTypeIndex(scene);
  uint32_t outsideX = 0;
  uint32_t outsideY = 0;
  uint32_t outsideZ = 0;
  mlNetVecOutsideDeadZone(v, &kOrigin, &outsideX, &outsideY, &outsideZ);
  const mlNetPosType_s& type = mlNetPosGetData()->types[index];
  uint32_t bits = type.moved.sizeInBits;
  if (outsideX != 0u) {
    bits += type.pos.firstEntry[kEntryX].sizeInBits;
  }
  if (outsideY != 0u) {
    bits += type.pos.firstEntry[kEntryY].sizeInBits;
  }
  if (outsideZ != 0u) {
    bits += type.pos.firstEntry[kEntryZ].sizeInBits;
  }
  return bits;
}
DETIP_NATIVE(sub_822488B0, mlNetVecCompressedBits);

// mlNetVecTypeSetTolerance(index) (name proposed): the position type's tolerance per axis, each component's extent
// over its steps (1 << 15 for x and z, 1 << 13 for y). A component of an unknown mode takes the previous one's extent,
// x 0.
void mlNetVecTypeSetTolerance(uint32_t index) {
  mlNetPosType_s& type = mlNetPosGetData()->types[index];
  float extent = ComponentExtent(type.pos.firstEntry[kEntryX], 0.0f);
  type.tolerance[0] = extent / kHorizontalSteps;
  extent = ComponentExtent(type.pos.firstEntry[kEntryY], extent);
  type.tolerance[1] = extent / kVerticalSteps;
  extent = ComponentExtent(type.pos.firstEntry[kEntryZ], extent);
  type.tolerance[2] = extent / kHorizontalSteps;
}
DETIP_NATIVE(sub_82248BB0, mlNetVecTypeSetTolerance);

}  // namespace detip::native::ml
