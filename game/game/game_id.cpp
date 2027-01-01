// game_id, native: the ids game objects share across boxes and saves (stage 1 game/game/game_id.cpp), kept in per
// session storages of 50 ids a unit, one for this box and one per remote box, and the patch up tasks waiting for an
// id's owner.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar_types.h"
#include "game/game/game.h"
#include "game/game/game_pending.h"
#include "game/game/game_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live.h"
#include "game/live/live_types.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::game {

namespace {

using obj::gameIdComplete_s;
using obj::gameIdInst_s;
using serialise::serialiseStream_s;

constexpr float kTimerDone = std::bit_cast<float>(0x3A83126Fu);  // 0x8204A4A0: 0.001
constexpr float kRequestPeriod = 5.0f;                           // 0x820E6E90

constexpr const char* kNameGameId = "gameId";                  // 0x82119AE4
constexpr const char* kNameGameIdComplete = "gameIdComplete";  // 0x82119AEC
constexpr const char* kNameId = "id";                          // 0x8210CD44
constexpr const char* kNameKey = "key";                        // 0x82111EB4
constexpr const char* kNameSave = "save";                      // 0x82119AFC
constexpr const char* kNameIndex = "index";                    // 0x8210B728

constexpr uint32_t kGameIdStructure = 6001;   // the node type of a gameIdInst_s
constexpr uint32_t kStructureNodeType = 18;   // a plain structure node
constexpr uint8_t kSaveWrap = 15;             // the save count starts over below this
constexpr uint16_t kIdWrap = 0x1FFF;          // the next id number starts over at 1 here
constexpr uint32_t kNoSessionIndex = 100;     // the current session's key without one
constexpr uint32_t kCurrentSessionIndex = 101;
constexpr int32_t kObjClassAvatar = 2;        // the class whose owners can be waiting to be deleted

// The live session states an id's session counts as running in.
constexpr int32_t kSessionStateA = 2;
constexpr int32_t kSessionStateB = 3;
constexpr int32_t kSessionStateC = 4;

// The workspace net pack's four entries (0x82BF1C70): the save count (0 to 15), the number (0 to 0x1FFF), the key (-1
// to 3) and the session index (0 or 1). Writable data the pack's set up fills.
constexpr uint32_t kNetPackEntryCount = 4;
constexpr uint32_t kPackTypeUnsigned = 1;
constexpr uint32_t kPackTypeInt = 0;

net::netPackEntry_s* NetPackEntries() {
  static net::netPackEntry_s entries[kNetPackEntryCount] = {
      {kPackTypeUnsigned, 0, 0, 0, {0.0f, 0, 0}, {0.0f, 0, 15}, {0.0f, 0, 0}},
      {kPackTypeUnsigned, 0, 0, 0, {0.0f, 0, 0}, {0.0f, 0, 0x1FFF}, {0.0f, 0, 0}},
      {kPackTypeInt, 0, 0, 0, {0.0f, 0xFFFFFFFFu, 0}, {0.0f, 3, 0}, {0.0f, 0, 0}},
      {kPackTypeInt, 0, 0, 0, {0.0f, 0, 0}, {0.0f, 1, 0}, {0.0f, 0, 0}},
  };
  return entries;
}

// The live session of a session index: the current one for 101, else the instance of that index.
const live::liveSessionInst_s* SessionOfIndex(uint32_t index) {
  const live::liveSessionWorkspace_s* sessions = live::liveSessionGetWorkspace();
  if (index == kCurrentSessionIndex) {
    return sessions->current;
  }
  return index < live::kSessionKeys ? sessions->instances[index].get() : nullptr;
}

// The first id of the unit holding a number in a storage.
gameIdInst_s* FirstInUnit(gameIdStorage_s* storage, uint16_t id) {
  const uint32_t unit = static_cast<uint32_t>(static_cast<int32_t>(id) / static_cast<int32_t>(kGameIdsPerUnit));
  return reinterpret_cast<gameIdInst_s*>(storage->units[unit].sentinel.nextPtr.get());
}

// The storage of a box (kGameIdKeyLocal for this one) in a session index.
gameIdStorage_s* Storage(uint32_t index, uint8_t key) {
  if (key == kGameIdKeyLocal) {
    return gameIdWorkspaceGetLocalStorage(index);
  }
  return gameIdWorkspaceGetRemoteStorage(index, static_cast<int8_t>(key));
}

// Whether two ids are one: their box, number and save count, and when asked their session index.
bool SameId(const gameIdComplete_s& inst, const gameIdComplete_s& id, bool withIndex) {
  return inst.key == id.key && id.id == inst.id && id.unknown_03 == inst.unknown_03 && (!withIndex || id.save == inst.save);
}

// A patch up task's timer counted down by the frame, held at zero (a NaN timer is left alone).
void CountDown(float* timer) {
  const float left = *timer;
  if (left > 0.0f) {
    const float counted = left - app::appGetDeltaTick();
    *timer = counted;
    if (!(counted > 0.0f)) {
      *timer = 0.0f;
    }
  }
}

bool IsRead(uint32_t type) {
  return type == serialise::kStreamRead || type == serialise::kStreamReadStub;
}

bool IsWrite(uint32_t type) {
  return type == serialise::kStreamWrite || type == serialise::kStreamWriteStub;
}

}  // namespace

gameIdWorkspace_s* gameIdGetWorkspace() {
  static gameIdWorkspace_s* workspace = New<gameIdWorkspace_s>();
  return workspace;
}

gameIdPatchup_s* gameIdGetPatchup() {
  static gameIdPatchup_s* patchup = New<gameIdPatchup_s>();
  return patchup;
}

net::netPackInst_s* gameIdGetPack() {
  return &gameIdGetWorkspace()->netpack;
}

gameIdStorage_s* gameIdWorkspaceGetLocalStorage(uint32_t save) {
  return &gameIdGetWorkspace()->sessions[save].localStorage;
}

// A remote box's storage, as the original computes it: index * 5 + key storages past the first session's local one,
// so a key of -1 (never asked for) or past 3 runs into the neighbouring storages as on the guest.
gameIdStorage_s* gameIdWorkspaceGetRemoteStorage(uint32_t save, int32_t key) {
  gameIdStorage_s* first = &gameIdGetWorkspace()->sessions[0].localStorage;
  return first + 1 + (static_cast<int32_t>(save) * 5 + key);
}

// gameIdMasterTick(): the patch up tasks run. A task asks for its id's owner every 5 seconds and otherwise only looks
// it up; once found the owner goes to the task's slot and its callback, and the task is freed, as it is when it times
// out.
void gameIdMasterTick() {
  ds::dsLinkedListNode_s* node = gameIdGetPatchup()->taskList.nextPtr;
  while (node != nullptr) {
    auto* task = reinterpret_cast<gameIdPatchupTask_s*>(node);
    ds::dsLinkedListNode_s* next = task->listNode.nextPtr;
    CountDown(&task->requestTimer);
    const gameIdComplete_s* id = &task->idToMatch;
    avatar::avatarInst_s* owner = nullptr;
    if (task->requestTimer < kTimerDone) {
      owner = gameIdFindOwner(id, 1, 1);
      task->requestTimer = kRequestPeriod;
    } else {
      owner = gameIdFindOwner(id, 0, 1);
    }
    bool finished = true;
    if (owner != nullptr) {
      if (task->matchedObj != nullptr) {
        *task->matchedObj = owner;
      }
      if (task->onPatchupCallback != nullptr) {
        task->onPatchupCallback(owner, id, task->onPatchupCallbackContext);
      }
    } else {
      CountDown(&task->timeout);
      finished = task->timeout < kTimerDone;
    }
    if (finished) {
      Unlink(&task->listNode);
      gl::glMemFree(task);
    }
    node = next;
  }
}
DETIP_NATIVE(sub_822219C0, gameIdMasterTick);

// gameIdMasterInit(): the next id 1, the workspace net pack over its four entries, every storage empty with units of
// 50 ids, and no patch up tasks.
void gameIdMasterInit() {
  gameIdWorkspace_s* workspace = gameIdGetWorkspace();
  net::netPackEntry_s* entries = NetPackEntries();
  workspace->netpack.sizeInBits = 0;
  workspace->netpack.firstEntry = entries;
  workspace->nextId = 1;
  workspace->netpack.numOfEntries = kNetPackEntryCount;
  workspace->netpack.sizeInBytes = 0;
  for (uint32_t entry = 0; entry < kNetPackEntryCount; ++entry) {
    net::meNetPackSetValues(&entries[entry]);
  }
  net::meNetPackRecalculateBitOffsets(&workspace->netpack);
  for (gameIdSessionStorage_s& session : workspace->sessions) {
    gameIdStorage_s* storages[] = {&session.localStorage, &session.remoteStorage[0], &session.remoteStorage[1], &session.remoteStorage[2], &session.remoteStorage[3]};
    for (gameIdStorage_s* storage : storages) {
      storage->numOfItems = 0;
      int32_t upperLimit = static_cast<int32_t>(kGameIdsPerUnit);
      for (gameIdStorageUnit_s& unit : storage->units) {
        unit.upperLimit = upperLimit;
        unit.numOfItemsInUnit = 0;
        unit.sentinel.prevPtr = nullptr;
        unit.sentinel.nextPtr = nullptr;
        upperLimit += static_cast<int32_t>(kGameIdsPerUnit);
      }
    }
  }
  gameIdPatchup_s* patchup = gameIdGetPatchup();
  patchup->taskList.nextPtr = nullptr;
  patchup->taskList.prevPtr = nullptr;
}
DETIP_NATIVE(sub_82221D58, gameIdMasterInit);

// gameIdSetup(inst, params, owner): the owner's id, the one in the parameters (made local when created locally) or a
// new one, added to the storage of its box and session.
void gameIdSetup(gameIdInst_s* inst, const obj::gameIdParams_s* params, obj::objInst_s* owner) {
  inst->owner = owner;
  inst->node.prevPtr = nullptr;
  inst->node.nextPtr = nullptr;
  if (params->useParams != 0) {
    if (&inst->complete != &params->id) {
      CopyGameIdComplete(&inst->complete, &params->id);
    }
    if (params->createdLocally != 0) {
      inst->complete.key = kGameIdKeyLocal;
    }
  } else {
    gameIdGenerate(&inst->complete);
  }
  meGameIdWorkspaceStorageAdd(Storage(inst->complete.save, inst->complete.key), inst);
}
DETIP_NATIVE(sub_82221E68, gameIdSetup);

// meGameIdSessionIsRunning(id): whether the live session of the id's index exists and is in states 2 to 4.
int32_t meGameIdSessionIsRunning(const gameIdComplete_s* id) {
  const live::liveSessionInst_s* session = SessionOfIndex(id->save);
  if (session == nullptr) {
    return 0;
  }
  const int32_t state = session->mode;
  return state == kSessionStateA || state == kSessionStateC || state == kSessionStateB ? 1 : 0;
}
DETIP_NATIVE(sub_82221F80, meGameIdSessionIsRunning);

// gameIdFindOwner(id, requestIfMissing, skipDestroyed): the object owning the id in its box's storage of its session,
// or null. Another box's id without an owner is asked for when requestIfMissing is set and its session runs;
// skipDestroyed hides an avatar owner that waits to be deleted.
avatar::avatarInst_s* gameIdFindOwner(const gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed) {
  obj::objInst_s* owner = nullptr;
  const uint8_t key = id->key;
  const uint16_t number = id->id;
  const uint8_t index = id->save;
  for (gameIdInst_s* inst = FirstInUnit(Storage(index, key), number); inst != nullptr;) {
    if (inst->complete.key == key && number == inst->complete.id && id->unknown_03 == inst->complete.unknown_03 && index == inst->complete.save) {
      owner = inst->owner;
    }
    inst = reinterpret_cast<gameIdInst_s*>(inst->node.nextPtr.get());
    if (owner != nullptr) {
      break;
    }
  }
  if (key != kGameIdKeyLocal && requestIfMissing != 0 && owner == nullptr && meGameIdSessionIsRunning(id) != 0) {
    live::liveSessionObjSyncAddId(id);
  }
  auto* avatar = reinterpret_cast<avatar::avatarInst_s*>(owner);
  if (skipDestroyed != 0 && owner != nullptr && obj::objInstIsDerivedFrom(owner, kObjClassAvatar) != 0 && avatar->deleteListNode.prevPtr != nullptr) {
    return nullptr;
  }
  return avatar;
}
DETIP_NATIVE(rex_net_gameIdFindOwner_82221FE8, gameIdFindOwner);

// meFindOwnerInAnySession(id): the object owning the id's number, box and save count in its box's storage of either
// session, or null.
avatar::avatarInst_s* meFindOwnerInAnySession(const gameIdComplete_s* id) {
  const uint8_t key = id->key;
  for (uint32_t index = 0; index < kGameIdSessions; ++index) {
    const uint16_t number = id->id;
    obj::objInst_s* owner = nullptr;
    for (gameIdInst_s* inst = FirstInUnit(Storage(index, key), number); inst != nullptr;) {
      if (SameId(inst->complete, *id, false)) {
        owner = inst->owner;
      }
      inst = reinterpret_cast<gameIdInst_s*>(inst->node.nextPtr.get());
      if (owner != nullptr) {
        break;
      }
    }
    if (owner != nullptr) {
      return reinterpret_cast<avatar::avatarInst_s*>(owner);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82222198, meFindOwnerInAnySession);

// gameIdGenerate(id): a new local id in the current session (index 0 without one): the next number nobody uses in
// either session; numbers run from 1 to 0x1FFE.
void gameIdGenerate(gameIdComplete_s* id) {
  gameIdWorkspace_s* workspace = gameIdGetWorkspace();
  id->key = kGameIdKeyLocal;
  id->unknown_03 = 0;
  id->id = workspace->nextId;
  const live::liveSessionInst_s* session = live::liveSessionGetWorkspace()->current;
  const auto index = static_cast<uint8_t>(session != nullptr ? session->key : kNoSessionIndex);
  id->save = index;
  if (index == kNoSessionIndex) {
    id->save = 0;
  }
  while (meFindOwnerInAnySession(id) != nullptr) {
    uint16_t number = static_cast<uint16_t>(workspace->nextId + 1);
    workspace->nextId = number;
    if (number == kIdWrap) {
      number = 1;
      workspace->nextId = 1;
    }
    id->id = number;
  }
}
DETIP_NATIVE(sub_822222D8, gameIdGenerate);

// gameIdInst_Serialise(stream, inst): the instance's id as a "gameId" structure. Reading sets the instance up again
// with the id read (local when its key says so); a failed read clears the id read.
int32_t gameIdInst_Serialise(serialiseStream_s* stream, gameIdInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gameIdInst_s)));
  obj::gameIdParams_s params{};
  gameIdComplete_s* complete = nullptr;
  if (IsWrite(stream->streamType)) {
    complete = &inst->complete;
  } else {
    std::memset(&params.id, 0, sizeof(params.id));
    complete = &params.id;
  }
  bool serialised = serialise::serialiseStreamRW_BeginStructureX(stream, complete, kNameGameId, kGameIdStructure, 0) != 0;
  if (serialised) {
    gameIdComplete_Serialise(stream, complete);
    serialised = serialise::serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!serialised) {
    if (stream->streamType == serialise::kStreamRead && complete != nullptr) {
      std::memset(complete, 0, sizeof(*complete));
    }
    stream->success = 0;
  }
  params.useParams = 1;
  params.createdLocally = complete->key == kGameIdKeyLocal ? 1 : 0;
  // The original passes 1 as the owner, which objInst_Serialise replaces at once with the object; natively no owner,
  // as an address that is not one cannot be stored in the 32 bit arena.
  if (IsRead(stream->streamType)) {
    gameIdSetup(inst, &params, nullptr);
  }
  return 1;
}
DETIP_NATIVE(sub_822223B0, gameIdInst_Serialise);

// gameIdComplete_Serialise(stream, id): the id's fields as a "gameIdComplete" structure, through a copy. Writing marks
// the copy for save; reading copies it back, and drops a session index whose live session is not active.
int32_t gameIdComplete_Serialise(serialiseStream_s* stream, gameIdComplete_s* id) {
  gameIdComplete_s local;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gameIdComplete_s)));
  CopyGameIdComplete(&local, id);
  if (IsWrite(stream->streamType)) {
    gameIdCompleteMarkForSave(&local);
  }
  if (serialise::serialiseStreamRW_BeginStructureX(stream, &local, kNameGameIdComplete, kStructureNodeType, 0) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gameIdComplete_s)));
    serialise::RWShort(stream, &local.id, kNameId);
    serialise::RWByte(stream, &local.key, kNameKey);
    serialise::RWByte(stream, &local.unknown_03, kNameSave);
    serialise::RWByte(stream, &local.save, kNameIndex);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else {
    if (stream->streamType == serialise::kStreamRead) {
      std::memset(&local, 0, sizeof(local));
    }
    stream->success = 0;
  }
  if (IsRead(stream->streamType)) {
    CopyGameIdComplete(id, &local);
    if (live::liveSessionInstIsActive(id->save) == 0) {
      id->save = 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_822224D8, gameIdComplete_Serialise);

// gameIdCompleteMarkForSave(id): the id's save count bumped. Past 14 it starts over at 1 and steps on while another
// object owns the id with that count, then once more (so it ends one past the first free count).
void gameIdCompleteMarkForSave(gameIdComplete_s* id) {
  id->unknown_03 = static_cast<uint8_t>(id->unknown_03 + 1);
  if (id->unknown_03 != kSaveWrap) {
    return;
  }
  id->unknown_03 = 1;
  while (gameIdFindOwner(id, 0, 0) != nullptr) {
    id->unknown_03 = static_cast<uint8_t>(id->unknown_03 + 1);
  }
  id->unknown_03 = static_cast<uint8_t>(id->unknown_03 + 1);
}
DETIP_NATIVE(sub_822229A8, gameIdCompleteMarkForSave);

// meGameIdWorkspaceStorageAdd(storage, inst): the id linked into the unit of the storage its number falls in.
void meGameIdWorkspaceStorageAdd(gameIdStorage_s* storage, gameIdInst_s* inst) {
  ++storage->numOfItems;
  const uint32_t unit = static_cast<uint32_t>(static_cast<int32_t>(inst->complete.id) / static_cast<int32_t>(kGameIdsPerUnit));
  gameIdStorageUnit_s& entry = storage->units[unit];
  ++entry.numOfItemsInUnit;
  LinkAfterFirst(&entry.sentinel, &inst->node);
}
DETIP_NATIVE(sub_82222A38, meGameIdWorkspaceStorageAdd);

// gameIdWorkspaceStorageRemove(storage, inst) (name proposed): the id unlinked from its unit of the storage, both counts
// lowered. The guest has it inlined at the end of _objInstDestruct.
void gameIdWorkspaceStorageRemove(gameIdStorage_s* storage, obj::gameIdInst_s* inst) {
  --storage->numOfItems;
  gameIdStorageUnit_s& entry = storage->units[inst->complete.id / kGameIdsPerUnit];
  --entry.numOfItemsInUnit;
  ds::dsLinkedListNode_s* const prev = inst->node.prevPtr;
  ds::dsLinkedListNode_s* const next = inst->node.nextPtr;
  if (prev != nullptr) {
    prev->nextPtr = next;
  }
  if (next != nullptr) {
    next->prevPtr = prev;
  }
  inst->node.prevPtr = nullptr;
  inst->node.nextPtr = nullptr;
}

}  // namespace detip::native::game
