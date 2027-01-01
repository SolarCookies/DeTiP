#pragma once

// net, native: the pack types (stage 1 game/ml/ml_net/ml_net.h and game/net/net_types.h). A pack instance packs a fixed
// list of entries into a bit stream, each a value of a type with a size in bits and a range; the entries are laid end
// to end, so each has a bit offset into the pack.
//
// On the guest each pack table points its instances at entries in the data section and works the entries out in place
// (meNetPackSetValues, meNetPackRecalculateBitOffsets). Natively the constant entries are kept as constexpr tables
// (IntEntry and the rest below, their values read from the retail data), and netPackInstInit gives the instance its own
// copy in the native allocator before working it out, so the instance can point at it in both pointer modes.
//
// The net sync's dead reckoning record (netDeadReckoningInst_s) is laid out in game/actor/actor_types.h, which had it
// first; game/net/net_deadreckoning.h uses that one.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::net {

enum netPackValueType_e : uint32_t {
  netPackValueType_Int = 0,
  netPackValueType_U32 = 1,
  netPackValueType_Float = 2,
  netPackValueType_Binary = 3,
  netPackValueType_Tag = 4,  // native only: a pinata tag (TagEntry)
};

// netPackValue_s: an entry's min, max or range, read as the entry's type says.
struct netPackValue_s {
  float floatValue;
  uint32_t intValue;
  uint32_t u32Value;
};

// netPackEntry_s: one value of a pack. Ints and u32s get their size from the range; floats and binaries keep the size
// they were given.
struct netPackEntry_s {
  uint32_t type;  // netPackValueType_e
  uint32_t sizeInBits;
  uint32_t mask;
  uint32_t indexInBits;  // the entry's bit offset in the pack
  netPackValue_s min;
  netPackValue_s max;
  netPackValue_s range;
};

// netPackInst_s: a pack instance over its entries.
struct netPackInst_s {
  uint32_t numOfEntries;
  Ptr<netPackEntry_s> firstEntry;  // [numOfEntries]
  uint32_t sizeInBits;
  uint32_t sizeInBytes;
};

static_assert(sizeof(netPackEntry_s) == 52);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(netPackInst_s) == 0x10);
#endif

// The constant entries as the retail data has them: type, min and max (and the size of a float or a binary); the mask,
// bit offset and range are worked out by netPackInstInit.
constexpr netPackEntry_s IntEntry(int32_t min, int32_t max) {
  netPackEntry_s entry{};
  entry.type = netPackValueType_Int;
  entry.min.intValue = static_cast<uint32_t>(min);
  entry.max.intValue = static_cast<uint32_t>(max);
  return entry;
}

constexpr netPackEntry_s U32Entry(uint32_t min, uint32_t max) {
  netPackEntry_s entry{};
  entry.type = netPackValueType_U32;
  entry.min.u32Value = min;
  entry.max.u32Value = max;
  return entry;
}

// Native only: a pinata tag. The original's entry is a u32 of 0 to 2260 in 12 bits; the same 12 bits hold the ids of the
// mods' tags after it (tags::kMaxEnd), so the entry is laid out as the original's and takes any tag there is.
inline constexpr uint32_t kTagEntryBits = 12;
constexpr netPackEntry_s TagEntry() {
  netPackEntry_s entry = U32Entry(0u, 2260u);
  entry.type = netPackValueType_Tag;
  return entry;
}

constexpr netPackEntry_s FloatEntry(uint32_t bits, float min, float max) {
  netPackEntry_s entry{};
  entry.type = netPackValueType_Float;
  entry.sizeInBits = bits;
  entry.min.floatValue = min;
  entry.max.floatValue = max;
  return entry;
}

constexpr netPackEntry_s BinaryEntry(uint32_t bits) {
  netPackEntry_s entry{};
  entry.type = netPackValueType_Binary;
  entry.sizeInBits = bits;
  return entry;
}

// The bits a game id takes in a pack (netPackCommonAvatarTo and From: save, id, key and user index).
inline constexpr uint32_t kGameIdBits = 21;

}  // namespace detip::native::net
