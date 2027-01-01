// net_pack, native: a pack instance's values read from a bit stream, and the per entry ranges, sizes and bit offsets
// every pack table is worked out with.

#include "game/net/net_pack.h"

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/net/net_support.h"
#include "game/tags/tags.h"
#include "game/tags/tags_raw.h"
#include "ml/ml_net.h"

namespace detip::native::net {

namespace {

static_assert(tags::kMaxEnd <= 1 << kTagEntryBits && tags::kSentinel == 2260);

// The largest tag a message may name: the original's 2260, or the last mod's.
uint32_t LargestTag() {
  return static_cast<uint32_t>(std::max(tags::kSentinel, tags::End() - 1));
}

}  // namespace

void netPackTagTo(uint8_t* buffer, int32_t tag, uint32_t bit) {
  ml::mlNetCompressIntTo(buffer, static_cast<uint32_t>(tag), 0u, LargestTag(), bit, MaskOfBits(kTagEntryBits), kTagEntryBits);
}

int32_t netPackTagFrom(const uint8_t* buffer, uint32_t bit) {
  uint32_t value = 0;
  ml::mlNetDecompressInt(buffer, &value, 0u, LargestTag(), bit, MaskOfBits(kTagEntryBits), kTagEntryBits);
  return static_cast<int32_t>(value);
}

uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

// netPackInstCompressFrom(pack, buffer, data, index, extraOffset): entry index of pack read from buffer at its bit
// offset plus extraOffset into data. An int is clamped into its min..max (signed); a u32 and a float are read through
// the maths library; a binary entry copies its bits to the top of data's words; an unknown type reads nothing. Natively a
// tag entry reads as the u32 it was, over the mods' tags too, and is told to tags_raw.
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset) {
  if (pack->firstEntry == nullptr) {
    std::memset(data, 0, sizeof(uint32_t));  // a pack nothing sets up: retail reads an int of no bits
    return;
  }
  const netPackEntry_s& entry = pack->firstEntry[index];
  switch (entry.type) {
    case netPackValueType_Int: {
      StagedWord bits;
      const uint32_t size = entry.sizeInBits;
      const int32_t range = static_cast<int32_t>(entry.range.intValue);
      const int32_t min = static_cast<int32_t>(entry.min.intValue);
      ml::mlNetCompressBlob(buffer, entry.indexInBits + extraOffset, bits.bytes, 0u, size);
      const int32_t max = static_cast<int32_t>(static_cast<uint32_t>(min) + static_cast<uint32_t>(range));
      int32_t value = static_cast<int32_t>(ShiftRightWord(bits.Load(0), 32u - size) + static_cast<uint32_t>(min));
      if (value < min) {
        value = min;
      } else if (value > max) {
        value = max;
      }
      StoreDataWord(data, static_cast<uint32_t>(value));
      return;
    }
    case netPackValueType_U32: {
      uint32_t value = LoadDataWord(data);
      ml::mlNetDecompressInt(buffer, &value, entry.min.u32Value, entry.range.u32Value, entry.indexInBits + extraOffset, entry.mask, entry.sizeInBits);
      StoreDataWord(data, value);
      return;
    }
    case netPackValueType_Tag: {
      const uint32_t bit = entry.indexInBits + extraOffset;
      const int32_t tag = netPackTagFrom(buffer, bit);
      tags::TracePackedTag(bit, tag);
      StoreDataWord(data, static_cast<uint32_t>(tag));
      return;
    }
    case netPackValueType_Float: {
      float value;
      std::memcpy(&value, data, sizeof(value));
      ml::mlNetDecompressFloat(buffer, &value, entry.min.floatValue, entry.range.floatValue, entry.indexInBits + extraOffset, entry.mask, entry.sizeInBits);
      std::memcpy(data, &value, sizeof(value));
      return;
    }
    case netPackValueType_Binary:
      BinaryFrom(buffer, entry.indexInBits + extraOffset, data, entry.sizeInBits);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8224EAE0, netPackInstCompressFrom);

// meNetPackSetValues(currentEntry): the entry's range from its min and max, its size in bits from the range (ints and
// u32s; a float keeps the size it was given), and its mask from its size.
void meNetPackSetValues(netPackEntry_s* currentEntry) {
  const uint32_t type = currentEntry->type;
  if (type < netPackValueType_U32) {
    const uint32_t range = currentEntry->max.intValue - currentEntry->min.intValue;
    currentEntry->range.intValue = range;
    currentEntry->sizeInBits = BitsFor(range);
  } else if (type == netPackValueType_U32 || type == netPackValueType_Tag) {
    const uint32_t range = currentEntry->max.u32Value - currentEntry->min.u32Value;
    currentEntry->range.u32Value = range;
    currentEntry->sizeInBits = BitsFor(range);
  } else if (type < netPackValueType_Binary) {
    currentEntry->range.floatValue = currentEntry->max.floatValue - currentEntry->min.floatValue;
  }
  currentEntry->mask = MaskOfBits(currentEntry->sizeInBits);
}
DETIP_NATIVE(sub_8224EC30, meNetPackSetValues);

// meNetPackRecalculateBitOffsets(pack): each entry's bit offset, the entries laid end to end, and the pack's size in
// bits and whole bytes.
void meNetPackRecalculateBitOffsets(netPackInst_s* pack) {
  pack->sizeInBits = 0u;
  pack->sizeInBytes = 0u;
  for (uint32_t i = 0; i < pack->numOfEntries; ++i) {
    netPackEntry_s& entry = pack->firstEntry[i];
    entry.indexInBits = pack->sizeInBits;
    pack->sizeInBits += entry.sizeInBits;
  }
  pack->sizeInBytes = (pack->sizeInBits + 7u) >> 3;
}
DETIP_NATIVE(sub_8224ECC0, meNetPackRecalculateBitOffsets);

// netPackInstInit (inlined on the guest): the guest points the pack at its entries in the data section and works them
// out in place; natively the pack gets a copy of the constant entries in the native allocator the first time (a pack
// set up again over another table gets a new copy), and the copy is worked out each time.
void netPackInstInit(netPackInst_s* pack, const netPackEntry_s* entries, uint32_t count) {
  netPackEntry_s* own = pack->firstEntry;
  if (own != nullptr && pack->numOfEntries != count) {
    DeleteArray(own);
    own = nullptr;
  }
  if (own == nullptr && count != 0) {
    own = NewArray<netPackEntry_s>(count);
  }
  for (uint32_t i = 0; i < count; ++i) {
    own[i] = entries[i];
  }
  pack->numOfEntries = count;
  pack->firstEntry = own;
  pack->sizeInBits = 0u;
  pack->sizeInBytes = 0u;
  for (uint32_t i = 0; i < count; ++i) {
    meNetPackSetValues(&own[i]);
  }
  meNetPackRecalculateBitOffsets(pack);
}

}  // namespace detip::native::net
