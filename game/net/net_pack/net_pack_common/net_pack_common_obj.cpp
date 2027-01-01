// net_pack_common_obj, native: the object packs: a game id written to a bit stream, an object with its size, and an
// object's size, definition id and parameters asset read back.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/net/net_pending.h"
#include "game/obj/obj_types.h"

namespace detip::native::net {

namespace {

// The obj packs' entries (0x82BF0C70, 0x82BF0CD8, 0x82BF0D40, 0x82BF0DA8 and 0x82BF0D0C).
constexpr netPackEntry_s kCompleteWithSizeEntries[] = {BinaryEntry(21), U32Entry(0u, 10112u)};
constexpr netPackEntry_s kWithSizeNoIdEntries[] = {U32Entry(0u, 10112u)};
constexpr netPackEntry_s kWithSizeAndObjDefIdNoIdEntries[] = {U32Entry(0u, 10112u), U32Entry(0u, 511u)};
constexpr netPackEntry_s kWithSizeAndObjDefIdAndParamsAidEntries[] = {BinaryEntry(21), U32Entry(0u, 10112u), U32Entry(0u, 511u), U32Entry(0u, 4294967295u)};
constexpr netPackEntry_s kExtraEntries[] = {U32Entry(0u, 133u)};

// The game id's fields in the game id pack.
constexpr uint32_t kGameIdField03 = 0;
constexpr uint32_t kGameIdId = 1;
constexpr uint32_t kGameIdKey = 2;
constexpr uint32_t kGameIdField04 = 3;

constexpr int32_t kNoGroup = -1;

}  // namespace

// netPackCommonAvatarTo(buffer, id, extraOffset, global): a game id written: the byte at +3, the id, the key and the
// byte at +4. A global id without a key takes the session key of its +4 byte's user in the local user group (none
// without a group). Returns the bits it takes, always 21.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global) {
  const uint8_t field04Byte = id->save;
  int32_t keyValue = static_cast<int8_t>(id->key);
  const uint32_t field03 = id->unknown_03;
  uint32_t key = static_cast<uint32_t>(keyValue);
  const uint32_t gameId = id->id;
  const uint32_t field04 = field04Byte;
  if (global != 0) {
    if (!(keyValue > -1)) {
      int32_t group = live::liveGetLocalUserGroup();
      if (group != kNoGroup) {
        group = static_cast<int32_t>(live::liveUserGroupGetSessionKey(static_cast<uint32_t>(group), field04Byte));
      }
      keyValue = group;
    }
    key = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(keyValue)));
  }
  const netPackInst_s* pack = game::gameIdGetPack();
  netPackInstCompressTo(pack, buffer, &field03, kGameIdField03, extraOffset);
  netPackInstCompressTo(pack, buffer, &gameId, kGameIdId, extraOffset);
  netPackInstCompressTo(pack, buffer, &key, kGameIdKey, extraOffset);
  netPackInstCompressTo(pack, buffer, &field04, kGameIdField04, extraOffset);
  return kGameIdBits;
}
DETIP_NATIVE(sub_822227E8, netPackCommonAvatarTo);

// netPackCommonObjInitDataTable(): the five obj packs. (IDA names this netPackCommonDoInitDataTable.)
void netPackCommonObjInitDataTable() {
  netPackCommonWorkspace_s* workspace = netPackCommonGetWorkspace();
  netPackInstInit(&workspace->objCompleteWithSize, kCompleteWithSizeEntries);
  netPackInstInit(&workspace->objWithSizeNoId, kWithSizeNoIdEntries);
  netPackInstInit(&workspace->objWithSizeAndObjDefIdNoId, kWithSizeAndObjDefIdNoIdEntries);
  netPackInstInit(&workspace->objWithSizeAndObjDefIdAndParamsAid, kWithSizeAndObjDefIdAndParamsAidEntries);
  netPackInstInit(&workspace->objExtra, kExtraEntries);
}
DETIP_NATIVE(sub_8224DB78, netPackCommonObjInitDataTable);

// netPackCommonObjWithSizeTo(buffer, obj, size, extraOffset, global): the object's global game id, then its size.
// Returns the pack's bits (the id's not counted).
uint32_t netPackCommonObjWithSizeTo(uint8_t* buffer, const obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, [[maybe_unused]] int32_t global) {
  netPackCommonAvatarTo(buffer, &obj->_id.complete, extraOffset, 1u);
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->objCompleteWithSize;
  netPackInstCompressTo(pack, buffer, &size, 1u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224DCC0, netPackCommonObjWithSizeTo);

// netPackCommonObjWithSizeAndObjDefIdAndParamsAidFrom(buffer, id, size, defId, objParamsAidHash, extraOffset,
// convertToLocal): the global game id, size, definition id and parameters asset hash read. Returns the pack's bits.
uint32_t netPackCommonObjWithSizeAndObjDefIdAndParamsAidFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, [[maybe_unused]] int32_t convertToLocal) {
  netPackCommonAvatarFrom(buffer, id, extraOffset, 1u);
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->objWithSizeAndObjDefIdAndParamsAid;
  netPackInstCompressFrom(pack, buffer, size, 1u, extraOffset);
  netPackInstCompressFrom(pack, buffer, defId, 2u, extraOffset);
  netPackInstCompressFrom(pack, buffer, objParamsAidHash, 3u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224DD30, netPackCommonObjWithSizeAndObjDefIdAndParamsAidFrom);

// netPackCommonObjWithSizeAndObjDefIdNoIdFrom(buffer, id, size, defId, extraOffset, convertToLocal): the size and the
// definition id read; id, when given, cleared to no id. Returns the pack's bits.
uint32_t netPackCommonObjWithSizeAndObjDefIdNoIdFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t extraOffset, [[maybe_unused]] int32_t convertToLocal) {
  if (id != nullptr) {
    id->id = 0;
    id->key = 0xFF;
    id->unknown_03 = 0;
    id->save = 0;
  }
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->objWithSizeAndObjDefIdNoId;
  netPackInstCompressFrom(pack, buffer, size, 0u, extraOffset);
  netPackInstCompressFrom(pack, buffer, defId, 1u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224DDB8, netPackCommonObjWithSizeAndObjDefIdNoIdFrom);

}  // namespace detip::native::net
