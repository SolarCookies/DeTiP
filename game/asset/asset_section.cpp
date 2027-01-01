// asset_section, native: the asset system's side of loading: its counted allocators, the synchronous load of one asset,
// the background loads and the tick that runs their callbacks on the main thread.
//
// On the guest this file was the section library's client: the allocators of a CAFF's .data and .gpu blocks, and the
// memory file callbacks the library read, decompressed and closed a section's file through, on its async thread. The
// installed content needs none of that mechanism: the assets layer reads an installed file and builds its native data
// (asset_pending.h), synchronously or in the background. What the game observes stays: a synchronous load gives the
// data, its sizes and a handle to close it with, or an error; a background load reports back from assetSectionTick,
// which fsTick runs, so its callback comes at the same point of the frame as before.
//
// The CAFF mechanics they served are kept at the end of this file, over native structures (asset_section_memfile.h),
// for a section library load: the .gpu block allocator and its free and the memory file callbacks. The read only
// protection of a loaded .gpu block (XQueryMemoryProtect, XPhysicalProtect) has no host meaning.

#include <cstring>
#include <mutex>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_section_memfile.h"
#include "game/fs/fs.h"
#include "game/xenontv/xenontv.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::asset {

namespace {

// What a load reports when the assets layer could not start or finish it without saying why (ERROR_FILE_NOT_FOUND).
constexpr int32_t kErrorFileNotFound = 2;

// The tick's lists and the totals, the guest's statics around 0x82C34980: the loads running in the background (the
// guest's pending callbacks, units whose decompress finished) and the finished loads whose completion is due, each a
// dsList2_s of unit pointers with a lock; the bytes the asset system's allocations hold.
struct assetSectionWorkspace_s {
  ds::dsList2_s pendingCallbacks;  // Ptr<assetLoadUnit_s>
  std::recursive_mutex pendingCallbacksLock;
  ds::dsList2_s finishedLoads;  // Ptr<assetLoadUnit_s>
  std::recursive_mutex finishedLoadsLock;
  uint32_t virtualTotal;
  uint32_t physicalTotal;
};

assetSectionWorkspace_s* Workspace() {
  static assetSectionWorkspace_s* const workspace = New<assetSectionWorkspace_s>();
  return workspace;
}

// The error of the running thread's last synchronous load (the guest's table at 0x82C34B80, 8 bytes a thread).
int32_t& SyncError() {
  thread_local int32_t error = 0;
  return error;
}

// The unit at a block of one of the tick's lists.
assetLoadUnit_s* UnitAt(const ds::dsList2_s& list, uint32_t index) {
  return *reinterpret_cast<Ptr<assetLoadUnit_s>*>(static_cast<uint8_t*>(list.base) + static_cast<size_t>(list.blockSize) * index);
}

uint32_t BlockCount(const ds::dsList2_s& list) {
  return static_cast<uint32_t>((static_cast<uint8_t*>(list.top) - static_cast<uint8_t*>(list.base)) / list.blockSize);
}

// A unit's background open taken off the assets layer once it finished: what it opened (null on failure) and the
// error. A unit whose open could not start finishes with ERROR_FILE_NOT_FOUND.
void FinishRequest(assetLoadUnit_s* unit) {
  int32_t error = 0;
  void* section = nullptr;
  if (unit->request == nullptr) {
    error = kErrorFileNotFound;
  } else if (unit->isBundle != 0) {
    section = assets::RequestFinishBundle(unit->request, &error);
  } else {
    section = assets::RequestFinishAsset(unit->request, &error);
  }
  if (section == nullptr && error == 0) {
    error = kErrorFileNotFound;
  }
  unit->request = nullptr;
  unit->section = section;
  unit->error = error;
}

// A unit put on the list of loads running in the background.
void AddPending(assetLoadUnit_s* unit) {
  assetSectionWorkspace_s* workspace = Workspace();
  std::lock_guard lock(workspace->pendingCallbacksLock);
  *static_cast<Ptr<assetLoadUnit_s>*>(ds::dsList2Insert(&workspace->pendingCallbacks)) = unit;
}

}  // namespace

uint32_t assetSectionGetVirtualTotal() {
  return Workspace()->virtualTotal;
}

uint32_t assetSectionGetPhysicalTotal() {
  return Workspace()->physicalTotal;
}

// meSectionVirtualAlloc(context, size): size bytes from glMemAlloc, counted.
void* meSectionVirtualAlloc(void* context, uint32_t size) {
  Workspace()->virtualTotal = Workspace()->virtualTotal + size;
  return gl::glMemAlloc(size);
}
DETIP_NATIVE(sub_821D2958, meSectionVirtualAlloc);

// meSectionVirtualFree(context, p): p freed and uncounted.
void meSectionVirtualFree(void* context, void* p) {
  const uint32_t size = gl::glMemGetAllocSize(p);
  Workspace()->virtualTotal = Workspace()->virtualTotal - size;
  gl::glMemFree(p);
}
DETIP_NATIVE(sub_821D2978, meSectionVirtualFree);

// meSectionVirtualAllocNoContext(size): as meSectionVirtualAlloc.
void* meSectionVirtualAllocNoContext(uint32_t size) {
  Workspace()->virtualTotal = Workspace()->virtualTotal + size;
  return gl::glMemAlloc(size);
}
DETIP_NATIVE(rex_meSectionVirtualAlloc_821D29C8, meSectionVirtualAllocNoContext);

// meSectionVirtualFreeNoContext(p): as meSectionVirtualFree.
void meSectionVirtualFreeNoContext(void* p) {
  const uint32_t size = gl::glMemGetAllocSize(p);
  Workspace()->virtualTotal = Workspace()->virtualTotal - size;
  gl::glMemFree(p);
}
DETIP_NATIVE(sub_821D29E0, meSectionVirtualFreeNoContext);

// assetSectionInit(): the lists of the tick. The guest also registered its allocators and memory file callbacks with
// the section library and set the library's hooks; the installed content has no sections.
void assetSectionInit() {
  assetSectionWorkspace_s* workspace = Workspace();
  ds::dsList2ConstructX(&workspace->pendingCallbacks, static_cast<int32_t>(sizeof(Ptr<assetLoadUnit_s>)), 1, 0);
  ds::dsList2ConstructX(&workspace->finishedLoads, static_cast<int32_t>(sizeof(Ptr<assetLoadUnit_s>)), 1, 0);
}
DETIP_NATIVE(sub_821D2C50, assetSectionInit);

// assetSectionTick(): the loads whose background open finished report what they opened (their finished callback),
// then the completion of every finished load runs, each unit removed from its list. Retail steps through both lists
// four blocks at a time (its block size shifted by 2 where a count of one was meant), so a tick looks at every fourth
// unit only, and stepping back one block after a removal; kept as retail does it.
void assetSectionTick() {
  assetSectionWorkspace_s* workspace = Workspace();
  std::lock_guard lock(workspace->pendingCallbacksLock);
  ds::dsList2_s& pending = workspace->pendingCallbacks;
  for (int32_t index = 0; index < static_cast<int32_t>(BlockCount(pending)); index += 4) {
    assetLoadUnit_s* unit = UnitAt(pending, static_cast<uint32_t>(index));
    if (unit->request != nullptr && assets::RequestIsDone(unit->request) == 0) {
      continue;
    }
    FinishRequest(unit);
    unit->finishedCallback(unit->section, unit, unit->error);
    ds::dsList2RemoveBlockQuick(&pending, static_cast<uint8_t*>(pending.base) + static_cast<size_t>(pending.blockSize) * static_cast<uint32_t>(index));
    index -= 1;
  }
  ds::dsList2_s& finished = workspace->finishedLoads;
  for (int32_t index = 0; index < static_cast<int32_t>(BlockCount(finished)); index += 4) {
    assetLoadUnit_s* unit = UnitAt(finished, static_cast<uint32_t>(index));
    unit->completedCallback(unit, unit->error);
    ds::dsList2RemoveBlockQuick(&finished, static_cast<uint8_t*>(finished.base) + static_cast<size_t>(finished.blockSize) * static_cast<uint32_t>(index));
    index -= 1;
  }
}
DETIP_NATIVE(sub_821D2D78, assetSectionTick);

// assetSectionLoadFromDisk(aid, data, size, physicalSize, error, ownFile): a synchronous load of the asset, opened by
// the assets layer. Returns its handle, or null with *error set. The guest took a file name and read the packed file
// unless ownFile; natively there is one installed file per asset and ownFile chooses nothing.
assets::Asset_s* assetSectionLoadFromDisk(const uint8_t* aid, Ptr<void>* data, uint32_t* size, uint32_t* physicalSize, int32_t* error, int32_t ownFile) {
  SyncError() = 0;
  int32_t openError = 0;
  assets::Asset_s* asset = assets::Open(LoadAid(aid), &openError);
  if (asset == nullptr && openError == 0) {
    openError = kErrorFileNotFound;
  }
  mePostLoadCallback(asset, nullptr, openError);
  const int32_t loadError = SyncError();
  *error = loadError;
  if (loadError != 0) {
    return nullptr;
  }
  *data = assets::AssetGetData(asset);
  *size = assets::AssetGetDataSize(asset);
  *physicalSize = assets::AssetGetGpuSize(asset);
  return asset;
}
DETIP_NATIVE(sub_821D2E68, assetSectionLoadFromDisk);

// assetSectionASyncLoadFromDisk(aid, section, callback, unit, flags): starts a background load of the asset into unit.
// The callback is ignored, as on the guest: completion always goes to meFinishedAsyncRead. section is where the
// handle goes; assetManCompletedAsyncLoad stores it there once the load is in, as the section library did.
int32_t assetSectionASyncLoadFromDisk(const uint8_t* aid, Ptr<assets::Asset_s>* section, assetLoadFinishedFunc callback, assetLoadUnit_s* unit, uint32_t flags) {
  assetSectionASyncLoadRequest(assets::OpenBegin(LoadAid(aid)), 0, meFinishedAsyncRead, unit);
  return 0;
}
DETIP_NATIVE(sub_821D2FA8, assetSectionASyncLoadFromDisk);

// A background open the assets layer runs, put on unit, which reports to callback from the tick once it finished.
void assetSectionASyncLoadRequest(assets::Request_s* request, uint32_t isBundle, assetLoadFinishedFunc callback, assetLoadUnit_s* unit) {
  unit->request = request;
  unit->isBundle = isBundle;
  unit->section = nullptr;
  unit->error = 0;
  unit->finishedCallback = callback;
  AddPending(unit);
}

// Starts a background open of a bundle into unit, which reports to callback (the guest's sectionAsyncIOLoad of a
// bundle at its offset in the package file).
int32_t assetSectionASyncLoadBundle(int32_t bundleId, assetLoadFinishedFunc callback, assetLoadUnit_s* unit) {
  assetSectionASyncLoadRequest(assets::BundleOpenBegin(bundleId), 1, callback, unit);
  return 0;
}

// mePostLoadCallback(section, unit, error): the error of the synchronous load, kept for the loading thread.
void mePostLoadCallback(void* section, assetLoadUnit_s* unit, int32_t error) {
  SyncError() = error;
}
DETIP_NATIVE(sub_821D3088, mePostLoadCallback);

// meFinishedAsyncBundleLoad(section, unit, error): the unit's completion is due on the next tick.
void meFinishedAsyncBundleLoad(void* section, assetLoadUnit_s* unit, int32_t error) {
  assetSectionWorkspace_s* workspace = Workspace();
  std::lock_guard lock(workspace->finishedLoadsLock);
  *static_cast<Ptr<assetLoadUnit_s>*>(ds::dsList2Insert(&workspace->finishedLoads)) = unit;
  unit->error = error;
}
DETIP_NATIVE(sub_821D3438, meFinishedAsyncBundleLoad);

namespace {

// The units whose memory file decompress finished, waiting for their callback (the guest's 0x82C349C8 list with its
// lock). The native tick works through its own load units; these are only the memory file callbacks' own.
struct memFileWorkspace_s {
  ds::dsList2_s pendingCallbacks;  // Ptr<assetSectionFileLoadUnit_s>
  std::recursive_mutex pendingCallbacksLock;
  uint32_t physicalTotal;
};

memFileWorkspace_s* MemFileWorkspace() {
  static memFileWorkspace_s* const workspace = [] {
    memFileWorkspace_s* created = New<memFileWorkspace_s>();
    ds::dsList2ConstructX(&created->pendingCallbacks, sizeof(Ptr<assetSectionFileLoadUnit_s>), 1, 0);
    return created;
  }();
  return workspace;
}

constexpr uint32_t kPhysicalAlignment = 32;
constexpr uint32_t kGenericRead = 0x80000000u;
constexpr uint32_t kOpenExisting = 3;

}  // namespace

void* assetSectionGetAsyncContext() {
  static uint8_t* const context = static_cast<uint8_t*>(AllocateCleared(24));
  return context;
}

// meSectionPhysicalAlloc(unit, size): size bytes of physical memory, 32 byte aligned and counted, kept in the unit.
void* meSectionPhysicalAlloc(assetSectionFileLoadUnit_s* unit, uint32_t size) {
  memFileWorkspace_s* workspace = MemFileWorkspace();
  workspace->physicalTotal += size;
  void* const p = gl::glMemPhysicalAllocNoWriteCombine(size, kPhysicalAlignment);
  unit->physSize = size;
  unit->physAlloc = p;
  return p;
}
DETIP_NATIVE(sub_821D2A28, meSectionPhysicalAlloc);

// meSectionPhysicalFree(unit, p): p back to the physical allocator, uncounted.
void meSectionPhysicalFree([[maybe_unused]] assetSectionFileLoadUnit_s* unit, void* p) {
  const uint32_t size = static_cast<uint32_t>(AllocationSize(p));
  memFileWorkspace_s* workspace = MemFileWorkspace();
  workspace->physicalTotal -= size;
  gl::glMemPhysicalFree(p);
}
DETIP_NATIVE(sub_821D2A80, meSectionPhysicalFree);

// meSectionReadMemFile(unit, offset, size, dest): a synchronous read of the section, from the packed file in memory when
// there is one. Returns the error, 0 on success.
int32_t meSectionReadMemFile(assetSectionFileLoadUnit_s* unit, uint32_t offset, uint32_t size, void* dest) {
  const uint8_t* const memory = unit->memoryPointer;
  if (memory != nullptr) {
    const uint8_t* const source = memory + offset;
    if (size != 0 && dest != source) {
      std::memcpy(dest, source, size);
    }
    return 0;
  }
  int32_t error = fs::fsSetFileOffset(unit->file, static_cast<int32_t>(unit->offset + offset));
  if (error != 0) {
    return error;
  }
  error = fs::fsReadFile(unit->file, dest, size, nullptr, nullptr);
  if (error != 0) {
    return error;
  }
  return fs::fsSyncIO(unit->file, 1);
}
DETIP_NATIVE(sub_821D2AD0, meSectionReadMemFile);

// meSectionDecompress(unit, source, sourceSize, dest, destSize): zlib; 0 when it produced exactly destSize bytes.
int32_t meSectionDecompress([[maybe_unused]] assetSectionFileLoadUnit_s* unit, const void* source, uint32_t sourceSize, void* dest, uint32_t destSize) {
  uint32_t produced = destSize;
  xenontv::ZlibUncompressMemory(source, sourceSize, dest, &produced);
  return produced == destSize ? 0 : 1;
}
DETIP_NATIVE(sub_821D2B90, meSectionDecompress);

// meSectionCloseMemFile(unit): waits for the unit's own file (not the shared packed one) to finish its IO. The guest
// returns what fsSyncIO left (0 without a file of its own).
int32_t meSectionCloseMemFile(const assetSectionFileLoadUnit_s* unit) {
  fs::FSObject_s* const file = unit->file;
  if (file == nullptr || unit->doNotCloseFile != 0) {
    return 0;
  }
  return fs::fsSyncIO(file, 1);
}
DETIP_NATIVE(sub_821D2BE8, meSectionCloseMemFile);

// meSectionAsyncOpenMemFile(unit, unused, callback, reference): an open file (the packed one) reports at once; else the
// async thread opens the unit's file and meOpenFileComplete reports.
void meSectionAsyncOpenMemFile(assetSectionFileLoadUnit_s* unit, [[maybe_unused]] void* unused, assetSectionMemFileCallback callback, void* reference) {
  ds::dsList2ConstructX(&unit->asyncReadList, sizeof(assetSectionAsyncReadData_s), 1, 0);
  if (unit->file != nullptr) {
    callback(assetSectionGetAsyncContext(), reference, 0);
    return;
  }
  unit->callback = callback;
  unit->callbackReference = reference;
  unit->doNotCloseFile = 0;
  fs::fsThreadAsyncAddFileOpenOperation(unit->filename, kGenericRead, kOpenExisting, meOpenFileComplete, unit);
  unit->filename[0] = 0;
}
DETIP_NATIVE(sub_821D30D0, meSectionAsyncOpenMemFile);

// meOpenFileComplete(unit, file, error): the opened file goes into the unit and its open callback runs. (The guest
// returns the callback's result, which the async thread drops.)
void meOpenFileComplete(void* unit, fs::FSObject_s* file, int32_t error) {
  assetSectionFileLoadUnit_s* const loading = static_cast<assetSectionFileLoadUnit_s*>(unit);
  void* const reference = loading->callbackReference;
  const assetSectionMemFileCallback callback = loading->callback;
  loading->file = file;
  callback(assetSectionGetAsyncContext(), reference, static_cast<uint32_t>(error));
}
DETIP_NATIVE(sub_821D3160, meOpenFileComplete);

// meSectionAsyncReadMemFile(unit, offset, length, destination, callback, reference): a read queued on the unit; it
// starts at once when it is the only one.
void meSectionAsyncReadMemFile(assetSectionFileLoadUnit_s* unit, uint32_t offset, uint32_t length, void* destination, assetSectionMemFileCallback callback, void* reference) {
  assetSectionAsyncReadData_s* const read = static_cast<assetSectionAsyncReadData_s*>(ds::dsList2Insert(&unit->asyncReadList));
  read->callback = callback;
  read->callbackReference = reference;
  read->destination = destination;
  read->length = length;
  read->offset = offset;
  read->unit = unit;
  if (unit->asyncReadList.listSize == 1) {
    meStartAsyncRead(read);
  }
}
DETIP_NATIVE(sub_821D3188, meSectionAsyncReadMemFile);

// meStartAsyncRead(read): the read's callback goes into its unit and the file read starts; meFinishedLoadSection
// reports.
void meStartAsyncRead(const assetSectionAsyncReadData_s* read) {
  assetSectionFileLoadUnit_s* const unit = read->unit;
  unit->callback = read->callback;
  unit->callbackReference = read->callbackReference;
  unit->destination = read->destination;
  if (fs::fsSetFileOffset(unit->file, static_cast<int32_t>(unit->offset + read->offset)) != 0) {
    return;
  }
  fs::fsReadFile(unit->file, unit->destination, read->length, meFinishedLoadSection, unit);
}
DETIP_NATIVE(sub_821D31E8, meStartAsyncRead);

// meSectionAsyncDecompress(unit, source, sourceSize, dest, destSize, callback, reference): a decompress queued for the
// async thread, which meDecompressFinished hears back from.
void meSectionAsyncDecompress(assetSectionFileLoadUnit_s* unit, const void* source, uint32_t sourceSize, void* dest, uint32_t destSize, assetSectionMemFileCallback callback, void* reference) {
  unit->callback = callback;
  unit->callbackReference = reference;
  ++unit->decompressCount;
  fs::fsThreadAsyncWorkspace_s* const async = fs::fsThreadAsyncGetWorkspace();
  {
    std::lock_guard lock(async->decompressLock);
    fs::fsThreadAsyncDecompressUnit_s* const job = static_cast<fs::fsThreadAsyncDecompressUnit_s*>(ds::dsList2Insert(&async->decompressList));
    job->callback = meDecompressFinished;
    job->reference = unit;
    job->dest = static_cast<uint8_t*>(dest);
    job->destSize = destSize;
    job->source = static_cast<const uint8_t*>(source);
    job->sourceSize = sourceSize;
  }
  platform::EventSet(async->event);
}
DETIP_NATIVE(sub_821D3270, meSectionAsyncDecompress);

// meDecompressFinished(unit, error): the unit's callback is due on the next tick.
void meDecompressFinished(void* unit, uint32_t error) {
  assetSectionFileLoadUnit_s* const loading = static_cast<assetSectionFileLoadUnit_s*>(unit);
  loading->error = static_cast<int32_t>(error);
  loading->runCallback = 1;
  memFileWorkspace_s* workspace = MemFileWorkspace();
  {
    std::lock_guard lock(workspace->pendingCallbacksLock);
    *static_cast<Ptr<assetSectionFileLoadUnit_s>*>(ds::dsList2Insert(&workspace->pendingCallbacks)) = loading;
  }
  --loading->decompressCount;
}
DETIP_NATIVE(sub_821D32F8, meDecompressFinished);

// meFinishedLoadSection(file, error, unit): the read's callback runs, the read leaves the queue and the next starts.
void meFinishedLoadSection([[maybe_unused]] fs::FSObject_s* file, int32_t error, void* unit) {
  assetSectionFileLoadUnit_s* const loading = static_cast<assetSectionFileLoadUnit_s*>(unit);
  loading->callback(assetSectionGetAsyncContext(), loading->callbackReference, static_cast<uint32_t>(error));
  uint8_t* const first = loading->asyncReadList.base;
  if (first == nullptr) {
    return;
  }
  ds::dsList2RemoveBlock(&loading->asyncReadList, first);
  if (loading->asyncReadList.listSize == 0) {
    return;
  }
  meStartAsyncRead(reinterpret_cast<const assetSectionAsyncReadData_s*>(loading->asyncReadList.base.get()));
}
DETIP_NATIVE(sub_821D3368, meFinishedLoadSection);

// meSectionAsyncCloseMemFile(unit): closes the unit's own file and frees its read queue.
void meSectionAsyncCloseMemFile(assetSectionFileLoadUnit_s* unit) {
  if (unit->doNotCloseFile == 0 && unit->file != nullptr) {
    fs::fsCloseFile(unit->file);
  }
  ds::dsList2Destruct(&unit->asyncReadList);
}
DETIP_NATIVE(sub_821D33E8, meSectionAsyncCloseMemFile);

}  // namespace detip::native::asset
