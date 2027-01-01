// asset_man, native: the asset manager: a cache of loaded assets by aid, reference counted, with units nothing holds
// kept on a dump list until a later tick (or a purge) releases them.
//
// The guest's trees held each unit's address as their 31 bit value; a host pointer does not fit, so every unit has a
// slot in the workspace's unitSlots and both trees hold the slot (assetManWorkspace_s). The tree from data to unit is
// keyed by the data's address as a 64 bit number.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "assets/asset_stats.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/db/db.h"
#include "game/ds/ds_binarytree.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "platform/platform_log.h"

namespace detip::native::asset {

namespace {

constexpr int32_t kErrorDirtyDisk = 2;

// How long a unit nothing holds waits on the dump list, in ticks.
constexpr int32_t kReleaseDelay = 2;

// The sizes the workspace's containers are made with (the guest's init is not decompiled).
constexpr uint32_t kInitialUnits = 256;

// The asset serialisers of the types that have one: {type, serialiser} at 0x82BF60E0, all three dbModel_Serialise.
constexpr int32_t kAssetSerialiserCount = 3;
constexpr uint32_t kAssetSerialiserTypes[kAssetSerialiserCount] = {15, 4, 69};

// The props whose lights take the "propLightsReplaceTexture" texture (tags 764, 884, 885, 903, 912 and 923: the
// original's jump table over tag - 764).
bool HasReplaceableLights(uint32_t tag) {
  switch (tag - 764) {
    case 0:
    case 120:
    case 121:
    case 139:
    case 148:
    case 159:
      return true;
    default:
      return false;
  }
}

assetManWorkspace_s* Workspace() {
  return assetManGetWorkspace();
}

// A unit is referenced while its count (above bit 0) is not 0.
bool Referenced(const assetManUnit_s* unit) {
  return (unit->refCount & 0xFFFE) != 0;
}

// The unit whose dump list node is node.
assetManUnit_s* UnitOfDumpNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<assetManUnit_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(assetManUnit_s, dumpNode));
}

// The key the data tree files data under.
uint64_t DataKey(const void* data) {
  return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(data));
}

// The slot table: a new slot for unit (a freed one first), the unit of a slot, a slot given back.
uint32_t AllocSlot(assetManUnit_s* unit) {
  assetManWorkspace_s* workspace = Workspace();
  uint32_t slot;
  if (workspace->freeSlots.listSize != 0) {
    uint8_t* last = static_cast<uint8_t*>(workspace->freeSlots.top) - workspace->freeSlots.blockSize;
    std::memcpy(&slot, last, sizeof(slot));
    ds::dsList2RemoveBlockQuick(&workspace->freeSlots, last);
  } else {
    slot = workspace->unitSlots.listSize;
    ds::dsList2Insert(&workspace->unitSlots);
  }
  reinterpret_cast<Ptr<assetManUnit_s>*>(static_cast<uint8_t*>(workspace->unitSlots.base))[slot] = unit;
  return slot;
}

assetManUnit_s* UnitOfSlot(int32_t slot) {
  if (slot < 0) {
    return nullptr;
  }
  return reinterpret_cast<Ptr<assetManUnit_s>*>(static_cast<uint8_t*>(Workspace()->unitSlots.base))[slot];
}

void FreeSlot(uint32_t slot) {
  assetManWorkspace_s* workspace = Workspace();
  reinterpret_cast<Ptr<assetManUnit_s>*>(static_cast<uint8_t*>(workspace->unitSlots.base))[slot] = nullptr;
  *static_cast<uint32_t*>(ds::dsList2Insert(&workspace->freeSlots)) = slot;
}

// The slot of a unit in the trees, -1 when the aid tree no longer has it.
int32_t SlotOf(const assetManUnit_s* unit) {
  return SearchTree64(&Workspace()->hashSortedTree, unit->aid);
}

// The type's init callback for a unit's aid, null when there is none.
assetTypeInitFunc TypeInit(uint64_t aid) {
  const assetType_s* type = Type(AidType(aid));
  return type != nullptr ? static_cast<assetTypeInitFunc>(type->initFunc) : nullptr;
}

assetTypeReleaseFunc TypeRelease(uint64_t aid) {
  const assetType_s* type = Type(AidType(aid));
  return type != nullptr ? static_cast<assetTypeReleaseFunc>(type->releaseFunc) : nullptr;
}

// The buffer an asynchronous load that failed prints its aid into (0x83EA0600, 17 bytes).
char* HashName() {
  static char name[17] = {};
  return name;
}

}  // namespace

// The workspace at 0x83D28B68, made on first use.
assetManWorkspace_s* assetManGetWorkspace() {
  static assetManWorkspace_s* const workspace = [] {
    assetManWorkspace_s* made = New<assetManWorkspace_s>();
    ConstructPageList(&made->unitList, static_cast<uint32_t>(sizeof(assetManUnit_s)), kInitialUnits);
    ds::dsBinaryTree64Construct(&made->hashSortedTree, kInitialUnits);
    ds::dsBinaryTree64Construct(&made->dataSortedTree, kInitialUnits);
    ds::dsList2ConstructX(&made->unitSlots, static_cast<int32_t>(sizeof(Ptr<assetManUnit_s>)), static_cast<int32_t>(kInitialUnits), 0);
    ds::dsList2ConstructX(&made->freeSlots, static_cast<int32_t>(sizeof(uint32_t)), static_cast<int32_t>(kInitialUnits), 0);
    return made;
  }();
  return workspace;
}

uint16_t* assetManUnitGetFlags(assetManUnit_s* unit) {
  return &unit->refCount;
}

// assetManOpen(aid): the data of the asset, loaded when it is not cached; null for a null aid, or after reporting a
// dirty disc when no database has it.
void* assetManOpen_821D1CD0(const uint8_t* aid) {
  if (LoadAid(aid) == 0) {
    return nullptr;
  }
  Ptr<assetManUnit_s> unit = nullptr;
  meLoadAsset(aid, &unit, nullptr, nullptr);
  if (unit == nullptr) {
    platform::LogWrite(platform::LogLevel::kDebug, "-----------------------------------------\n");
    platform::LogWrite(platform::LogLevel::kDebug, "Failed to find asset:\n");
    platform::LogWrite(platform::LogLevel::kDebug, "\n-----------------------------------------\n");
    app::appErrorReportDirtyDisk(kErrorDirtyDisk);
    return nullptr;
  }
  return unit->dbAsset->virtualData;
}
DETIP_NATIVE(sub_821D1CD0, assetManOpen_821D1CD0);

// assetManOpen(aidString): the data of the asset an aid string names, as assetManOpen by aid, which also prints the
// string when no database has it; null for a string that is no aid. (Not in stage 1's decompile: the recompiled
// build hooks it to dump and inject mod data; this is the retail body.)
void* assetManOpen(const char* aidString) {
  Ptr<assetManUnit_s> unit = nullptr;
  if (std::memcmp(aidString, "aid_", 4) != 0) {
    return nullptr;
  }
  uint8_t aid[kAidSize];
  statsCommonGetStatsAidFromTag(aidString, aid);
  meLoadAsset(aid, &unit, nullptr, nullptr);
  if (unit == nullptr) {
    platform::LogWrite(platform::LogLevel::kDebug, "-----------------------------------------\n");
    platform::LogWrite(platform::LogLevel::kDebug, "Failed to find asset:\n");
    platform::LogWrite(platform::LogLevel::kDebug, aidString);
    platform::LogWrite(platform::LogLevel::kDebug, "\n-----------------------------------------\n");
    app::appErrorReportDirtyDisk(kErrorDirtyDisk);
    return nullptr;
  }
  return unit->dbAsset->virtualData;
}
DETIP_NATIVE(rex_assetManOpen_821D1C10, assetManOpen);

// assetManAsset_Serialise(stream, asset, aid): the asset's address and, for the types with one (models, accessories,
// model extras), its own serialiser, in a pushed structure. Returns asset.
void* assetManAsset_Serialise(serialise::serialiseStream_s* stream, void* asset, const uint8_t* aid) {
  const uint32_t type = AidType(LoadAid(aid));
  if (serialise::serialiseStreamRW_Push(stream) == 0) {
    return asset;
  }
  serialise::serialiseStreamRW_AddressX(stream, asset, "hash");
  for (int32_t i = 0; i < kAssetSerialiserCount; ++i) {
    if (type == kAssetSerialiserTypes[i]) {
      db::dbModel_Serialise(stream, static_cast<db::dbModel_s*>(asset));
      break;
    }
  }
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return asset;
}
DETIP_NATIVE(sub_821D1D68, assetManAsset_Serialise);

// assetManOpenAsync(aid, callbackContext, callback): the asset loaded (or found) and callback(context, aid, data) told
// once it is in; a background load calls back itself when it finishes. The guest passes the unit, whose first 8 bytes
// are its aid; natively the unit keeps the aid as a number, so its bytes are passed.
void assetManOpenAsync(const uint8_t* aid, void* callbackContext, assetManOpenCallback callback) {
  if (LoadAid(aid) == 0) {
    return;
  }
  Ptr<assetManUnit_s> unit = nullptr;
  meLoadAsset(aid, &unit, callbackContext, callback);
  assetManUnit_s* loaded = unit;
  if (loaded == nullptr) {
    return;
  }
  uint8_t unitAid[kAidSize];
  StoreAid(unitAid, loaded->aid);
  callback(callbackContext, unitAid, loaded->dbAsset->virtualData);
}
DETIP_NATIVE(sub_821D1E08, assetManOpenAsync);

// assetManCloseUnitX(unit): one reference less. At the last, the unit goes to the dump list for a later tick to
// release, or is released at once while purging. The unit goes in after the node the walk from the sentinel along the
// previous links ends at, as the guest's does.
void assetManCloseUnitX(assetManUnit_s* unit) {
  const uint16_t count = unit->refCount;
  const uint32_t lowered = (static_cast<uint32_t>(count) & ~0xFFFEu) | ((((static_cast<uint32_t>(count) >> 1) - 1) << 1) & 0xFFFEu);
  unit->refCount = static_cast<uint16_t>(lowered);
  if ((lowered & 0xFFFE) != 0 || unit->dbAsset == nullptr) {
    return;
  }
  void* data = unit->dbAsset->virtualData;
  assetManWorkspace_s* workspace = Workspace();
  if (workspace->isPurging != 0) {
    meReleaseAsset(unit, data);
    meClearUnit(unit, data);
    return;
  }
  ds::dsLinkedListNode_s* tail = &workspace->dumpListSentinel;
  while (tail->prevPtr != nullptr) {
    tail = tail->prevPtr;
  }
  ds::dsLinkedListNode_s* node = &unit->dumpNode;
  ds::dsLinkedListNode_s* next = tail->nextPtr;
  tail->nextPtr = node;
  unit->dumpNode.prevPtr = tail;
  unit->dumpNode.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
  unit->releaseOnTick = workspace->tick + kReleaseDelay;
}
DETIP_NATIVE(sub_821D1E80, assetManCloseUnitX);

// assetManPurge(): every unit on the dump list nothing holds discarded at once, and the list emptied. Returns 1 when
// any was discarded. A discarded unit's node is unlinked after its block went back to the page list, as on the guest.
int32_t assetManPurge() {
  assetManWorkspace_s* workspace = Workspace();
  int32_t discarded = 0;
  ++workspace->isPurging;
  for (ds::dsLinkedListNode_s* node = workspace->dumpListSentinel.nextPtr; node != nullptr;) {
    assetManUnit_s* unit = UnitOfDumpNode(node);
    ds::dsLinkedListNode_s* next = unit->dumpNode.nextPtr;
    if (unit->dbAsset != nullptr && !Referenced(unit)) {
      discarded = 1;
      meDiscardUnit(unit);
    }
    Unlink(&unit->dumpNode);
    node = next;
  }
  --workspace->isPurging;
  return discarded;
}
DETIP_NATIVE(sub_821D1F60, assetManPurge);

// assetManGetSize(data): the virtual and physical bytes of the asset holding data, 0 for none.
uint32_t assetManGetSize(const void* data) {
  const assetManUnit_s* unit = meFindUnitByData(data);
  if (unit == nullptr) {
    return 0;
  }
  const assetDbAsset_s* asset = unit->dbAsset;
  return asset->physicalSize + asset->virtualSize;
}
DETIP_NATIVE(sub_821D2020, assetManGetSize);

// assetManGetAidFromAsset(data, aid): the aid of the asset holding data into aid; 1, or 0 with aid cleared.
int32_t assetManGetAidFromAsset(const void* data, uint8_t* aid) {
  const assetManUnit_s* unit = meFindUnitByData(data);
  if (unit == nullptr) {
    StoreAid(aid, 0);
    return 0;
  }
  StoreAid(aid, unit->aid);
  return 1;
}
DETIP_NATIVE(sub_821D2070, assetManGetAidFromAsset);

// meLoadAsset(aid, unitOut, callbackContext, callback): the unit of aid, made and loaded when needed, one reference
// more, into *unitOut. A unit still loading in the background is waited for (the file system ticking). A failed load
// clears the unit and *unitOut is null; an asset with no data (yet) leaves *unitOut as it was.
void meLoadAsset(const uint8_t* aid, Ptr<assetManUnit_s>* unitOut, void* callbackContext, assetManOpenCallback callback) {
  assetManWorkspace_s* workspace = Workspace();
  uint32_t failed = 0;
  int32_t loaded = 0;
  bool created = false;
  assetManUnit_s* unit = meFindUnitByHash(aid);
  if (unit == nullptr) {
    unit = static_cast<assetManUnit_s*>(ds::dsPageListInsert(&workspace->unitList));
    unit->aid = LoadAid(aid);
    unit->dbAsset = nullptr;
    unit->refCount = 0;
    unit->releaseOnTick = 0;
    ds::dsBinaryTree64AddNode(&workspace->hashSortedTree, LoadAid(aid), AllocSlot(unit));
    unit->extra = 0;
    created = true;
  } else {
    Unlink(&unit->dumpNode);
    // Retail reads the asset's load unit without checking the unit has an asset.
    const assetLoadUnit_s* loadUnit = unit->dbAsset->unit;
    if (loadUnit != nullptr) {
      const assetDbAsyncContext_s* context = static_cast<const assetDbAsyncContext_s*>(static_cast<void*>(loadUnit->userContext));
      while (context->finishedLoading != 1) {
        fs::fsTick();
      }
    }
  }
  if (!Referenced(unit) && unit->dbAsset == nullptr) {
    loaded = assetDbLoad(aid, &unit->dbAsset, &failed, callbackContext, callback, &unit->extra);
  }
  assetDbAsset_s* asset = unit->dbAsset;
  if (asset == nullptr) {
    unit->refCount = static_cast<uint16_t>(unit->refCount & 1);
    meClearUnit(unit, nullptr);
    *unitOut = nullptr;
    return;
  }
  const uint16_t count = unit->refCount;
  unit->refCount = static_cast<uint16_t>(((count & 0xFFFE) + 2) | (count & 1));
  void* data = asset->virtualData;
  if (created) {
    // The database of an asset no database loaded is the first free slot's (id 0), or none.
    const assetDb_s* db = GetDb(asset->dbId);
    if (db != nullptr && db->openFunc != nullptr) {
      db->openFunc(db->id, aid, data);
    }
  }
  if (data == nullptr) {
    return;
  }
  if (loaded != 0) {
    const assetTypeInitFunc init = TypeInit(unit->aid);
    if (init != nullptr) {
      const assets::InitTimer timer(unit->aid);  // native only: the asset service's figures
      init(data);
    }
    ds::dsBinaryTree64AddNode(&workspace->dataSortedTree, DataKey(data), static_cast<uint32_t>(SlotOf(unit)));
  }
  *unitOut = unit;
}
DETIP_NATIVE(rex_meLoadAsset_821D2120, meLoadAsset);

// meFindUnitByHash(aid): the cached unit of aid, or null.
assetManUnit_s* meFindUnitByHash(const uint8_t* aid) {
  return UnitOfSlot(SearchTree64(&Workspace()->hashSortedTree, LoadAid(aid)));
}
DETIP_NATIVE(sub_821D2368, meFindUnitByHash);

// meReleaseAsset(unit, data): the type releases the data, the unit leaves the dump list, and the database asset is
// freed and returned to its page list.
void meReleaseAsset(assetManUnit_s* unit, void* data) {
  const assetTypeReleaseFunc release = TypeRelease(unit->aid);
  if (release != nullptr) {
    release(data);
  }
  Unlink(&unit->dumpNode);
  assetDbAsset_s* asset = unit->dbAsset;
  uint8_t aid[kAidSize];
  StoreAid(aid, unit->aid);
  meDoTheFree(asset, GetDb(asset->dbId), aid);
  FreePageListBlock(assetDbGetAssetMemory(), asset);
}
DETIP_NATIVE(sub_821D23C8, meReleaseAsset);

// assetManTick(): one tick on; every unit on the dump list nothing holds whose wait is over is released and cleared.
// Units whose asset went away leave the list.
void assetManTick() {
  assetManWorkspace_s* workspace = Workspace();
  const int32_t tick = workspace->tick + 1;
  workspace->tick = tick;
  for (ds::dsLinkedListNode_s* node = workspace->dumpListSentinel.nextPtr; node != nullptr;) {
    assetManUnit_s* unit = UnitOfDumpNode(node);
    ds::dsLinkedListNode_s* next = unit->dumpNode.nextPtr;
    if (unit->dbAsset != nullptr && !Referenced(unit)) {
      if (!(unit->releaseOnTick > tick)) {
        void* data = unit->dbAsset->virtualData;
        meReleaseAsset(unit, data);
        meClearUnit(unit, data);
      }
    } else {
      Unlink(&unit->dumpNode);
    }
    node = next;
  }
}
DETIP_NATIVE(sub_821D24C0, assetManTick);

// meClearUnit(unit, data): the unit out of the dump list and both trees, its slot freed, cleared and returned to the
// page list. The guest deleted a data tree node even when the search ended on another key (meDelete of null);
// natively only the node holding data is deleted.
void meClearUnit(assetManUnit_s* unit, const void* data) {
  assetManWorkspace_s* workspace = Workspace();
  Unlink(&unit->dumpNode);
  const uint64_t key = unit->aid;
  ds::dsBinaryTree64Node_s* hashNode = FindNode64(workspace->hashSortedTree.rootNode, key);
  if (hashNode != nullptr && hashNode->comparisonValue == key) {
    const uint32_t slot = hashNode->colourAndData >> 1;
    ds::dsBinaryTree64DeleteNode(&workspace->hashSortedTree, hashNode);
    FreeSlot(slot);
  }
  if (data != nullptr) {
    ds::dsBinaryTree64Node_s* dataNode = FindNode64(workspace->dataSortedTree.rootNode, DataKey(data));
    if (dataNode != nullptr && dataNode->comparisonValue == DataKey(data)) {
      ds::dsBinaryTree64DeleteNode(&workspace->dataSortedTree, dataNode);
    }
  }
  unit->dbAsset = nullptr;
  unit->aid = 0xFFFFFFFFFFFFFFFFull;
  unit->releaseOnTick = -1;
  FreePageListBlock(&workspace->unitList, unit);
}
DETIP_NATIVE(sub_821D2588, meClearUnit);

// meFindUnitByData(data): the unit holding data, or null.
assetManUnit_s* meFindUnitByData(const void* data) {
  return UnitOfSlot(SearchTree64(&Workspace()->dataSortedTree, DataKey(data)));
}
DETIP_NATIVE(sub_821D26F8, meFindUnitByData);

// assetManCompletedAsyncLoad(section, loadUnit, error): a background load finished: the handle goes where the load
// was told to put it, the asset takes its data and sizes, its type initialises it, and the caller's callback runs. A
// failed load shows the dirty disc error first (and goes on).
// Retail quirk not kept: its error path leaves the dirty disc user in the register that held the context, so after a
// failed load the rest ran on that number as if it were the context; natively the context stays. A failed load has no
// handle, so its data is null and its type's init does not run.
void assetManCompletedAsyncLoad(void* section, assetLoadUnit_s* loadUnit, int32_t error) {
  assetDbAsyncContext_s* context = static_cast<assetDbAsyncContext_s*>(static_cast<void*>(loadUnit->userContext));
  if (error != 0) {
    libcmt::sprintf_s(HashName(), 17, "%016I64x", LoadAid(context->aid));
    platform::LogWarn("assets: the background load of {} failed (error {})", HashName(), error);
    platform::ShowDirtyDiscError(ui::uiSystemInstGetUserIndex());
  }
  assets::Asset_s* loaded = static_cast<assets::Asset_s*>(section);
  const uint8_t* aid = context->aid;
  assetManUnit_s* unit = meFindUnitByHash(aid);
  assetDbAsset_s* asset = context->assetDbPtr;
  asset->virtualSize = loaded != nullptr ? assets::AssetGetDataSize(loaded) : 0u;
  asset->physicalSize = loaded != nullptr ? assets::AssetGetGpuSize(loaded) : 0u;
  *context->sectionAsset = loaded;
  asset->virtualData = loaded != nullptr ? assets::AssetGetData(loaded) : nullptr;
  void* data = context->assetDbPtr->virtualData;
  const assetTypeInitFunc init = TypeInit(unit->aid);
  if (init != nullptr && data != nullptr) {
    const assets::InitTimer timer(unit->aid);  // native only: the asset service's figures
    init(asset->virtualData);
  }
  ds::dsBinaryTree64AddNode(&Workspace()->dataSortedTree, DataKey(data), static_cast<uint32_t>(SlotOf(unit)));
  context->finishedLoading = 1;
  context->callback(context->callbackContext, aid, data);
}
DETIP_NATIVE(sub_821D2758, assetManCompletedAsyncLoad);

// meDiscardUnit(unit): the unit's asset released and the unit cleared. Returns 1, or 0 for no unit.
int32_t meDiscardUnit(assetManUnit_s* unit) {
  if (unit == nullptr) {
    return 0;
  }
  void* data = unit->dbAsset->virtualData;
  Unlink(&unit->dumpNode);
  meReleaseAsset(unit, unit->dbAsset->virtualData);
  meClearUnit(unit, data);
  return 1;
}
DETIP_NATIVE(sub_821D28B8, meDiscardUnit);

// assetManClose(owner) (rest batch): retail's body releases a prop's texture override (+3960) and its opened asset
// (+3964), which does not look like the beta's assetManClose; the PDB places it here (a folded function, maybe).
void assetManClose(entity::entityAvatarPinataProp_s* owner) {
  Ptr<gl::glModelTexOverride_s>* override = entity::entityAvatarPinataPropGetLightsOverride(owner);
  if (*override != nullptr) {
    gl::glModelTexOverrideReplaceTexture(*override, nullptr, 0);
    gl::glMemFree(*override);
    *override = nullptr;
  }
  Ptr<void>* data = entity::entityAvatarPinataPropGetLightsTexture(owner);
  if (*data != nullptr) {
    assetManCloseUnitX(meFindUnitByData(*data));
    *data = nullptr;
  }
}
DETIP_NATIVE(sub_8235ADF8, assetManClose);

// entityAvatarPinataProp_meReplaceLightsTexture(prop): for a prop with lights, the model's "swap" texture overridden
// by the "propLightsReplaceTexture" asset (the old override and asset let go first). When the asset is not there the
// override is dropped from the prop. Retail quirk: that path tests the override the wrong way round, so with an override
// it is only forgotten, and without one a null override is restored and freed.
void entityAvatarPinataProp_meReplaceLightsTexture(entity::entityAvatarPinataProp_s* prop) {
  if (!HasReplaceableLights(entity::entityAvatarPinataPropGetTag(prop))) {
    return;
  }
  assetManClose(prop);
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid("propLightsReplaceTexture", aid);
  Ptr<gl::glModelTexOverride_s>* override = entity::entityAvatarPinataPropGetLightsOverride(prop);
  *override = gl::glModelTexOverrideAlloc(reinterpret_cast<model::modelInst_s*>(entity::entityAvatarPinataPropGetModel(prop)), "swap");
  Ptr<void>* texture = entity::entityAvatarPinataPropGetLightsTexture(prop);
  void* data = assetManOpen_821D1CD0(aid);
  *texture = data;
  if (data != nullptr) {
    gl::glModelTexOverrideReplaceTexture(*override, data, 0);
    return;
  }
  if (*override == nullptr) {
    gl::glModelTexOverrideReplaceTexture(nullptr, nullptr, 0);
    gl::glMemFree(nullptr);
    *override = nullptr;
  }
  *texture = nullptr;
}
DETIP_NATIVE(sub_8235AA98, entityAvatarPinataProp_meReplaceLightsTexture);

}  // namespace detip::native::asset
