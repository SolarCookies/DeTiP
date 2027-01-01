// net_sync_bif_dov2bud, native: a bud's create pack, the version 2 dynamic object version, and the bud's create params
// size. Its create execute grows the bud's avatar there and then, when the garden's budget takes it, and keeps its
// modes only then.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 2 bud pack's entries (0x82BBF3A0).
constexpr netPackEntry_s kBudEntries[] = {U32Entry(0u, 7u), U32Entry(0u, 7u), U32Entry(0u, 1u), U32Entry(0u, 1u)};

}  // namespace

// netSyncBifDOV2BudInit(): the version 2 bud pack.
void netSyncBifDOV2BudInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2Bud, kBudEntries);
}
DETIP_NATIVE(sub_824FC5B8, netSyncBifDOV2BudInit);

// _netSyncBifDOV2BudGetCreateSize(obj): the bits of the bud's create pack.
uint32_t _netSyncBifDOV2BudGetCreateSize(const obj::objInst_s* obj) {
  return BifBudGetCreateSize(&netSyncBifGetWorkspace()->dov2Bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj));
}
DETIP_NATIVE(sub_824FC620, _netSyncBifDOV2BudGetCreateSize);

// _netSyncBifBudGetCreateParamsSize(params): the size of a bud's create params (64 bytes on the guest).
uint32_t _netSyncBifBudGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifBudCreateParams_s));
}
DETIP_NATIVE(sub_824FC640, _netSyncBifBudGetCreateParamsSize);

// _netSyncBifDOV2BudPackCreate(obj, buffer, offset): the bud written at *offset, which moves past it.
void _netSyncBifDOV2BudPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifBudPackCreate(&netSyncBifGetWorkspace()->dov2Bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FC648, _netSyncBifDOV2BudPackCreate);

// _netSyncBifDOV2BudUnpackCreate(obj, params, buffer, offset): the bud read into its create params.
void _netSyncBifDOV2BudUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifBudUnpackCreate(&netSyncBifGetWorkspace()->dov2Bud, reinterpret_cast<netSyncBifBudCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FC728, _netSyncBifDOV2BudUnpackCreate);

// _netSyncBifDOV2BudCreateExecute(obj, params): the bud made from its create params. A bud with an avatar that is not
// made for its params only grows the avatar now (its modes kept only when it grew), or is refused by the budget; either
// way its patch up task is cleared. Returns obj.
obj::objInst_s* _netSyncBifDOV2BudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartGroupBudInst_s* bud = reinterpret_cast<bif::bifPartGroupBudInst_s*>(obj);
  const netSyncBifBudCreateParams_s* create = reinterpret_cast<const netSyncBifBudCreateParams_s*>(params);
  bool copyIds = true;
  _netSyncBifPartCreateExecute(obj, params);
  if (create->hasAvatar != 0 && (create->part.generic.properties & kCreateForParamsOnly) == 0) {
    copyIds = BifDOBudGrowAvatar(bud, create);
    bud->patchupTask = nullptr;
  }
  if (copyIds) {
    BifBudCopyIds(bud, create);
  }
  bud->receivedCatalyst = create->receivedCatalyst;
  return obj;
}
DETIP_NATIVE(sub_824FC7E8, _netSyncBifDOV2BudCreateExecute);

}  // namespace detip::native::net
