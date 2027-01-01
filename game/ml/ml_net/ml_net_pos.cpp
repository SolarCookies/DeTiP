// ml_net_pos, native: positions packed for the network, by the position type of the scene they are in.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "ml/ml_net.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

namespace {

constexpr float kFarPositive = 100000.0f;  // 0x82161228
constexpr float kFarNegative = -100000.0f;  // 0x8216122C
constexpr float kBelowGround = 232.0f;     // 0x821614CC: the margin under a background's lowest point
constexpr float kAboveGround = 50.0f;      // 0x820E74EC: the margin over its highest point

constexpr uint32_t kHorizontalBits = 15;  // x and z
constexpr uint32_t kVerticalBits = 13;    // y
constexpr uint32_t kBinaryBits = 32;

// The bits a position takes: 77 or 43 in full, 64 or 30 without y, the first of each with x and z sent whole.
constexpr uint32_t kPosBitsFullXZ = 77;
constexpr uint32_t kPosBits = 43;
constexpr uint32_t kPosXZBitsFullXZ = 64;
constexpr uint32_t kPosXZBits = 30;

constexpr mlVec kOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin

mlNetPosData_s* g_netPosData = nullptr;

// A component per axis, as the dead zone test writes them and the moved entries carry them.
struct Moved {
  uint32_t x, y, z;
};

// netPackEntrySetup*, inlined: the type, its size, and a zero mask, index and range.
void SetupEntry(net::netPackEntry_s& entry, uint32_t type, uint32_t bits, float min, float max, uint32_t maxU32) {
  entry.type = type;
  entry.sizeInBits = bits;
  entry.mask = 0u;
  entry.indexInBits = 0u;
  entry.min = {min, 0u, 0u};
  entry.max = {max, 0u, maxU32};
  entry.range = {0.0f, 0u, 0u};
}

// netPackInstInit, inlined over the tables' own entries: the instance over count entries, each entry's values worked
// out, then the bit offsets.
void InstInit(net::netPackInst_s& inst, net::netPackEntry_s* entries, uint32_t count) {
  inst.numOfEntries = count;
  inst.firstEntry = entries;
  inst.sizeInBits = 0u;
  inst.sizeInBytes = 0u;
  for (uint32_t i = 0; i < count; ++i) {
    net::meNetPackSetValues(&entries[i]);
  }
  net::meNetPackRecalculateBitOffsets(&inst);
}

// netPackInstUpdateFieldFloat, inlined: a float entry's size and range changed, its values worked out again, then the
// instance's bit offsets.
void UpdateFieldFloat(net::netPackInst_s& inst, int index, uint32_t bits, float min, float max) {
  net::netPackEntry_s& entry = inst.firstEntry[index];
  entry.min.floatValue = min;
  entry.sizeInBits = bits;
  entry.max.floatValue = max;
  net::meNetPackSetValues(&entry);
  net::meNetPackRecalculateBitOffsets(&inst);
}

// The three components of vec through one pack instance, x, y and z as entries 0, 2 and 1.
void PackPositionTo(const net::netPackInst_s& inst, uint8_t* buffer, const mlVec* vec, uint32_t extraOffset) {
  net::netPackInstCompressTo(&inst, buffer, &vec->x, kEntryX, extraOffset);
  net::netPackInstCompressTo(&inst, buffer, &vec->y, kEntryY, extraOffset);
  net::netPackInstCompressTo(&inst, buffer, &vec->z, kEntryZ, extraOffset);
}

void PackPositionFrom(const net::netPackInst_s& inst, const uint8_t* buffer, mlVec* vec, uint32_t extraOffset) {
  net::netPackInstCompressFrom(&inst, buffer, &vec->x, kEntryX, extraOffset);
  net::netPackInstCompressFrom(&inst, buffer, &vec->y, kEntryY, extraOffset);
  net::netPackInstCompressFrom(&inst, buffer, &vec->z, kEntryZ, extraOffset);
}

mlNetPosType_s& TypeOf(const app::appScene_s* scene) {
  return mlNetPosGetData()->types[mlNetPosTypeIndex(scene)];
}

}  // namespace

mlNetPosData_s* mlNetPosGetData() {
  if (g_netPosData == nullptr) {
    g_netPosData = New<mlNetPosData_s>();
  }
  return g_netPosData;
}

uint32_t mlNetPosTypeIndex(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return 0;
  }
  return mlNetPosGetData()->typeOfScene[app::TrapAreaLike(app::appSceneGetThreadId(scene))];
}

// mlNetPosInitDataTable(): the four position types set up: x and z in 15 bits, y in 13, over -100000..100000; the full
// precision form with x and z as 32 bit binary; the moved flags as 0..1; unset bounds; then each type's tolerance.
// Every app scene uses type 0 except 1 (type 1), 33 (type 2) and 34 (type 3).
void mlNetPosInitDataTable() {
  mlNetPosData_s& data = *mlNetPosGetData();
  for (int i = 0; i < kNetPosTypes; ++i) {
    net::netPackEntry_s* pos = data.posEntries[i];
    net::netPackEntry_s* fullXZ = data.posFullXZEntries[i];
    net::netPackEntry_s* moved = data.movedEntries[i];
    SetupEntry(pos[kEntryX], net::netPackValueType_Float, kHorizontalBits, kFarNegative, kFarPositive, 0u);
    SetupEntry(pos[kEntryZ], net::netPackValueType_Float, kHorizontalBits, kFarNegative, kFarPositive, 0u);
    SetupEntry(pos[kEntryY], net::netPackValueType_Float, kVerticalBits, kFarNegative, kFarPositive, 0u);
    SetupEntry(fullXZ[kEntryX], net::netPackValueType_Binary, kBinaryBits, 0.0f, 0.0f, 0u);
    SetupEntry(fullXZ[kEntryZ], net::netPackValueType_Binary, kBinaryBits, 0.0f, 0.0f, 0u);
    SetupEntry(fullXZ[kEntryY], net::netPackValueType_Float, kVerticalBits, kFarNegative, kFarPositive, 0u);
    for (int axis = 0; axis < kNetPosAxes; ++axis) {
      SetupEntry(moved[axis], net::netPackValueType_U32, 0u, 0.0f, 0.0f, 1u);
    }
    mlNetPosType_s& type = data.types[i];
    InstInit(type.pos, pos, kNetPosAxes);
    InstInit(type.posFullXZ, fullXZ, kNetPosAxes);
    InstInit(type.moved, moved, kNetPosAxes);
    type.boundsState = 0;
    type.boundsMin = {kFarNegative, kFarNegative, kFarNegative};
    type.boundsMax = {kFarPositive, kFarPositive, kFarPositive};
    mlNetVecTypeSetTolerance(static_cast<uint32_t>(i));
  }
  std::memset(data.typeOfScene, 0, sizeof(data.typeOfScene));
  data.typeOfScene[1] = 1;
  data.typeOfScene[33] = 2;
  data.typeOfScene[34] = 3;
}
DETIP_NATIVE(sub_82247C68, mlNetPosInitDataTable);

// mlNetPosAlertOfNewBackground(min, max, scene): the bounds of the scene's position type grown to hold the background
// min..max, with a margin of 1 (232 below and 50 above in y), the first time reset from unset; the float entries'
// ranges set to the bounds and the tolerances worked out again. Only once per type: nothing for type 0, a type whose
// bounds are set, or a type whose bounds are fixed (below 0, which skips the reset).
void mlNetPosAlertOfNewBackground(const mlVec* min, const mlVec* max, const app::appScene_s* scene) {
  if (scene == nullptr) {
    return;
  }
  const uint32_t index = mlNetPosTypeIndex(scene);
  if (index == 0) {
    return;
  }
  mlNetPosType_s& type = mlNetPosGetData()->types[index];
  const int32_t state = type.boundsState;
  if (state > 0) {
    return;
  }
  if (state == 0) {
    type.boundsMin = {kFarPositive, kFarPositive, kFarPositive};
    type.boundsMax = {kFarNegative, kFarNegative, kFarNegative};
  }
  type.boundsMin = Min(type.boundsMin, *min - mlVec{1.0f, kBelowGround, 1.0f});
  type.boundsMax = Max(type.boundsMax, *max + mlVec{1.0f, kAboveGround, 1.0f});
  UpdateFieldFloat(type.pos, kEntryX, kHorizontalBits, type.boundsMin.x, type.boundsMax.x);
  UpdateFieldFloat(type.pos, kEntryY, kVerticalBits, type.boundsMin.y, type.boundsMax.y);
  UpdateFieldFloat(type.pos, kEntryZ, kHorizontalBits, type.boundsMin.z, type.boundsMax.z);
  UpdateFieldFloat(type.posFullXZ, kEntryY, kVerticalBits, type.boundsMin.y, type.boundsMax.y);
  mlNetVecTypeSetTolerance(index);
  mlNetVecTypeSetTolerance(index);
  type.boundsState = 1;
}
DETIP_NATIVE(sub_82247F98, mlNetPosAlertOfNewBackground);

// mlNetPosCompressTo(buffer, vec, extraOffset, scene, fullXZPrecision): vec packed into buffer by the scene's position
// type. Returns the bits it takes: 77 with fullXZPrecision, else 43.
uint32_t mlNetPosCompressTo(uint8_t* buffer, const mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision) {
  mlNetPosType_s& type = TypeOf(scene);
  if (fullXZPrecision != 0) {
    PackPositionTo(type.posFullXZ, buffer, vec, extraOffset);
    return kPosBitsFullXZ;
  }
  PackPositionTo(type.pos, buffer, vec, extraOffset);
  return kPosBits;
}
DETIP_NATIVE(sub_822482C8, mlNetPosCompressTo);

// mlNetPosCompressFrom(buffer, vec, extraOffset, scene, fullXZPrecision): vec unpacked from buffer, as
// mlNetPosCompressTo packed it. Returns the bits it took.
uint32_t mlNetPosCompressFrom(const uint8_t* buffer, mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision) {
  mlNetPosType_s& type = TypeOf(scene);
  if (fullXZPrecision != 0) {
    PackPositionFrom(type.posFullXZ, buffer, vec, extraOffset);
    return kPosBitsFullXZ;
  }
  PackPositionFrom(type.pos, buffer, vec, extraOffset);
  return kPosBits;
}
DETIP_NATIVE(sub_822483F0, mlNetPosCompressFrom);

// mlNetVecCompressTo(v, origin, toleranceX, toleranceY, toleranceZ, buffer, extraOffset, scene) (name proposed, the
// sender of mlNetVecCompressedBits): v packed into buffer by the scene's position type: a moved flag per axis (outside
// the -0.1..0.1 dead zone), then only the moved components. origin and the tolerances are not read; the dead zone test
// is given the origin. Returns the bits written.
uint32_t mlNetVecCompressTo(const mlVec* v, [[maybe_unused]] const mlVec* origin, [[maybe_unused]] float toleranceX, [[maybe_unused]] float toleranceY, [[maybe_unused]] float toleranceZ, uint8_t* buffer, uint32_t extraOffset, const app::appScene_s* scene) {
  const uint32_t index = mlNetPosTypeIndex(scene);
  Moved moved = {};
  mlNetVecOutsideDeadZone(v, &kOrigin, &moved.x, &moved.y, &moved.z);
  mlNetPosType_s& type = mlNetPosGetData()->types[index];
  net::netPackInstCompressTo(&type.moved, buffer, &moved.x, kEntryX, extraOffset);
  net::netPackInstCompressTo(&type.moved, buffer, &moved.y, kEntryY, extraOffset);
  net::netPackInstCompressTo(&type.moved, buffer, &moved.z, kEntryZ, extraOffset);
  uint32_t bits = type.moved.sizeInBits;
  const auto component = [&](uint32_t isMoved, float value, int entryIndex) {
    if (isMoved == 0u) {
      return;
    }
    const net::netPackEntry_s& entry = type.pos.firstEntry[entryIndex];
    mlNetCompressFloatTo(buffer, value, entry.min.floatValue, entry.range.floatValue, bits + extraOffset, entry.mask, entry.sizeInBits);
    bits += entry.sizeInBits;
  };
  component(moved.x, v->x, kEntryX);
  component(moved.y, v->y, kEntryY);
  component(moved.z, v->z, kEntryZ);
  return bits;
}
DETIP_NATIVE(sub_82248518, mlNetVecCompressTo);

// mlNetVecCompressFrom(v, origin, buffer, extraOffset, scene) (name proposed): v unpacked from buffer, as
// mlNetVecCompressTo packed it; a component not sent is 0. origin is not read. Returns the bits read. (The original
// reads the flags into locals it leaves uninitialised; they are cleared here.)
uint32_t mlNetVecCompressFrom(mlVec* v, [[maybe_unused]] const mlVec* origin, const uint8_t* buffer, uint32_t extraOffset, const app::appScene_s* scene) {
  const uint32_t index = mlNetPosTypeIndex(scene);
  Moved moved = {};
  mlNetPosType_s& type = mlNetPosGetData()->types[index];
  net::netPackInstCompressFrom(&type.moved, buffer, &moved.x, kEntryX, extraOffset);
  net::netPackInstCompressFrom(&type.moved, buffer, &moved.y, kEntryY, extraOffset);
  net::netPackInstCompressFrom(&type.moved, buffer, &moved.z, kEntryZ, extraOffset);
  uint32_t bits = type.moved.sizeInBits;
  const auto component = [&](uint32_t isMoved, float& value, int entryIndex) {
    if (isMoved == 0u) {
      value = 0.0f;
      return;
    }
    const net::netPackEntry_s& entry = type.pos.firstEntry[entryIndex];
    mlNetDecompressFloat(buffer, &value, entry.min.floatValue, entry.range.floatValue, bits + extraOffset, entry.mask, entry.sizeInBits);
    bits += entry.sizeInBits;
  };
  component(moved.x, v->x, kEntryX);
  component(moved.y, v->y, kEntryY);
  component(moved.z, v->z, kEntryZ);
  return bits;
}
DETIP_NATIVE(sub_822486E8, mlNetVecCompressFrom);

// mlNetPosXZCompressTo(buffer, vec, extraOffset, scene, fullXZPrecision): x and z of vec packed into buffer by the
// scene's position type. Returns the bits they take: 64 with fullXZPrecision, else 30.
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision) {
  mlNetPosType_s& type = TypeOf(scene);
  const net::netPackInst_s& inst = fullXZPrecision != 0 ? type.posFullXZ : type.pos;
  net::netPackInstCompressTo(&inst, buffer, &vec->x, kEntryX, extraOffset);
  net::netPackInstCompressTo(&inst, buffer, &vec->z, kEntryZ, extraOffset);
  return fullXZPrecision != 0 ? kPosXZBitsFullXZ : kPosXZBits;
}
DETIP_NATIVE(sub_822489B0, mlNetPosXZCompressTo);

// mlNetPosXZCompressFrom(buffer, vec, extraOffset, scene, fullXZPrecision): x and z of vec unpacked from buffer, as
// mlNetPosXZCompressTo packed them, and y set to 0. Returns the bits they took.
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision) {
  mlNetPosType_s& type = TypeOf(scene);
  vec->y = 0.0f;
  const net::netPackInst_s& inst = fullXZPrecision != 0 ? type.posFullXZ : type.pos;
  net::netPackInstCompressFrom(&inst, buffer, &vec->x, kEntryX, extraOffset);
  net::netPackInstCompressFrom(&inst, buffer, &vec->z, kEntryZ, extraOffset);
  return fullXZPrecision != 0 ? kPosXZBitsFullXZ : kPosXZBits;
}
DETIP_NATIVE(sub_82248AA8, mlNetPosXZCompressFrom);

}  // namespace detip::native::ml
