#pragma once

// asset, native (stage 2): the structures of stage 1 game/asset/asset_types.h on host data, for an asset system that
// sits on the installed content (docs/native_install.md) instead of CAFF packages.
//
// Same names, fields and order as the guest structures where the guest's meaning survives, little endian, every guest
// address a Ptr and every callback an Fn. What the original kept of a CAFF section, an open file or a scatter read
// becomes a handle of the assets layer (asset_pending.h): an opened asset, an opened bundle or a request running in
// the background. Structures that held a section load unit or a file therefore differ from the guest's in size even in
// 32 bit pointer mode, and carry no size assert; the others keep the guest's size there.
//
// An aid (assetId_s) is 8 bytes in the guest's byte order: its first byte holds the type's top bits, as every native
// module and every save keeps it. Inside the asset system it is read as a 64 bit number (LoadAid, asset_support.h).

#include <cstddef>
#include <cstdint>
#include <mutex>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::assets {

struct Asset_s;          // an installed asset the assets layer opened
struct Bundle_s;         // an opened bundle of packages.json, or the texts of a language
struct Request_s;        // an open running in the background
struct PackageHeader_s;  // the bundles of one package, in its file's order

}  // namespace detip::native::assets

namespace detip::native::asset {

inline constexpr uint32_t kAidSize = 8;
inline constexpr int32_t kAssetDbCount = 4;
inline constexpr int32_t kAssetTypeCount = 73;
inline constexpr uint32_t kAidStringSize = 87;
inline constexpr uint32_t kAidEntryWithIndexSize = 92;
inline constexpr uint32_t kAidUnsortedIndexOffset = 0x58;  // where an entry with keepUnsortedIndex keeps its index
inline constexpr uint32_t kMaxAidString = 128;

// The type index of a 64 bit aid: its top 7 bits.
inline uint32_t AidType(uint64_t aid) {
  return static_cast<uint32_t>(aid >> 57);
}

// The database callbacks (assetDbInsertX, 821D0460). A database's load leaves the asset's data, its sizes and the
// assets layer's handle it came in (the stage 1 section), and an extra word for the asset manager's unit.
struct assetLoadUnit_s;
using assetDbGetTimeStampFunc = uint32_t (*)(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex);
using assetDbLoadFunc = int32_t (*)(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra);
using assetDbLoadAsyncFunc = int32_t (*)(uint32_t dbId, uint32_t userIndex, const uint8_t* aid, assetLoadUnit_s* unit, uint32_t* extra);
using assetDbFreeFunc = void (*)(uint32_t dbId, const uint8_t* aid, void* virtualData);
using assetDbReleaseFunc = void (*)(uint32_t dbId, const uint8_t* aid, void* virtualData);
using assetDbOpenFunc = void (*)(uint32_t dbId, const uint8_t* aid, void* virtualData);
struct assetIdArray_s;
using assetDbListFunc = void (*)(uint32_t dbId, assetIdArray_s* out, int32_t maskCount, char** masks);
using assetDbListByHashFunc = void (*)(uint32_t dbId, ds::dsBinaryTree64_s* out, int32_t maskCount, char** masks);
using assetDbFindFunc = int32_t (*)(uint32_t dbId, const uint8_t* aid, char* name);

// assetDb_s: one database slot, its id and callbacks (assetDbInsertX, 821D0460). Retail adds the slot at +0x20.
struct assetDb_s {
  uint32_t id;                                  // 0 for a free slot
  Fn<assetDbGetTimeStampFunc> getTimeStampFunc;  // the timestamp of aid, 0 when the database lacks it
  Fn<assetDbLoadFunc> loadFunc;
  Fn<assetDbLoadAsyncFunc> loadAsyncFunc;
  Fn<assetDbFreeFunc> freeFunc;
  Fn<assetDbReleaseFunc> releaseFunc;  // never written by the retail insert
  Fn<assetDbOpenFunc> openFunc;        // cleared by the insert
  Fn<assetDbListFunc> listFunc;
  Fn<assetDbListByHashFunc> listByHashFunc;  // retail only
  Fn<assetDbFindFunc> findFunc;
  int32_t speed;   // the higher wins between databases with the same timestamp
  Ptr<void> userData;
};

// assetDbAsset_s: an asset as a database loaded it (assetDbLoad, 821D05A0).
struct assetDbAsset_s {
  Ptr<void> virtualData;
  uint32_t virtualSize;
  uint32_t timeStamp;
  uint32_t dbId;
  uint32_t physicalSize;
  Ptr<assets::Asset_s> assetSection;  // what it was loaded in, closed on free (a section on the guest)
  Ptr<assetLoadUnit_s> unit;          // the load unit of an asynchronous load
};

// What a background load reports to when its request finished, and what the tick runs once it is due.
using assetLoadFinishedFunc = void (*)(void* section, assetLoadUnit_s* unit, int32_t error);
using assetLoadCompletedFunc = void (*)(assetLoadUnit_s* unit, int32_t error);

// assetLoadUnit_s: a load running in the background, the native stand in for stage 1's assetSectionFileLoadUnit_s.
// The file, its name, the packed file's offset, the queue of reads and the decompress count of the guest's unit were the
// mechanics of reading a CAFF; here the assets layer reads the installed file, and the unit keeps what the asset
// system itself looks at: who to tell, and what came back.
struct assetLoadUnit_s {
  Ptr<assets::Request_s> request;  // the open the assets layer runs, null once finished
  uint32_t isBundle;               // the request opens a bundle rather than one asset
  Ptr<void> section;               // what it opened: an assets::Asset_s, or an assets::Bundle_s for a bundle
  Fn<assetLoadFinishedFunc> finishedCallback;  // run by the tick when the request finished (sectionAsyncIOLoad's callback)
  int32_t error;
  Ptr<void> userContext;  // assetDbAsyncContext_s, or the package manager's load unit
  uint32_t dbId;          // the database loading it
  Fn<assetLoadCompletedFunc> completedCallback;  // (unit, error), run by the tick once the load is due
};

// assetDbAsyncContext_s: what an asynchronous load reports back to (assetDbLoad, 821D05A0). Retail holds the 64 bit
// aid where the beta had a 32 bit hash.
using assetManOpenCallback = void (*)(void* callbackContext, const uint8_t* aid, void* data);
struct assetDbAsyncContext_s {
  Ptr<void> callbackContext;
  Fn<assetManOpenCallback> callback;
  uint8_t aid[kAidSize];
  Ptr<Ptr<void>> virtualDataPtr;
  Ptr<uint32_t> virtualSizePtr;
  Ptr<uint32_t> physicalSizePtr;
  Ptr<Ptr<assets::Asset_s>> sectionAsset;
  Ptr<assetDbAsset_s> assetDbPtr;
  uint32_t finishedLoading;
};

// assetType_s: one entry of the Types table (meGetTypeFromName, 821D38D8; statsCommonGetStatsAidFromTag, 821D1890).
// The names are the guest's constant table; the db and base modules install the callbacks. relocate made a CAFF's
// pointers real and never runs on installed content, whose loaders build native structures.
using assetTypeRelocateFunc = void (*)(void* data, void* base, void* memTable);
using assetTypeInitFunc = int32_t (*)(void* data);
using assetTypeReleaseFunc = void (*)(void* data);
struct assetType_s {
  Ptr<const char> name;
  uint32_t nameLength;  // the length of name and its terminator, which aids carry after "aid_"
  Fn<assetTypeRelocateFunc> relocateFunc;
  Fn<assetTypeInitFunc> initFunc;
  Fn<assetTypeReleaseFunc> releaseFunc;
};

// One asset of a streamed bundle (meLoadBundleCompleted, 821CC018).
struct assetDbBundleAsset_s {
  uint8_t aid[kAidSize];
  uint8_t unknown_08[8];
  uint32_t loadState;  // cleared when the bundle is in
  uint8_t unknown_14[4];
  Ptr<void> data;
  uint8_t unknown_1C[4];
  Ptr<void> memTable;  // the asset's physical blocks on the guest; none on installed content
  uint32_t hasPhysical;
};

// assetDbBundle_s: one streamed bundle of the bundle list (meDelistBundle, 821CB9D8; meFreeBundle, 821CC210).
struct assetDbBundle_s {
  Ptr<assets::Request_s> file;  // the bundle's open while it loads (an FSObject_s on the guest)
  Ptr<char> name;               // allocated
  Ptr<char> path;               // allocated, 259 bytes
  uint32_t numAssets;
  Ptr<assetDbBundleAsset_s> assets;
  Ptr<assets::Bundle_s> physical;  // the opened bundle, which owns its assets' data (the physical header block on the guest)
  Ptr<void> virtualData;
  uint8_t unknown_1C[4];
  int32_t openCount;
  int32_t isLoaded;
  int32_t isInUse;  // cleared when nothing holds the bundle any more
  int32_t refCount;
  int32_t lockCount;
  uint8_t unknown_34[4];
  ds::dsList2_s list;
  uint8_t unknown_4C[4];
};

// assetDbBundleWorkspace_s: the bundle streamer's globals at 0x82C3450C (assetDbBundleLoadTick, 821CBA60).
struct assetDbBundleWorkspace_s {
  int32_t numBundles;
  int32_t numBundlesLoaded;
  int32_t doUnloadBundles;
  Ptr<ds::dsList_s> bundles;  // of assetDbBundle_s
  int32_t nowLoading;
  uint8_t unknown_14[4];
  int32_t canDoBundleUnload;
};

// The state of the bundle being streamed, at 0x82C34624 (meLoadBundleUpdate, 821CBD00). The guest read a 40 byte
// header into it and walked its blocks; the native one waits for the bundle's open.
struct assetDbBundleLoadState_s {
  uint32_t state;   // kBundleStateHeader while the open runs, kBundleStateRelocate once it is in
  Ptr<char> name;   // the bundle's name, how meFindBundleByName finds it again
  // The guest's header from here on, which only meSetupPhysicalMemBlockLoad reads natively.
  uint16_t numAssets;      // +0x08
  uint16_t flags;          // +0x0A bit 0: the bundle is compressed
  uint8_t unknown_0C[8];   // +0x0C
  uint32_t tableSize;      // +0x14
  uint8_t unknown_18[4];   // +0x18
  uint32_t physicalSize;   // +0x1C
  uint8_t unknown_20[12];  // +0x20
  uint32_t virtualSize;    // +0x2C
  int32_t assetIndex;      // +0x30 the asset whose physical blocks are loading, -1 for none
  int32_t blockIndex;      // +0x34
};

// assetIdArray_s: an array of aid strings and a tree from their hashes to their indices (assetIdArrayAllocX, 821D0AA8).
struct assetIdArray_s {
  ds::dsList2_s aidList;  // 87 byte strings, or 92 with keepUnsortedIndex (the index at +0x58)
  ds::dsBinaryTree64_s hashSortedTree;
  int32_t isSortedAlphabetically;
  int32_t keepUnsortedIndex;
};

// assetManUnit_s: one cached asset (meLoadAsset, 821D2120). Retail keys it by the 64 bit aid.
struct assetManUnit_s {
  uint64_t aid;  // -1 once cleared; read and written as a number (the page list's in use word is its first half)
  Ptr<assetDbAsset_s> dbAsset;
  int32_t releaseOnTick;  // the tick from which a unit on the dump list may go
  ds::dsLinkedListNode_s dumpNode;
  uint16_t refCount;  // the count above bit 0 (suppressWarning)
  uint8_t unknown_1A[2];
  uint32_t extra;  // what the database's load leaves for the unit
};

// assetManWorkspace_s at 0x83D28B68: the units, the trees from aid to unit and from data to unit, and the dump list.
// The trees hold 31 bit values, which a host pointer does not fit, so each unit has a slot in unitSlots and both trees
// hold the slot; the data tree is keyed by the data's address as a 64 bit number (the guest's was a 32 bit tree).
struct assetManWorkspace_s {
  Fn<assetManOpenCallback> openCallback;
  int32_t tick;
  ds::dsPageList_s unitList;
  ds::dsBinaryTree64_s hashSortedTree;
  ds::dsBinaryTree64_s dataSortedTree;
  ds::dsLinkedListNode_s dumpListSentinel;  // prev is the list's last node, next its first
  int32_t isPurging;
  ds::dsList2_s unitSlots;  // Ptr<assetManUnit_s> by slot, null for a free one
  ds::dsList2_s freeSlots;  // uint32_t slots to reuse
};

// assetDbDebug_s: the installed content database's userData (assetDbDebugAdd, 821CC780), the debug database of the
// guest. Its index is content/index.csv instead of db_index.bin.
using assetDbDebugGetFileNameFunc = const char* (*)(uint32_t dbId, const uint8_t* aid);
struct assetDbDebugEntry_s;
struct assetDbDebug_s {
  Ptr<assetIdArray_s> aids;
  Ptr<assetDbDebugEntry_s> entries;  // by aid index
  uint32_t numEntries;
  Ptr<const char> directory;
  Fn<assetDbDebugGetFileNameFunc> getFileNameFunc;  // the file of the asset
  ds::dsList2_s asyncReads;  // assetDbDebugAsyncRead_s, the first one reading
};

// One asset of the index: its timestamp and, once loaded, where it is.
struct assetDbDebugEntry_s {
  uint32_t timeStamp;
  uint32_t virtualSize;
  Ptr<void> virtualData;
  uint32_t physicalSize;
  Ptr<assets::Asset_s> section;
};

// assetDbDebugAsyncRead_s: a queued asynchronous load. The guest kept the file name (260 bytes); the native one keeps
// the aid the assets layer opens by.
struct assetDbDebugAsyncRead_s {
  uint8_t aid[kAidSize];
  Ptr<assetLoadUnit_s> unit;
};

// assetDbDemand_s: the demand database's userData: the callback naming an asset's file, or null.
struct assetDbDemand_s {
  Fn<assetDbDebugGetFileNameFunc> getFileNameFunc;
};

// The package manager (asset_db_package_manager.cpp). The guest kept these as offsets into its workspace and load
// units; natively they are structures with the guest's field order.

// assetDbPackageManagerBundleInfo_s: one bundle a load unit requires (12 bytes, from the package's header).
struct assetDbPackageManagerBundleInfo_s {
  int32_t bundleId;
  uint32_t offset;    // where it starts in the package file (kept from packages.json, not read)
  uint32_t fileSize;
};

// assetDbPackageManagerRootEntityInfo_s: one root entity of the look up table: its aid and its package (16 bytes).
struct assetDbPackageManagerRootEntityInfo_s {
  uint8_t aid[kAidSize];
  int32_t packageId;
  uint8_t unknown_0C[4];
};

// assetDbPackageManagerPackageInfo_s: one package of the look up table (60 bytes).
struct assetDbPackageManagerPackageInfo_s {
  int32_t packageId;
  uint32_t timestamp;
  uint32_t users;            // load units that hold the package
  ds::dsList2_s bundleIds;   // int32_t
  uint32_t keepOpen;         // closes to skip: a free that keeps it open counts one up
  int32_t isLoaded;
  ds::dsList2_s waitingUnits;  // Ptr<assetDbPackageManagerLoadUnit_s> waiting for the first one's load
};

// assetDbPackageManagerBundleData_s: one loaded bundle of the bundle list (36 bytes).
struct assetDbPackageManagerBundleData_s {
  Ptr<assets::Bundle_s> section;
  uint32_t numAssets;
  Ptr<ds::dsBinaryTree64_s> aidTree;  // the assets' aids to their indices
  uint32_t users;   // packages that hold the bundle
  uint32_t opens;   // assets taken from it and not freed
  int32_t isLoaded;
  uint32_t isCommon;
  int32_t bundleId;
  uint32_t timestamp;
};

// The sizes of one bundle by its id, from the look up table.
struct assetDbPackageManagerBundleSizes_s {
  uint32_t virtualSize;
  uint32_t physicalSize;
};

struct assetDbPackageManagerWorkspace_s;

// assetDbPackageManagerLoadUnit_s: a package load (472 bytes on the guest, whose section load unit inside it is the
// native assetLoadUnit_s here). Other modules allocate it by assetDbPackageManagerLoadUnitSize().
struct assetDbPackageManagerLoadUnit_s {
  Ptr<assetDbPackageManagerWorkspace_s> workspace;
  int32_t finishedLoading;
  int32_t requiredPackageId;
  uint32_t bundlesLoaded;
  uint32_t bundlesRequired;
  int32_t packageInfoIndex;
  Ptr<const assets::PackageHeader_s> file;    // the package, once open (an FSObject_s on the guest)
  Ptr<const assets::PackageHeader_s> headerBuffer;  // its header, once read
  ds::dsList2_s requiredBundles;  // assetDbPackageManagerBundleInfo_s
  Ptr<assets::Bundle_s> sectionAsset;  // the bundle that just loaded
  assetLoadUnit_s sectionLoadUnit;
  int32_t loadingBundleId;
  uint32_t isCommon;
  uint32_t isLoading;
  uint32_t timestamp;
  uint8_t aidHash[kAidSize];  // 0 for a unit that loads nothing
  uint32_t freeAutomatically;  // the unit was allocated by meStartLoadingPackage
  uint32_t bundlesUnheld;      // nonzero: the bundles it adds start with no user
  uint32_t cancelled;
  uint32_t waitsForLoad;       // in a package info's waiting units
  uint32_t netSyncAcks;        // boxes still loading along with this unit
  float netSyncTimer;          // seconds the unit waits for their acks
  uint8_t netSyncPlayer;       // the session key of the box that asked, 254 for none
  uint8_t unknown_1C9[3];
  uint32_t netSyncRemoteUnit;  // the asking box's load unit, a number of that box, sent back with the ack
  uint32_t netSyncRemoteSpare;
  uint8_t unknown_1D4[4];
};

inline constexpr uint8_t kNoNetSyncPlayer = 254;

// assetDbPackageManagerWorkspace_s at 0x82C346D8. The critical sections are recursive mutexes, as theirs were.
struct assetDbPackageManagerWorkspace_s {
  char packageRoot[260];
  ds::dsList2_s rootEntityList;  // assetDbPackageManagerRootEntityInfo_s, sorted by aid
  ds::dsList2_s packageInfos;    // assetDbPackageManagerPackageInfo_s, sorted by id
  uint32_t packagesOpened;
  uint32_t packagesLoaded;
  uint32_t virtualInUse;   // the sizes of the bundles some package uses
  uint32_t physicalInUse;
  uint32_t virtualLoaded;  // the sizes of the bundles in memory
  uint32_t physicalLoaded;
  ds::dsList2_s bundleList;       // assetDbPackageManagerBundleData_s
  ds::dsList2_s pendingReadList;  // Ptr<assetDbPackageManagerLoadUnit_s> waiting for their header read
  std::recursive_mutex pendingListLock;
  std::recursive_mutex bundleListLock;
  int32_t isLoading;
  uint32_t lutTimestamp;
  int32_t netSyncWait;     // nonzero: no keep alive
  float keepAliveTimer;
  Ptr<assetDbPackageManagerBundleSizes_s> bundleSizes;  // by bundle id
};

// assetDbPackageManagerBundleQuickLookupData_s: the result of the last find in a bundle, one per thread.
struct assetDbPackageManagerBundleQuickLookupData_s {
  Ptr<assets::Bundle_s> section;
  int32_t index;        // the asset's index in the bundle, from 1
  int32_t bundleIndex;  // the bundle's index in the bundle list
};

// assetDbPackageManagerNetSyncWorkspace_s at 0x83D27C48: the load units kept for the other boxes.
inline constexpr uint32_t kNetSyncUnits = 8;
struct assetDbPackageManagerNetSyncWorkspace_s {
  ds::dsList2_s preloadedPackages;  // assetDbPackageManagerLoadUnit_s, one per package the host preloaded
  uint32_t packagesPreloaded;       // set once the host's preload list came in
  assetDbPackageManagerLoadUnit_s dynamicPackages[kNetSyncUnits];  // for the loads other boxes ask for
  Ptr<assetDbPackageManagerLoadUnit_s> pendingUnits[kNetSyncUnits];  // local units the other boxes load along with
  uint32_t freedPackages[kNetSyncUnits];  // the package ids freed here, for the other boxes
  uint32_t freedCount;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/asset/asset_types.h and the offsets of the package manager).
static_assert(sizeof(assetDb_s) == 0x30 && sizeof(assetDbAsset_s) == 0x1C && sizeof(assetDbAsyncContext_s) == 0x28);
static_assert(sizeof(assetType_s) == 0x14 && sizeof(assetDbBundleAsset_s) == 0x28 && sizeof(assetDbBundle_s) == 0x50);
static_assert(sizeof(assetIdArray_s) == 0x68 && sizeof(assetDbDebug_s) == 0x28 && sizeof(assetDbDebugEntry_s) == 0x14);
static_assert(sizeof(assetDbDemand_s) == 0x4 && sizeof(assetDbPackageManagerBundleInfo_s) == 12);
static_assert(sizeof(assetDbPackageManagerRootEntityInfo_s) == 16 && sizeof(assetDbPackageManagerPackageInfo_s) == 60);
static_assert(sizeof(assetDbPackageManagerBundleData_s) == 36 && sizeof(assetDbPackageManagerBundleQuickLookupData_s) == 12);
static_assert(offsetof(assetDbPackageManagerLoadUnit_s, sectionLoadUnit) == 0x38);
#endif

}  // namespace detip::native::asset
