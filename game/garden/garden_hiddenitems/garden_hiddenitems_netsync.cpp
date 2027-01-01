// garden_hiddenitems_netsync, native: the hidden items kept in step between the boxes of a session (stage 1
// game/garden/garden_hiddenitems/garden_hiddenitems_netsync.cpp): a batch of new items sent by the host, and items dug
// up; and, by the source map, the harvest menu's save.

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

constexpr const char* kNameHarvestMenuFlag = "ignored";  // 8213789C

// The live messages: a batch of items (73, or 99 for a batch that replaces the old one) and an item dug up (74), on
// channel 6, with the session key of the direct send.
constexpr uint32_t kMsgBatchOfItems = 73;
constexpr uint32_t kMsgBatchOfItemsReset = 99;
constexpr uint32_t kMsgItemRemoved = 74;
constexpr uint32_t kMsgChannel = 6;
constexpr uint32_t kSessionKey = 101;

// The bit the batch's item count is packed at, after the reset flag.
constexpr uint32_t kCountBit = 1;

// How near a dug position must be to an item, on x and on z, and the dig sound's volume.
constexpr float kItemRemovedRange = 0.1f;  // 8215C720
constexpr float kDigVolume = 0.6f;         // 820CC430

}  // namespace

// gardenHarvestMenuWorkspace_Serialise(stream, workspace): the five ignored flags (the synced effects' on flags), in a
// serialising loop. Returns 1.
int32_t gardenHarvestMenuWorkspace_Serialise(serialiseStream_s* stream, gardenHarvestMenuWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenHarvestMenuWorkspace_s)));
  stream->isSerialisingLoop = 1;
  for (uint32_t& ignored : workspace->ignored) {
    serialise::RWBool(stream, &ignored, kNameHarvestMenuFlag);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824DF048, gardenHarvestMenuWorkspace_Serialise);

// gardenHiddenItemsNetSyncSendBatchOfItems(address, items, reset): the still hidden items' positions, after the reset
// flag and their count, sent to the member at address, or to each connected member of the session without one.
void gardenHiddenItemsNetSyncSendBatchOfItems(const platform::online::liveMsgAddress_s* address, gardenHiddenItems_s* items, uint32_t reset) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint8_t* const bytes = static_cast<uint8_t*>(buffer);
  uint32_t value = reset != 0 ? 1u : 0u;
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, 0u);
  uint32_t bits = FirstEntryBits(kBoolPack) + net::netPackPinataGetWord(kCountPackBits);
  uint32_t sent = 0;
  for (int32_t index = 0; index < items->batchSize; ++index) {
    const gardenHiddenItemsItem_s& item = items->items[index];
    if (item.hidden == 0) {
      continue;
    }
    const app::appScene_s* scene = gardenMainGetGardenScene();
    bits += ml::mlNetPosXZCompressTo(bytes, &item.pos, bits, scene, 0);
    ++sent;
  }
  value = sent;
  net::netPackInstCompressTo(Pack(kCountPack), buffer, &value, 0u, kCountBit);
  const uint32_t msgId = reset != 0 ? kMsgBatchOfItemsReset : kMsgBatchOfItems;
  if (address != nullptr) {
    // The outbox takes the address as a plain pointer; it only reads it.
    void* const to = const_cast<platform::online::liveMsgAddress_s*>(address);
    live::liveMsgsOutboxSendEx(0u, kSessionKey, 1u, msgId, kMsgChannel, nullptr, buffer, bits, to, 0u, 1u, 0u, 0u);
  } else {
    SendToConnectedMembers(msgId, buffer, bits);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DF0F8, gardenHiddenItemsNetSyncSendBatchOfItems);

// gardenHiddenItemsNetSyncHandleBatchOfItems(msg, offset): the garden's hidden items replaced by the batch received:
// room for a batch made anew, then each position read and marked as hidden.
//
// Retail quirk: the original reads as many positions as the message counts, past the batch's room when the count is
// larger than this box's batch size; natively the positions past it are not read.
void gardenHiddenItemsNetSyncHandleBatchOfItems(live::liveMsg_s* msg, uint32_t offset) {
  gardenMain_s* garden = gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  if (hidden->items != nullptr) {
    gl::glMemFree(hidden->items);
    hidden->items = nullptr;
    hidden->numItems = 0;
  }
  hidden->items = static_cast<gardenHiddenItemsItem_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(hidden->batchSize) * static_cast<uint32_t>(sizeof(gardenHiddenItemsItem_s))));
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  const uint8_t* const bytes = static_cast<const uint8_t*>(buffer);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  uint32_t value = 0;
  uint32_t bits = net::netPackPinataCompressBoolFrom(bytes, &value, 0u);
  net::netPackInstCompressFrom(Pack(kCountPack), buffer, &value, 0u, bits);
  bits += net::netPackPinataGetWord(kCountPackBits);
  const uint32_t count = value;
  const uint32_t room = hidden->batchSize > 0 ? static_cast<uint32_t>(hidden->batchSize) : 0u;
  for (uint32_t index = 0; index < count && index < room; ++index) {
    gardenHiddenItemsItem_s& item = hidden->items[index];
    bits += ml::mlNetPosXZCompressFrom(bytes, &item.pos, bits, garden->scene, 0);
    item.hidden = 1;
    ++hidden->numItems;
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DF360, gardenHiddenItemsNetSyncHandleBatchOfItems);

// gardenHiddenItemsNetSyncSendItemRemoved(pos): a dug position, relative to the first garden scene on the app scene
// stack (none when there is none), sent to each connected member.
void gardenHiddenItemsNetSyncSendItemRemoved(const ml::mlVec* pos) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  const app::appSceneUnit_s* unit = AppSceneOfId(app::kAppSceneIdGarden);
  const app::appScene_s* scene = unit != nullptr ? unit->scene.get() : nullptr;
  const uint32_t bits = ml::mlNetPosXZCompressTo(static_cast<uint8_t*>(buffer), pos, 0u, scene, 0);
  SendToConnectedMembers(kMsgItemRemoved, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DF4C0, gardenHiddenItemsNetSyncSendItemRemoved);

// gardenHiddenItemsNetSyncHandleItemRemoved(msg, offset): the first hidden item within 0.1 of the dug position on x
// and z (a NaN coordinate matches) stops being hidden, with the dig sound. The count of items in use is left as it
// is, as in the original.
void gardenHiddenItemsNetSyncHandleItemRemoved(live::liveMsg_s* msg, uint32_t offset) {
  gardenMain_s* garden = gardenMainGetGarden();
  if (garden == nullptr || garden->hiddenItems.items == nullptr) {
    return;
  }
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  ml::mlVec dug = {};
  ml::mlNetPosXZCompressFrom(static_cast<const uint8_t*>(buffer), &dug, 0u, garden->scene, 0);
  const int32_t count = hidden->batchSize;
  for (int32_t index = 0; index < count; ++index) {
    gardenHiddenItemsItem_s& item = hidden->items[index];
    if (dug.x < item.pos.x - kItemRemovedRange || dug.x > item.pos.x + kItemRemovedRange) {
      continue;
    }
    if (dug.z < item.pos.z - kItemRemovedRange || dug.z > item.pos.z + kItemRemovedRange) {
      continue;
    }
    item.hidden = 0;
    const uint32_t token = audio::audioCueIdGetToken(hidden->digSound);
    scene::sceneSfxOneShotHash(garden->scene, &token, nullptr, nullptr, kDigVolume);
    break;
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DF640, gardenHiddenItemsNetSyncHandleItemRemoved);

}  // namespace detip::native::garden
