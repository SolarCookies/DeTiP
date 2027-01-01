// net_sync_bif_part, native: a part's create pack, the live version: whether it is fully grown and whether it is
// stunted, and the execute every part class's create execute starts with. Also the part pack helpers every part
// class's create pack goes through (stage 1 net_sync_bif_parts.h, inlined).

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

// Whether a part's anim is complete, as its pack create asks: only when the part is fully grown.
uint32_t BifPartAnimComplete(const bif::bifPartInst_s* part, const bif::bifAnim_s* anim) {
  if (part->isFullyGrown == 0) {
    return 0;
  }
  return bif::bifAnimIsComplete(anim) != 0 ? 1u : 0u;
}

// _netSyncBifPartPackCreate and its copies: whether the part is fully grown and whether it is stunted, at *offset,
// which moves past the pack.
void BifPartPackCreate(const netPackInst_s* pack, const bif::bifPartInst_s* part, uint8_t* buffer, uint32_t* offset) {
  uint32_t flag = part->isFullyGrown != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &flag, 0u, *offset);
  flag = part->isStunted != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &flag, 1u, *offset);
  *offset += pack->sizeInBits;
}

// _netSyncBifPartUnpackCreate and its copies: the flags read into the part's create params, its scene cleared.
void BifPartUnpackCreate(const netPackInst_s* pack, netSyncBifPartCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  params->scene = nullptr;
  netPackInstCompressFrom(pack, buffer, &params->isFullyGrown, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &params->isStunted, 1u, *offset);
  *offset += pack->sizeInBits;
}

// One field of a part sent through a one entry pack (the boosts and the vegetables), at *offset, which moves past it.
void BifPackOne(const netPackInst_s* pack, const void* field, uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressTo(pack, buffer, field, 0u, *offset);
  *offset += pack->sizeInBits;
}

void BifUnpackOne(const netPackInst_s* pack, void* field, const uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressFrom(pack, buffer, field, 0u, *offset);
  *offset += pack->sizeInBits;
}

// _netSyncBifPartGetCreateSize(obj): the bits of the part's create pack.
uint32_t _netSyncBifPartGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return netSyncBifGetWorkspace()->part.sizeInBits;
}
DETIP_NATIVE(sub_824FE490, _netSyncBifPartGetCreateSize);

// _netSyncBifPartPackCreate(obj, buffer, offset): the part's flags written at *offset.
void _netSyncBifPartPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPartPackCreate(&netSyncBifGetWorkspace()->part, reinterpret_cast<bif::bifPartInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FE4A8, _netSyncBifPartPackCreate);

// _netSyncBifPartUnpackCreate(obj, params, buffer, offset): the part's flags read into its create params.
void _netSyncBifPartUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifPartUnpackCreate(&netSyncBifGetWorkspace()->part, reinterpret_cast<netSyncBifPartCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FE538, _netSyncBifPartUnpackCreate);

// _netSyncBifPartCreateExecute(obj, params): the part's flags taken from its create params; a fully grown one is cleared
// and its owner told it is fully grown, else a stunted one is cleared and its owner told it is stunted. Returns obj.
obj::objInst_s* _netSyncBifPartCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartInst_s* part = reinterpret_cast<bif::bifPartInst_s*>(obj);
  const netSyncBifPartCreateParams_s* create = reinterpret_cast<const netSyncBifPartCreateParams_s*>(params);
  const uint32_t fullyGrown = create->isFullyGrown;
  part->isFullyGrown = fullyGrown;
  const uint32_t stunted = create->isStunted;
  part->isStunted = stunted;
  if (fullyGrown != 0) {
    part->isFullyGrown = 0u;
    bif::_bifPartInstNotifyOwnerIsFullyGrown(part);
  } else if (stunted != 0) {
    part->isStunted = 0u;
    bif::_bifPartInstNotifyOwnerIsStunted(part);
  }
  return obj;
}
DETIP_NATIVE(sub_824FE5A8, _netSyncBifPartCreateExecute);

}  // namespace detip::native::net
