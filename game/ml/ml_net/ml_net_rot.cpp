// ml_net_rot, native: rotations packed for the network, each angle wrapped to -pi..pi.

#include "core/native.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "ml/ml_fpu.h"

namespace detip::native::ml {

namespace {

mlNetRotData_s g_netRotData;

}  // namespace

mlNetRotData_s* mlNetRotGetData() {
  return &g_netRotData;
}

net::netPackInst_s* mlNetRotGetPack() {
  return &g_netRotData.rot;
}

net::netPackInst_s* mlNetRotGetYawPack() {
  return &g_netRotData.yaw;
}

// mlNetRotCompressTo(buffer, rot, extraOffset): rot's pitch, yaw and roll, each wrapped to -pi..pi, packed into
// buffer. Returns the bits they take.
uint32_t mlNetRotCompressTo(uint8_t* buffer, const mlRot_s* rot, uint32_t extraOffset) {
  mlNetRotData_s& data = g_netRotData;
  data.angles[0] = ml::angle::ModPI(rot->p);
  data.angles[1] = ml::angle::ModPI(rot->y);
  data.angles[2] = ml::angle::ModPI(rot->r);
  net::netPackInstCompressTo(&data.rot, buffer, &data.angles[0], 0u, extraOffset);
  net::netPackInstCompressTo(&data.rot, buffer, &data.angles[1], 1u, extraOffset);
  net::netPackInstCompressTo(&data.rot, buffer, &data.angles[2], 2u, extraOffset);
  return data.rot.sizeInBits;
}
DETIP_NATIVE(sub_82248DA8, mlNetRotCompressTo);

// mlNetRotCompressFrom(buffer, rot, extraOffset): rot's pitch, yaw and roll unpacked from buffer. Returns the bits
// they took.
uint32_t mlNetRotCompressFrom(const uint8_t* buffer, mlRot_s* rot, uint32_t extraOffset) {
  mlNetRotData_s& data = g_netRotData;
  net::netPackInstCompressFrom(&data.rot, buffer, &rot->p, 0u, extraOffset);
  net::netPackInstCompressFrom(&data.rot, buffer, &rot->y, 1u, extraOffset);
  net::netPackInstCompressFrom(&data.rot, buffer, &rot->r, 2u, extraOffset);
  return data.rot.sizeInBits;
}
DETIP_NATIVE(sub_82248E98, mlNetRotCompressFrom);

// mlNetRotCompressYawTo(buffer, yaw, extraOffset): yaw, wrapped to -pi..pi, packed into buffer. Returns the bits it
// takes.
uint32_t mlNetRotCompressYawTo(uint8_t* buffer, float yaw, uint32_t extraOffset) {
  mlNetRotData_s& data = g_netRotData;
  data.angles[1] = ml::angle::ModPI(yaw);
  net::netPackInstCompressTo(&data.yaw, buffer, &data.angles[1], 0u, extraOffset);
  return data.yaw.sizeInBits;
}
DETIP_NATIVE(sub_82248F10, mlNetRotCompressYawTo);

}  // namespace detip::native::ml
