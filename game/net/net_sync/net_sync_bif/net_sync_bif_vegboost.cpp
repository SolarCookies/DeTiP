// net_sync_bif_vegboost, native: a vegetable boost's create pack, the live version: its mode; a boosting one has its
// anim set to the end of its cycle. Also the live vegetable's pack init.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/net/net_sync/net_sync_bif_pending.h"

namespace detip::native::net {

namespace {

// The live boost's and vegetable's pack entries (0x82BBE910 and 0x82BBE80C).
constexpr netPackEntry_s kVegBoostEntries[] = {U32Entry(0u, 4u)};
constexpr netPackEntry_s kVegetableEntries[] = {U32Entry(0u, 4u)};

constexpr int32_t kModeBoosting = 2;
constexpr float kCycle = 1.0f;  // 0x8215C734

}  // namespace

// netSyncBifVegBoostInit(): the boost pack.
void netSyncBifVegBoostInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->vegBoost, kVegBoostEntries);
}
DETIP_NATIVE(sub_824FE980, netSyncBifVegBoostInit);

// _netSyncBifVegBoostGetCreateSize(obj): the bits of the boost's create pack.
uint32_t _netSyncBifVegBoostGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->vegBoost.sizeInBits;
}
DETIP_NATIVE(sub_824FE9D8, _netSyncBifVegBoostGetCreateSize);

// _netSyncBifVegBoostPackCreate(obj, buffer, offset): the boost's mode written at *offset, which moves past it.
void _netSyncBifVegBoostPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&netSyncBifGetWorkspace()->vegBoost, &reinterpret_cast<bif::bifPartVegBoostInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FE9E8, _netSyncBifVegBoostPackCreate);

// _netSyncBifVegBoostUnpackCreate(obj, params, buffer, offset): the boost's mode read into its create params.
void _netSyncBifVegBoostUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&netSyncBifGetWorkspace()->vegBoost, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FEA48, _netSyncBifVegBoostUnpackCreate);

// _netSyncBifVegBoostCreateExecute(obj, params): the boost's mode taken from its create params; a boosting one has its
// anim's stream set to the end of its cycle and its owner's animation updated, built and its pose marked dirty.
// Returns obj.
obj::objInst_s* _netSyncBifVegBoostCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartVegBoostInst_s* boost = reinterpret_cast<bif::bifPartVegBoostInst_s*>(obj);
  _netSyncBifPartCreateExecute(obj, params);
  const int32_t mode = reinterpret_cast<const netSyncBifValueCreateParams_s*>(params)->value;
  boost->mode = mode;
  if (mode == kModeBoosting) {
    avatar::avatarInst_s* owner = boost->__bifPart.owner;
    avatar::animMixerSetStreamCycle(boost->anim.mixer, boost->anim.animStreamId, kCycle);
    avatar::avatarAnimUpdateAnimation(owner);
    avatar::avatarAnimBuildAnimation(owner);
    gl::glModelSetDoubleBufferedPoseDirty(owner->_model.draw);
  }
  return obj;
}
DETIP_NATIVE(sub_824FEAB0, _netSyncBifVegBoostCreateExecute);

// netSyncBifVegetableInit() (name proposed): the live vegetable pack.
void netSyncBifVegetableInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->vegetable, kVegetableEntries);
}
DETIP_NATIVE(sub_824FEB30, netSyncBifVegetableInit);

}  // namespace detip::native::net
