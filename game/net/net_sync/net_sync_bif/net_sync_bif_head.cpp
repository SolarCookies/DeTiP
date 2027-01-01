// net_sync_bif_head, native: a head's create pack, the live version: its mode, sub mode, timers and anim index, its
// foodsource and its anim. Also the head helpers every version's goes through (stage 1 net_sync_bif_parts.h, inlined).

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/bif/bif.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"

namespace detip::native::net {

namespace {

// The live head pack's entries (0x82BBEB80).
constexpr netPackEntry_s kHeadEntries[] = {IntEntry(0, 15), IntEntry(0, 15), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), FloatEntry(6, 0.0f, 60.0f), U32Entry(0u, 5u)};

constexpr uint32_t kFoodSourceBits = 2;
constexpr uint32_t kFoodSourceType = 7;

// The head modes whose model switches a create toggles (12 takes its sub mode): 3 to 10 and 13.
constexpr int32_t kModeSubMode = 12;
constexpr uint32_t kModeSwitchFirst = 3;
constexpr uint32_t kModeSwitchBand = 10;
constexpr uint32_t kModeSwitchSkipA = 8;
constexpr uint32_t kModeSwitchSkipB = 9;

}  // namespace

// Whether the head has a foodsource, and whether its foodsource is enabled.
uint32_t BifHeadHasFoodSource(const bif::bifPartHeadInst_s* head) {
  return head->foodSource != nullptr ? 1u : 0u;
}

uint32_t BifHeadFoodSourceEnabled(const bif::bifPartHeadInst_s* head) {
  const scene::scenePinataFoodSource_s* foodSource = head->foodSource;
  return foodSource == nullptr ? 0u : ((foodSource->flags & scene::kFoodSourceEnabled) != 0 ? 1u : 0u);
}

// The head's create fields written: mode, sub mode, the three timers and the anim index, in the pack's order.
void BifHeadPackFields(const netPackInst_s* pack, const bif::bifPartHeadInst_s* head, uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressTo(pack, buffer, &head->mode, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &head->prevMode, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &head->budOpenTimer, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &head->flowerOpenTimer, 3u, *offset);
  netPackInstCompressTo(pack, buffer, &head->flowerClosedTimer, 4u, *offset);
  netPackInstCompressTo(pack, buffer, &head->animMode, 5u, *offset);
  *offset += pack->sizeInBits;
}

// The same fields read into the head's create fields.
void BifHeadUnpackFields(const netPackInst_s* pack, netSyncBifHeadCreateFields_s* fields, const uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressFrom(pack, buffer, &fields->mode, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &fields->subMode, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &fields->timers[0], 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &fields->timers[1], 3u, *offset);
  netPackInstCompressFrom(pack, buffer, &fields->timers[2], 4u, *offset);
  netPackInstCompressFrom(pack, buffer, &fields->animIndex, 5u, *offset);
  *offset += pack->sizeInBits;
}

// _netSyncBifHeadCreateExecute and the dynamic object versions': the head made from its create fields. A head with a
// foodsource gets one inserted into its scene when it has none, and one that should not be enabled has its enabled bit
// cleared and its occupancy taken out of the partition; then its anim is set and restored (the live version first takes
// the anim's cycle duration scale), and modes 3 to 10 and 13 have their model switches toggled. Returns the head.
obj::objInst_s* BifHeadCreateExecute(bif::bifPartHeadInst_s* head, netSyncBifPartCreateParams_s* params, const bif::bifAnimState_s* state, const netSyncBifHeadCreateFields_s* fields, const float* cycleDurationScale) {
  avatar::avatarInst_s* owner = head->__bifPart.owner;
  obj::objInst_s* obj = &head->__bifPart.inst;
  _netSyncBifPartCreateExecute(obj, &params->generic);
  head->mode = fields->mode;
  head->prevMode = fields->subMode;
  head->budOpenTimer = fields->timers[0];
  head->flowerOpenTimer = fields->timers[1];
  head->flowerClosedTimer = fields->timers[2];
  head->animMode = static_cast<int32_t>(fields->animIndex);
  if (fields->hasFoodSource != 0) {
    if (head->foodSource == nullptr) {
      scene::scenePinataFoodSourceWorkspace_s* foodSources = app::appSceneGetPinataFoodSources(params->scene);
      head->foodSource = scene::scenePinataFoodSourceInsert(foodSources, reinterpret_cast<avatar::avatarInst_s*>(head), owner, nullptr, kFoodSourceType, 1u);
    }
    if (fields->foodSourceEnabled == 0) {
      scene::scenePinataFoodSource_s* foodSource = head->foodSource;
      app::appScene_s* scene = foodSource->manager->scene;
      foodSource->flags &= ~scene::kFoodSourceEnabled;
      scene::_scenePartitionCubeRemoveOccupancy(&scene->partition, &foodSource->partition, &foodSource->partition.occupiedMin, &foodSource->partition.occupiedMax);
    }
  }
  const bif::bifPartHeadAnimPair_s* anims = &head->anims.bud;
  const uint32_t animIndex = static_cast<uint32_t>(head->animMode);
  bif::bifAnimSetAnimAid(&head->anim, anims[animIndex].animationAid, anims[animIndex].animationEventAid);
  if (cycleDurationScale != nullptr) {
    head->anim.animCycleDurationScale = *cycleDurationScale;
  }
  bif::bifAnimStateRestore(&head->anim, state, owner, 0u, 0u);
  int32_t mode = head->mode;
  if (mode == kModeSubMode) {
    mode = head->prevMode;
  }
  const uint32_t band = static_cast<uint32_t>(mode) - kModeSwitchFirst;
  if (band <= kModeSwitchBand && band != kModeSwitchSkipA && band != kModeSwitchSkipB) {
    bif::bifPartHeadToggleModelSwitches(owner, static_cast<int32_t>(head->modelSwitches));
  }
  return obj;
}

// netSyncBifHeadInit(): the head pack.
void netSyncBifHeadInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->head, kHeadEntries);
}
DETIP_NATIVE(sub_824FE060, netSyncBifHeadInit);

// _netSyncBifHeadGetCreateSize(obj): the bits of the head's create pack: the anim's, its own and two foodsource flags.
uint32_t _netSyncBifHeadGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  return workspace->anim.sizeInBits + workspace->head.sizeInBits + kFoodSourceBits;
}
DETIP_NATIVE(sub_824FE0C8, _netSyncBifHeadGetCreateSize);

// _netSyncBifDOV1HeadGetCreateParamsSize(params): the size of a head's live create params (128 bytes on the guest). (The
// beta names it version 1 too, in this file.)
uint32_t _netSyncBifDOV1HeadGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifHeadCreateParams_s));
}
DETIP_NATIVE(sub_824FE0E8, _netSyncBifDOV1HeadGetCreateParamsSize);

// _netSyncBifHeadPackCreate(obj, buffer, offset): the head's fields, its foodsource's two flags and its anim (never
// complete), written at *offset.
void _netSyncBifHeadPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartHeadInst_s* head = reinterpret_cast<bif::bifPartHeadInst_s*>(obj);
  BifHeadPackFields(&netSyncBifGetWorkspace()->head, head, buffer, offset);
  const uint32_t enabled = BifHeadFoodSourceEnabled(head);
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, BifHeadHasFoodSource(head), enabled);
  _netSyncBifAnimPackCreate(&head->anim, buffer, offset, 0);
}
DETIP_NATIVE(sub_824FE0F0, _netSyncBifHeadPackCreate);

// _netSyncBifHeadUnpackCreate(obj, params, buffer, offset): the head's fields read into its create params, its two
// foodsource flags and its anim's.
void _netSyncBifHeadUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netSyncBifHeadCreateParams_s* create = reinterpret_cast<netSyncBifHeadCreateParams_s*>(params);
  BifHeadUnpackFields(&netSyncBifGetWorkspace()->head, &create->fields, buffer, offset);
  *offset += netPackPinataCompressBoolFrom(buffer, &create->fields.hasFoodSource, *offset);
  *offset += netPackPinataCompressBoolFrom(buffer, &create->fields.foodSourceEnabled, *offset);
  _netSyncBifAnimUnpackCreate(&create->anim, buffer, offset);
}
DETIP_NATIVE(sub_824FE200, _netSyncBifHeadUnpackCreate);

// _netSyncBifHeadCreateExecute(obj, params): the head made from its live create fields. Returns obj.
obj::objInst_s* _netSyncBifHeadCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  netSyncBifHeadCreateParams_s* create = reinterpret_cast<netSyncBifHeadCreateParams_s*>(params);
  return BifHeadCreateExecute(reinterpret_cast<bif::bifPartHeadInst_s*>(obj), &create->part, &create->anim.state, &create->fields, &create->anim.cycleDurationScale);
}
DETIP_NATIVE(sub_824FE308, _netSyncBifHeadCreateExecute);

}  // namespace detip::native::net
