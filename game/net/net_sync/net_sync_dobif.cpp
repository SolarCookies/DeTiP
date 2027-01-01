// net_sync_dobif, native: the version 1 dynamic object bif net sync: a whole plant packed, unpacked and made again,
// and its size. (Nothing in the retail build sets up its header pack.)

#include "core/native.h"
#include "game/net/net_pack.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::net {

namespace {

// The version 1 part classes' net sync functions (0x820E63E8), from class 92. The guest's group branch, head, boost
// and vegetable size getters are constant ones the linker shared (120 and 44); natively each takes its own create
// params' size.
uint32_t DOGroupBranchParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifDOGroupBranchCreateParams_s));
}

uint32_t DOHeadParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifDOHeadCreateParams_s));
}

uint32_t ValueParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifValueCreateParams_s));
}

constexpr netSyncBifClassFunctions_s kClassFunctions[kBifClassCount] = {
    {nullptr, nullptr, 0},
    {nullptr, nullptr, 0},
    {netSyncBifDOV1GroupBranchInit, DOGroupBranchParamsSize, 1},
    {netSyncBifDOV1BudInit, _netSyncBifBudGetCreateParamsSize, 1},
    {netSyncBifDOV1HeadInit, DOHeadParamsSize, 1},
    {nullptr, nullptr, 0},
    {netSyncBifDOV1ProdPointInit, _netSyncBifDOV1ProdPointGetCreateParamsSize, 1},
    {netSyncBifDOV1VegBoostInit, ValueParamsSize, 1},
    {netSyncBifDOV1VegetableInit, ValueParamsSize, 1},
};

const netSyncBifVersion_s& Version() {
  static const netSyncBifVersion_s version = {&netSyncBifGetWorkspace()->dov1Header, 2, &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdNoId, 2, obj::kSetDOV1CreateSlave, kClassFunctions};
  return version;
}

}  // namespace

const netSyncBifClassFunctions_s* netSyncDOV1BifGetClassFunctions() {
  return kClassFunctions;
}

// netSyncDOV1BifPack(obj, buffer, offset): the bif written at *offset, which moves past it.
void netSyncDOV1BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset) {
  netSyncBifCommonPack(Version(), avatar, buffer, offset);
}
DETIP_NATIVE(sub_824FF640, netSyncDOV1BifPack);

// netSyncDOV1BifUnpack(obj, params, buffer, offset): the bif read into params: the part count, then each part's create
// params, one after the other, and their total size.
void netSyncDOV1BifUnpack([[maybe_unused]] obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  uint8_t* cursor = netSyncBifCommonUnpackHeader(Version(), params, buffer, offset);
  for (uint32_t i = 0; i < netSyncBifParamsCount(params); ++i) {
    obj::objNetSyncCreateParams_s* part = reinterpret_cast<obj::objNetSyncCreateParams_s*>(cursor);
    obj::objNetSyncUnpackDOV1CreateSLAVENoIdParams(buffer, offset, part);
    cursor += part->size;
  }
  netSyncBifCommonUnpackTotal(params);
}
DETIP_NATIVE(sub_824FF780, netSyncDOV1BifUnpack);

// netSyncDOV1BifExecute(obj, params, scene, createForParams): each part of the bif made from its create params.
void netSyncDOV1BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams) {
  netSyncBifCommonExecute(Version(), avatar, params, scene, createForParams);
}
DETIP_NATIVE(sub_824FF860, netSyncDOV1BifExecute);

// netSyncDOV1BifGetSizeInBits(obj): the bits the bif's pack takes.
uint32_t netSyncDOV1BifGetSizeInBits(const avatar::avatarInst_s* avatar) {
  const uint32_t bits = Version().header->sizeInBits;
  return netSyncBifCommonGetSizeInBits(Version(), support::supportPinataMsg_Send_GetBifTrunk(const_cast<avatar::avatarInst_s*>(avatar)), bits);
}
DETIP_NATIVE(sub_824FF948, netSyncDOV1BifGetSizeInBits);

}  // namespace detip::native::net
