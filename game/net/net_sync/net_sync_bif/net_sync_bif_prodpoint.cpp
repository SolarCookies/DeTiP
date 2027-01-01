// net_sync_bif_prodpoint, native: a produce point part's create pack, the live version: its mode and timer, then its
// produce point's generic pack. Also the produce point helpers every version's goes through (stage 1
// net_sync_bif_parts.h, inlined).

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::net {

namespace {

// The live produce point pack's entries (0x82BBEAB0).
constexpr netPackEntry_s kProdPointEntries[] = {U32Entry(0u, 8u), FloatEntry(9, 0.0f, 500.0f)};

bif::bifPartProdPointInst_s* PartOf(obj::objInst_s* obj) {
  return reinterpret_cast<bif::bifPartProdPointInst_s*>(obj);
}

}  // namespace

// The produce point create pack: the part's mode and timer, at *offset, which moves past them.
void BifProdPointPackCreate(const netPackInst_s* pack, const bif::bifPartProdPointInst_s* part, uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressTo(pack, buffer, &part->mode, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &part->immaturityTimer, 1u, *offset);
  *offset += pack->sizeInBits;
}

// _netSyncBifDOV1ProdPointGetCreateSize and its version 2 copy: the produce point pack, its generic pack and per
// locator the produce flag and, for a produce, its game id.
uint32_t BifDOProdPointGetCreateSize(const netPackInst_s* pack, const netPackInst_s* genericPack, const netPackInst_s* avatarPack, const bif::bifPartProdPointInst_s* part) {
  const support::supportPinataAvatarProducePoint_s* prodPoint = part->producer;
  int32_t count = prodPoint->locatorCount;
  uint32_t bits = genericPack->sizeInBits;
  if (count > 0) {
    const uint32_t flagBits = avatarPack->sizeInBits;
    const support::supportPinataAvatarProducePt_s* slot = prodPoint->points;
    for (; count != 0; --count, ++slot) {
      bits += flagBits;
      if (slot->avatar != nullptr) {
        bits += kGameIdBits;
      }
    }
  }
  return pack->sizeInBits + bits;
}

// netSyncBifDOV1ProdPointGenericPack and its version 2 copy: the produce point's fields (growth and delay durations,
// delay timer, locator count, active count, paused count, whether it produces by itself, the produce's tag), then per
// locator whether it has a produce and the produce's global game id.
void BifDOProdPointGenericPack(const netPackInst_s* pack, const netPackInst_s* avatarPack, support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset) {
  uint32_t flag = prodPoint->selfProduce != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &prodPoint->growthDuration, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->delayDuration, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->delayTimer, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->locatorCount, 3u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->activeCount, 4u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->pausedRefCount, 5u, *offset);
  netPackInstCompressTo(pack, buffer, &flag, 6u, *offset);
  netPackInstCompressTo(pack, buffer, &prodPoint->tag, 7u, *offset);
  *offset += pack->sizeInBits;
  if (prodPoint->locatorCount <= 0) {
    return;
  }
  for (int32_t i = 0; i < prodPoint->locatorCount; ++i) {
    avatar::avatarInst_s* produce = prodPoint->points[i].avatar;
    flag = produce != nullptr ? 1u : 0u;
    netPackInstCompressTo(avatarPack, buffer, &flag, 0u, *offset);
    *offset += avatarPack->sizeInBits;
    if (flag != 0) {
      netPackCommonAvatarTo(buffer, &reinterpret_cast<const obj::objInst_s*>(produce)->_id.complete, *offset, 1u);
      *offset += kGameIdBits;
    }
  }
}

// netSyncBifDOV1ProdPointGenericUnpack and its version 2 copy: the fields read into the generic create params, then per
// locator its produce flag and, with one, the produce's game id.
void BifDOProdPointGenericUnpack(const netPackInst_s* pack, const netPackInst_s* avatarPack, netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  void* const fields[] = {&params->growthDuration, &params->delayDuration, &params->delayTimer, &params->locatorCount, &params->activeCount, &params->pausedRefCount, &params->selfProduce, &params->tag};
  for (uint32_t i = 0; i < 8; ++i) {
    netPackInstCompressFrom(pack, buffer, fields[i], i, *offset);
  }
  *offset += pack->sizeInBits;
  if (params->locatorCount == 0) {
    return;
  }
  for (uint32_t i = 0; i < static_cast<uint32_t>(params->locatorCount); ++i) {
    netPackInstCompressFrom(avatarPack, buffer, &params->hasAvatar[i], 0u, *offset);
    *offset += avatarPack->sizeInBits;
    if (params->hasAvatar[i] != 0) {
      netPackCommonAvatarFrom(buffer, &params->avatarIds[i], *offset, 1u);
      *offset += kGameIdBits;
    }
  }
}

// netSyncBifProdPointInit(): the produce point pack.
void netSyncBifProdPointInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->prodPoint, kProdPointEntries);
}
DETIP_NATIVE(sub_824FE618, netSyncBifProdPointInit);

// _netSyncBifProdPointGetCreateSize(obj): the bits of the produce point's create pack: its own and the generic pack's.
uint32_t _netSyncBifProdPointGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->prodPointGeneric.sizeInBits + workspace->prodPoint.sizeInBits;
}
DETIP_NATIVE(sub_824FE680, _netSyncBifProdPointGetCreateSize);

// _netSyncBifProdPointGetCreateParamsSize(params): the size of a produce point's live create params (76 bytes on the
// guest).
uint32_t _netSyncBifProdPointGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifProdPointCreateParams_s));
}
DETIP_NATIVE(sub_824FE698, _netSyncBifProdPointGetCreateParamsSize);

// _netSyncBifProdPointPackCreate(obj, buffer, offset): the mode and timer, then the produce point, written at *offset.
void _netSyncBifProdPointPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartProdPointInst_s* part = PartOf(obj);
  BifProdPointPackCreate(&netSyncBifGetWorkspace()->prodPoint, part, buffer, offset);
  netSyncBifProdPointGenericPack(part->producer, buffer, offset);
}
DETIP_NATIVE(sub_824FE6A0, _netSyncBifProdPointPackCreate);

// _netSyncBifProdPointUnpackCreate(obj, params, buffer, offset): the mode and timer read into the create params, then
// the generic pack (inlined) into its six fields.
void _netSyncBifProdPointUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifProdPointCreateParams_s* create = reinterpret_cast<netSyncBifProdPointCreateParams_s*>(params);
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  netPackInstCompressFrom(&workspace->prodPoint, buffer, &create->mode, 0u, *offset);
  netPackInstCompressFrom(&workspace->prodPoint, buffer, &create->immaturityTimer, 1u, *offset);
  *offset += workspace->prodPoint.sizeInBits;
  netSyncBifProdPointGenericParams_s& generic = create->generic;
  void* const fields[] = {&generic.growthDuration, &generic.delayDuration, &generic.delayTimer, &generic.locatorCount, &generic.selfProduce, &generic.tag};
  for (uint32_t i = 0; i < 6; ++i) {
    netPackInstCompressFrom(&workspace->prodPointGeneric, buffer, fields[i], i, *offset);
  }
  *offset += workspace->prodPointGeneric.sizeInBits;
}
DETIP_NATIVE(sub_824FE718, _netSyncBifProdPointUnpackCreate);

// _netSyncBifProdPointCreateExecute(obj, params): the part's mode and timer, and its produce point's fields, taken from
// the create params; the produce point's active count cleared. Returns obj.
obj::objInst_s* _netSyncBifProdPointCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartProdPointInst_s* part = PartOf(obj);
  const netSyncBifProdPointCreateParams_s* create = reinterpret_cast<const netSyncBifProdPointCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  support::supportPinataAvatarProducePoint_s* prodPoint = part->producer;
  part->mode = create->mode;
  part->immaturityTimer = create->immaturityTimer;
  prodPoint->growthDuration = create->generic.growthDuration;
  prodPoint->delayDuration = create->generic.delayDuration;
  prodPoint->delayTimer = create->generic.delayTimer;
  prodPoint->locatorCount = create->generic.locatorCount;
  prodPoint->activeCount = 0;
  prodPoint->selfProduce = create->generic.selfProduce;
  prodPoint->tag = create->generic.tag;
  return obj;
}
DETIP_NATIVE(sub_824FE820, _netSyncBifProdPointCreateExecute);

}  // namespace detip::native::net
