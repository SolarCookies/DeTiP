// net_sync_bif_dovegboost, native: a vegetable boost's and a vegetable's create packs, the version 1 dynamic object
// version: their mode. The linker placed the version 2 vegetable's unpack and the executes of the vegetable (all three
// versions) and the dynamic object boost here too.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 1 boost's and vegetable's pack entries (0x82BBEE24 and 0x82BBE944).
constexpr netPackEntry_s kVegBoostEntries[] = {U32Entry(0u, 4u)};
constexpr netPackEntry_s kVegetableEntries[] = {U32Entry(0u, 4u)};

}  // namespace

// _netSyncBifDOV2VegetableUnpackCreate(obj, params, buffer, offset) (name proposed): a version 2 vegetable's mode read
// into its create params.
void _netSyncBifDOV2VegetableUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&netSyncBifGetWorkspace()->dov2Vegetable, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FD9D8, _netSyncBifDOV2VegetableUnpackCreate);

// _netSyncBifVegetableCreateExecute(obj, params) (name proposed; bifPartVegetable's class init sets it for all three
// versions): the vegetable's mode taken from its create params. Returns obj.
obj::objInst_s* _netSyncBifVegetableCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  _netSyncBifPartCreateExecute(obj, params);
  reinterpret_cast<bif::bifPartVegetableInst_s*>(obj)->mode = reinterpret_cast<const netSyncBifValueCreateParams_s*>(params)->value;
  return obj;
}
DETIP_NATIVE(sub_824FDA40, _netSyncBifVegetableCreateExecute);

// netSyncBifDOV1VegBoostInit(): the version 1 boost pack.
void netSyncBifDOV1VegBoostInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1VegBoost, kVegBoostEntries);
}
DETIP_NATIVE(sub_824FDA88, netSyncBifDOV1VegBoostInit);

// _netSyncBifDOV1VegBoostGetCreateSize(obj): the bits of the boost's create pack.
uint32_t _netSyncBifDOV1VegBoostGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov1VegBoost.sizeInBits;
}
DETIP_NATIVE(sub_824FDAE0, _netSyncBifDOV1VegBoostGetCreateSize);

// _netSyncBifDOV1VegBoostPackCreate(obj, buffer, offset): the boost's mode written at *offset, which moves past it.
void _netSyncBifDOV1VegBoostPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&netSyncBifGetWorkspace()->dov1VegBoost, &reinterpret_cast<bif::bifPartVegBoostInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FDAF0, _netSyncBifDOV1VegBoostPackCreate);

// _netSyncBifDOV1VegBoostUnpackCreate(obj, params, buffer, offset): the boost's mode read into its create params.
void _netSyncBifDOV1VegBoostUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&netSyncBifGetWorkspace()->dov1VegBoost, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FDB50, _netSyncBifDOV1VegBoostUnpackCreate);

// _netSyncBifDOV2VegBoostCreateExecute(obj, params): the dynamic object boost's mode taken from its create params.
// Returns obj.
obj::objInst_s* _netSyncBifDOV2VegBoostCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  _netSyncBifPartCreateExecute(obj, params);
  reinterpret_cast<bif::bifPartVegBoostInst_s*>(obj)->mode = reinterpret_cast<const netSyncBifValueCreateParams_s*>(params)->value;
  return obj;
}
DETIP_NATIVE(sub_824FDBB8, _netSyncBifDOV2VegBoostCreateExecute);

// netSyncBifDOV1VegetableInit() (name proposed): the version 1 vegetable pack.
void netSyncBifDOV1VegetableInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1Vegetable, kVegetableEntries);
}
DETIP_NATIVE(sub_824FDC00, netSyncBifDOV1VegetableInit);

// _netSyncBifDOV1VegetableGetCreateSize(obj) (name proposed): the bits of the vegetable's create pack.
uint32_t _netSyncBifDOV1VegetableGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov1Vegetable.sizeInBits;
}
DETIP_NATIVE(sub_824FDC58, _netSyncBifDOV1VegetableGetCreateSize);

// _netSyncBifDOV1VegetablePackCreate(obj, buffer, offset) (name proposed): the vegetable's mode written at *offset,
// which moves past it.
void _netSyncBifDOV1VegetablePackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&netSyncBifGetWorkspace()->dov1Vegetable, &reinterpret_cast<bif::bifPartVegetableInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FDC68, _netSyncBifDOV1VegetablePackCreate);

}  // namespace detip::native::net
