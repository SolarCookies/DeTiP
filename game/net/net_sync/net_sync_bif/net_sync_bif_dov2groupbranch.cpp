// net_sync_bif_dov2groupbranch, native: a group branch's create pack, the version 2 dynamic object version: four of its fields
// and its anim. Also the create execute both dynamic object versions use.

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 2 group branch pack's entries (0x82BBF2D0).
constexpr netPackEntry_s kGroupBranchEntries[] = {FloatEntry(6, 0.0f, 1.0f), U32Entry(0u, 12u), U32Entry(0u, 12u), U32Entry(0u, 5u)};

}  // namespace

// netSyncBifDOV2GroupBranchInit(): the version 2 group branch pack.
void netSyncBifDOV2GroupBranchInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2GroupBranch, kGroupBranchEntries);
}
DETIP_NATIVE(sub_824FCB68, netSyncBifDOV2GroupBranchInit);

// _netSyncBifDOV2GroupBranchGetCreateSize(obj): the bits of the group branch's create pack: the anim's and its own.
uint32_t _netSyncBifDOV2GroupBranchGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->dov2Anim.sizeInBits + workspace->dov2GroupBranch.sizeInBits;
}
DETIP_NATIVE(sub_824FCBD0, _netSyncBifDOV2GroupBranchGetCreateSize);

// _netSyncBifDOV2GroupBranchPackCreate(obj, buffer, offset): the group branch's progress to catch up to, mode, previous
// mode and progress stage, then its anim (complete when the part is fully grown and the anim is), written at *offset.
void _netSyncBifDOV2GroupBranchPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartGroupBranchInst_s* branch = reinterpret_cast<bif::bifPartGroupBranchInst_s*>(obj);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov2GroupBranch;
  netPackInstCompressTo(pack, buffer, &branch->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->mode, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->prevMode, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->progressStage, 3u, *offset);
  *offset += pack->sizeInBits;
  const int32_t complete = static_cast<int32_t>(BifPartAnimComplete(&branch->__bifPartGroup.__bifPart, &branch->anim));
  _netSyncBifDOV2AnimPackCreate(&branch->anim, buffer, offset, complete);
}
DETIP_NATIVE(sub_824FCBE8, _netSyncBifDOV2GroupBranchPackCreate);

// _netSyncBifDOV2GroupBranchUnpackCreate(obj, params, buffer, offset): the group branch's fields read into its create
// params, then its anim's.
void _netSyncBifDOV2GroupBranchUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOGroupBranchCreateParams_s* create = reinterpret_cast<netSyncBifDOGroupBranchCreateParams_s*>(params);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->dov2GroupBranch;
  netPackInstCompressFrom(pack, buffer, &create->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->mode, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->prevMode, 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->progressStage, 3u, *offset);
  *offset += pack->sizeInBits;
  _netSyncBifDOV2AnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FCCB0, _netSyncBifDOV2GroupBranchUnpackCreate);

// _netSyncBifDOV2GroupBranchCreateExecute(obj, params) (name proposed: IDA leaves it unnamed;
// bifPartGroupBranchClassFuncInit sets it for both dynamic object versions): the group branch made from its four create
// fields and its anim state restored. Returns obj.
obj::objInst_s* _netSyncBifDOV2GroupBranchCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartGroupBranchInst_s* branch = reinterpret_cast<bif::bifPartGroupBranchInst_s*>(obj);
  const netSyncBifDOGroupBranchCreateParams_s* create = reinterpret_cast<const netSyncBifDOGroupBranchCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  branch->progressStart = branch->__bifPartGroup.__bifPart.progress;
  branch->progressToCatchUpTo = create->progressToCatchUpTo;
  branch->mode = create->mode;
  branch->prevMode = create->prevMode;
  branch->extremityTimer = 0.0f;
  branch->progressStage = create->progressStage;
  const uint32_t keepRunning = branch->stopWhenGrown;
  avatar::avatarInst_s* owner = branch->__bifPartGroup.__bifPart.owner;
  bif::bifAnimStateRestore(&branch->anim, &create->anim, owner, keepRunning, 0u);
  return obj;
}
DETIP_NATIVE(sub_824FCD58, _netSyncBifDOV2GroupBranchCreateExecute);

}  // namespace detip::native::net
