// net_sync_bif_groupbranch, native: a group branch's create pack, the live version: seven of its fields and its anim.
// The linker placed the version 1 vegetable's unpack here too.

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The live group branch pack's entries (0x82BBECB8).
constexpr netPackEntry_s kGroupBranchEntries[] = {FloatEntry(6, 0.0f, 1.0f), U32Entry(0u, 12u), U32Entry(0u, 12u), U32Entry(0u, 5u), U32Entry(0u, 1u), U32Entry(0u, 1u), FloatEntry(13, 0.0f, 300.0f)};

bif::bifPartGroupBranchInst_s* BranchOf(obj::objInst_s* obj) {
  return reinterpret_cast<bif::bifPartGroupBranchInst_s*>(obj);
}

}  // namespace

// _netSyncBifDOV1VegetableUnpackCreate(obj, params, buffer, offset) (name proposed; bifPartVegetable's class init sets
// it): a version 1 vegetable's mode read into its create params.
void _netSyncBifDOV1VegetableUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&netSyncBifGetWorkspace()->dov1Vegetable, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FDCC8, _netSyncBifDOV1VegetableUnpackCreate);

// netSyncBifGroupBranchInit(): the group branch pack.
void netSyncBifGroupBranchInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->groupBranch, kGroupBranchEntries);
}
DETIP_NATIVE(sub_824FDD30, netSyncBifGroupBranchInit);

// _netSyncBifGroupBranchGetCreateSize(obj): the bits of the group branch's create pack: the anim's and its own.
uint32_t _netSyncBifGroupBranchGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->anim.sizeInBits + workspace->groupBranch.sizeInBits;
}
DETIP_NATIVE(sub_824FDD98, _netSyncBifGroupBranchGetCreateSize);

// _netSyncBifGroupBranchGetCreateParamsSize(params): the size of a group branch's live create params (136 bytes on the
// guest).
uint32_t _netSyncBifGroupBranchGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifGroupBranchCreateParams_s));
}
DETIP_NATIVE(sub_824FDDB0, _netSyncBifGroupBranchGetCreateParamsSize);

// _netSyncBifGroupBranchPackCreate(obj, buffer, offset): the group branch's fields (the progress to catch up to, mode,
// previous mode, progress stage, whether it needs and received a catalyst, the hidden anim's speed), then its anim
// (complete when the part is fully grown and the anim is), written at *offset.
void _netSyncBifGroupBranchPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartGroupBranchInst_s* branch = BranchOf(obj);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->groupBranch;
  netPackInstCompressTo(pack, buffer, &branch->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->mode, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->prevMode, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->progressStage, 3u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->needsCatalyst, 4u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->receivedCatalyst, 5u, *offset);
  netPackInstCompressTo(pack, buffer, &branch->hiddenSpeed, 6u, *offset);
  *offset += pack->sizeInBits;
  const int32_t complete = static_cast<int32_t>(BifPartAnimComplete(&branch->__bifPartGroup.__bifPart, &branch->anim));
  _netSyncBifAnimPackCreate(&branch->anim, buffer, offset, complete);
}
DETIP_NATIVE(sub_824FDDB8, _netSyncBifGroupBranchPackCreate);

// _netSyncBifGroupBranchUnpackCreate(obj, params, buffer, offset): the group branch's fields read into its create
// params, then its anim's.
void _netSyncBifGroupBranchUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifGroupBranchCreateParams_s* create = reinterpret_cast<netSyncBifGroupBranchCreateParams_s*>(params);
  const netPackInst_s* pack = &netSyncBifGetWorkspace()->groupBranch;
  netPackInstCompressFrom(pack, buffer, &create->progressToCatchUpTo, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->mode, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->prevMode, 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->progressStage, 3u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->needsCatalyst, 4u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->receivedCatalyst, 5u, *offset);
  netPackInstCompressFrom(pack, buffer, &create->hiddenSpeed, 6u, *offset);
  *offset += pack->sizeInBits;
  _netSyncBifAnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FDEC8, _netSyncBifGroupBranchUnpackCreate);

// _netSyncBifDOV1GroupBranchCreateExecute(obj, params): the group branch made from its seven create fields and its anim
// state restored. (The beta names it version 1 too, in this file; it takes the live version's fields.) Returns obj.
obj::objInst_s* _netSyncBifDOV1GroupBranchCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartGroupBranchInst_s* branch = BranchOf(obj);
  const netSyncBifGroupBranchCreateParams_s* create = reinterpret_cast<const netSyncBifGroupBranchCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  branch->progressStart = branch->__bifPartGroup.__bifPart.progress;
  avatar::avatarInst_s* owner = branch->__bifPartGroup.__bifPart.owner;
  const uint32_t keepRunning = branch->stopWhenGrown;
  branch->progressToCatchUpTo = create->progressToCatchUpTo;
  branch->mode = create->mode;
  branch->prevMode = create->prevMode;
  branch->progressStage = create->progressStage;
  branch->needsCatalyst = create->needsCatalyst;
  branch->receivedCatalyst = create->receivedCatalyst;
  branch->hiddenSpeed = create->hiddenSpeed;
  branch->extremityTimer = 0.0f;
  branch->anim.animCycleDurationScale = create->anim.cycleDurationScale;
  bif::bifAnimStateRestore(&branch->anim, &create->anim.state, owner, keepRunning, 0u);
  return obj;
}
DETIP_NATIVE(sub_824FDFB8, _netSyncBifDOV1GroupBranchCreateExecute);

}  // namespace detip::native::net
