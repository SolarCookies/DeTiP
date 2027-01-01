// net_sync_bif_dov2head, native: a head's create pack, the version 2 dynamic object version: its fields, its foodsource
// and its anim.

#include "core/native.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::net {

namespace {

// The version 2 head pack's entries (0x82BBF198).
constexpr netPackEntry_s kHeadEntries[] = {IntEntry(0, 15), IntEntry(0, 15), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), U32Entry(0u, 5u)};

constexpr uint32_t kFoodSourceBits = 2;

}  // namespace

// netSyncBifDOV2HeadInit(): the version 2 head pack.
void netSyncBifDOV2HeadInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->dov2Head, kHeadEntries);
}
DETIP_NATIVE(sub_824FCDE0, netSyncBifDOV2HeadInit);

// _netSyncBifDOV2HeadGetCreateSize(obj): the bits of the head's create pack: the anim's, its own and two foodsource
// flags.
uint32_t _netSyncBifDOV2HeadGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->dov2Anim.sizeInBits + workspace->dov2Head.sizeInBits + kFoodSourceBits;
}
DETIP_NATIVE(sub_824FCE48, _netSyncBifDOV2HeadGetCreateSize);

// _netSyncBifDOV2HeadPackCreate(obj, buffer, offset): the head's fields, its foodsource's two flags and its anim (never
// complete), written at *offset.
void _netSyncBifDOV2HeadPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartHeadInst_s* head = reinterpret_cast<bif::bifPartHeadInst_s*>(obj);
  BifHeadPackFields(&netSyncBifGetWorkspace()->dov2Head, head, buffer, offset);
  const uint32_t enabled = BifHeadFoodSourceEnabled(head);
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, BifHeadHasFoodSource(head), enabled);
  _netSyncBifDOV2AnimPackCreate(&head->anim, buffer, offset, 0);
}
DETIP_NATIVE(sub_824FCE68, _netSyncBifDOV2HeadPackCreate);

// _netSyncBifDOV2HeadUnpackCreate(obj, params, buffer, offset): the head's fields read into its create params, its two
// foodsource flags and its anim's.
void _netSyncBifDOV2HeadUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifDOHeadCreateParams_s* create = reinterpret_cast<netSyncBifDOHeadCreateParams_s*>(params);
  BifHeadUnpackFields(&netSyncBifGetWorkspace()->dov2Head, &create->fields, buffer, offset);
  *offset += netPackPinataCompressBoolFrom(buffer, &create->fields.hasFoodSource, *offset);
  *offset += netPackPinataCompressBoolFrom(buffer, &create->fields.foodSourceEnabled, *offset);
  _netSyncBifDOV2AnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FCF78, _netSyncBifDOV2HeadUnpackCreate);

}  // namespace detip::native::net
