#pragma once

// ml_net, native: positions and rotations packed for the network (stage 1 game/ml/ml_net/): the per scene position
// tables and the rotation packs.
//
// Each scene picks one of four position types by its app scene id. A position type packs a position's x, z and y (its
// entries are stored in that order), the same with x and z sent whole, and per axis a flag that the component is
// outside the dead zone. Stage 1's maths wave reads the same 88 byte type records as mlNetVecType_s
// (stage 1 ml/ml_net.cpp): their entries' types, sizes and ranges are its components' modes, bits and extents.

#include <cstddef>
#include <cstdint>

#include "game/net/net_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ml {

// One position type (name proposed): how a position is packed, and the bounds its float range comes from.
struct mlNetPosType_s {
  net::netPackInst_s pos;
  net::netPackInst_s posFullXZ;  // x and z sent whole as binary
  net::netPackInst_s moved;
  int32_t boundsState;  // 0 until a background sets the bounds, then 1; below 0 the bounds are fixed
  float tolerance[3];
  mlVec boundsMin;
  mlVec boundsMax;
};

inline constexpr int kNetPosTypes = 4;
inline constexpr int kNetPosAxes = 3;
inline constexpr int kNetPosScenes = 49;

// The position tables (name proposed; 0x82C4DC50 on the guest): the entries of every type, the types, and a type per
// app scene id. The packs point at the entries, so the tables live in the native allocator (mlNetPosGetData).
struct mlNetPosData_s {
  net::netPackEntry_s posEntries[kNetPosTypes][kNetPosAxes];
  net::netPackEntry_s posFullXZEntries[kNetPosTypes][kNetPosAxes];
  net::netPackEntry_s movedEntries[kNetPosTypes][kNetPosAxes];
  mlNetPosType_s types[kNetPosTypes];
  uint8_t typeOfScene[kNetPosScenes];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(mlNetPosType_s) == 88 && offsetof(mlNetPosData_s, types) == 0x750 && offsetof(mlNetPosData_s, typeOfScene) == 0x8B0);
#endif

// The entries of a position type, by axis.
inline constexpr int kEntryX = 0;
inline constexpr int kEntryZ = 1;
inline constexpr int kEntryY = 2;

// The position tables, made the first time they are asked for.
mlNetPosData_s* mlNetPosGetData();

// The position type index of a scene (appSceneGetThreadId, inlined): 0 for no scene, else the type of its app scene id.
uint32_t mlNetPosTypeIndex(const app::appScene_s* scene);

void mlNetPosInitDataTable();
void mlNetPosAlertOfNewBackground(const mlVec* min, const mlVec* max, const app::appScene_s* scene);
uint32_t mlNetPosCompressTo(uint8_t* buffer, const mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision);
uint32_t mlNetPosCompressFrom(const uint8_t* buffer, mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision);
uint32_t mlNetVecCompressTo(const mlVec* v, const mlVec* origin, float toleranceX, float toleranceY, float toleranceZ, uint8_t* buffer, uint32_t extraOffset, const app::appScene_s* scene);
uint32_t mlNetVecCompressFrom(mlVec* v, const mlVec* origin, const uint8_t* buffer, uint32_t extraOffset, const app::appScene_s* scene);
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* vec, uint32_t extraOffset, const app::appScene_s* scene, int32_t fullXZPrecision);

// The rotation packing (Me_106 in the beta, name proposed; 0x83D3CAB4 on the guest): the pitch, yaw and roll pack, the
// yaw only pack (netMainInit sets both up), and the wrapped angles staged for packing.
struct mlNetRotData_s {
  net::netPackInst_s rot;
  net::netPackInst_s yaw;
  float angles[3];  // pitch, yaw, roll
};

mlNetRotData_s* mlNetRotGetData();
net::netPackInst_s* mlNetRotGetPack();
net::netPackInst_s* mlNetRotGetYawPack();

uint32_t mlNetRotCompressTo(uint8_t* buffer, const mlRot_s* rot, uint32_t extraOffset);
uint32_t mlNetRotCompressFrom(const uint8_t* buffer, mlRot_s* rot, uint32_t extraOffset);
uint32_t mlNetRotCompressYawTo(uint8_t* buffer, float yaw, uint32_t extraOffset);

}  // namespace detip::native::ml
