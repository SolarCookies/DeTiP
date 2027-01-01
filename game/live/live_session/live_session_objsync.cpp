// live_session_objsync, native: the object sync of a session (stage 1 game/live/live_session/live_session_objsync.cpp):
// the per user lists of object ids to sync, the storage buffers the sync messages are packed into, and the net sync
// pack callbacks of a synced object; and the session users' quality pass the source map files here.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/game/game.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_id.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kObjSyncFirstMsg = 32;
constexpr uint32_t kObjSyncLastMsg = 41;
constexpr uint32_t kObjSyncStorageType = 7;
constexpr uint32_t kMsgObjSyncFirst = 33;
constexpr uint32_t kIdBits = 21;
constexpr uint32_t kMsgIdsRequest = 40;
constexpr uint32_t kMsgIdsAnswer = 39;
constexpr uint32_t kMsgUserQuality = 9;
constexpr uint32_t kMsgUserQualityProperties = 6;
constexpr uint32_t kUserReleased = 0x140610;  // meLiveSessionGroupClear: the user still has references
constexpr uint32_t kReasonUserLeft = 0x8014061E;
constexpr uint32_t kReasonUserLost = 0x80140609;
constexpr uint32_t kSkipSync = 0x10;     // net sync properties: the next sync is skipped
constexpr uint32_t kCreatePending = 0x20;
constexpr float kSyncTimeLocal = 15.0f;   // 0x82109684
constexpr float kSyncTimeRemote = 60.0f;  // 0x821611C0
constexpr float kQualityInterval = 15.0f;  // 0x82109684
constexpr float kTimerLive = 0.001f;       // 0x8204A4A0

// The six sync requests (the guest's constant table at 0x820EB8A8) and the names their post ticks are given
// (0x82BF1B08); the extra buffers' post tick is given "N/A" (0x82119EB0). Every request but the creation on the host's
// is sent to every member, so a member hears the updates and heartbeats that keep its remote objects alive.
uint32_t NoPostTick(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request, uint32_t target, const char* name) {
  return 0xFFFFFFFFu;
}

// The dirty flag request's post tick (0x8223B0C0, no stage 1 version): the workspace's hook when there is one, else -1.
uint32_t HookPostTick(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request, uint32_t target, const char* name) {
  const liveObjSyncPostTickFunc hook = liveObjSyncGetWorkspace()->hook;
  if (hook == nullptr) {
    return 0xFFFFFFFFu;
  }
  return hook(buffer, request, target, name);
}

const liveObjSyncRequest_s* Requests() {
  static const liveObjSyncRequest_s requests[kObjSyncFixedBuffers] = {
      {1, 0, meLiveSessionObjSyncNetSyncPackCreate, NoPostTick, 33, 4, 0},
      {0, 1, meLiveSessionObjSyncNetSyncPackCreate, NoPostTick, 34, 4, 0},
      {1, 1, meLiveSessionObjSyncNetSyncPackDestroy, NoPostTick, 36, 4, 0},
      {1, 0, meLiveSessionObjSyncNetSyncPackUpdate, HookPostTick, 37, 2, 0},
      {1, 0, meLiveSessionObjSyncNetSyncPackId, NoPostTick, 38, 0, 0},
      {1, 1, meLiveSessionObjSyncNetSyncPackId, NoPostTick, 35, 4, 0},
  };
  return requests;
}

constexpr const char* kPostTickNames[kObjSyncFixedBuffers] = {"Creation", "CreationOnHost", "Destruction", "DirtyFlag", "HeartBeat", "DeletedFromHeartBeat"};
constexpr const char* kExtraPostTickName = "N/A";

// The object sync messages' header pack (the guest's entries at 0x82BF1AA0): the sender's user key and the count.
constexpr net::netPackEntry_s kObjSyncPackEntries[] = {
    net::IntEntry(0, 3),
    net::U32Entry(0, 511),
};

// The local user's key in a session (liveUserGroupGetSessionKey for the ui's user, -1 when it is not set).
uint32_t LocalUserKey(uint32_t sessionKey) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  return liveUserGroupGetWorkspace()->users[user].set != 0 ? liveUserGroupGetSessionKey(user, sessionKey) : 0xFFFFFFFFu;
}

// SUCCEEDED of objNetSyncCanSync(objNetSyncShouldSync(inst)): whether the instance syncs.
uint32_t CanSync(const obj::objInst_s* inst) {
  const uint32_t result = obj::objNetSyncCanSync(obj::objNetSyncShouldSync(inst));
  return (result & 0x80000000u) == 0 ? 1 : 0;
}

// Whether a buffer's object list is made (its block size set).
bool HasObjects(const liveObjSyncBuffer_s* buffer) {
  return buffer->objects.blockSize != 0;
}

// A buffer's storages forgotten and its waiting objects let go of, when its list is made.
void ResetBuffer(liveObjSyncBuffer_s* buffer) {
  buffer->storages.prevPtr = nullptr;
  buffer->storages.nextPtr = nullptr;
  if (HasObjects(buffer)) {
    buffer->objects.top = buffer->objects.base;
    buffer->objects.listSize = 0;
  }
}

void EmptyList(ds::dsList2_s* list) {
  list->top = list->base;
  list->listSize = 0;
}

liveMsgsStorage_s* FirstStorage(liveObjSyncBuffer_s* buffer) {
  return OwnerOf<liveMsgsStorage_s>(static_cast<ds::dsLinkedListNode_s*>(buffer->storages.nextPtr));
}

obj::gameIdComplete_s* IdAt(uint8_t* entry) {
  return reinterpret_cast<obj::gameIdComplete_s*>(entry);
}

// An instance's update record (message 37): its id into a net sync buffer, its size unpacked with the obj pack after
// it, then the update applied to the owner unless the id is this box's; with no owner the update's bits are skipped.
void UnpackUpdate(const uint8_t* data, uint32_t* offset) {
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  const uint32_t start = *offset;
  auto* params = reinterpret_cast<obj::objNetSyncCreateParams_s*>(obj::objNetSyncGetBuffer());
  const uint32_t at = *offset;
  net::netPackCommonAvatarFrom(data, &params->gameId, at, 1);
  uint32_t size = 0;
  net::netPackInstCompressFrom(&packs->objCompleteWithSize, data, &size, 1, at);
  *offset += packs->objCompleteWithSize.sizeInBits;
  if (static_cast<int8_t>(obj::objIdIsLocal(params->gameId.key, params->gameId.save)) == -1) {
    obj::objNetSyncFreeBuffer(reinterpret_cast<uint8_t*>(params));
    return;
  }
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&params->gameId, 1, 1);
  if (owner == nullptr) {
    *offset = size + start;
    obj::objNetSyncFreeBuffer(reinterpret_cast<uint8_t*>(params));
    return;
  }
  // The original passes the update's size as a seventh word, which the native update does not take.
  obj::objNetSyncUnpackUpdateCommon(&owner->objectInstance, data, offset, 1, start, params);
  obj::objNetSyncFreeBuffer(reinterpret_cast<uint8_t*>(params));
}

// The asset package net sync's freed packages sent, and the count cleared.
void SendPackageFrees() {
  asset::assetDbPackageManagerNetSyncWorkspace_s* netsync = asset::assetDbPackageManagerGetNetSyncWorkspace();
  for (uint32_t i = 0; i < netsync->freedCount; ++i) {
    asset::assetDbPackageManagerNetSyncSendFree(netsync->freedPackages[i]);
  }
  netsync->freedCount = 0;
}

// A user whose quality ran out, taken out of both session instances' groups, when this box hosts the session it had
// at the tick's start, or is its client and the user's member key there is the host's. Stops once a removal frees the
// user.
void RemoveLostUser(liveSessionUser_s* user, const liveSessionInst_s* session) {
  if (liveSessionInstIsHostingInst(session) == 0) {
    if (liveSessionInstIsClientInst(session) == 0) {
      return;
    }
    const uint32_t key = ResolveKey(session->key & 0xFF) & 0xFF;
    const liveSessionInst_s* inst = SessionInst(key);
    if (key >= kSessionKeys || inst == nullptr || user->memberKeys[key] != inst->hostKey) {
      return;
    }
  }
  uint32_t result = kUserReleased;
  for (uint32_t key = 0; key < kSessionKeys && result == kUserReleased; ++key) {
    liveSessionInst_s* inst = SessionInst(key);
    if (inst == nullptr) {
      continue;
    }
    const uint32_t resolved = ResolveKey(key) & 0xFF;
    const uint32_t member = static_cast<uint8_t>(user->memberKeys[resolved]);
    if (!(static_cast<int8_t>(member) > -1)) {
      continue;
    }
    const uint32_t reason = (user->properties & kUserUnreachable) != 0 ? kReasonUserLeft : kReasonUserLost;
    result = liveSessionGroupRemoveByKeyOrAddress(&inst->group, member, &user->addresses[resolved], reason);
  }
}

// The lowest of value and a running lowest, as the original's branch keeps it.
void KeepLowest(float& lowest, float value) {
  lowest = std::min(lowest, value);
}

uint32_t MessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  return meLiveSessionObjSyncMessageHandler(user, data, bit, address, context);
}

}  // namespace

// liveSessionObjSyncAddId(id) (name proposed): while the object sync runs, the id is added to its user's answer list
// unless the list has it already.
void liveSessionObjSyncAddId(const obj::gameIdComplete_s* id) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  if (sync->state != 1) {
    return;
  }
  const int32_t key = static_cast<int8_t>(id->key);
  // Retail indexes the lists with any key; natively a key outside the four has no list.
  if (key < 0 || key >= static_cast<int32_t>(kObjSyncIdLists)) {
    return;
  }
  ds::dsList2_s* list = &sync->answerLists[key];
  if (liveSessionObjSyncIdListHas(list, id) == 0) {
    liveSessionObjSyncIdListAdd(list, id);
  }
}
DETIP_NATIVE(sub_8223A930, liveSessionObjSyncAddId);

// meLiveSessionObjSyncClearStorageBuffer(buffer): every storage of the buffer returned, and its object list emptied.
void meLiveSessionObjSyncClearStorageBuffer(liveObjSyncBuffer_s* buffer) {
  ds::dsLinkedListNode_s* node = buffer->storages.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    liveMsgsStorageReturnToStorage(OwnerOf<liveMsgsStorage_s>(node));
    node = next;
  }
  if (HasObjects(buffer)) {
    EmptyList(&buffer->objects);
  }
}
DETIP_NATIVE(sub_8223AF78, meLiveSessionObjSyncClearStorageBuffer);

// meLiveSessionObjSyncNetSyncPackDestroy(inst, target): the instance's destroy message (update set 2) packed, with its
// size, when it syncs; whether it does.
uint32_t meLiveSessionObjSyncNetSyncPackDestroy(obj::objInst_s* inst, liveMsgsStorage_s* target) {
  const uint32_t syncs = CanSync(inst);
  if (syncs == 0) {
    return syncs;
  }
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  uint32_t size = 0;
  obj::objNetSyncGetUpdateSize(2, inst, inst->defId, &size);
  uint32_t offset = 0;
  uint8_t* buffer = liveSessionObjSyncPackGetStorage(target, packs->objCompleteWithSize.sizeInBits + size, &offset);
  const uint32_t start = offset;
  offset = packs->objCompleteWithSize.sizeInBits + start;
  obj::objNetSyncCallGenericPack(2, inst, inst->defId, buffer, &offset);
  net::netPackCommonObjWithSizeTo(buffer, inst, offset - start, start, 1);
  return syncs;
}
DETIP_NATIVE(sub_8223B2D8, meLiveSessionObjSyncNetSyncPackDestroy);

// meLiveSessionObjSyncNetSyncPackUpdate(inst, target): the instance's update (set 1) packed after the header when it
// syncs; whether it does.
uint32_t meLiveSessionObjSyncNetSyncPackUpdate(obj::objInst_s* inst, liveMsgsStorage_s* target) {
  const uint32_t syncs = CanSync(inst);
  if (syncs == 0) {
    return syncs;
  }
  uint32_t size = 0;
  obj::objNetSyncGetUpdateSize(1, inst, inst->defId, &size);
  uint32_t pos = 0;
  uint8_t* buffer = liveSessionObjSyncPackGetStorage(target, net::netPackCommonGetWorkspace()->objCompleteWithSize.sizeInBits + size, &pos);
  obj::objNetSyncPackUpdate(inst, buffer, &pos, 0);
  return syncs;
}
DETIP_NATIVE(sub_8223B3A0, meLiveSessionObjSyncNetSyncPackUpdate);

// meLiveSessionObjSyncNetSyncPackId(inst, target): the instance's id packed in 21 bits; always 1.
uint32_t meLiveSessionObjSyncNetSyncPackId(obj::objInst_s* inst, liveMsgsStorage_s* target) {
  uint32_t pos = 0;
  uint8_t* buffer = liveSessionObjSyncPackGetStorage(target, kIdBits, &pos);
  net::netPackCommonAvatarTo(buffer, &inst->_id.complete, pos, 1);
  return 1;
}
DETIP_NATIVE(sub_8223B438, meLiveSessionObjSyncNetSyncPackId);

// meLiveSessionObjSyncResetBuffer(buffer, request): the buffer emptied; its object list constructed (a pointer a block,
// 16 at a time) unless the request packs at once.
void meLiveSessionObjSyncResetBuffer(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request) {
  if (request == nullptr || request->packNow == 0) {
    ds::dsList2ConstructX(&buffer->objects, sizeof(Ptr<obj::objInst_s>), 16, 0);
  }
  buffer->storages.prevPtr = nullptr;
  buffer->storages.nextPtr = nullptr;
  buffer->average = 0;
  buffer->index = 0;
  buffer->count = 0;
  for (uint32_t& size : buffer->sizes) {
    size = 0;
  }
}
DETIP_NATIVE(sub_8223B790, meLiveSessionObjSyncResetBuffer);

// liveSessionObjSyncBufferRemoveObject(object, buffer) (name proposed): the object taken off the buffer's list (the
// blocks after it moved down, dsList2RemoveBlock inlined); whether it was there.
int32_t liveSessionObjSyncBufferRemoveObject(obj::objInst_s* object, liveObjSyncBuffer_s* buffer) {
  ds::dsList2_s* objects = &buffer->objects;
  uint8_t* top = objects->top;
  uint8_t* block = objects->base;
  for (; block < top; block += sizeof(Ptr<obj::objInst_s>)) {
    if (object == *reinterpret_cast<Ptr<obj::objInst_s>*>(block)) {
      break;
    }
  }
  if (!(block < top)) {
    return 0;
  }
  const uint32_t blockSize = objects->blockSize;
  uint8_t* last = objects->top - blockSize;
  if (block < last) {
    std::memmove(block, block + blockSize, static_cast<size_t>(last - block));
  }
  uint8_t* newTop = objects->top - objects->blockSize;
  objects->listSize = static_cast<uint16_t>(objects->listSize + 0xFFFF);
  objects->top = newTop;
  return 1;
}
DETIP_NATIVE(sub_8223B810, liveSessionObjSyncBufferRemoveObject);

// meLiveSessionObjSyncRequestSyncInternal(inst, buffer, request): a request that packs at once packs now; otherwise the
// instance is put on the buffer's list unless it is there. Returns the pack's result, or nonzero (the guest returns
// the list or the new block).
uint32_t meLiveSessionObjSyncRequestSyncInternal(obj::objInst_s* inst, liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request) {
  if (request->packNow != 0) {
    return meLiveSessionObjSyncPackSync(inst, buffer, request);
  }
  ds::dsList2_s* objects = &buffer->objects;
  uint8_t* top = objects->top;
  for (uint8_t* block = objects->base; block < top; block += sizeof(Ptr<obj::objInst_s>)) {
    if (*reinterpret_cast<Ptr<obj::objInst_s>*>(block) == inst) {
      return 1;
    }
  }
  Ptr<obj::objInst_s>* added = static_cast<Ptr<obj::objInst_s>*>(ds::dsList2Insert(objects));
  *added = inst;
  return 1;
}
DETIP_NATIVE(sub_8223BEE0, meLiveSessionObjSyncRequestSyncInternal);

// liveSessionObjSyncUnpackUsingStaticBufferForExtraData(buffer, unused, extraBits, values): the extra data unpacked
// through the workspace's pack, its first value (the user key) into *extraBits when asked and its second into
// *values; the pack's bits.
uint32_t liveSessionObjSyncUnpackUsingStaticBufferForExtraData(const uint8_t* buffer, uint32_t unused, uint8_t* extraBits, uint32_t* values) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  uint32_t first = 0;
  net::netPackInstCompressFrom(&sync->pack, buffer, &first, 0, 0);
  if (extraBits != nullptr) {
    *extraBits = static_cast<uint8_t>(first);
  }
  net::netPackInstCompressFrom(&sync->pack, buffer, values, 1, 0);
  return sync->pack.sizeInBits;
}
DETIP_NATIVE(sub_8223BF88, liveSessionObjSyncUnpackUsingStaticBufferForExtraData);

// liveSessionObjSyncIdListHas(list, id) (name proposed): whether the list of ids holds id (same user key, number and
// save slot).
int32_t liveSessionObjSyncIdListHas(const ds::dsList2_s* list, const obj::gameIdComplete_s* id) {
  uint8_t* top = list->top;
  uint8_t* entry = list->base;
  if (!(entry < top)) {
    return 0;
  }
  const int32_t key = static_cast<int8_t>(id->key);
  do {
    const obj::gameIdComplete_s* other = IdAt(entry);
    if (key == static_cast<int8_t>(other->key) && id->id == other->id && id->unknown_03 == other->unknown_03 && id->save == other->save) {
      return 1;
    }
    entry += sizeof(obj::gameIdComplete_s);
  } while (entry < top);
  return 0;
}
DETIP_NATIVE(sub_8223BFF8, liveSessionObjSyncIdListHas);

// liveSessionObjSyncIdListAdd(list, id) (name proposed): a copy of the id added to the list.
void liveSessionObjSyncIdListAdd(ds::dsList2_s* list, const obj::gameIdComplete_s* id) {
  obj::gameIdComplete_s* added = static_cast<obj::gameIdComplete_s*>(ds::dsList2Insert(list));
  if (added == id) {
    return;
  }
  std::memcpy(added, id, sizeof(obj::gameIdComplete_s));
}
DETIP_NATIVE(sub_8223C070, liveSessionObjSyncIdListAdd);

// liveSessionObjSyncFindEntry(xuid) (name proposed): the first session user with that XUID, null for none.
liveSessionUser_s* liveSessionObjSyncFindEntry(const uint64_t* xuid) {
  for (ds::dsLinkedListNode_s* node = liveSessionUsersGetWorkspace()->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    liveSessionUser_s* entry = OwnerOf<liveSessionUser_s>(node);
    if (liveSessionUserIsId(entry, xuid) != 0) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8223C620, liveSessionObjSyncFindEntry);

// liveSessionObjSyncInit(params): the object sync stopped, its message handler registered (messages 32 to 41), every
// buffer reset, the id lists constructed (16 at a time) and the extra data pack set up with its two entries. Returns
// 0.
int32_t liveSessionObjSyncInit(const liveMainParams_s* params) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  sync->state = 0;
  sync->handler = liveMsgsInboxRegisterHandler(MessageHandler, kObjSyncFirstMsg, kObjSyncLastMsg, 1, nullptr);
  for (uint32_t i = 0; i < kObjSyncFixedBuffers; ++i) {
    meLiveSessionObjSyncResetBuffer(&sync->buffers[i], &Requests()[i]);
  }
  for (liveObjSyncExtra_s& extra : sync->extra) {
    extra.unknown_00 = 0;
    extra.request = nullptr;
    meLiveSessionObjSyncResetBuffer(&extra.buffer, nullptr);
  }
  for (uint32_t i = 0; i < kObjSyncIdLists; ++i) {
    ds::dsList2ConstructX(&sync->requestLists[i], sizeof(obj::gameIdComplete_s), 16, 0);
    ds::dsList2ConstructX(&sync->answerLists[i], sizeof(obj::gameIdComplete_s), 16, 0);
  }
  net::netPackInstInit(&sync->pack, kObjSyncPackEntries);
  return 0;
}
DETIP_NATIVE(sub_8223A5A8, liveSessionObjSyncInit);

// liveSessionObjSyncPostTick(): while the object sync runs and the outbox can send this frame, every buffer's post
// tick and both id lists of each user key ticked, then the package net sync's frees sent; while it is stopped only the
// frees are sent.
void liveSessionObjSyncPostTick() {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  const uint32_t state = sync->state;
  if (state == 0) {
    SendPackageFrees();
    return;
  }
  if (state != 1 || liveMsgsOutboxCanSendThisFrame() == 0) {
    return;
  }
  for (liveObjSyncExtra_s& extra : sync->extra) {
    meLiveSessionObjSyncPostTickBuffer(&extra.buffer, extra.request, 0xFFFFFFFFu, kExtraPostTickName);
  }
  for (uint32_t i = 0; i < kObjSyncFixedBuffers; ++i) {
    meLiveSessionObjSyncPostTickBuffer(&sync->buffers[i], &Requests()[i], 0xFFFFFFFFu, kPostTickNames[i]);
  }
  for (uint32_t i = 0; i < kObjSyncIdLists; ++i) {
    liveSessionObjSyncTickRequestList(&sync->requestLists[i], i);
    liveSessionObjSyncTickAnswerList(&sync->answerLists[i], i);
  }
  SendPackageFrees();
}
DETIP_NATIVE(sub_8223A6D0, liveSessionObjSyncPostTick);

// liveSessionObjSyncRequestSync(inst, type): while the object sync runs, a destroy (type 2) first takes the instance
// off every buffer whose request holds objects; then, when it may sync as that type, it is synced through the type's
// fixed buffer. The request's result, 0 when it may not sync, or nonzero while the sync is stopped (the guest returns
// the instance).
int32_t liveSessionObjSyncRequestSync(obj::objInst_s* inst, uint32_t how) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  if (sync->state != 1) {
    return inst != nullptr ? 1 : 0;
  }
  if (static_cast<int32_t>(how) == 2) {
    for (uint32_t i = 0; i < kObjSyncFixedBuffers; ++i) {
      if (Requests()[i].packNow == 0) {
        liveSessionObjSyncBufferRemoveObject(inst, &sync->buffers[i]);
      }
    }
    for (liveObjSyncExtra_s& extra : sync->extra) {
      const liveObjSyncRequest_s* request = extra.request;
      if (request == nullptr || request->packNow == 0) {
        liveSessionObjSyncBufferRemoveObject(inst, &extra.buffer);
      }
    }
  }
  if (meLiveSessionObjSyncCanSyncBaseTypes(inst, how) == 0) {
    return 0;
  }
  return static_cast<int32_t>(meLiveSessionObjSyncRequestSyncInternal(inst, &sync->buffers[how], &Requests()[how]));
}
DETIP_NATIVE(sub_8223A840, liveSessionObjSyncRequestSync);

// liveSessionObjSyncPackGetStorage(target, size, offset): a storage with room for size bits found for the target. A
// fresh one first gets its header (the ui user's key in the current session, -1 without a user, and a count of 0);
// then the storage's record count is bumped and size reserved. *offset is the bit offset to pack at; the storage's data
// is returned.
uint8_t* liveSessionObjSyncPackGetStorage(liveMsgsStorage_s* target, uint32_t size, uint32_t* offset) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  liveMsgsStorage_s* storage = meLiveMsgsStorageGetSuitableStorage(target, 1, nullptr, size + 146, kStorageCanAddExtraStorage, kObjSyncStorageType);
  uint8_t* data = storage->data;
  uint32_t count = 0;
  *offset = storage->dataSizeInBits;
  if (storage->dataSizeInBits == 0) {
    count = 0;
    const uint32_t key = LocalUserKey(CurrentKey());
    const uint32_t userKey = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
    net::netPackInstCompressTo(&sync->pack, data, &userKey, 0, 0);
    net::netPackInstCompressTo(&sync->pack, data, &count, 1, 0);
    const uint32_t headerBits = sync->pack.sizeInBits;
    storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + headerBits);
    *offset += headerBits;
  }
  net::netPackInstCompressFrom(&sync->pack, data, &count, 1, 0);
  ++count;
  net::netPackInstCompressTo(&sync->pack, data, &count, 1, 0);
  storage->dataSizeInBits = static_cast<uint16_t>(storage->dataSizeInBits + size);
  return data;
}
DETIP_NATIVE(sub_8223A998, liveSessionObjSyncPackGetStorage);

// meLiveSessionObjSyncPackSync(inst, buffer, request): when the instance syncs, the request's pack callback packs it
// into the buffer's storage (a new one linked in first when the buffer has none), and the bits it used are kept in the
// buffer's ring of the last ten sizes. The callback's result, or objNetSyncCanSync's failure.
uint32_t meLiveSessionObjSyncPackSync(obj::objInst_s* inst, liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request) {
  const uint32_t result = obj::objNetSyncCanSync(obj::objNetSyncShouldSync(inst));
  if ((result & 0x80000000u) != 0) {
    return result;
  }
  liveMsgsStorage_s* storage = FirstStorage(buffer);
  if (storage == nullptr) {
    storage = liveMsgsStorageGetFromStorage(kObjSyncStorageType);
    LinkAfterFirst(&buffer->storages, &storage->link);
  }
  const uint32_t usedBefore = storage->dataSizeInBits;
  const uint32_t packed = request->pack(inst, storage);
  if (packed == 0) {
    return packed;
  }
  buffer->sizes[buffer->index] = storage->dataSizeInBits - usedBefore;
  const uint32_t filled = buffer->count + 1;
  const uint32_t index = buffer->index + 1;
  buffer->count = filled;
  buffer->index = index;
  if (index >= kObjSyncSizes) {
    buffer->index = 0;
  }
  if (filled > kObjSyncSizes) {
    buffer->count = 0;
  }
  return packed;
}
DETIP_NATIVE(sub_8223AB00, meLiveSessionObjSyncPackSync);

// meLiveSessionObjSyncClearStorage(): every buffer's storage returned and object list emptied, and the eight id lists
// emptied (their blocks kept). The guest returns the third list's base, which no caller reads.
void meLiveSessionObjSyncClearStorage() {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  for (liveObjSyncBuffer_s& buffer : sync->buffers) {
    meLiveSessionObjSyncClearStorageBuffer(&buffer);
  }
  for (liveObjSyncExtra_s& extra : sync->extra) {
    meLiveSessionObjSyncClearStorageBuffer(&extra.buffer);
  }
  for (ds::dsList2_s& list : sync->requestLists) {
    EmptyList(&list);
  }
  for (ds::dsList2_s& list : sync->answerLists) {
    EmptyList(&list);
  }
}
DETIP_NATIVE(sub_8223AE90, meLiveSessionObjSyncClearStorage);

// meLiveSessionObjSyncCanSyncBaseTypes(inst, type): whether the instance syncs as that type: only an instance of the
// current session's key; one marked to skip a sync has the mark cleared and does not; types 0, 2, 3 and 4 also need
// objNetSyncCanSync to succeed.
uint32_t meLiveSessionObjSyncCanSyncBaseTypes(obj::objInst_s* inst, uint32_t type) {
  if (inst->_id.complete.save != CurrentKey()) {
    return 0;
  }
  const uint32_t flags = inst->_netsync.properties;
  if ((flags & kSkipSync) != 0) {
    inst->_netsync.properties = flags & ~kSkipSync;
    return 0;
  }
  const int32_t kind = static_cast<int32_t>(type);
  if (kind == 0 || (kind > 1 && kind <= 4)) {
    return CanSync(inst);
  }
  return 1;
}
DETIP_NATIVE(sub_8223AFF0, meLiveSessionObjSyncCanSyncBaseTypes);

// meLiveSessionObjSyncMessageHandler(user, data, bit, address, context): an object sync message: its id and extra
// data unpacked, handed to meLiveSessionObjSyncMessageHandlerData when there is a user, and the data buffer released.
// That handler's result, 0 without a user.
uint32_t meLiveSessionObjSyncMessageHandler(liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const liveNetworkAddress_s* address, void* context) {
  uint32_t msgId = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &msgId, 0, bit);
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  uint32_t values = 0;
  liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, &values, bit);
  uint8_t userKey = 0;
  uint32_t offset = liveSessionObjSyncUnpackUsingStaticBufferForExtraData(buffer, 0, &userKey, &values);
  uint32_t result = 0;
  if (user != nullptr) {
    result = meLiveSessionObjSyncMessageHandlerData(userKey, msgId & 0xFFFF, buffer, 1, values, &offset);
  }
  ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_8223B0E8, meLiveSessionObjSyncMessageHandler);

// meLiveSessionObjSyncNetSyncPackCreate(inst, target): the instance's create packed (update set 0 after the create
// header): its id, then the header's size, definition id and parameters asset. Clears the instance's pending create
// mark; always 1.
uint32_t meLiveSessionObjSyncNetSyncPackCreate(obj::objInst_s* inst, liveMsgsStorage_s* target) {
  net::netPackInst_s* createPack = &net::netPackCommonGetWorkspace()->objWithSizeAndObjDefIdAndParamsAid;
  uint32_t size = 0;
  uint32_t offset = 0;
  obj::objNetSyncGetUpdateSize(0, inst, inst->defId, &size);
  uint8_t* buffer = liveSessionObjSyncPackGetStorage(target, createPack->sizeInBits + size, &offset);
  const uint32_t start = offset;
  offset = createPack->sizeInBits + start;
  obj::objNetSyncCallGenericPack(0, inst, inst->defId, buffer, &offset);
  size = offset - start;
  net::netPackCommonAvatarTo(buffer, &inst->_id.complete, start, 1);
  net::netPackInstCompressTo(createPack, buffer, &size, 1, start);
  size = inst->defId;
  net::netPackInstCompressTo(createPack, buffer, &size, 2, start);
  net::netPackInstCompressTo(createPack, buffer, inst->objParamsAid, 3, start);
  inst->_netsync.properties &= ~kCreatePending;
  return 1;
}
DETIP_NATIVE(sub_8223B1D0, meLiveSessionObjSyncNetSyncPackCreate);

// meLiveSessionObjSyncPostTickBuffer(buffer, request, target, name): a buffer with waiting objects (or a storage
// holding data) has the request's post tick called and every waiting object packed, then its storages sent (to the
// target, or to the session with the request's message id and properties) and its waiting objects let go of. Then the
// mean of its last sizes: with ten of them, without the largest and the smallest.
void meLiveSessionObjSyncPostTickBuffer(liveObjSyncBuffer_s* buffer, const liveObjSyncRequest_s* request, uint32_t target, const char* name) {
  ds::dsList2_s* objects = &buffer->objects;
  const bool hasObjects = HasObjects(buffer);
  const liveMsgsStorage_s* storage = FirstStorage(buffer);
  if ((hasObjects && objects->listSize != 0) || (storage != nullptr && storage->dataSizeInBits != 0)) {
    if (HasObjects(buffer)) {
      request->postTick(buffer, request, target, name);
      uint8_t* end = objects->top;
      for (uint8_t* at = objects->base; at < end; at += sizeof(Ptr<obj::objInst_s>)) {
        meLiveSessionObjSyncPackSync(*reinterpret_cast<Ptr<obj::objInst_s>*>(at), buffer, request);
      }
    }
    const int32_t to = static_cast<int8_t>(target);
    const uint32_t sendTo = to > -1 ? target : 0xFFFFFFFFu;
    const uint32_t mode = to > -1 ? 1u : (request->toAll != 0 ? 2u : 0u);
    liveMsgsStorageSendToGroup(FirstStorage(buffer), liveSessionGetWorkspace()->current, mode, sendTo, 0, request->msgId, request->properties);
    if (HasObjects(buffer)) {
      objects->top = objects->base;
      objects->listSize = 0;
    }
  }
  const uint32_t count = buffer->count;
  if (count == 0) {
    return;
  }
  const bool full = count == kObjSyncSizes;
  uint32_t smallest = 0xFFFFFFFFu;
  uint32_t largest = 0;
  uint32_t sum = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t size = buffer->sizes[i];
    sum += size;
    if (full) {
      smallest = std::min(smallest, size);
      largest = std::max(largest, size);
    }
  }
  if (full) {
    buffer->average = (sum - largest - smallest) / (count - 2);
    return;
  }
  buffer->average = sum / count;
}
DETIP_NATIVE(sub_8223B8C0, meLiveSessionObjSyncPostTickBuffer);

// The object sync tick of a user's request list (list, userKey) (name proposed): while the user is in the current
// session, every id of the list whose object exists here is synced, and the others are asked for: packed after the
// local user's key and their count, the first buffer's post tick run, then sent to the session (message 40) while the
// game live wait is set. The list is emptied and the data buffer let go of.
void liveSessionObjSyncTickRequestList(ds::dsList2_s* list, uint32_t userKey) {
  if (list->listSize == 0) {
    return;
  }
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  if (liveSessionGroupUserIsSet(kSessionKeyCurrent, userKey) != 0) {
    uint32_t count = 0;
    uint32_t bits = sync->pack.sizeInBits;
    uint8_t* end = list->top;
    for (uint8_t* entry = list->base; entry < end; entry += sizeof(obj::gameIdComplete_s)) {
      avatar::avatarInst_s* owner = game::gameIdFindOwner(IdAt(entry), 0, 1);
      if (owner != nullptr) {
        liveSessionObjSyncRequestSync(&owner->objectInstance, 0);
        continue;
      }
      ++count;
      bits += net::netPackCommonAvatarTo(buffer, IdAt(entry), bits, 1);
    }
    meLiveSessionObjSyncPostTickBuffer(&sync->buffers[0], &Requests()[0], userKey, kPostTickNames[0]);
    if (count != 0 && game::gameLiveMainGetWaiting() != 0) {
      const uint32_t sessionKey = CurrentKey();
      const uint32_t localKey = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(LocalUserKey(sessionKey))));
      net::netPackInstCompressTo(&sync->pack, buffer, &localKey, 0, 0);
      net::netPackInstCompressTo(&sync->pack, buffer, &count, 1, 0);
      liveSessionSendMessage(sessionKey, 1, userKey, 1, kMsgIdsRequest, 0, nullptr, buffer, bits);
    }
  }
  list->listSize = 0;
  list->top = list->base;
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8223BA78, liveSessionObjSyncTickRequestList);

// The object sync tick of a user's answer list (list, memberKey) (name proposed): while the member and the local user
// are in the current session, the list's ids are packed after the local user's key and their count, and sent to the
// member (message 39) while the session runs. The list is emptied.
void liveSessionObjSyncTickAnswerList(ds::dsList2_s* list, uint32_t memberKey) {
  if (list->listSize == 0) {
    return;
  }
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  if (liveSessionGroupUserIsSet(kSessionKeyCurrent, memberKey) != 0 && static_cast<int8_t>(LocalUserKey(kSessionKeyCurrent)) != -1) {
    uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
    const uint32_t countField = list->listSize;
    const uint32_t localKey = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(LocalUserKey(CurrentKey()))));
    net::netPackInstCompressTo(&sync->pack, buffer, &localKey, 0, 0);
    net::netPackInstCompressTo(&sync->pack, buffer, &countField, 1, 0);
    uint32_t bits = sync->pack.sizeInBits;
    for (uint8_t* entry = list->base; entry < list->top; entry += sizeof(obj::gameIdComplete_s)) {
      bits += net::netPackCommonAvatarTo(buffer, IdAt(entry), bits, 1);
    }
    liveSessionInst_s* session = liveSessionGetWorkspace()->current;
    if (session != nullptr) {
      const int32_t state = session->mode;
      const int32_t key = static_cast<int8_t>(memberKey);
      if ((state == 2 || state == 4 || state == 3) && key != -1) {
        liveSessionGroup_s* group = &session->group;
        if (MemberInUse(GroupMember(group, memberKey))) {
          const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, memberKey);
          if (address != nullptr) {
            liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgIdsAnswer, 0, nullptr, buffer, bits, address, 0, 1, 0, 0);
          }
        }
      }
    }
    ReleaseDataBuffer(buffer);
  }
  list->listSize = 0;
  list->top = list->base;
}
DETIP_NATIVE(sub_8223BC88, liveSessionObjSyncTickAnswerList);

// meLiveSessionObjSyncSetMode(mode): the object sync's mode. Starting from idle (0) every buffer loses its storages
// and waiting objects and every id list is emptied; going idle clears the storage.
void meLiveSessionObjSyncSetMode(uint32_t mode) {
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  const int32_t current = static_cast<int32_t>(sync->state);
  if (static_cast<int32_t>(mode) == current) {
    return;
  }
  if (current == 0) {
    for (liveObjSyncBuffer_s& buffer : sync->buffers) {
      ResetBuffer(&buffer);
    }
    for (liveObjSyncExtra_s& extra : sync->extra) {
      ResetBuffer(&extra.buffer);
    }
    for (ds::dsList2_s& list : sync->requestLists) {
      EmptyList(&list);
    }
    for (ds::dsList2_s& list : sync->answerLists) {
      EmptyList(&list);
    }
  }
  sync->state = mode;
  if (mode == 0) {
    meLiveSessionObjSyncClearStorage();
  }
}
DETIP_NATIVE(sub_8223ABF0, meLiveSessionObjSyncSetMode);

// meLiveSessionObjSyncMessageHandlerData(userKey, msgId, data, flag, count, offset): count records of an object sync
// message read from data at *offset (moved on past each): 33 and 34 an instance's create, 35 an id whose owner syncs
// again, 36 an instance's destroy, 37 an instance's update, 38 an id whose owner gets its sync time (shorter for an id
// of this box), 39 an id added to the user's request list, 40 a create the user's scene drops from its pending list.
// Always 0.
uint32_t meLiveSessionObjSyncMessageHandlerData(uint32_t userKey, uint32_t msgId, const uint8_t* data, uint32_t flag, uint32_t count, uint32_t* offset) {
  if (count == 0) {
    return 0;
  }
  const uint32_t record = (msgId & 0xFFFF) - kMsgObjSyncFirst;
  liveObjSyncWorkspace_s* sync = liveObjSyncGetWorkspace();
  for (uint32_t left = count; left != 0; --left) {
    switch (record) {
      case 0:
      case 1:
        // The original passes a fourth word, 1, the native unpack does not take.
        obj::objNetSyncUnpackCreate(data, offset, record);
        break;
      case 2: {
        obj::gameIdComplete_s id{};
        net::netPackCommonAvatarFrom(data, &id, *offset, 1);
        *offset += kIdBits;
        avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1, 1);
        if (owner != nullptr) {
          liveSessionObjSyncRequestSync(&owner->objectInstance, 0);
        }
        break;
      }
      case 3:
        obj::objNetSyncUnpackDestroy(data, offset);
        break;
      case 4:
        UnpackUpdate(data, offset);
        break;
      case 5: {
        obj::gameIdComplete_s id{};
        net::netPackCommonAvatarFrom(data, &id, *offset, 0);
        *offset += kIdBits;
        avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1, 1);
        if (owner == nullptr) {
          break;
        }
        obj::objInst_s* object = &owner->objectInstance;
        const bool local = static_cast<int8_t>(obj::objIdIsLocal(object->_id.complete.key, object->_id.complete.save)) == -1;
        object->_netsync.lifeTimer = local ? kSyncTimeLocal : kSyncTimeRemote;
        break;
      }
      case 6: {
        obj::gameIdComplete_s id{};
        net::netPackCommonAvatarFrom(data, &id, *offset, 1);
        const int32_t key = static_cast<int8_t>(userKey);
        *offset += kIdBits;
        // Retail indexes the lists with any key; natively a key outside the four has no list.
        if (key < 0 || key >= static_cast<int32_t>(kObjSyncIdLists)) {
          break;
        }
        ds::dsList2_s* list = &sync->requestLists[key];
        if (liveSessionObjSyncIdListHas(list, &id) == 0) {
          liveSessionObjSyncIdListAdd(list, &id);
        }
        break;
      }
      case 7: {
        obj::objNetSyncCreateParams_s params{};
        const uint32_t bits = net::netPackCommonAvatarFrom(data, &params.gameId, *offset, 1);
        *offset += bits;
        avatar::netsync::avatarNetSyncScene_s* scene = avatar::avatarNetSyncGetSceneFromParams(userKey);
        if (scene != nullptr) {
          game::gameLiveSessionPropertiesRemoveRecord(scene, &params);
        }
        break;
      }
      default:
        break;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8223B488, meLiveSessionObjSyncMessageHandlerData);

// liveSessionUserTickAll(): every session user's quality updated once a pass; a pass starts over each time a user's
// quality runs out (that user removed when the session allows it). Every so often (the list's timer) the lowest
// qualities of the remote users are kept and, when this box hosts the session, the lowest goes to the session group's
// unique remote boxes (message 9) and every remote user is pinged.
void liveSessionUserTickAll() {
  liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  const liveSessionInst_s* session = liveSessionGetWorkspace()->current;
  float timer = users->timer;
  bool expired = false;
  if (timer > 0.0f) {
    timer -= app::appGetDeltaTick();
    users->timer = timer;
    expired = !(timer > 0.0f);
  }
  bool refresh = false;
  if (expired || !(timer > kTimerLive)) {
    refresh = true;
    users->timer = kQualityInterval;
  }
  float lowestSet2 = 1.0f;
  float lowestSet1 = 1.0f;
  float lowest208 = 1.0f;
  float lowestSet0 = 1.0f;
  for (bool restart = true; restart;) {
    restart = false;
    if (!users->sentinel.nextPtr) {
      break;
    }
    for (ds::dsLinkedListNode_s* node = users->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
      liveSessionUser_s* user = OwnerOf<liveSessionUser_s>(node);
      if (user->ticked != 0) {
        continue;
      }
      user->ticked = 1;
      if (liveSessionUserUpdateQuality(user) == 0) {
        RemoveLostUser(user, session);
        restart = true;
        break;
      }
      if (refresh && (user->properties & kUserLocal) == 0) {
        KeepLowest(lowestSet2, user->stats[2].mean);
        KeepLowest(lowestSet1, user->stats[1].mean);
        KeepLowest(lowest208, user->remoteQuality);
        KeepLowest(lowestSet0, user->stats[0].mean);
      }
    }
    if (!restart) {
      for (ds::dsLinkedListNode_s* node = users->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
        OwnerOf<liveSessionUser_s>(node)->ticked = 0;
      }
    }
  }
  liveSessionInst_s* current = liveSessionGetWorkspace()->current;
  if (refresh && current != nullptr) {
    users->qualitySet2 = lowestSet2;
    users->qualitySet1 = lowestSet1;
    users->qualitySet0 = lowestSet0;
    const bool hosting = current->mode == 0 || current->hosting != 0;
    users->quality208 = hosting ? lowest208 : 1.0f;
    float lowest = lowestSet2;
    users->qualityLowest = lowest;
    if (lowestSet0 < lowestSet2) {
      lowest = lowestSet0;
      users->qualityLowest = lowest;
    }
    if (lowestSet1 < lowest) {
      lowest = lowestSet1;
      users->qualityLowest = lowest;
    }
    if (hosting) {
      uint8_t message[8] = {};
      StoreMsgFloat(message, lowest);
      message[4] = static_cast<uint8_t>(current->key);
      const int32_t state = current->mode;
      if (state == 2 || state == 4 || state == 3) {
        liveSessionGroup_s* group = &current->group;
        const int32_t count = static_cast<int32_t>(group->uniqueRemoteCount);
        for (int32_t i = 0; i < count; ++i) {
          const uint32_t remote = static_cast<uint8_t>(group->uniqueRemoteKeys[i]);
          if (!MemberInUse(GroupMember(group, remote))) {
            continue;
          }
          const liveNetworkAddress_s* address = liveSessionGroupGetAddress(group, remote);
          if (address != nullptr) {
            liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgUserQuality, kMsgUserQualityProperties, message, nullptr, 0, address, 0, 1, 0, 0);
          }
        }
      }
      liveMsgsOutboxGetWorkspace()->pingRequested = 1;
    }
  }
}
DETIP_NATIVE(sub_8223C1A8, liveSessionUserTickAll);

}  // namespace detip::native::live
