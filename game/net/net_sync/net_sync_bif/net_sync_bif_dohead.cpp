// net_sync_bif_dohead, native: a head's create pack, the version 1 dynamic object version: its fields, its foodsource
// and its anim.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The version 1 head pack's entries (0x82BBF880).
constexpr netPackEntry_s kHeadEntries[] = {IntEntry(0, 15), IntEntry(0, 15), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), U32Entry(0u, 5u)};

constexpr uint32_t kFoodSourceBits = 2;

}  // namespace

// netSyncBifDOV1HeadInit(): the version 1 head pack.
void netSyncBifDOV1HeadInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov1Head, kHeadEntries);
}
DETIP_NATIVE(sub_824FB4E8, netSyncBifDOV1HeadInit);

// _netSyncBifDOV1HeadGetCreateSize(obj): the bits of the head's create pack: the anim's, its own and two foodsource
// flags.
uint32_t _netSyncBifDOV1HeadGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->dov1Anim.sizeInBits + workspace->dov1Head.sizeInBits + kFoodSourceBits;
}
DETIP_NATIVE(sub_824FB550, _netSyncBifDOV1HeadGetCreateSize);

// _netSyncBifDOV1HeadPackCreate(obj, buffer, offset): the head's fields, its foodsource's two flags and its anim (never
// complete), written at *offset.
void _netSyncBifDOV1HeadPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartHeadInst_s* head = reinterpret_cast<bif::bifPartHeadInst_s*>(obj);
  BifHeadPackFields(&netSyncBifGetWorkspace()->dov1Head, head, buffer, offset);
  const uint32_t enabled = BifHeadFoodSourceEnabled(head);
  *offset += netPackDOV1PinataCompressBoolTo(buffer, static_cast<int32_t>(BifHeadHasFoodSource(head)), *offset);
  *offset += netPackDOV1PinataCompressBoolTo(buffer, static_cast<int32_t>(enabled), *offset);
  _netSyncBifDOV1AnimPackCreate(&head->anim, buffer, offset, 0);
}
DETIP_NATIVE(sub_824FB570, _netSyncBifDOV1HeadPackCreate);

// _netSyncBifDOV1HeadUnpackCreate(obj, params, buffer, offset): the head's fields read into its create params, its two
// foodsource flags and its anim's.
void _netSyncBifDOV1HeadUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOHeadCreateParams_s* create = reinterpret_cast<netSyncBifDOHeadCreateParams_s*>(params);
  BifHeadUnpackFields(&netSyncBifGetWorkspace()->dov1Head, &create->fields, buffer, offset);
  *offset += netPackDOV1PinataCompressBoolFrom(buffer, &create->fields.hasFoodSource, *offset);
  *offset += netPackDOV1PinataCompressBoolFrom(buffer, &create->fields.foodSourceEnabled, *offset);
  _netSyncBifDOV1AnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FB6A0, _netSyncBifDOV1HeadUnpackCreate);

// _netSyncBifDOV1HeadCreateExecute(obj, params): the head made from its dynamic object create fields; both dynamic
// object versions use it. Returns obj.
obj::objInst_s* _netSyncBifDOV1HeadCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  netSyncBifDOHeadCreateParams_s* create = reinterpret_cast<netSyncBifDOHeadCreateParams_s*>(params);
  return BifHeadCreateExecute(reinterpret_cast<bif::bifPartHeadInst_s*>(obj), &create->part, &create->anim, &create->fields, nullptr);
}
DETIP_NATIVE(sub_824FD080, _netSyncBifDOV1HeadCreateExecute);

}  // namespace detip::native::net
