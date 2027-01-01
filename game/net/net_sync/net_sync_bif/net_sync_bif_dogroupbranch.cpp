// net_sync_bif_dogroupbranch, native: a group branch's create pack, the version 1 dynamic object version: four of its fields
// and its anim.

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 1 group branch pack's entries (0x82BBF9B8).
constexpr netPackEntry_s kGroupBranchEntries[] = {FloatEntry(6, 0.0f, 1.0f), U32Entry(0u, 12u), U32Entry(0u, 12u), U32Entry(0u, 5u), BinaryEntry(4), BinaryEntry(6), BinaryEntry(1)};

}  // namespace

// netSyncBifDOV1GroupBranchInit(): the version 1 group branch pack.
void netSyncBifDOV1GroupBranchInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1GroupBranch, kGroupBranchEntries);
}
DETIP_NATIVE(sub_824FB2F8, netSyncBifDOV1GroupBranchInit);

// _netSyncBifDOV1GroupBranchGetCreateSize(obj): the bits of the group branch's create pack: the anim's and its own.
uint32_t _netSyncBifDOV1GroupBranchGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->dov1Anim.sizeInBits + workspace->dov1GroupBranch.sizeInBits;
}
DETIP_NATIVE(sub_824FB360, _netSyncBifDOV1GroupBranchGetCreateSize);

// _netSyncBifDOV1GroupBranchPackCreate(obj, buffer, offset): the group branch's progress to catch up to, mode, previous
// mode and progress stage, then its anim (complete when the part is fully grown and the anim is), written at *offset.
void _netSyncBifDOV1GroupBranchPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartGroupBranchInst_s* branch = reinterpret_cast<bif::bifPartGroupBranchInst_s*>(obj);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov1GroupBranch;
  netPackInstCompressTo(pack, buffer, &branch->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->mode, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->prevMode, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->progressStage, 3u, *offset);
  *offset += pack->sizeInBits;
  const int32_t complete = static_cast<int32_t>(BifPartAnimComplete(&branch->__bifPartGroup.__bifPart, &branch->anim));
  _netSyncBifDOV1AnimPackCreate(&branch->anim, buffer, offset, complete);
}
DETIP_NATIVE(sub_824FB378, _netSyncBifDOV1GroupBranchPackCreate);

// _netSyncBifDOV1GroupBranchUnpackCreate(obj, params, buffer, offset): the group branch's fields read into its create
// params, then its anim's.
void _netSyncBifDOV1GroupBranchUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOGroupBranchCreateParams_s* create = reinterpret_cast<netSyncBifDOGroupBranchCreateParams_s*>(params);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov1GroupBranch;
  netPackInstCompressFrom(pack, buffer, &create->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->mode, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->prevMode, 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->progressStage, 3u, *offset);
  *offset += pack->sizeInBits;
  _netSyncBifDOV1AnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FB440, _netSyncBifDOV1GroupBranchUnpackCreate);

}  // namespace detip::native::net
