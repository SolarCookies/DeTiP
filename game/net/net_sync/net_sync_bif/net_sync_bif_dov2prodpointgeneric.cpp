// net_sync_bif_dov2prodpointgeneric, native: a produce point's generic pack, the version 2 dynamic object version, and
// the execute that makes a remote produce point: its fields, and a produce in each slot the garden's budget takes.

#include <bit>

#include "core/native.h"
#include "game/budget/budget.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/net/net_sync/net_sync_bif_pending.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::net {

namespace {

constexpr float kProduceFullness = std::bit_cast<float>(0x3F733333u);  // 0x821617EC: 0.95

// The class the garden budget counts a produce as (Fruit).
constexpr int32_t kClassProduce = 17;

// The message the made produce is sent (objMsg 435, the produce created): the four words the original sets.
constexpr uint32_t kMsgProduceCreated = 435;

struct ProduceCreatedMsg_s {
  obj::objMsg_s head;
  uint32_t words[4];
};

// One slot with a produce: made when the garden is not too full and its budget takes it (not for a params only create).
// Returns whether it was made.
bool MakeProduce(support::supportPinataAvatarProducePoint_s* prodPoint, support::supportPinataAvatarProducePt_s* slot, uint32_t index, app::appScene_s* scene, int32_t createForParams) {
  if (budget::Fullness() > kProduceFullness) {
    return false;
  }
  // The original inlines gardenBudgetGetIsTagAvailable for the produce here (budget::CheckTag runs its rules).
  if (budget::CheckTag(prodPoint->tag, kClassProduce, budget::CheckFrom::kTagAvailable) == 0 || createForParams != 0) {
    return false;
  }
  slot->avatar = support::supportPinataAvatarProducePointCreate(prodPoint, index, scene, 1u);
  return true;
}

}  // namespace

// netSyncBifDOV2ProdPointGenericExecute(prodPoint, prodParams, scene, createForParams): the produce point's fields taken
// from its generic create params, then a produce made in each slot whose flag is set (an empty slot cleared; a refused
// one gives the params the delay duration as their delay timer), and each produce made sent the created message.
void netSyncBifDOV2ProdPointGenericExecute(support::supportPinataAvatarProducePoint_s* prodPoint, netSyncBifDOProdPointGenericParams_s* params, app::appScene_s* scene, int32_t createForParams) {
  prodPoint->growthDuration = params->growthDuration;
  prodPoint->delayDuration = params->delayDuration;
  prodPoint->delayTimer = params->delayTimer;
  const int32_t count = params->locatorCount;
  prodPoint->locatorCount = count;
  prodPoint->activeCount = params->activeCount;
  prodPoint->pausedRefCount = params->pausedRefCount;
  prodPoint->selfProduce = params->selfProduce;
  prodPoint->tag = params->tag;
  prodPoint->activeCount = 0;
  if (count > 0) {
    for (int32_t i = 0; i < prodPoint->locatorCount; ++i) {
      support::supportPinataAvatarProducePt_s* slot = &prodPoint->points[i];
      if (params->hasAvatar[i] == 0) {
        slot->avatar = nullptr;
      } else if (!MakeProduce(prodPoint, slot, static_cast<uint32_t>(i), scene, createForParams)) {
        params->delayTimer = prodPoint->delayDuration;
      }
      slot->task = nullptr;
    }
  }
  for (int32_t i = 0; i < prodPoint->activeCount; ++i) {
    obj::objInst_s* produce = reinterpret_cast<obj::objInst_s*>(prodPoint->points[i].avatar.get());
    ProduceCreatedMsg_s msg = {};
    obj::objMsgInit(&msg.head, kMsgProduceCreated);
    msg.words[3] = 1u;
    msg.words[1] = 1u;
    msg.words[0] = 0xFFFFFFFFu;
    msg.words[2] = 0xFFFFFFFFu;
    produce->func->message(produce, &msg.head);
  }
}
DETIP_NATIVE(sub_824FBDE8, netSyncBifDOV2ProdPointGenericExecute);

// netSyncBifDOV2ProdPointGenericPack(prodPoint, buffer, offset): the produce point written at *offset, which moves past
// it.
void netSyncBifDOV2ProdPointGenericPack(support::supportPinataAvatarProducePoint_s* prodPoint, uint8_t* buffer, uint32_t* offset) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  BifDOProdPointGenericPack(&workspace->dov2ProdPointGeneric, &workspace->dov2ProdPointGenericAvatar, prodPoint, buffer, offset);
}
DETIP_NATIVE(sub_824FD4C0, netSyncBifDOV2ProdPointGenericPack);

// netSyncBifDOV2ProdPointGenericUnpack(params, buffer, offset): the produce point read into its generic create params.
void netSyncBifDOV2ProdPointGenericUnpack(netSyncBifDOProdPointGenericParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  const netSyncBifWorkspace_s* workspace = netSyncBifGetWorkspace();
  BifDOProdPointGenericUnpack(&workspace->dov2ProdPointGeneric, &workspace->dov2ProdPointGenericAvatar, params, buffer, offset);
}
DETIP_NATIVE(sub_824FD668, netSyncBifDOV2ProdPointGenericUnpack);

}  // namespace detip::native::net
