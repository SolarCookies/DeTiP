#pragma once

// platform, native: the Xbox network types the game's pending headers name under platform::online: the box's title
// address (XNADDR) and the net pack layout (the same as net::netPack*, game/net/net_types.h; the forwarding functions
// in game/net/net_pack/net_pack_access.cpp take these and hand net's own on). One definition here, which those headers
// include.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::platform::online {

// The box's title address (XNADDR, 36 bytes), as XNetGetTitleXnAddr (sub_829387B0) fills it.
struct XnAddr_s {
  uint8_t bytes[36];
};

// netPackValue_s, netPackEntry_s and netPackInst_s: a net pack's value range, one value of a pack and the pack (the
// layout of game/net/net_types.h).
struct netPackValue_s {
  float floatValue;
  uint32_t intValue;
  uint32_t u32Value;
};

struct netPackEntry_s {
  uint32_t type;  // netPackValueType_e
  uint32_t sizeInBits;
  uint32_t mask;
  uint32_t indexInBits;
  netPackValue_s min;
  netPackValue_s max;
  netPackValue_s range;
};

struct netPackInst_s {
  uint32_t numOfEntries;
  Ptr<netPackEntry_s> firstEntry;  // [numOfEntries]
  uint32_t sizeInBits;
  uint32_t sizeInBytes;
};

static_assert(sizeof(XnAddr_s) == 36 && sizeof(netPackEntry_s) == 52);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(netPackInst_s) == 0x10);
#endif

}  // namespace detip::native::platform::online
