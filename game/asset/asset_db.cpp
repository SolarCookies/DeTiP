// asset_db, native: the asset databases: registering one, and loading, finding, listing and freeing assets through
// them.

#include <cstdlib>
#include <cstring>
#include <mutex>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "platform/platform_log.h"

namespace detip::native::asset {

namespace {

// The id the guest's counter at 0x82BF60F8 starts from; the first database gets the next one.
constexpr uint32_t kFirstDbId = 4951;

// The page list the database assets come from (0x82C34890), made on first use.
constexpr uint32_t kAssetMemoryBlocks = 256;

constexpr int32_t kMaxMasks = 10;

}  // namespace

uint32_t& assetDbGetNextId() {
  static uint32_t nextId = kFirstDbId;
  return nextId;
}

assetDb_s* assetDbGetSlots() {
  static assetDb_s* const slots = NewArray<assetDb_s>(kAssetDbCount);
  return slots;
}

// The database assets' page list (0x82C34890).
ds::dsPageList_s* assetDbGetAssetMemory() {
  static ds::dsPageList_s* const memory = [] {
    ds::dsPageList_s* list = New<ds::dsPageList_s>();
    ConstructPageList(list, static_cast<uint32_t>(sizeof(assetDbAsset_s)), kAssetMemoryBlocks);
    return list;
  }();
  return memory;
}

// The name buffer (0x83EB0740) assetDbLoad has assetDbFindByHash fill with the missing asset's name, and which the
// plant code reads.
char* assetDbGetNameBuffer() {
  static char* const buffer = static_cast<char*>(gl::glMemAllocCleared(kMaxAidString));
  return buffer;
}

// meFreeAssetFromPackage(dbId, aid, data): the bundle holding aid loses one open, under the bundle list lock.
// Retail drops the count at address 0x10 when no bundle has it; natively nothing is dropped then.
void meFreeAssetFromPackage(uint32_t dbId, const uint8_t* aid, void* virtualData) {
  assetDbPackageManagerWorkspace_s* workspace = assetDbPackageManagerGetWorkspace();
  std::lock_guard lock(workspace->bundleListLock);
  const ds::dsList2_s& bundles = workspace->bundleList;
  assetDbPackageManagerBundleData_s* found = nullptr;
  for (uint8_t* bundle = bundles.base; bundle < bundles.top; bundle += bundles.blockSize) {
    if (meFindBundleWithAid(reinterpret_cast<assetDbPackageManagerBundleData_s*>(bundle), aid) != 0) {
      found = reinterpret_cast<assetDbPackageManagerBundleData_s*>(bundle);
      break;
    }
  }
  if (found != nullptr) {
    --found->opens;
  }
}
DETIP_NATIVE(sub_821D0358, meFreeAssetFromPackage);

// meFindFromPackage(dbId, aid, name): 1 when a database other than dbId finds aid (filling name), else 0.
int32_t meFindFromPackage(uint32_t dbId, const uint8_t* aid, char* name) {
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    const assetDb_s* db = DbSlot(i);
    const uint32_t id = db->id;
    if (id == 0 || id == dbId || db->findFunc == nullptr) {
      continue;
    }
    if (db->findFunc(id, aid, name) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821D03D8, meFindFromPackage);

// assetDbInsertX(getTimeStamp, load, loadAsync, free, release, list, listByHash, find, speed, userData): a new
// database in the first free slot. Returns its id, never 0. The release callback is not kept. Retail writes the slot
// at address 0 when all four are taken; natively that stops the program.
uint32_t assetDbInsertX(assetDbGetTimeStampFunc getTimeStampFunc, assetDbLoadFunc loadFunc, assetDbLoadAsyncFunc loadAsyncFunc, assetDbFreeFunc freeFunc, assetDbReleaseFunc releaseFunc, assetDbListFunc listFunc, assetDbListByHashFunc listByHashFunc, assetDbFindFunc findFunc, int32_t speed, void* userData) {
  assetDb_s* db = nullptr;
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    if (DbSlot(i)->id == 0) {
      db = DbSlot(i);
      break;
    }
  }
  if (db == nullptr) {
    std::abort();
  }
  const uint32_t counted = assetDbGetNextId() + 1;
  assetDbGetNextId() = counted;
  db->id = counted == 0 ? 1 : counted;
  db->getTimeStampFunc = getTimeStampFunc;
  db->loadFunc = loadFunc;
  db->loadAsyncFunc = loadAsyncFunc;
  db->findFunc = findFunc;
  db->freeFunc = freeFunc;
  db->openFunc = nullptr;
  db->speed = speed;
  db->userData = userData;
  db->listFunc = listFunc;
  db->listByHashFunc = listByHashFunc;
  return db->id;
}
DETIP_NATIVE(sub_821D0460, assetDbInsertX);

// meDoTheFree(asset, db, aid): frees what holds asset: its async load unit and context, then the assets layer's
// handle it came in (its section on the guest), or the database's free callback when it came in none.
void meDoTheFree(assetDbAsset_s* asset, const assetDb_s* db, const uint8_t* aid) {
  if (asset->unit != nullptr) {
    gl::glMemFree(asset->unit->userContext);
    asset->unit->userContext = nullptr;
    gl::glMemFree(asset->unit);
    asset->unit = nullptr;
  }
  if (asset->assetSection != nullptr) {
    assets::Close(asset->assetSection);
    asset->assetSection = nullptr;
    return;
  }
  if (db->freeFunc != nullptr) {
    db->freeFunc(db->id, aid, asset->virtualData);
  }
}
DETIP_NATIVE(sub_821D0510, meDoTheFree);

// assetDbLoad(aid, assetPtr, failed, callbackContext, callback, extra): loads aid from the database with the newest
// timestamp (the fastest among equals) into *assetPtr, made when null, else freed first. With a callback context and
// a database that loads asynchronously, the load is only started and 0 returned. Otherwise returns the database's
// result, clearing *failed when it is nonzero. With no database holding aid, the dirty disc error is shown; retail
// then goes on through the null database's callbacks, natively the load stops there and 0 is returned.
int32_t assetDbLoad(const uint8_t* aid, Ptr<assetDbAsset_s>* assetPtr, uint32_t* failed, void* callbackContext, assetManOpenCallback callback, uint32_t* extra) {
  assetDbAsset_s* asset = *assetPtr;
  uint32_t timestamp = 0;
  int32_t speed = 0;
  if (asset != nullptr) {
    timestamp = asset->timeStamp;
    speed = GetDb(asset->dbId)->speed;
  }

  assetDb_s* best = nullptr;
  uint32_t userIndex = 0;
  {
    uint32_t index = 0;
    for (int32_t i = 0; i < kAssetDbCount; ++i) {
      assetDb_s* db = DbSlot(i);
      if (db->id == 0) {
        continue;
      }
      const uint32_t found = db->getTimeStampFunc(db->id, aid, &index);
      if (found == 0 || found < timestamp || db == best) {
        continue;
      }
      if (found == timestamp && !(db->speed > speed)) {
        continue;
      }
      speed = db->speed;
      best = db;
      userIndex = index;
      timestamp = found;
    }
  }

  if (best == nullptr) {
    assetDbFindByHash(assetDbGetNameBuffer(), aid);
    platform::LogWarn("assets: no database holds {} ({:02x}{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}{:02x})", assetDbGetNameBuffer(), aid[0], aid[1], aid[2], aid[3], aid[4], aid[5], aid[6], aid[7]);
    platform::ShowDirtyDiscError(ui::uiSystemInstGetUserIndex());
  }

  if (asset == nullptr) {
    asset = static_cast<assetDbAsset_s*>(ds::dsPageListInsert(assetDbGetAssetMemory()));
    asset->dbId = 0;
    asset->timeStamp = 0;
    asset->virtualData = nullptr;
    asset->virtualSize = 0;
    asset->physicalSize = 0;
    asset->assetSection = nullptr;
    *assetPtr = asset;
  } else {
    const assetType_s* type = Type(AidType(LoadAid(aid)));
    if (type != nullptr && type->releaseFunc != nullptr) {
      type->releaseFunc(asset->virtualData);
    }
    meDoTheFree(asset, GetDb(asset->dbId), aid);
  }

  if (best == nullptr) {
    return 0;
  }
  const assetDb_s* db = best;
  asset->timeStamp = timestamp;
  asset->dbId = db->id;

  if (callbackContext != nullptr && db->loadAsyncFunc != nullptr) {
    assetDbAsyncContext_s* context = static_cast<assetDbAsyncContext_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(assetDbAsyncContext_s))));
    assetLoadUnit_s* unit = static_cast<assetLoadUnit_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(assetLoadUnit_s))));
    asset->unit = unit;
    unit->userContext = context;
    context->finishedLoading = 0;
    CopyAid(context->aid, aid);
    context->callback = callback;
    context->callbackContext = callbackContext;
    context->physicalSizePtr = &asset->physicalSize;
    context->sectionAsset = &asset->assetSection;
    context->virtualDataPtr = &asset->virtualData;
    context->virtualSizePtr = &asset->virtualSize;
    context->assetDbPtr = asset;
    db->loadAsyncFunc(db->id, userIndex, aid, asset->unit, extra);
    return 0;
  }

  const int32_t result = db->loadFunc(db->id, aid, userIndex, &asset->virtualData, &asset->virtualSize, &asset->physicalSize, &asset->assetSection, extra);
  asset->unit = nullptr;
  if (result != 0) {
    *failed = 0;
    return result;
  }
  return 0;
}
DETIP_NATIVE(sub_821D05A0, assetDbLoad);

// assetDbExists(aid): 1 when any database has a timestamp for aid, else 0.
int32_t assetDbExists(const uint8_t* aid) {
  uint32_t index = 0;
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    const assetDb_s* db = DbSlot(i);
    if (db->id == 0) {
      continue;
    }
    if (db->getTimeStampFunc(db->id, aid, &index) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821D0890, assetDbExists);

// assetDbGetList(array, pattern): every database adds the aids that match pattern to array. A pattern starting with
// "aid_" becomes up to 10 masks first, freed afterwards.
void assetDbGetList(assetIdArray_s* array, const char* pattern) {
  char* masks[kMaxMasks] = {};
  int32_t maskCount = 0;
  if (std::memcmp(pattern, "aid_", 4) == 0) {
    maskCount = assetIdDebugCreateMask(pattern, masks, kMaxMasks);
  }
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    const assetDb_s* db = DbSlot(i);
    if (db->id != 0 && db->listFunc != nullptr) {
      db->listFunc(db->id, array, maskCount, masks);
    }
  }
  for (int32_t i = 0; i < kMaxMasks; ++i) {
    if (masks[i] != nullptr) {
      gl::glMemFree(masks[i]);
    }
  }
}
DETIP_NATIVE(sub_821D0900, assetDbGetList);

}  // namespace detip::native::asset
