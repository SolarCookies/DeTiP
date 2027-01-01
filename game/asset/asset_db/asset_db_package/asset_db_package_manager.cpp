// asset_db_package_manager, native: packages of bundles: load units that open a package, read its header and load its
// bundles one by one, and the lookups of assets inside loaded bundles.
//
// On the guest a package was "<root><id>.pkg", opened on the file system's async thread, its 4 KB header read when the
// tick got to it, and each bundle a CAFF section read from its offset in that file; packageLut.plt was the look up
// table. Natively packages.json holds both (asset_pending.h): a package's header is a record of the assets layer, and
// each bundle is opened by id in the background, reporting through the asset tick as the guest's section load did.
// The package manager's own bookkeeping (users, opens, the memory in use and loaded, waiting units, the network sync's
// tables) is kept as it was.
//
// The disc's file cache (XFileCacheInit, XFileCachePreload, XFileCacheControl, which the guest drove when the game
// volume was the disc) is console only and dropped; the counters and the timer that decided when to call it are kept.

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_db/asset_db_package/asset_db_package_support.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_binarytree.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/table/table.h"
#include "lib/crt/crt.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

namespace detip::native::asset {

using assetpm::BlockAt;
using assetpm::BlockCount;

namespace {

constexpr float kNetSyncTimeout = 3.0f;      // 0x8212B3DC
constexpr float kKeepAliveDelay = 5.0f;      // 0x820E6E90

// What fsGetFileSystemType answers for the disc (GDFX); the guest's names call it the network.
constexpr int32_t kFileSystemDisc = 2;
constexpr int32_t kErrorFileNotFound = 2;
constexpr uint32_t kTagSize = 128;

using LoadUnit = assetDbPackageManagerLoadUnit_s;
using PackageInfo = assetDbPackageManagerPackageInfo_s;
using BundleData = assetDbPackageManagerBundleData_s;
using RootEntity = assetDbPackageManagerRootEntityInfo_s;

assetDbPackageManagerWorkspace_s* Ws() {
  return assetDbPackageManagerGetWorkspace();
}

// The quick lookup of the running thread (the guest's table at 0x82C34678, 12 bytes a thread).
assetDbPackageManagerBundleQuickLookupData_s& QuickLookup() {
  thread_local assetDbPackageManagerBundleQuickLookupData_s lookup = {};
  return lookup;
}

// The block of the list compare accepts for key (dsList2BinarySearch over the whole list), null for an empty list.
void* SearchList(ds::dsList2_s* list, ds::dsListSearchFunc compare, void* key) {
  uint8_t* top = list->top;
  uint8_t* base = list->base;
  if (!(top > base)) {
    return nullptr;
  }
  return ds::dsList2BinarySearch(list, base, top - list->blockSize, compare, key);
}

// The root entity info of an aid, or null.
RootEntity* FindRootEntity(const uint8_t* aid) {
  return static_cast<RootEntity*>(SearchList(&Ws()->rootEntityList, meFindRootEntityInfo, const_cast<uint8_t*>(aid)));
}

// The package info of a package id in the workspace's list, or null.
PackageInfo* FindPackageInfo(assetDbPackageManagerWorkspace_s* workspace, int32_t* packageId) {
  return static_cast<PackageInfo*>(SearchList(&workspace->packageInfos, meFindPackageInfo, packageId));
}

// The bundle data unit of a bundle id in the workspace's bundle list, or null. Callers hold the bundle list lock.
BundleData* FindBundleData(assetDbPackageManagerWorkspace_s* workspace, int32_t bundleId) {
  const ds::dsList2_s& bundles = workspace->bundleList;
  for (uint32_t index = 0; index < BlockCount(bundles); ++index) {
    BundleData* bundle = BlockAt<BundleData>(bundles, index);
    if (bundle->bundleId == bundleId) {
      return bundle;
    }
  }
  return nullptr;
}

// The sizes of a bundle by its id.
assetDbPackageManagerBundleSizes_s* BundleSizes(assetDbPackageManagerWorkspace_s* workspace, uint32_t bundleId) {
  return &workspace->bundleSizes[bundleId];
}

// A pending network unit's slot freed: the first slot of the network sync's pending table that holds unit.
void ForgetPendingUnit(LoadUnit* unit) {
  assetDbPackageManagerNetSyncWorkspace_s* netSync = assetDbPackageManagerGetNetSyncWorkspace();
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    if (netSync->pendingUnits[index] == unit) {
      netSync->pendingUnits[index] = nullptr;
      return;
    }
  }
}

// A read from the disc counted in netSyncWait (the guest started the disc's file cache with the first).
void CountDiscRead() {
  if (fs::fsGetFileSystemType() != kFileSystemDisc) {
    return;
  }
  Ws()->netSyncWait = Ws()->netSyncWait + 1;
}

// Until the unit's header read stops running, the package manager and the file system tick.
void WaitForHeaderRead(LoadUnit* unit) {
  while (unit->isLoading == 1) {
    assetDbPackageManagerTick();
    fs::fsTick();
  }
}

// The asset name of a bundle's asset, up to its first ',' (the section library's asset information names were
// "<name>,<more>"; the assets layer gives the name alone, taken whole).
void TagOfAssetName(char* tag, const char* name) {
  const char* separator = std::strstr(name, ",");
  const uint32_t length = separator != nullptr ? static_cast<uint32_t>(separator - name) : StringLength(name);
  libcmt::strncpy_s(tag, kTagSize, name, length);
}

}  // namespace

// The workspace at 0x82C346D8, made on first use.
assetDbPackageManagerWorkspace_s* assetDbPackageManagerGetWorkspace() {
  static assetDbPackageManagerWorkspace_s* const workspace = New<assetDbPackageManagerWorkspace_s>();
  return workspace;
}

const void* assetDbPackageManagerGetPackageListBegin() {
  return Ws()->packageInfos.base.get();
}

const void* assetDbPackageManagerGetPackageListEnd() {
  return Ws()->packageInfos.top.get();
}

uint32_t assetDbPackageManagerLoadUnitSize() {
  return static_cast<uint32_t>(sizeof(assetDbPackageManagerLoadUnit_s));
}

// assetDbPackageManagerTick(): with no header read running, the next waiting load unit's header is read and handled
// (the guest read the package file's 4 KB header here and handled it when the read finished). When the game runs from
// the disc and nothing reads, the keep alive timer runs down (the guest told the disc's file cache once it passed 0).
void assetDbPackageManagerTick() {
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  if (workspace->isLoading == 0 && workspace->pendingReadList.listSize != 0) {
    LoadUnit* unit;
    {
      std::lock_guard lock(workspace->pendingListLock);
      uint8_t* first = workspace->pendingReadList.base;
      unit = *reinterpret_cast<Ptr<LoadUnit>*>(first);
      ds::dsList2RemoveBlockQuick(&workspace->pendingReadList, first);
    }
    unit->headerBuffer = unit->file;
    workspace->isLoading = 1;
    meFinishedHeaderRead(unit->file, 0, unit);
  }
  if (fs::fsGetFileSystemType() != kFileSystemDisc || workspace->netSyncWait != 0) {
    return;
  }
  const float timer = workspace->keepAliveTimer;
  if (!(timer > 0.0f)) {
    return;
  }
  const float left = timer - gl::glTickerGetSecs();
  workspace->keepAliveTimer = left;
}
DETIP_NATIVE(sub_821CE3F8, assetDbPackageManagerTick);

// assetDbPackageManagerLoadPackageByIdButThisIsSlow(unit, packageId, flags): the unit set up and the package with
// that id started loading, for the first root entity of that package (searched linearly). Returns
// meStartLoadingPackage's result, or 0 for an unknown package.
int32_t assetDbPackageManagerLoadPackageByIdButThisIsSlow(assetDbPackageManagerLoadUnit_s* unit, int32_t packageId, uint32_t flags) {
  assetDbPackageManagerInitLoadUnit(unit);
  const ds::dsList2_s& roots = Ws()->rootEntityList;
  for (uint32_t index = 0; index < BlockCount(roots); ++index) {
    const RootEntity* root = BlockAt<RootEntity>(roots, index);
    if (root->packageId == packageId) {
      return static_cast<int32_t>(meStartLoadingPackage(Ws(), unit, packageId, static_cast<int32_t>(flags), root->aid));
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821CE5E8, assetDbPackageManagerLoadPackageByIdButThisIsSlow);

// assetDbPackageManagerInitLoadUnit(unit): the unit cleared, finished, for no package and no network game.
void assetDbPackageManagerInitLoadUnit(assetDbPackageManagerLoadUnit_s* unit) {
  std::memset(static_cast<void*>(unit), 0, sizeof(assetDbPackageManagerLoadUnit_s));
  unit->loadingBundleId = -1;
  unit->finishedLoading = 1;
  unit->packageInfoIndex = -1;
  unit->requiredPackageId = -1;
  unit->netSyncPlayer = kNoNetSyncPlayer;
}
DETIP_NATIVE(sub_821CE810, assetDbPackageManagerInitLoadUnit);

// assetDbPackageManagerIsUnitLoaded(unit): whether the unit finished. In a network game it also waits for the other
// boxes' acks until its timer runs out (the timer runs down here, by the frame length).
int32_t assetDbPackageManagerIsUnitLoaded(assetDbPackageManagerLoadUnit_s* unit) {
  if (unit->netSyncPlayer == kNoNetSyncPlayer) {
    return unit->finishedLoading;
  }
  const float left = unit->netSyncTimer - gl::glTickerGetSecs();
  unit->netSyncTimer = left;
  if (unit->finishedLoading == 0) {
    return 0;
  }
  if (unit->netSyncAcks == 0) {
    return 1;
  }
  return left > 0.0f ? 0 : 1;
}
DETIP_NATIVE(sub_821CEA08, assetDbPackageManagerIsUnitLoaded);

// assetDbBundlePackageSaveUnit_Serialise(stream, unit): one package id. Returns 1.
int32_t assetDbBundlePackageSaveUnit_Serialise(serialise::serialiseStream_s* stream, uint32_t* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(uint32_t)));
  serialise::RWInt(stream, unit, "packageId");
  return 1;
}
DETIP_NATIVE(sub_821CED38, assetDbBundlePackageSaveUnit_Serialise);

// meOpenFileComplete(unit, file, error): an opened package waits for its header read.
void meOpenFileComplete(assetDbPackageManagerLoadUnit_s* unit, const assets::PackageHeader_s* file, int32_t error) {
  if (error != 0) {
    return;
  }
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  std::lock_guard lock(workspace->pendingListLock);
  unit->file = file;
  *static_cast<Ptr<LoadUnit>*>(ds::dsList2Insert(&workspace->pendingReadList)) = unit;
}
DETIP_NATIVE(sub_821CF400, meOpenFileComplete);

// meFinishedLoadingCommon(workspace, unit, info): the unit finished (with every bundle it required) and its network
// timer reset; the info's waiting units finish too, and their list is emptied.
void meFinishedLoadingCommon(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit, assetDbPackageManagerPackageInfo_s* info) {
  const uint32_t required = unit->bundlesRequired;
  unit->isLoading = 0;
  unit->finishedLoading = 1;
  unit->netSyncTimer = kNetSyncTimeout;
  unit->bundlesLoaded = required;
  ++workspace->packagesLoaded;
  if (info == nullptr) {
    return;
  }
  ds::dsList2_s& waiting = info->waitingUnits;
  for (uint32_t index = 0; index < BlockCount(waiting); ++index) {
    meFinishedLoadingCommon(workspace, *BlockAt<Ptr<LoadUnit>>(waiting, index), nullptr);
  }
  waiting.listSize = 0;
  waiting.top = waiting.base;
}
DETIP_NATIVE(sub_821CF7B8, meFinishedLoadingCommon);

// meIsBundleIdLoaded(workspace, bundleId): the loaded flag of the bundle with that id, 0 when it is not in the list.
int32_t meIsBundleIdLoaded(assetDbPackageManagerWorkspace_s* workspace, int32_t bundleId) {
  std::lock_guard lock(workspace->bundleListLock);
  const BundleData* bundle = FindBundleData(workspace, bundleId);
  return bundle != nullptr ? bundle->isLoaded : 0;
}
DETIP_NATIVE(sub_821CF850, meIsBundleIdLoaded);

// meCompletedLoadSectionFile(sectionUnit, error): a bundle of the package is in: its data unit is made and the next
// bundle starts. A failed load shows the dirty disc error first (and goes on, with no bundle).
// Retail quirk not kept: its error path leaves the dirty disc user in the register that held the load unit, so after
// a failed load the rest ran on that number as if it were the unit; natively the unit stays.
void meCompletedLoadSectionFile(assetLoadUnit_s* sectionUnit, int32_t error) {
  LoadUnit* unit = static_cast<LoadUnit*>(static_cast<void*>(sectionUnit->userContext));
  if (error != 0) {
    platform::LogWarn("assets: bundle {} of a package failed to load (error {})", unit->loadingBundleId, error);
    platform::ShowDirtyDiscError(ui::uiSystemInstGetUserIndex());
  }
  unit->sectionAsset = static_cast<assets::Bundle_s*>(static_cast<void*>(sectionUnit->section));
  ++unit->bundlesLoaded;
  meAddNewBundleDataUnit(unit->workspace, unit->sectionAsset, unit->loadingBundleId, unit->isCommon, unit->timestamp, unit);
  meLoadNextSectionFile(unit->workspace, unit);
}
DETIP_NATIVE(sub_821CF8D0, meCompletedLoadSectionFile);

// meSortRootEntityList(a, b): the order of two root entities by aid for qsort: -1, 1 or 0.
int32_t meSortRootEntityList(const void* a, const void* b) {
  const uint64_t left = LoadAid(static_cast<const uint8_t*>(a));
  const uint64_t right = LoadAid(static_cast<const uint8_t*>(b));
  if (left < right) {
    return -1;
  }
  return left > right ? 1 : 0;
}
DETIP_NATIVE(sub_821CFE50, meSortRootEntityList);

// meFindRootEntityInfo(a, b): the order of two aids for dsList2BinarySearch: 1 above, 2 below, 0 equal.
int32_t meFindRootEntityInfo(void* a, void* b) {
  const uint64_t left = LoadAid(static_cast<const uint8_t*>(a));
  const uint64_t right = LoadAid(static_cast<const uint8_t*>(b));
  if (left > right) {
    return 1;
  }
  return left < right ? 2 : 0;
}
DETIP_NATIVE(sub_821CFE78, meFindRootEntityInfo);

// meFindPackageInfo(a, b): the order of two package ids for dsList2BinarySearch: 1 above, 2 below, 0 equal.
int32_t meFindPackageInfo(void* a, void* b) {
  const int32_t right = *static_cast<const int32_t*>(b);
  const int32_t left = *static_cast<const int32_t*>(a);
  if (left > right) {
    return 1;
  }
  return left < right ? 2 : 0;
}
DETIP_NATIVE(sub_821CFEA0, meFindPackageInfo);

// meFindBundleWithAid(bundle, aid): 1 when the bundle's aid tree has aid, its index (plus one) left in the running
// thread's quick lookup; else 0.
int32_t meFindBundleWithAid(const assetDbPackageManagerBundleData_s* bundle, const uint8_t* aid) {
  assetDbPackageManagerBundleQuickLookupData_s& lookup = QuickLookup();
  const int32_t index = assetIdArraySearchAidHash(bundle->aidTree, aid);
  if (index < 0) {
    return 0;
  }
  lookup.index = index + 1;
  return 1;
}
DETIP_NATIVE(sub_821D0208, meFindBundleWithAid);

// meLoadAssetFromPackage(dbId, aid, userIndex, virtualData, virtualSize, physicalSize, section, extra): the asset the
// running thread's last find located, taken from its bundle; the bundle counts one more open. Returns 1. The physical
// size is left as it was, as on the guest.
int32_t meLoadAssetFromPackage(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra) {
  assetDbPackageManagerBundleQuickLookupData_s& lookup = QuickLookup();
  const uint32_t index = static_cast<uint32_t>(lookup.index);
  *virtualData = assets::BundleGetAssetData(lookup.section, index);
  *virtualSize = assets::BundleGetAssetDataSize(lookup.section, index);
  lookup.section = nullptr;
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  {
    std::lock_guard lock(workspace->bundleListLock);
    BundleData* bundle = BlockAt<BundleData>(workspace->bundleList, static_cast<uint32_t>(lookup.bundleIndex));
    ++bundle->opens;
    *section = nullptr;
  }
  *extra = 1;
  return 1;
}
DETIP_NATIVE(sub_821D0290, meLoadAssetFromPackage);

// assetDbPackageManagerLoadBundlesX(aid, unit, forceSync, netSync): the package of the root entity with aid starts
// loading into unit (set up first). With netSync, the unit goes in the first free slot of the network sync's pending
// table and the other boxes are told (nothing is told when the table is full). Returns the bundles the package
// requires, or 0 for an unknown root entity or one without a package.
uint32_t assetDbPackageManagerLoadBundlesX(const uint8_t* aid, assetDbPackageManagerLoadUnit_s* unit, uint32_t forceSync, int32_t netSync) {
  assetDbPackageManagerInitLoadUnit(unit);
  const RootEntity* root = FindRootEntity(aid);
  if (root == nullptr || root->packageId == 0) {
    return 0;
  }
  if (netSync != 0) {
    assetDbPackageManagerNetSyncWorkspace_s* netSyncWorkspace = assetDbPackageManagerGetNetSyncWorkspace();
    for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
      if (netSyncWorkspace->pendingUnits[index] == nullptr) {
        netSyncWorkspace->pendingUnits[index] = unit;
        assetDbPackageManagerNetSyncSendLoad(unit, static_cast<uint32_t>(root->packageId));
        break;
      }
    }
  }
  return meStartLoadingPackage(Ws(), unit, root->packageId, static_cast<int32_t>(forceSync), aid);
}
DETIP_NATIVE(sub_821CE4F0, assetDbPackageManagerLoadBundlesX);

// assetDbPackageManagerFreeBundlesUsingLoadUnit(unit): the unit's load cancelled and its package closed, the bundles no
// package holds removed, and the unit reset. A unit the local box loaded for the network leaves its package id in the
// network sync's freed list for the other boxes. Nothing happens for a unit that loads nothing.
// Retail quirk: the freed list has no bound check; the ninth entry is the count itself (the word after the list), read
// back after the store, as the original does. Entries past that went beyond the workspace and are dropped natively.
void assetDbPackageManagerFreeBundlesUsingLoadUnit(assetDbPackageManagerLoadUnit_s* unit) {
  if (LoadAid(unit->aidHash) == 0) {
    return;
  }
  assetDbPackageManagerCancelLoad(unit);
  const uint32_t key = assetpm::LocalSessionKey(live::kSessionKeyCurrent);
  if (static_cast<int8_t>(unit->netSyncPlayer) == static_cast<int8_t>(key)) {
    assetDbPackageManagerNetSyncWorkspace_s* netSync = assetDbPackageManagerGetNetSyncWorkspace();
    const uint32_t count = netSync->freedCount;
    if (count < kNetSyncUnits) {
      netSync->freedPackages[count] = static_cast<uint32_t>(unit->requiredPackageId);
    } else if (count == kNetSyncUnits) {
      netSync->freedCount = static_cast<uint32_t>(unit->requiredPackageId);
    }
    ++netSync->freedCount;
  }
  if (unit->bundlesLoaded == 0) {
    return;
  }
  meClosePackage(Ws(), unit->aidHash, 0);
  meRemoveOldBundles(Ws());
  assetDbPackageManagerInitLoadUnit(unit);
}
DETIP_NATIVE(sub_821CE660, assetDbPackageManagerFreeBundlesUsingLoadUnit);

// assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(unit): once its header read is done, the unit leaves the
// network sync's pending table and its package is closed but kept open (a preloaded package stays); the unit is reset.
void assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(assetDbPackageManagerLoadUnit_s* unit) {
  if (LoadAid(unit->aidHash) == 0) {
    return;
  }
  WaitForHeaderRead(unit);
  if (unit->netSyncPlayer != kNoNetSyncPlayer) {
    ForgetPendingUnit(unit);
  }
  meClosePackage(Ws(), unit->aidHash, 1);
  assetDbPackageManagerInitLoadUnit(unit);
}
DETIP_NATIVE(sub_821CE740, assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded);

// assetDbPackageManagerCancelLoad(unit): once its header read is done, the unit leaves the network sync's pending table
// and, while it still waits for its header read, the pending reads: the package counts one open and one user less, its
// file is let go and the unit is marked cancelled.
// Retail quirk: without a package info (an unknown package id) the user count at guest address 8 goes down; natively
// nothing does.
void assetDbPackageManagerCancelLoad(assetDbPackageManagerLoadUnit_s* unit) {
  WaitForHeaderRead(unit);
  if (unit->netSyncPlayer != kNoNetSyncPlayer) {
    ForgetPendingUnit(unit);
  }
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  std::lock_guard lock(workspace->pendingListLock);
  ds::dsList2_s& pending = workspace->pendingReadList;
  uint32_t index = 0;
  const uint32_t count = BlockCount(pending);
  while (index < count && *BlockAt<Ptr<LoadUnit>>(pending, index) != unit) {
    ++index;
  }
  if (index >= count) {
    return;
  }
  PackageInfo* info = FindPackageInfo(workspace, &unit->requiredPackageId);
  LoadUnit* queued = *BlockAt<Ptr<LoadUnit>>(pending, index);

  // dsList2RemoveBlock, inlined, with the packages opened count lowered among its stores.
  uint8_t* entry = BlockAt<uint8_t>(pending, index);
  const uint32_t size = pending.blockSize;
  uint8_t* last = static_cast<uint8_t*>(pending.top) - size;
  if (entry < last) {
    std::memmove(entry, entry + size, static_cast<size_t>(last - entry));
  }
  pending.top = static_cast<uint8_t*>(pending.top) - pending.blockSize;
  pending.listSize = static_cast<uint16_t>(pending.listSize - 1);
  --workspace->packagesOpened;

  if (info != nullptr) {
    --info->users;
  }
  if (queued->file != nullptr) {
    queued->file = nullptr;
  }
  queued->cancelled = 1;
}
DETIP_NATIVE(sub_821CE868, assetDbPackageManagerCancelLoad);

// assetDbPackageManagerGetMemoryToLoad(aid, virtualSize, physicalSize) (proposed name): the virtual and physical memory
// the bundles not loaded yet of the root entity's package would take, both 0 for a package that is loaded already or
// an unknown root entity. Either output may be null.
// Retail quirk: without a package info the loaded flag is read at guest address 0x24; natively both stay 0.
void assetDbPackageManagerGetMemoryToLoad(const uint8_t* aid, uint32_t* virtualSize, uint32_t* physicalSize) {
  RootEntity* root = FindRootEntity(aid);
  if (virtualSize != nullptr) {
    *virtualSize = 0;
  }
  if (physicalSize != nullptr) {
    *physicalSize = 0;
  }
  if (root == nullptr || root->packageId == 0) {
    return;
  }

  // The sums: the bundles still to load ([0] virtual, [1] physical) and all of them ([2], [3], which nobody reads).
  uint32_t sums[4] = {};
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  const PackageInfo* info = FindPackageInfo(workspace, &root->packageId);
  if (info == nullptr || info->isLoaded != 0) {
    return;
  }
  const ds::dsList2_s& bundleIds = info->bundleIds;
  for (uint32_t index = 0; index < BlockCount(bundleIds); ++index) {
    const int32_t bundleId = *BlockAt<int32_t>(bundleIds, index);
    const int32_t loaded = meIsBundleIdLoaded(workspace, bundleId);
    const assetDbPackageManagerBundleSizes_s* sizes = BundleSizes(workspace, static_cast<uint32_t>(bundleId));
    if (loaded == 0) {
      sums[0] += sizes->virtualSize;
      sums[1] += sizes->physicalSize;
    }
    sums[2] += sizes->virtualSize;
    sums[3] += sizes->physicalSize;
  }
  if (virtualSize != nullptr) {
    *virtualSize = sums[0];
  }
  if (physicalSize != nullptr) {
    *physicalSize = sums[1];
  }
}
DETIP_NATIVE(sub_821CEA70, assetDbPackageManagerGetMemoryToLoad);

// assetDbPackageManagerGetMemoryToFree(aid, virtualSize, physicalSize) (proposed name): the virtual and physical memory
// unloading the root entity's loaded package would give back (its bundles no other package holds), both 0 for a
// package that is not loaded or an unknown root entity. Either output may be null.
// Retail quirk: without a package info the loaded flag is read at guest address 0x24; natively both stay 0.
void assetDbPackageManagerGetMemoryToFree(const uint8_t* aid, uint32_t* virtualSize, uint32_t* physicalSize) {
  RootEntity* root = FindRootEntity(aid);
  if (virtualSize != nullptr) {
    *virtualSize = 0;
  }
  if (physicalSize != nullptr) {
    *physicalSize = 0;
  }
  if (root == nullptr || root->packageId == 0) {
    return;
  }
  uint32_t sums[4] = {};
  const PackageInfo* info = FindPackageInfo(Ws(), &root->packageId);
  if (info == nullptr || info->isLoaded == 0) {
    return;
  }
  const ds::dsList2_s& bundleIds = info->bundleIds;
  for (uint32_t index = 0; index < BlockCount(bundleIds); ++index) {
    meAddBundleMemoryToFree(BlockAt<int32_t>(bundleIds, index), sums);
  }
  if (virtualSize != nullptr) {
    *virtualSize = sums[0];
  }
  if (physicalSize != nullptr) {
    *physicalSize = sums[1];
  }
}
DETIP_NATIVE(sub_821CEC10, assetDbPackageManagerGetMemoryToFree);

// meAddBundleMemoryToFree(bundleId, sizes) (proposed name): the bundle's sizes added to sizes[0] and [1] when only one
// package holds it, and to sizes[2] and [3] always.
// Retail quirk: a bundle that is not in the list has its user count read at guest address 0x0C; natively it counts as
// held by none.
void meAddBundleMemoryToFree(const int32_t* bundleId, uint32_t* sizes) {
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  std::lock_guard lock(workspace->bundleListLock);
  const BundleData* bundle = FindBundleData(workspace, *bundleId);
  const assetDbPackageManagerBundleSizes_s* bundleSizes = BundleSizes(workspace, static_cast<uint32_t>(*bundleId));
  if (bundle != nullptr && bundle->users == 1) {
    const uint32_t physicalSize = sizes[1];
    sizes[0] += bundleSizes->virtualSize;
    sizes[1] = bundleSizes->physicalSize + physicalSize;
  }
  const uint32_t physicalTotal = sizes[3];
  sizes[2] += bundleSizes->virtualSize;
  sizes[3] = bundleSizes->physicalSize + physicalTotal;
}
DETIP_NATIVE(sub_821CEDD0, meAddBundleMemoryToFree);

// meClosePackage(workspace, aid, keepOpen): one user of the root entity's package less. keepOpen instead counts a
// close to skip; a close with closes to skip first closes once more for each. The last user's close releases the
// package's bundles (a bundle no package holds any more leaves the memory in use) and marks it not loaded.
// Retail quirk: without a package info (or a bundle) the counts at low guest addresses change; natively they are
// skipped.
void meClosePackage(assetDbPackageManagerWorkspace_s* workspace, const uint8_t* aid, int32_t keepOpen) {
  RootEntity* root = static_cast<RootEntity*>(SearchList(&workspace->rootEntityList, meFindRootEntityInfo, const_cast<uint8_t*>(aid)));
  if (root == nullptr || root->packageId == 0) {
    return;
  }
  PackageInfo* info = FindPackageInfo(workspace, &root->packageId);
  if (info == nullptr) {
    return;
  }
  const uint32_t skips = info->keepOpen;
  if (keepOpen != 0) {
    info->keepOpen = skips + 1;
    return;
  }
  if (skips != 0) {
    info->keepOpen = skips - 1;
    meClosePackage(workspace, aid, 0);
  }
  --info->users;
  const uint32_t loaded = workspace->packagesLoaded;
  --workspace->packagesOpened;
  workspace->packagesLoaded = loaded - 1;
  if (info->users != 0) {
    return;
  }
  const ds::dsList2_s& bundleIds = info->bundleIds;
  for (uint32_t index = 0; index < BlockCount(bundleIds); ++index) {
    const int32_t bundleId = *BlockAt<int32_t>(bundleIds, index);
    std::lock_guard lock(workspace->bundleListLock);
    BundleData* bundle = FindBundleData(workspace, bundleId);
    if (bundle == nullptr) {
      continue;
    }
    --bundle->users;
    if (bundle->users == 0 && bundle->bundleId >= 0) {
      const assetDbPackageManagerBundleSizes_s* sizes = BundleSizes(workspace, static_cast<uint32_t>(bundle->bundleId));
      workspace->virtualInUse -= sizes->virtualSize;
      workspace->physicalInUse -= sizes->physicalSize;
    }
  }
  info->isLoaded = 0;
}
DETIP_NATIVE(sub_821CEEC8, meClosePackage);

// meRemoveOldBundles(workspace): every bundle no package holds and nothing has open is removed: its aid tree freed, its
// bundle closed and its sizes taken off the loaded memory. The original works on the package manager's workspace,
// whatever it is given.
void meRemoveOldBundles(assetDbPackageManagerWorkspace_s* workspace) {
  assetDbPackageManagerWorkspace_s* own = Ws();
  std::lock_guard lock(own->bundleListLock);
  ds::dsList2_s& bundles = own->bundleList;
  for (int32_t index = 0; index < static_cast<int32_t>(BlockCount(bundles)); ++index) {
    BundleData* bundle = BlockAt<BundleData>(bundles, static_cast<uint32_t>(index));
    if (bundle->opens != 0 || bundle->users != 0) {
      continue;
    }

    // The aid tree destructed, inlined: its node memory, its node stack and itself.
    ds::dsBinaryTree64_s* tree = bundle->aidTree;
    ds::dsMemoryContainerDestruct(&tree->nodeMemory.memoryContainer);
    ds::dsList2Destruct(&tree->nodeStack);
    gl::glMemFree(tree);
    bundle->aidTree = nullptr;

    if (bundle->bundleId >= 0) {
      const assetDbPackageManagerBundleSizes_s* sizes = BundleSizes(own, static_cast<uint32_t>(bundle->bundleId));
      own->virtualLoaded -= sizes->virtualSize;
      own->physicalLoaded -= sizes->physicalSize;
    }
    if (bundle->section != nullptr) {
      assets::BundleClose(bundle->section);
    }
    bundle->section = nullptr;
    ds::dsList2RemoveBlockQuick(&bundles, bundle);

    // The last bundle moved into this one's place: look at it again.
    index -= 1;
  }
}
DETIP_NATIVE(sub_821CF0A0, meRemoveOldBundles);

// meStartLoadingPackage(workspace, unit, packageId, forceSync, aid): unit (allocated, and freed once loaded, when there
// is none and the load is forced) set up for the package and the root entity's aid. The first user opens the package,
// whose header read follows; later users finish at once when the package is in, or wait for the first one's load.
// forceSync waits for the whole package, ticking the loading screen, the garden and the file system. Returns the
// bundles the package requires. The original works on the package manager's workspace, whatever it is given.
// Retail quirks: without a package info the fields of guest address 0 are written and read (natively the program
// stops); a unit it allocated is freed by the last bundle's load while the forced wait still reads it, so natively the
// wait for such a unit watches the package's loaded flag instead.
uint32_t meStartLoadingPackage(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit, int32_t packageId, int32_t forceSync, const uint8_t* aid) {
  assetDbPackageManagerWorkspace_s* own = Ws();
  if (unit == nullptr && forceSync != 0) {
    unit = static_cast<LoadUnit*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(LoadUnit))));
    unit->freeAutomatically = 1;
  }
  CopyAid(unit->aidHash, aid);
  unit->bundlesUnheld = 0;
  PackageInfo* info = FindPackageInfo(own, &packageId);
  if (info == nullptr) {
    std::abort();
  }
  unit->workspace = own;
  unit->bundlesLoaded = 0;
  unit->bundlesRequired = info->bundleIds.listSize;
  unit->finishedLoading = 0;

  // The info's index in the list, by a signed division (twllei: a block size of 0 traps).
  const int32_t span = static_cast<int32_t>(reinterpret_cast<uint8_t*>(info) - static_cast<uint8_t*>(own->packageInfos.base));
  const int32_t blockSize = own->packageInfos.blockSize;
  if (blockSize == 0) {
    std::abort();
  }
  unit->packageInfoIndex = span / blockSize;
  unit->requiredPackageId = packageId;
  unit->isCommon = 0;
  unit->timestamp = info->timestamp;
  unit->sectionLoadUnit.userContext = unit;

  ++own->packagesOpened;
  ++info->users;
  unit->isLoading = 1;
  const bool freedWhenLoaded = unit->freeAutomatically != 0 && info->users == 1;
  if (info->users == 1) {
    // The guest opened "<root><id>.pkg" on the async thread, which reported to meOpenFileComplete.
    const assets::PackageHeader_s* header = assets::PackageGetHeader(packageId);
    meOpenFileComplete(unit, header, header != nullptr ? 0 : kErrorFileNotFound);
    CountDiscRead();
  } else if (info->isLoaded != 0) {
    meFinishedLoadingCommon(own, unit, info);
  } else {
    *static_cast<Ptr<LoadUnit>*>(ds::dsList2Insert(&info->waitingUnits)) = unit;
    unit->waitsForLoad = 1;
  }

  const uint32_t required = unit->bundlesRequired;
  if (forceSync != 0) {
    while (freedWhenLoaded ? info->isLoaded == 0 : unit->bundlesLoaded != unit->bundlesRequired) {
      video::videoMainUpdateUILoadingScreen();
      app::appSceneKeepGardenTicking(app::appSceneGetActiveScene());
      assetDbPackageManagerTick();
      fs::fsTick();
      platform::YieldThread();
    }
  }
  return freedWhenLoaded ? required : unit->bundlesRequired;
}
DETIP_NATIVE(sub_821CF1B8, meStartLoadingPackage);

// meFinishedHeaderRead(file, error, unit): the package header read: its bundles copied into the unit's required
// bundles and the first bundle's load started. The file and the error are not looked at. (The guest freed the 4 KB
// header buffer; the record is the assets layer's.)
void meFinishedHeaderRead(const assets::PackageHeader_s* file, int32_t error, assetDbPackageManagerLoadUnit_s* unit) {
  const assets::PackageHeader_s* header = unit->headerBuffer;
  const uint32_t count = header->numBundles;
  ds::dsList2_s* required = &unit->requiredBundles;
  ds::dsList2ConstructX(required, static_cast<int32_t>(sizeof(assetDbPackageManagerBundleInfo_s)), static_cast<int32_t>(count), 0);
  for (uint32_t index = 0; index < count; ++index) {
    assetDbPackageManagerBundleInfo_s* block = reinterpret_cast<assetDbPackageManagerBundleInfo_s*>(assetpm::List2InsertGrowing(required));
    const assets::PackageBundle_s& bundle = header->bundles[index];
    block->bundleId = bundle.bundleId;
    block->offset = bundle.offset;
    block->fileSize = bundle.fileSize;
  }
  unit->headerBuffer = nullptr;
  meLoadNextSectionFile(unit->workspace, unit);
}
DETIP_NATIVE(sub_821CF450, meFinishedHeaderRead);

// meLoadNextSectionFile(workspace, unit): the unit's next required bundle: one already in counts one more user (the
// first user adds it to the memory in use) and the next is looked at; one not in starts opening, and
// meCompletedLoadSectionFile comes back here. With every bundle in, the package is let go, the package is loaded and
// the unit finished (and freed when meStartLoadingPackage allocated it); the last disc read sets the keep alive timer
// to 5 seconds.
// Retail quirk: without a package info the loaded flag at guest address 0x24 is set; natively it is skipped.
void meLoadNextSectionFile(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit) {
  ds::dsList2_s& required = unit->requiredBundles;
  while (unit->bundlesLoaded < unit->bundlesRequired) {
    const assetDbPackageManagerBundleInfo_s* bundleInfo = BlockAt<assetDbPackageManagerBundleInfo_s>(required, unit->bundlesLoaded);
    if (meIsBundleIdLoaded(workspace, bundleInfo->bundleId) == 0) {
      // Not in yet: the bundle opens in the background (the guest read it from its offset in the package file). The
      // completion carries on from here.
      assetLoadUnit_s* sectionUnit = &unit->sectionLoadUnit;
      unit->loadingBundleId = bundleInfo->bundleId;
      sectionUnit->completedCallback = meCompletedLoadSectionFile;
      assetSectionASyncLoadBundle(bundleInfo->bundleId, meFinishedAsyncBundleLoad, sectionUnit);
      return;
    }
    std::lock_guard lock(workspace->bundleListLock);
    BundleData* bundle = FindBundleData(workspace, bundleInfo->bundleId);
    ++bundle->users;
    ++unit->bundlesLoaded;
    if (bundle->users == 1 && bundleInfo->bundleId >= 0) {
      const assetDbPackageManagerBundleSizes_s* sizes = BundleSizes(workspace, static_cast<uint32_t>(bundleInfo->bundleId));
      workspace->virtualInUse += sizes->virtualSize;
      workspace->physicalInUse += sizes->physicalSize;
    }
  }

  PackageInfo* info = FindPackageInfo(workspace, &unit->requiredPackageId);
  ds::dsList2Destruct(&unit->requiredBundles);
  assetDbPackageManagerWorkspace_s* owner = unit->workspace;
  unit->file = nullptr;
  owner->isLoading = 0;
  if (info != nullptr) {
    info->isLoaded = 1;
  }
  meFinishedLoadingCommon(workspace, unit, info);
  if (unit->freeAutomatically != 0) {
    gl::glMemFree(unit);
  }
  if (fs::fsGetFileSystemType() != kFileSystemDisc) {
    return;
  }
  const int32_t reads = Ws()->netSyncWait - 1;
  Ws()->netSyncWait = reads;
  if (reads == 0) {
    Ws()->keepAliveTimer = kKeepAliveDelay;
  }
}
DETIP_NATIVE(sub_821CF568, meLoadNextSectionFile);

// meReadLUTFile(workspace): the package look up table (packages.json, packageLut.plt on the guest) read into the
// workspace: the root entity infos (aid and package id), the package infos with their bundle ids, and the bundle sizes
// by bundle id; both lists are sorted for their binary searches. Returns the table's timestamp. The guest first read
// GAME:\buildVersion.ver when the game ran from the disc and handed the build version to the disc's file cache, with a
// debug option for both shoulder buttons held; that is console only and dropped.
// Retail quirk: the bundle size table was allocated for the highest bundle id times 8 plus one byte, so the highest
// id's sizes were written past its end; natively it holds every id up to the highest.
uint32_t meReadLUTFile(assetDbPackageManagerWorkspace_s* workspace) {
  assetDbPackageManagerWorkspace_s* own = Ws();
  const assets::PackageTable_s* table = assets::PackagesGetTable();
  const uint32_t timestamp = table->timestamp;

  ds::dsList2_s* roots = &own->rootEntityList;
  ds::dsList2ConstructX(roots, static_cast<int32_t>(sizeof(RootEntity)), static_cast<int32_t>(table->numRoots), 0);
  for (uint32_t index = 0; index < table->numRoots; ++index) {
    RootEntity* root = reinterpret_cast<RootEntity*>(assetpm::List2InsertGrowing(roots));
    StoreAid(root->aid, table->roots[index].aid);
    root->packageId = table->roots[index].packageId;
  }

  uint32_t highestBundleId = 0;
  ds::dsList2_s* infos = &own->packageInfos;
  ds::dsList2ConstructX(infos, static_cast<int32_t>(sizeof(PackageInfo)), static_cast<int32_t>(table->numPackages), 0);
  for (uint32_t index = 0; index < table->numPackages; ++index) {
    const assets::PackageInfo_s& package = table->packages[index];
    PackageInfo* info = reinterpret_cast<PackageInfo*>(assetpm::List2InsertGrowing(infos));
    ds::dsList2ConstructX(&info->bundleIds, static_cast<int32_t>(sizeof(int32_t)), static_cast<int32_t>(package.numBundles), 0);
    info->packageId = package.packageId;
    info->timestamp = package.timestamp;
    info->users = 0;
    info->keepOpen = 0;
    info->isLoaded = 0;
    ds::dsList2ConstructX(&info->waitingUnits, static_cast<int32_t>(sizeof(Ptr<LoadUnit>)), 0, 0);
    info->waitingUnits.allocSize = 1;
    for (uint32_t bundle = 0; bundle < package.numBundles; ++bundle) {
      int32_t* slot = reinterpret_cast<int32_t*>(assetpm::List2InsertGrowing(&info->bundleIds));
      const uint32_t bundleId = static_cast<uint32_t>(package.bundleIds[bundle]);
      *slot = static_cast<int32_t>(bundleId);
      highestBundleId = std::max(highestBundleId, bundleId);
    }
  }

  own->bundleSizes = static_cast<assetDbPackageManagerBundleSizes_s*>(gl::glMemAllocCleared((highestBundleId + 1) * static_cast<uint32_t>(sizeof(assetDbPackageManagerBundleSizes_s))));
  for (uint32_t index = 0; index < table->numBundleSizes; ++index) {
    const assets::PackageBundleSizes_s& sizes = table->bundleSizes[index];
    const uint32_t bundleId = static_cast<uint32_t>(sizes.bundleId);
    if (bundleId > highestBundleId) {
      continue;
    }
    BundleSizes(own, bundleId)->virtualSize = sizes.virtualSize;
    BundleSizes(own, bundleId)->physicalSize = sizes.physicalSize;
  }

  if (infos->top > infos->base) {
    libcmt::qsort(infos->base, infos->listSize, infos->blockSize, table::meSortList);
  }
  if (roots->top > roots->base) {
    libcmt::qsort(roots->base, roots->listSize, roots->blockSize, meSortRootEntityList);
  }
  return timestamp;
}
DETIP_NATIVE(sub_821CF968, meReadLUTFile);

// meAddNewBundleDataUnit(workspace, section, bundleId, isCommon, timestamp, unit): a loaded bundle added to the bundle
// list as a new bundle data unit (loaded, with its asset count and aid tree), its sizes added to the memory in use and
// loaded; it starts with one user unless the unit says otherwise. A bundle that is in already counts one user more and
// the new one is closed. Returns 1 for a new unit, 0 for one that was there. A failed load has no bundle, and its unit
// holds no asset.
int32_t meAddNewBundleDataUnit(assetDbPackageManagerWorkspace_s* workspace, assets::Bundle_s* section, int32_t bundleId, uint32_t isCommon, uint32_t timestamp, assetDbPackageManagerLoadUnit_s* unit) {
  std::lock_guard lock(workspace->bundleListLock);
  BundleData* existing = FindBundleData(workspace, bundleId);
  if (existing != nullptr) {
    ++existing->users;
    if (section != nullptr) {
      assets::BundleClose(section);
    }
    return 0;
  }

  // dsList2Insert, inlined with its growth left to meRealloc.
  ds::dsList2_s& bundles = workspace->bundleList;
  if (bundles.top == bundles.max) {
    ds::meRealloc(&bundles, bundles.allocSize);
  }
  BundleData* bundle = reinterpret_cast<BundleData*>(static_cast<uint8_t*>(bundles.top));
  bundles.listSize = static_cast<uint16_t>(bundles.listSize + 1);
  bundles.top = static_cast<uint8_t*>(bundles.top) + bundles.blockSize;

  std::memset(static_cast<void*>(bundle), 0, sizeof(BundleData));
  bundle->isCommon = isCommon;
  bundle->isLoaded = 1;
  bundle->opens = 0;
  bundle->section = nullptr;
  bundle->bundleId = bundleId;
  bundle->timestamp = timestamp;
  bundle->users = unit->bundlesUnheld == 0 ? 1u : 0u;
  if (bundleId >= 0) {
    const assetDbPackageManagerBundleSizes_s* sizes = BundleSizes(workspace, static_cast<uint32_t>(bundleId));
    const uint32_t physicalInUse = workspace->physicalInUse;
    const uint32_t virtualLoaded = workspace->virtualLoaded;
    const uint32_t physicalLoaded = workspace->physicalLoaded;
    workspace->virtualInUse += sizes->virtualSize;
    workspace->physicalInUse = physicalInUse + sizes->physicalSize;
    workspace->virtualLoaded = virtualLoaded + sizes->virtualSize;
    workspace->physicalLoaded = physicalLoaded + sizes->physicalSize;
  }
  bundle->section = section;
  bundle->numAssets = section != nullptr ? assets::BundleGetNumAssets(section) : 0u;
  meCacheHashedAssetId(bundle);
  return 1;
}
DETIP_NATIVE(sub_821CFEC8, meAddNewBundleDataUnit);

// meCacheHashedAssetId(bundle): the bundle's aid tree: every asset's name hashed to its aid (statsCommonGetStatsAidFromTag)
// and added with its index, unless the tree has that aid already. The bundle's asset indices start at 1, the tree's
// at 0.
void meCacheHashedAssetId(assetDbPackageManagerBundleData_s* bundle) {
  const uint32_t count = bundle->numAssets;
  ds::dsBinaryTree64_s* tree = static_cast<ds::dsBinaryTree64_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsBinaryTree64_s))));
  ds::dsBinaryTree64Construct(tree, count);
  bundle->aidTree = tree;
  char tag[kTagSize];
  uint8_t aid[kAidSize];
  for (uint32_t index = 1; index <= bundle->numAssets; ++index) {
    TagOfAssetName(tag, assets::BundleGetAssetName(bundle->section, index));
    statsCommonGetStatsAidFromTag(tag, aid);
    if (assetIdArraySearchAidHash(bundle->aidTree, aid) == -1) {
      ds::dsBinaryTree64AddNode(bundle->aidTree, LoadAid(aid), index - 1);
    }
  }
}
DETIP_NATIVE(sub_821D0050, meCacheHashedAssetId);

// meGetPackageTimestamp(dbId, aid, userIndex): the timestamp of the first loaded bundle that has the aid, which the
// running thread's quick lookup then holds (its bundle, and the bundle's index in the list); 0 when no bundle has it.
uint32_t meGetPackageTimestamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex) {
  assetDbPackageManagerBundleQuickLookupData_s& lookup = QuickLookup();
  assetDbPackageManagerWorkspace_s* workspace = Ws();
  std::lock_guard lock(workspace->bundleListLock);
  const ds::dsList2_s& bundles = workspace->bundleList;
  uint32_t timestamp = 0;
  for (uint32_t index = 0; index < BlockCount(bundles); ++index) {
    const BundleData* bundle = BlockAt<BundleData>(bundles, index);
    if (meFindBundleWithAid(bundle, aid) == 0) {
      continue;
    }
    timestamp = bundle->timestamp;
    lookup.section = bundle->section;
    lookup.bundleIndex = static_cast<int32_t>(index);
    break;
  }
  return timestamp;
}
DETIP_NATIVE(sub_821D0130, meGetPackageTimestamp);

}  // namespace detip::native::asset
