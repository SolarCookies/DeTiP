// net_pack_common_do, native: the dynamic object packs: an object's game id, size, definition id and parameters asset,
// as the master sends them and the master and slave read them.

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"

namespace detip::native::net {

namespace {

// The do packs' entries (0x82BF0FB0, 0x82BF0F7C, 0x82BF1018, 0x82BF10E8 and 0x82BF11B8).
constexpr netPackEntry_s kCompleteWithSizeEntries[] = {BinaryEntry(21), U32Entry(0u, 64000u)};
constexpr netPackEntry_s kWithSizeNoIdEntries[] = {U32Entry(0u, 64000u)};
constexpr netPackEntry_s kWithSizeAndObjDefIdNoIdEntries[] = {U32Entry(0u, 64000u), BinaryEntry(2), U32Entry(0u, 511u)};
constexpr netPackEntry_s kMasterEntries[] = {BinaryEntry(21), U32Entry(0u, 64000u), U32Entry(0u, 511u), U32Entry(0u, 4294967295u)};
constexpr netPackEntry_s kSlaveEntries[] = {BinaryEntry(21), U32Entry(0u, 64000u), BinaryEntry(2), U32Entry(0u, 511u), U32Entry(0u, 4294967295u)};

// An id with no game id: 0, no key, the bytes at +3 and +4 cleared.
void ClearId(obj::gameIdComplete_s* id) {
  id->id = 0;
  id->key = 0xFF;
  id->unknown_03 = 0;
  id->save = 0;
}

}  // namespace

// netPackCommonDoInitDataTable(): the five do packs. (IDA names this netPackCommonAvatarInitDataTable.)
void netPackCommonDoInitDataTable() {
  netPackCommonWorkspace_s* workspace = netPackCommonGetWorkspace();
  netPackInstInit(&workspace->doCompleteWithSize, kCompleteWithSizeEntries);
  netPackInstInit(&workspace->doWithSizeNoId, kWithSizeNoIdEntries);
  netPackInstInit(&workspace->doWithSizeAndObjDefIdNoId, kWithSizeAndObjDefIdNoIdEntries);
  netPackInstInit(&workspace->doWithSizeAndObjDefIdAndParamsAidMaster, kMasterEntries);
  netPackInstInit(&workspace->doWithSizeAndObjDefIdAndParamsAidSlave, kSlaveEntries);
}
DETIP_NATIVE(sub_8224D4E8, netPackCommonDoInitDataTable);

// netPackCommonDoWithSizeAndObjDefIdNoIdFrom(buffer, id, size, defId, extraOffset, convertToLocal): the size and the
// definition id read; id, when given, cleared to no id. Returns the pack's bits.
uint32_t netPackCommonDoWithSizeAndObjDefIdNoIdFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t extraOffset, [[maybe_unused]] int32_t convertToLocal) {
  if (id != nullptr) {
    ClearId(id);
  }
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdNoId;
  netPackInstCompressFrom(pack, buffer, size, 0u, extraOffset);
  netPackInstCompressFrom(pack, buffer, defId, 2u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224D640, netPackCommonDoWithSizeAndObjDefIdNoIdFrom);

// netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(buffer, obj, size, extraOffset, global): the object's global
// game id, then size, its definition id and its parameters asset hash (the aid's first word). Returns the pack's bits
// (the id's not counted).
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(uint8_t* buffer, const obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, [[maybe_unused]] int32_t global) {
  netPackCommonAvatarTo(buffer, &obj->_id.complete, extraOffset, 1u);
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidMaster;
  netPackInstCompressTo(pack, buffer, &size, 1u, extraOffset);
  const uint32_t defId = obj->defId;
  netPackInstCompressTo(pack, buffer, &defId, 2u, extraOffset);
  netPackInstCompressTo(pack, buffer, obj->objParamsAid, 3u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224D6B8, netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo);

// netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom(buffer, id, size, defId, objParamsAidHash, extraOffset,
// convertToLocal): the master pack read: the global game id, size, definition id and parameters asset hash. Returns
// the pack's bits.
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, [[maybe_unused]] int32_t convertToLocal) {
  netPackCommonAvatarFrom(buffer, id, extraOffset, 1u);
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidMaster;
  netPackInstCompressFrom(pack, buffer, size, 1u, extraOffset);
  netPackInstCompressFrom(pack, buffer, defId, 2u, extraOffset);
  netPackInstCompressFrom(pack, buffer, objParamsAidHash, 3u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224D748, netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERFrom);

// netPackCommonDoWithSizeAndObjDefIdAndParamsAidSLAVEFrom(buffer, id, size, defId, objParamsAidHash, extraOffset,
// convertToLocal): the slave pack read, as the master's with its fields at 1, 3 and 4. Returns the pack's bits.
uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidSLAVEFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t* size, uint32_t* defId, uint32_t* objParamsAidHash, uint32_t extraOffset, [[maybe_unused]] int32_t convertToLocal) {
  netPackCommonAvatarFrom(buffer, id, extraOffset, 1u);
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidSlave;
  netPackInstCompressFrom(pack, buffer, size, 1u, extraOffset);
  netPackInstCompressFrom(pack, buffer, defId, 3u, extraOffset);
  netPackInstCompressFrom(pack, buffer, objParamsAidHash, 4u, extraOffset);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224D7D0, netPackCommonDoWithSizeAndObjDefIdAndParamsAidSLAVEFrom);

}  // namespace detip::native::net
