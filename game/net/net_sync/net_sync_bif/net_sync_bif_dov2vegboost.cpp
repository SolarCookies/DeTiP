// net_sync_bif_dov2vegboost, native: a vegetable boost's and a vegetable's create packs, the version 2 dynamic object
// version: their mode.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 2 boost's and vegetable's pack entries (0x82BBEE8C and 0x82BBEE58).
constexpr netPackEntry_s kVegBoostEntries[] = {U32Entry(0u, 4u)};
constexpr netPackEntry_s kVegetableEntries[] = {U32Entry(0u, 4u)};

}  // namespace

// netSyncBifDOV2VegBoostInit(): the version 2 boost pack.
void netSyncBifDOV2VegBoostInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2VegBoost, kVegBoostEntries);
}
DETIP_NATIVE(sub_824FD7E0, netSyncBifDOV2VegBoostInit);

// _netSyncBifDOV2VegBoostGetCreateSize(obj): the bits of the boost's create pack.
uint32_t _netSyncBifDOV2VegBoostGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov2VegBoost.sizeInBits;
}
DETIP_NATIVE(sub_824FD838, _netSyncBifDOV2VegBoostGetCreateSize);

// _netSyncBifDOV2VegBoostPackCreate(obj, buffer, offset): the boost's mode written at *offset, which moves past it.
void _netSyncBifDOV2VegBoostPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&netSyncBifGetWorkspace()->dov2VegBoost, &reinterpret_cast<bif::bifPartVegBoostInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FD848, _netSyncBifDOV2VegBoostPackCreate);

// _netSyncBifDOV2VegBoostUnpackCreate(obj, params, buffer, offset): the boost's mode read into its create params.
void _netSyncBifDOV2VegBoostUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&netSyncBifGetWorkspace()->dov2VegBoost, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FD8A8, _netSyncBifDOV2VegBoostUnpackCreate);

// netSyncBifDOV2VegetableInit() (name proposed): the version 2 vegetable pack.
void netSyncBifDOV2VegetableInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2Vegetable, kVegetableEntries);
}
DETIP_NATIVE(sub_824FD910, netSyncBifDOV2VegetableInit);

// _netSyncBifDOV2VegetableGetCreateSize(obj) (name proposed): the bits of the vegetable's create pack.
uint32_t _netSyncBifDOV2VegetableGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->dov2Vegetable.sizeInBits;
}
DETIP_NATIVE(sub_824FD968, _netSyncBifDOV2VegetableGetCreateSize);

// _netSyncBifDOV2VegetablePackCreate(obj, buffer, offset) (name proposed): the vegetable's mode written at *offset,
// which moves past it.
void _netSyncBifDOV2VegetablePackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&netSyncBifGetWorkspace()->dov2Vegetable, &reinterpret_cast<bif::bifPartVegetableInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FD978, _netSyncBifDOV2VegetablePackCreate);

}  // namespace detip::native::net
