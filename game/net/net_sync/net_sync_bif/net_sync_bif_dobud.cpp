// net_sync_bif_dobud, native: a bud's create pack, the version 1 dynamic object version. Its create execute grows the
// bud's avatar there and then, when the garden's budget takes it.

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/budget/budget.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/net/net_sync/net_sync_bif_pending.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::net {

namespace {

// The version 1 bud pack's entries (0x82BBFB58).
constexpr netPackEntry_s kBudEntries[] = {U32Entry(0u, 7u), U32Entry(0u, 7u), U32Entry(0u, 1u), U32Entry(0u, 1u)};

constexpr int32_t kModeRefused = 5;
constexpr int32_t kClassBud = 7;

}  // namespace

// The version 1 and 2 create executes' growing of a bud's avatar: grown when the garden has space and its budget takes
// the bud's tag (the produce then paused), else the bud set to its refused mode. True when it was grown.
bool BifDOBudGrowAvatar(bif::bifPartGroupBudInst_s* bud, const netSyncBifBudCreateParams_s* params) {
  if (garden::CheckSpace() == 0) {
    // The original inlines the space check for the bud here (budget::CheckTag runs its rules).
    if (budget::CheckTag(bud->tag, kClassBud, budget::CheckFrom::kSpaceCheck) != 0) {
      bif::_bifPartGroupBudInstCreateBudAvatar(bud, params->part.scene, 1u);
      support::supportPinataMsg_Send_PauseProduce(&bud->__bifPartGroup.__bifPart.inst, 1u);
      return true;
    }
  }
  bif::bifPartGroupBudInstSetMode(bud, kModeRefused);
  return false;
}

// netSyncBifDOV1BudInit(): the version 1 bud pack.
void netSyncBifDOV1BudInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1Bud, kBudEntries);
}
DETIP_NATIVE(sub_824FAD08, netSyncBifDOV1BudInit);

// _netSyncBifDOV1BudGetCreateSize(obj): the bits of the bud's create pack.
uint32_t _netSyncBifDOV1BudGetCreateSize(const obj::objInst_s* obj) {
  return BifBudGetCreateSize(&netSyncBifGetWorkspace()->dov1Bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj));
}
DETIP_NATIVE(sub_824FAD70, _netSyncBifDOV1BudGetCreateSize);

// _netSyncBifDOV1BudPackCreate(obj, buffer, offset): the bud written at *offset, which moves past it.
void _netSyncBifDOV1BudPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifBudPackCreate(&netSyncBifGetWorkspace()->dov1Bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FAD90, _netSyncBifDOV1BudPackCreate);

// _netSyncBifDOV1BudUnpackCreate(obj, params, buffer, offset): the bud read into its create params.
void _netSyncBifDOV1BudUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifBudUnpackCreate(&netSyncBifGetWorkspace()->dov1Bud, reinterpret_cast<netSyncBifBudCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FAE70, _netSyncBifDOV1BudUnpackCreate);

// _netSyncBifDOV1BudCreateExecute(obj, params): the bud made from its create params. A bud with an avatar that is not
// made for its params only grows the avatar now, or is refused by the budget; either way its patch up task is cleared.
// Returns obj.
obj::objInst_s* _netSyncBifDOV1BudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartGroupBudInst_s* bud = reinterpret_cast<bif::bifPartGroupBudInst_s*>(obj);
  const netSyncBifBudCreateParams_s* create = reinterpret_cast<const netSyncBifBudCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  if (create->hasAvatar != 0 && (create->part.generic.properties & kCreateForParamsOnly) == 0) {
    BifDOBudGrowAvatar(bud, create);
    bud->patchupTask = nullptr;
  }
  BifBudCopyIds(bud, create);
  bud->receivedCatalyst = create->receivedCatalyst;
  return obj;
}
DETIP_NATIVE(sub_824FAF30, _netSyncBifDOV1BudCreateExecute);

}  // namespace detip::native::net
