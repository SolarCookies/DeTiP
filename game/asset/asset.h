#pragma once

// asset, native (stage 2): the asset manager, the asset databases, asset ids and the package manager, on the installed
// content (docs/native_install.md) instead of CAFF packages. What the rest of the game calls keeps its stage 1 name
// and meaning: assets opened by aid or by name and closed by their data, units with reference counts released a few
// ticks after the last close, the databases' getters and lists, and the package and bundle bookkeeping a level load and
// the network see. Where the guest read a CAFF, a package file or the pack's index, the native code asks the assets
// layer (asset_pending.h, whose design note says what it offers).
//
// An aid is 8 bytes in the guest's byte order (assetId_s); an aid string is "aid_<type>_<name>".

#include <cstdint>

#include "game/asset/asset_list_types.h"
#include "game/asset/asset_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::entity {
struct entityAvatarPinataProp_s;
}  // namespace detip::native::entity

namespace detip::native::asset {

// asset_support: the aid as a number and back.
uint64_t LoadAid(const uint8_t* aid);
void StoreAid(uint8_t* aid, uint64_t value);

// asset_type: the Types table.
int32_t meGetTypeFromName(const char* name);
assetType_s* assetTypeGet(int32_t index);  // native only: the table's entry, which the db and base modules fill

// asset_list: the lists of assets (aidlist assets, assetList_s in asset_list_types.h).
const uint8_t* assetListGetNextAid(const assetList_s* list, const uint8_t* aid);
int32_t assetList_Serialise(serialise::serialiseStream_s* stream, Ptr<const assetList_s>* list);

// asset_id: aid strings and their hashes.
int32_t assetIdArraySearchAidHash(const ds::dsBinaryTree64_s* tree, const uint8_t* aid);
int32_t assetIdIsEqual(const char* a, const char* b);
void assetIdPrintf(char* out, const char* format, ...);
void statsCommonGetStatsAidFromTag(const char* tag, uint8_t* aid);
const char* assetIdGetTailString(const char* aid);
const char* assetIdGetStringMinusDomainAndProject(const char* aid);

// asset_id_debug: aid masks.
int32_t j_glStringCompare(const void* a, const void* b);
const char* j_strstr(const char* string, const char* search);
int32_t assetIdDebugCreateMask(const char* pattern, char** masks, int32_t maxMasks);
int32_t assetIdDebugMaskName(const char* aidString, int32_t maskCount, char* const* masks);

// asset_id_array: arrays of aid strings, and the database lookups that share their file.
int32_t assetDbFindByHash(char* name, const uint8_t* aid);
assetDb_s* assetDbGetUserData(uint32_t dbId);
assetIdArray_s* assetIdArrayAllocX(uint32_t allocSize, uint32_t unused);
void assetIdArraySort(assetIdArray_s* array);
int32_t assetIdArraySearchI(const assetIdArray_s* array, const char* aidString);
int32_t assetIdArraySearchHashI(const assetIdArray_s* array, const uint8_t* aid);
int32_t assetIdArrayInsert(assetIdArray_s* array, const char* aidString);
uint32_t assetIdArrayInsertNoSearch(assetIdArray_s* array, const char* aidString, uint32_t index);
void assetIdArrayMakeList(const assetIdArray_s* array, assetIdArray_s* out, int32_t maskCount, char* const* masks);
void assetIdArrayMakeHashTree(const assetIdArray_s* array, ds::dsBinaryTree64_s* tree, int32_t maskCount, char* const* masks);
void assetIdArrayFree(assetIdArray_s* array);
const char* assetIdArrayGetString(const assetIdArray_s* array, uint32_t index);  // native only: the string at index

// asset_db: the databases.
assetDb_s* assetDbGetSlots();             // native only: the four database slots
ds::dsPageList_s* assetDbGetAssetMemory();  // native only: the page list the database assets come from
char* assetDbGetNameBuffer();               // native only: the missing asset's name the dirty disc path fills
uint32_t& assetDbGetNextId();               // native only: the last database id handed out
void meFreeAssetFromPackage(uint32_t dbId, const uint8_t* aid, void* virtualData);
int32_t meFindFromPackage(uint32_t dbId, const uint8_t* aid, char* name);
uint32_t assetDbInsertX(assetDbGetTimeStampFunc getTimeStampFunc, assetDbLoadFunc loadFunc, assetDbLoadAsyncFunc loadAsyncFunc, assetDbFreeFunc freeFunc, assetDbReleaseFunc releaseFunc, assetDbListFunc listFunc, assetDbListByHashFunc listByHashFunc, assetDbFindFunc findFunc, int32_t speed, void* userData);
void meDoTheFree(assetDbAsset_s* asset, const assetDb_s* db, const uint8_t* aid);
int32_t assetDbLoad(const uint8_t* aid, Ptr<assetDbAsset_s>* assetPtr, uint32_t* failed, void* callbackContext, assetManOpenCallback callback, uint32_t* extra);
int32_t assetDbExists(const uint8_t* aid);
void assetDbGetList(assetIdArray_s* array, const char* pattern);

// asset_db_debug: the installed content database (the guest's debug database).
char* j_strchr(char* string, int32_t character);
const char* meGetDebugFilename(uint32_t dbId, const uint8_t* aid);
const uint8_t* meDebugGetAid(uint32_t dbId, const uint8_t* aid);
void meParseIndexLine(assetDbDebug_s* debug, const char* name, uint32_t timeStamp);
void assetDbDebugAdd(const char* directory, uint32_t unused1, assetDbDebugGetFileNameFunc getFileNameFunc, uint32_t unused3, uint32_t unused4, uint32_t unused5, int32_t binaryIndex);
uint32_t meDebugGetTimeStamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex);
int32_t meDebugLoadAsync(uint32_t dbId, uint32_t userIndex, const uint8_t* aid, assetLoadUnit_s* unit, uint32_t* extra);
void meFinishedAsyncRead(void* section, assetLoadUnit_s* unit, int32_t error);
int32_t meDebugLoad(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra);
void meDebugFree(uint32_t dbId, const uint8_t* aid, void* data);
void meDebugList(uint32_t dbId, assetIdArray_s* out, int32_t maskCount, char** masks);
void meDebugListByHash(uint32_t dbId, ds::dsBinaryTree64_s* out, int32_t maskCount, char** masks);
int32_t meDebugFind(uint32_t dbId, const uint8_t* aid, char* name);
void assetDbDebugGetFileNameForAsset(char* out, uint32_t size, const char* aidString, const char* directory);
const char* meGetLoctextFilename(uint32_t dbId, const uint8_t* aid);

// asset_db_demand: the demand database (the texts, by aid).
void meAssetDbDemandAdd();
uint32_t meDemandGetTimeStamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex);
int32_t meDemandLoad(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra);

// asset_db_bundle: the bundle streamer.
assetDbBundleWorkspace_s* assetDbBundleGetWorkspace();  // native only
int32_t assetDbBundleBundlesWaitingToBeLoaded();
void meDelistBundle(assetDbBundle_s* bundle);
int32_t assetDbBundleLoadTick();
int32_t meLoadBundle(assetDbBundle_s* bundle);
int32_t meLoadBundleUpdate(assets::Bundle_s* file, int32_t error, assetDbBundleLoadState_s* state);
void meLoadBundleCompleted(assetDbBundle_s* bundle);
int32_t assetDbBundleSaveData_Serialise(serialise::serialiseStream_s* stream, ds::dsList2_s* data);
int32_t assetDbBundleSaveUnit_Serialise(serialise::serialiseStream_s* stream, uint32_t* unit);
void meFreeBundle(assetDbBundle_s* bundle);
void meUnloadBundle(assetDbBundle_s* bundle);
assetDbBundle_s* meFindBundleByName(const char* name);

// asset_db_package_manager: packages of bundles.
assetDbPackageManagerWorkspace_s* assetDbPackageManagerGetWorkspace();  // native only
// The package list's first and one past its last block (the package infos' base and top, read inline by the guest at
// 0x82C347F0 and 0x82C347F4): equal while no package is known. Native only.
const void* assetDbPackageManagerGetPackageListBegin();
const void* assetDbPackageManagerGetPackageListEnd();
uint32_t assetDbPackageManagerLoadUnitSize();                           // native only: the bytes of a load unit
void assetDbPackageManagerTick();
int32_t assetDbPackageManagerLoadPackageByIdButThisIsSlow(assetDbPackageManagerLoadUnit_s* unit, int32_t packageId, uint32_t flags);
void assetDbPackageManagerInitLoadUnit(assetDbPackageManagerLoadUnit_s* unit);
int32_t assetDbPackageManagerIsUnitLoaded(assetDbPackageManagerLoadUnit_s* unit);
int32_t assetDbBundlePackageSaveUnit_Serialise(serialise::serialiseStream_s* stream, uint32_t* unit);
void meOpenFileComplete(assetDbPackageManagerLoadUnit_s* unit, const assets::PackageHeader_s* file, int32_t error);
void meFinishedLoadingCommon(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit, assetDbPackageManagerPackageInfo_s* info);
int32_t meIsBundleIdLoaded(assetDbPackageManagerWorkspace_s* workspace, int32_t bundleId);
void meCompletedLoadSectionFile(assetLoadUnit_s* sectionUnit, int32_t error);
int32_t meSortRootEntityList(const void* a, const void* b);
int32_t meFindRootEntityInfo(void* a, void* b);
int32_t meFindPackageInfo(void* a, void* b);
int32_t meFindBundleWithAid(const assetDbPackageManagerBundleData_s* bundle, const uint8_t* aid);
int32_t meLoadAssetFromPackage(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra);
uint32_t assetDbPackageManagerLoadBundlesX(const uint8_t* aid, assetDbPackageManagerLoadUnit_s* unit, uint32_t forceSync, int32_t netSync);
void assetDbPackageManagerFreeBundlesUsingLoadUnit(assetDbPackageManagerLoadUnit_s* unit);
void assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(assetDbPackageManagerLoadUnit_s* unit);
void assetDbPackageManagerCancelLoad(assetDbPackageManagerLoadUnit_s* unit);
void assetDbPackageManagerGetMemoryToLoad(const uint8_t* aid, uint32_t* virtualSize, uint32_t* physicalSize);
void assetDbPackageManagerGetMemoryToFree(const uint8_t* aid, uint32_t* virtualSize, uint32_t* physicalSize);
void meAddBundleMemoryToFree(const int32_t* bundleId, uint32_t* sizes);
void meClosePackage(assetDbPackageManagerWorkspace_s* workspace, const uint8_t* aid, int32_t keepOpen);
void meRemoveOldBundles(assetDbPackageManagerWorkspace_s* workspace);
uint32_t meStartLoadingPackage(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit, int32_t packageId, int32_t forceSync, const uint8_t* aid);
void meFinishedHeaderRead(const assets::PackageHeader_s* file, int32_t error, assetDbPackageManagerLoadUnit_s* unit);
void meLoadNextSectionFile(assetDbPackageManagerWorkspace_s* workspace, assetDbPackageManagerLoadUnit_s* unit);
uint32_t meReadLUTFile(assetDbPackageManagerWorkspace_s* workspace);
int32_t meAddNewBundleDataUnit(assetDbPackageManagerWorkspace_s* workspace, assets::Bundle_s* section, int32_t bundleId, uint32_t isCommon, uint32_t timestamp, assetDbPackageManagerLoadUnit_s* unit);
void meCacheHashedAssetId(assetDbPackageManagerBundleData_s* bundle);
uint32_t meGetPackageTimestamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex);

// asset_db_package_manager_netsync: the package manager in a network game, and its setup.
assetDbPackageManagerNetSyncWorkspace_s* assetDbPackageManagerGetNetSyncWorkspace();  // native only
void assetDbPackageManagerNetSyncInit();
void assetDbPackageManagerNetSyncRequestPreloadList();
void assetDbPackageManagerNetSyncSendInitialPackageList(uint32_t sessionKey, uint32_t member);
void meHandleInitialPackageList(void* msg, uint32_t msgOffset);
void assetDbPackageManagerNetSyncSendLoad(assetDbPackageManagerLoadUnit_s* unit, uint32_t packageId);
void meHandleLoad(void* msg, uint32_t msgOffset);
void assetDbPackageManagerNetSyncSendLoadComplete(uint32_t sessionKey, uint32_t member, uint32_t packageId, uint32_t remoteUnit);
void meHandleLoadComplete(void* msg, uint32_t msgOffset);
void assetDbPackageManagerNetSyncSendFree(uint32_t packageId);
void meHandleFree(void* msg, uint32_t msgOffset);
int32_t meLiveMsgHandler(uint32_t user, void* msg, uint32_t msgOffset);
int32_t assetDbPackageManagerInit(const char* packageRoot);

// asset_man: the asset manager.
assetManWorkspace_s* assetManGetWorkspace();  // native only
void* assetManOpen_821D1CD0(const uint8_t* aid);
void* assetManOpen(const char* aidString);
void* assetManAsset_Serialise(serialise::serialiseStream_s* stream, void* asset, const uint8_t* aid);
void assetManOpenAsync(const uint8_t* aid, void* callbackContext, assetManOpenCallback callback);
void assetManCloseUnitX(assetManUnit_s* unit);
int32_t assetManPurge();
uint32_t assetManGetSize(const void* data);
int32_t assetManGetAidFromAsset(const void* data, uint8_t* aid);
void meLoadAsset(const uint8_t* aid, Ptr<assetManUnit_s>* unitOut, void* callbackContext, assetManOpenCallback callback);
assetManUnit_s* meFindUnitByHash(const uint8_t* aid);
void meReleaseAsset(assetManUnit_s* unit, void* data);
void assetManTick();
void meClearUnit(assetManUnit_s* unit, const void* data);
assetManUnit_s* meFindUnitByData(const void* data);
void assetManCompletedAsyncLoad(void* section, assetLoadUnit_s* loadUnit, int32_t error);
int32_t meDiscardUnit(assetManUnit_s* unit);
uint16_t* assetManUnitGetFlags(assetManUnit_s* unit);  // native only: the unit's count word (bit 0 suppresses a warning)

// The data an open asset holds closed once (meFindUnitByData then assetManCloseUnitX, as callers inline it).
inline void assetManCloseData(const void* data) {
  assetManCloseUnitX(meFindUnitByData(data));
}

// asset_man (rest batch): a prop's lights texture.
void assetManClose(entity::entityAvatarPinataProp_s* owner);
void entityAvatarPinataProp_meReplaceLightsTexture(entity::entityAvatarPinataProp_s* prop);

// asset_section: the background loads and their tick.
uint32_t assetSectionGetVirtualTotal();   // native only: the bytes the asset system's allocations hold
uint32_t assetSectionGetPhysicalTotal();  // native only
void* meSectionVirtualAlloc(void* context, uint32_t size);
void meSectionVirtualFree(void* context, void* p);
void* meSectionVirtualAllocNoContext(uint32_t size);
void meSectionVirtualFreeNoContext(void* p);
void assetSectionInit();
void assetSectionTick();
assets::Asset_s* assetSectionLoadFromDisk(const uint8_t* aid, Ptr<void>* data, uint32_t* size, uint32_t* physicalSize, int32_t* error, int32_t ownFile);
int32_t assetSectionASyncLoadFromDisk(const uint8_t* aid, Ptr<assets::Asset_s>* section, assetLoadFinishedFunc callback, assetLoadUnit_s* unit, uint32_t flags);
void assetSectionASyncLoadRequest(assets::Request_s* request, uint32_t isBundle, assetLoadFinishedFunc callback, assetLoadUnit_s* unit);  // native only
int32_t assetSectionASyncLoadBundle(int32_t bundleId, assetLoadFinishedFunc callback, assetLoadUnit_s* unit);  // native only
void mePostLoadCallback(void* section, assetLoadUnit_s* unit, int32_t error);
void meFinishedAsyncBundleLoad(void* section, assetLoadUnit_s* unit, int32_t error);

// asset_section_packed: whether the installed content holds an asset.
int32_t debugPackInitialized();
int32_t meIsInPackedList(const uint8_t* aid);
void assetPackedPrintf(const char* format, ...);

}  // namespace detip::native::asset
