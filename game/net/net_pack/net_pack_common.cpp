// net_pack_common, native: the common pack tables (session key, scene id and the single field packs), the start up of
// every common table, and a pack instance's values written to a bit stream.

#include <cstring>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/net/net_pending.h"
#include "game/net/net_support.h"
#include "ml/ml_net.h"

namespace detip::native::net {

namespace {

netPackCommonWorkspace_s g_netPackCommon;

// The single field packs' entries (0x82BF006C, 0x82BF02B4, 0x82BF0BA0, 0x82BF0BD4, 0x82BF0C08 and 0x82BF0C3C).
constexpr netPackEntry_s kSceneControllerEntries[] = {BinaryEntry(21)};
constexpr netPackEntry_s kSessionKeyEntries[] = {IntEntry(-2, 4)};
constexpr netPackEntry_s kSceneIdEntries[] = {IntEntry(0, 2)};
constexpr netPackEntry_s kStateIdEntries[] = {U32Entry(0u, 156u)};
constexpr netPackEntry_s kSingle4Entries[] = {U32Entry(0u, 1253u)};
constexpr netPackEntry_s kSingle5Entries[] = {U32Entry(0u, 49u)};

// The input packs' entries (0x82BF0E78: the stick's x and y magnitudes, then their signs; 0x82BF0F48: a button).
constexpr netPackEntry_s kInputStickEntries[] = {FloatEntry(6, 0.0f, 1.0f), FloatEntry(6, 0.0f, 1.0f), U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kInputButtonEntries[] = {U32Entry(0u, 1u)};

// The local user's session key group.
constexpr uint32_t kLocalSessionKeyGroup = 101;
constexpr int32_t kNoKey = -1;

}  // namespace

netPackCommonWorkspace_s* netPackCommonGetWorkspace() {
  return &g_netPackCommon;
}

// netPackCommonInitDataTable(): the common packs, then the avatar, do, input (inlined) and obj tables.
void netPackCommonInitDataTable() {
  netPackCommonWorkspace_s* workspace = &g_netPackCommon;
  netPackInstInit(&workspace->sceneController, kSceneControllerEntries);
  netPackInstInit(&workspace->sessionKey, kSessionKeyEntries);
  netPackInstInit(&workspace->sceneId, kSceneIdEntries);
  netPackInstInit(&workspace->stateId, kStateIdEntries);
  netPackInstInit(&workspace->single4, kSingle4Entries);
  netPackInstInit(&workspace->single5, kSingle5Entries);
  netPackCommonAvatarInitDataTable();
  netPackCommonDoInitDataTable();
  netPackInstInit(&workspace->inputStick, kInputStickEntries);
  netPackInstInit(&workspace->inputButton, kInputButtonEntries);
  netPackCommonObjInitDataTable();
}
DETIP_NATIVE(sub_8224E5E0, netPackCommonInitDataTable);

// netPackCommonCompressLocalSessionKeyTo(buffer, extraOffset) (name proposed; IDA has it as
// netPackPinataCompressSupportPinataTagTo): the session key of the local user, -1 when it is not signed in, written as
// netPackCommonCompressSessionKeyTo does. Returns the bits it takes.
uint32_t netPackCommonCompressLocalSessionKeyTo(uint8_t* buffer, uint32_t extraOffset) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  int32_t key = kNoKey;
  if (live::liveUserGroupIsUserSet(user) != 0) {
    key = static_cast<int32_t>(live::liveUserGroupGetSessionKey(user, kLocalSessionKeyGroup));
  }
  const uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const netPackInst_s* pack = &g_netPackCommon.sessionKey;
  netPackInstCompressTo(pack, buffer, &value, 0u, extraOffset);
  return EntryBits(pack);
}
DETIP_NATIVE(sub_8224E7C8, netPackCommonCompressLocalSessionKeyTo);

// netPackCommonCompressSessionKeyTo(buffer, key, extraOffset): the session key written (sign extended). Returns the
// bits it takes.
uint32_t netPackCommonCompressSessionKeyTo(uint8_t* buffer, uint32_t key, uint32_t extraOffset) {
  const uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const netPackInst_s* pack = &g_netPackCommon.sessionKey;
  netPackInstCompressTo(pack, buffer, &value, 0u, extraOffset);
  return EntryBits(pack);
}
DETIP_NATIVE(sub_8224E870, netPackCommonCompressSessionKeyTo);

// netPackCommonCompressSessionKeyFrom(buffer, key, extraOffset): the session key read into the byte at key. Returns
// the bits it took.
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t extraOffset) {
  uint32_t value = 0u;
  const netPackInst_s* pack = &g_netPackCommon.sessionKey;
  netPackInstCompressFrom(pack, buffer, &value, 0u, extraOffset);
  *key = static_cast<uint8_t>(value);
  return EntryBits(pack);
}
DETIP_NATIVE(sub_8224E8C8, netPackCommonCompressSessionKeyFrom);

// netPackCommonCompressSceneIdFrom(buffer, id, extraOffset): the app scene id read into the byte at id. Returns the
// bits it took.
uint32_t netPackCommonCompressSceneIdFrom(const uint8_t* buffer, uint8_t* id, uint32_t extraOffset) {
  uint32_t value = 0u;
  const netPackInst_s* pack = &g_netPackCommon.sceneId;
  netPackInstCompressFrom(pack, buffer, &value, 0u, extraOffset);
  const uint32_t bits = EntryBits(pack);
  *id = static_cast<uint8_t>(value);
  return bits;
}
DETIP_NATIVE(sub_8224E930, netPackCommonCompressSceneIdFrom);

// netPackInstCompressTo(pack, buffer, data, index, extraOffset): entry index of pack written from data to buffer at its
// bit offset plus extraOffset. An int is clamped into its min..max (signed) and sent less min in the top bits; a u32
// and a float go through the maths library; a binary entry sends the top bits of data's words; an unknown type writes
// nothing.
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset) {
  if (pack->firstEntry == nullptr) {
    return;  // a pack nothing sets up: retail reads its entry from low memory, an int of no bits
  }
  const netPackEntry_s& entry = pack->firstEntry[index];
  switch (entry.type) {
    case netPackValueType_Int: {
      const uint32_t bit = entry.indexInBits + extraOffset;
      const int32_t min = static_cast<int32_t>(entry.min.intValue);
      const int32_t max = static_cast<int32_t>(entry.range.intValue + static_cast<uint32_t>(min));
      int32_t value = static_cast<int32_t>(LoadDataWord(data));
      const uint32_t size = entry.sizeInBits;
      if (value < min) {
        value = min;
      } else if (value > max) {
        value = max;
      }
      StagedWord bits;
      bits.Store(0, ShiftLeftWord(static_cast<uint32_t>(value) - static_cast<uint32_t>(min), 32u - size));
      ml::mlNetCompressBlob(bits.bytes, 0u, buffer, bit, size);
      return;
    }
    case netPackValueType_U32:
      ml::mlNetCompressIntTo(buffer, LoadDataWord(data), entry.min.u32Value, entry.range.u32Value, entry.indexInBits + extraOffset, entry.mask, entry.sizeInBits);
      return;
    case netPackValueType_Tag:
      netPackTagTo(buffer, static_cast<int32_t>(LoadDataWord(data)), entry.indexInBits + extraOffset);
      return;
    case netPackValueType_Float: {
      float value;
      std::memcpy(&value, data, sizeof(value));
      ml::mlNetCompressFloatTo(buffer, value, entry.min.floatValue, entry.range.floatValue, entry.indexInBits + extraOffset, entry.mask, entry.sizeInBits);
      return;
    }
    case netPackValueType_Binary:
      BinaryTo(data, buffer, entry.indexInBits + extraOffset, entry.sizeInBits);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8224E998, netPackInstCompressTo);

}  // namespace detip::native::net
