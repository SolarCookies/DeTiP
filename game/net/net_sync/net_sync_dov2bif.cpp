// net_sync_dov2bif, native: the version 2 dynamic object bif net sync: its packs, and a whole plant packed, unpacked
// and made again, and its size.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif_support.h"
#include "game/net/net_pack.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::net {

namespace {

// The version 2 part classes' net sync functions (0x820E6348), from class 92. The guest's group branch, head, boost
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
    {netSyncBifDOV2GroupBranchInit, DOGroupBranchParamsSize, 1},
    {netSyncBifDOV2BudInit, _netSyncBifBudGetCreateParamsSize, 1},
    {netSyncBifDOV2HeadInit, DOHeadParamsSize, 1},
    {nullptr, nullptr, 0},
    {netSyncBifDOV2ProdPointInit, _netSyncBifDOV1ProdPointGetCreateParamsSize, 1},
    {netSyncBifDOV2VegBoostInit, ValueParamsSize, 1},
    {netSyncBifDOV2VegetableInit, ValueParamsSize, 1},
};

const netSyncBifVersion_s& Version() {
  static const netSyncBifVersion_s version = {&netSyncBifGetWorkspace()->dov2Header, 1, &netPackCommonGetWorkspace()->doWithSizeAndObjDefIdNoId, 2, obj::kSetDOV2Create, kClassFunctions};
  return version;
}

// The version 2 header and catalyst packs' entries (0x82BBE6A0 and 0x82BBE708), and the anim's, the produce point
// generic's and its avatar flag's (0x82BBF470, 0x82BBEEC0 and 0x82BBF060).
constexpr netPackEntry_s kHeaderEntries[] = {U32Entry(0u, 10112u), U32Entry(0u, 127u)};
constexpr netPackEntry_s kCatalystEntries[] = {U32Entry(0u, 65535u), IntEntry(-1, 30)};
constexpr netPackEntry_s kAnimEntries[] = {U32Entry(0u, 127u), FloatEntry(6, 0.0f, 1.0f), FloatEntry(16, 0.0f, 2000.0f), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kProdPointGenericEntries[] = {FloatEntry(12, 0.0f, 2000.0f), FloatEntry(10, 0.0f, 500.0f), FloatEntry(10, 0.0f, 500.0f), IntEntry(0, 15), IntEntry(0, 15), IntEntry(0, 15), IntEntry(0, 1), TagEntry()};
constexpr netPackEntry_s kProdPointGenericAvatarEntries[] = {IntEntry(0, 1)};

}  // namespace

const netSyncBifClassFunctions_s* netSyncDOV2BifGetClassFunctions() {
  return kClassFunctions;
}

// netSyncDOV2BifInit(): the header packs, every bif part class's version 2 net sync, then the anim and produce point
// generic packs.
void netSyncDOV2BifInit() {
  netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  netPackInstInit(&workspace->dov2Header, kHeaderEntries);
  netPackInstInit(&workspace->dov2Catalyst, kCatalystEntries);
  netSyncBifCommonInitClasses(kClassFunctions);
  netPackInstInit(&workspace->dov2Anim, kAnimEntries);
  netPackInstInit(&workspace->dov2ProdPointGeneric, kProdPointGenericEntries);
  netPackInstInit(&workspace->dov2ProdPointGenericAvatar, kProdPointGenericAvatarEntries);
}
DETIP_NATIVE(sub_824FFA20, netSyncDOV2BifInit);

// netSyncDOV2BifPack(obj, buffer, offset): the bif written at *offset, which moves past it.
void netSyncDOV2BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset) {
  netSyncBifCommonPack(Version(), avatar, buffer, offset);
}
DETIP_NATIVE(sub_824FFBA0, netSyncDOV2BifPack);

// netSyncDOV2BifUnpack(obj, params, buffer, offset): the bif read into params: the part count, then each part's create
// params, one after the other, and their total size.
void netSyncDOV2BifUnpack([[maybe_unused]] obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  uint8_t* cursor = netSyncBifCommonUnpackHeader(Version(), params, buffer, offset);
  for (uint32_t i = 0; i < netSyncBifParamsCount(params); ++i) {
    obj::objNetSyncCreateParams_s* part = reinterpret_cast<obj::objNetSyncCreateParams_s*>(cursor);
    obj::objNetSyncUnpackDOV2CreateNoIdParams(buffer, offset, part);
    cursor += part->size;
  }
  netSyncBifCommonUnpackTotal(params);
}
DETIP_NATIVE(sub_824FFCE0, netSyncDOV2BifUnpack);

// netSyncDOV2BifExecute(obj, params, scene, createForParams): each part of the bif made from its create params.
void netSyncDOV2BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams) {
  netSyncBifCommonExecute(Version(), avatar, params, scene, createForParams);
}
DETIP_NATIVE(sub_824FFDC0, netSyncDOV2BifExecute);

// netSyncDOV2BifGetSizeInBits(obj): the bits the bif's pack takes.
uint32_t netSyncDOV2BifGetSizeInBits(const avatar::avatarInst_s* avatar) {
  const uint32_t bits = Version().header->sizeInBits;
  return netSyncBifCommonGetSizeInBits(Version(), support::supportPinataMsg_Send_GetBifTrunk(const_cast<avatar::avatarInst_s*>(avatar)), bits);
}
DETIP_NATIVE(sub_824FFEA8, netSyncDOV2BifGetSizeInBits);

void netSyncDOV2BifNoteTags(const uint8_t* params, size_t bifAt, tags::RawTags* found) {
  auto* const parts = reinterpret_cast<entity::plant::plantBifParams_s*>(const_cast<uint8_t*>(params) + bifAt);
  const uint8_t* cursor = netSyncBifParamsFirstPart(parts);
  for (uint32_t i = 0; i < netSyncBifParamsCount(parts); ++i) {
    const auto* const part = reinterpret_cast<const obj::objNetSyncCreateParams_s*>(cursor);
    if (part->defId == static_cast<uint32_t>(bif::kDefIdBifPartProdPoint)) {
      const size_t tag = offsetof(netSyncBifDOProdPointCreateParams_s, generic) + offsetof(netSyncBifDOProdPointGenericParams_s, tag);
      tags::NoteWord(found, params, static_cast<uint32_t>(cursor - params + tag), tags::RawRole::kReference);
    }
    cursor += part->size;
  }
}

}  // namespace detip::native::net
