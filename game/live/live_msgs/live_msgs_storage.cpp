// live_msgs_storage, native: the store of message storages (a packet's worth of data each) that outgoing and incoming
// messages are packed into, grown on demand and guarded by a spin lock (stage 1 game/live/live_msgs/live_msgs_storage.cpp).

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"
#include "ml/ml_net.h"

namespace detip::native::live {

namespace {

constexpr int32_t kFirstStorages = 250;
constexpr int32_t kMoreStorages = 100;

// The storage's own failures of meLiveMsgsStoragePassesSuitabilityTests.
constexpr uint32_t kErrorTerminated = 0x80140A0Fu;
constexpr uint32_t kErrorFull = 0x80140A06u;
constexpr uint32_t kErrorOtherAddress = 0x80140A07u;

// The fields a storage starts with when it is handed out or back, its properties aside.
void ResetStorage(liveMsgsStorage_s* storage, uint32_t properties) {
  std::memset(&storage->address, 0, sizeof(liveNetworkAddress_s));
  storage->chain.prevPtr = nullptr;
  storage->chain.nextPtr = nullptr;
  storage->sequence = 0;
  storage->retryTimer = 0.0f;
  storage->sentAtCpuTime = 0;
  storage->dataSizeInBits = 0;
  storage->sentAttempts = 0;
  storage->maxTimeouts = 0;
  storage->retries = 0;
  storage->properties = properties;
}

// The first node of the list a node is in, back along prev.
ds::dsLinkedListNode_s* FirstOf(ds::dsLinkedListNode_s* node) {
  while (node->prevPtr) {
    node = node->prevPtr;
  }
  return node;
}

int32_t Converted(uint32_t result) {
  return static_cast<int32_t>(obj::objNetSyncCanSync(result));
}

}  // namespace

// liveMsgsStorageInit(params): the store set up once, with 250 storages. Returns 0.
int32_t liveMsgsStorageInit(const liveMainParams_s* params) {
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  const int32_t initialised = store->initialised;
  if (initialised == 0) {
    store->sentinel.prevPtr = nullptr;
    store->totalCreated = initialised;
    store->sentinel.nextPtr = nullptr;
    store->totalLocal = 0;
    store->initialised = 1;
    store->lock.lockedThread = -1;
    meLiveMsgsStorageCreateMoreStorage(kFirstStorages);
  }
  return 0;
}
DETIP_NATIVE(sub_82231B78, liveMsgsStorageInit);

// liveMsgsStorageGetFromStorage(a): a storage out of the store, under its lock.
liveMsgsStorage_s* liveMsgsStorageGetFromStorage(uint32_t a) {
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  SpinLock(store->lock);
  liveMsgsStorage_s* storage = meLiveMsgsStorageGetFromStorage(a);
  SpinUnlock(store->lock);
  return storage;
}
DETIP_NATIVE(sub_82231BE0, liveMsgsStorageGetFromStorage);

// liveMsgsStorageReturnToStorage(storage): the storage reset, taken off its list and put back first in the store.
void liveMsgsStorageReturnToStorage(liveMsgsStorage_s* storage) {
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  SpinLock(store->lock);
  ResetStorage(storage, kStorageInStore);
  Unlink(&storage->link);
  LinkAfterFirst(&store->sentinel, &storage->link);
  ++store->totalLocal;
  SpinUnlock(store->lock);
}
DETIP_NATIVE(sub_82231C38, liveMsgsStorageReturnToStorage);

// liveMsgsStorageAddData(list, a, src, sizeInBits, srcBit, address, b, c): sizeInBits bits of src from srcBit appended
// to the first storage of list with room for them. Returns that storage, null when none has room.
liveMsgsStorage_s* liveMsgsStorageAddData(liveMsgsStorage_s* list, uint32_t a, const uint8_t* src, uint32_t sizeInBits, uint32_t srcBit, const liveNetworkAddress_s* address, uint32_t b, uint32_t c) {
  liveMsgsStorage_s* found = meLiveMsgsStorageGetSuitableStorage(list, 1, address, sizeInBits, kStorageMustUseThisStorage, c);
  if (found != nullptr) {
    ml::mlNetCompressBlob(src, srcBit, found->data, found->dataSizeInBits, sizeInBits);
    found->dataSizeInBits = static_cast<uint16_t>(found->dataSizeInBits + sizeInBits);
  }
  return found;
}
DETIP_NATIVE(sub_82231D48, liveMsgsStorageAddData);

// liveMsgsStorageSendToGroup(list, inst, a, b, c, d, e): every storage of list that holds data sent through the
// instance's group (sendToType a, member key b, message d with properties e), and every storage returned to the store.
void liveMsgsStorageSendToGroup(liveMsgsStorage_s* list, liveSessionInst_s* group, uint32_t a, uint32_t b, uint32_t unused, uint32_t d, uint32_t e) {
  if (list == nullptr) {
    return;
  }
  ds::dsLinkedListNode_s* node = FirstOf(&list->link)->nextPtr;
  while (node != nullptr) {
    liveMsgsStorage_s* unit = OwnerOf<liveMsgsStorage_s>(node);
    const uint32_t bits = unit->dataSizeInBits;
    ds::dsLinkedListNode_s* next = unit->link.nextPtr;
    if (bits != 0) {
      liveSessionGroupSendMessage(group, a, b, 1, d, e, nullptr, unit->data, bits, 0);
    }
    liveMsgsStorageReturnToStorage(unit);
    node = next;
  }
}
DETIP_NATIVE(sub_82231DB8, liveMsgsStorageSendToGroup);

// liveMsgsStorageClearIndividualsBuffer(storage): the storage emptied of data and its address, no longer terminated.
void liveMsgsStorageClearIndividualsBuffer(liveMsgsStorage_s* storage) {
  storage->dataSizeInBits = 0;
  storage->properties &= ~kStorageTerminated;
  std::memset(storage->data, 0, sizeof(storage->data));
  std::memset(&storage->address, 0, sizeof(liveNetworkAddress_s));
}
DETIP_NATIVE(sub_82231E68, liveMsgsStorageClearIndividualsBuffer);

// meLiveMsgsStorageCreateMoreStorage(count): count new storages in one cleared block (the process heap's on the
// guest), each reset and put first in the store.
void meLiveMsgsStorageCreateMoreStorage(int32_t count) {
  liveMsgsStorage_s* block = static_cast<liveMsgsStorage_s*>(AllocateCleared(static_cast<size_t>(static_cast<uint32_t>(count)) * sizeof(liveMsgsStorage_s)));
  if (count <= 0) {
    return;
  }
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  liveMsgsStorage_s* storage = block;
  for (int32_t left = count; left != 0; --left) {
    ResetStorage(storage, kStorageInStore);
    storage->link.prevPtr = nullptr;
    storage->link.nextPtr = nullptr;
    LinkAfterFirst(&store->sentinel, &storage->link);
    ++store->totalLocal;
    ++store->totalCreated;
    ++storage;
  }
}
DETIP_NATIVE(sub_82231EC8, meLiveMsgsStorageCreateMoreStorage);

// meLiveMsgsStoragePassesSuitabilityTests(storage, a, address, sizeInBits, properties): 0 when the storage takes
// sizeInBits more bits: it is not terminated, has the room, and (MustUseSameAddress) goes to address, or an error.
uint32_t meLiveMsgsStoragePassesSuitabilityTests(liveMsgsStorage_s* storage, uint32_t a, const liveNetworkAddress_s* address, uint32_t sizeInBits, uint32_t properties) {
  if (storage->properties & kStorageTerminated) {
    return kErrorTerminated;
  }
  if (kStorageDataBits - storage->dataSizeInBits < sizeInBits) {
    return kErrorFull;
  }
  if ((properties & kStorageMustUseSameAddress) && storage->address.addressSet != 0 && liveNetworkAddressAreEqual(address, &storage->address) == 0) {
    return kErrorOtherAddress;
  }
  return 0;
}
DETIP_NATIVE(sub_82231FD8, meLiveMsgsStoragePassesSuitabilityTests);

// meLiveMsgsStorageGetSuitableStorage(list, a, address, sizeInBits, properties, b): the storage of list that passes
// the suitability tests: list itself (a new storage when it is null), else the first of its list. Without one, a new
// storage appended to the list with CanAddExtraStorage, else null.
liveMsgsStorage_s* meLiveMsgsStorageGetSuitableStorage(liveMsgsStorage_s* list, uint32_t a, const liveNetworkAddress_s* address, uint32_t sizeInBits, uint32_t properties, uint32_t b) {
  liveMsgsStorage_s* head = list;
  if (head == nullptr) {
    head = meLiveMsgsStorageGetFromStorage(b);
  }
  if (Converted(meLiveMsgsStoragePassesSuitabilityTests(head, 1, address, sizeInBits, properties)) >= 0) {
    return head;
  }
  liveMsgsStorage_s* found = nullptr;
  for (ds::dsLinkedListNode_s* node = FirstOf(&head->link)->nextPtr; node != nullptr; node = node->nextPtr) {
    if (found != nullptr) {
      return found;
    }
    liveMsgsStorage_s* storage = OwnerOf<liveMsgsStorage_s>(node);
    if (Converted(meLiveMsgsStoragePassesSuitabilityTests(storage, 1, address, sizeInBits, properties)) >= 0) {
      found = storage;
    }
  }
  if (found != nullptr || !(properties & kStorageCanAddExtraStorage)) {
    return found;
  }
  liveMsgsStorage_s* added = meLiveMsgsStorageGetFromStorage(b);
  Append(&head->link, &added->link);
  return added;
}
DETIP_NATIVE(sub_82232090, meLiveMsgsStorageGetSuitableStorage);

// meLiveMsgsStorageGetFromStorage(a): the store's first storage (100 more made when it is empty), reset and taken off
// the store.
liveMsgsStorage_s* meLiveMsgsStorageGetFromStorage(uint32_t a) {
  liveMsgsStorageInst_s* store = liveMsgsStorageGetWorkspace();
  ds::dsLinkedListNode_s* node = store->sentinel.nextPtr;
  if (node == nullptr) {
    meLiveMsgsStorageCreateMoreStorage(kMoreStorages);
    node = store->sentinel.nextPtr;
  }
  liveMsgsStorage_s* storage = OwnerOf<liveMsgsStorage_s>(node);
  ResetStorage(storage, kStorageTakenOut);
  --store->totalLocal;
  Unlink(&storage->link);
  return storage;
}
DETIP_NATIVE(sub_822321C0, meLiveMsgsStorageGetFromStorage);

}  // namespace detip::native::live
