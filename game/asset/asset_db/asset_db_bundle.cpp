// asset_db_bundle, native: streaming bundles in: the bundle list, the load and freeing bundles nothing holds.
//
// On the guest a bundle was a .bnl file under the data root's bundles folder, read by a scatter read in stages (its
// 40 byte header, the asset table, the physical header, every physical block of every asset, the virtual block), and
// its assets relocated through the Types table. The install converts the bundles' texts (content/texts), so natively
// the assets layer opens the bundle the path names in the background (asset_pending.h, TextsOpenBegin) and the
// streamer takes its assets as they come. Nothing in the retail game adds a bundle to this list (the language's
// texts load as the package manager's common bundle instead), so the streamer only ever sees an empty list.
//
// Left out: meSetupPhysicalMemBlockLoad (sub_821CBC78), which pointed the next read at a new physical block of an
// asset's memtable; installed bundles have no memtables.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_section_memfile.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"

namespace detip::native::asset {

namespace {

constexpr uint32_t kPathSize = 259;
constexpr int32_t kErrorFileNotFound = 2;

// The load states. The guest walked header, virtual, physical start, physical blocks and relocate; natively the open
// runs while the state is the header's, and the bundle is relocated (taken in) once it finished.
enum : uint32_t {
  kStateHeader = 0,
  kStateRelocate = 4,
};

assetDbBundleWorkspace_s* Workspace() {
  return assetDbBundleGetWorkspace();
}

// The state of the bundle being streamed (0x82C34624) and the load unit its open reports through.
struct assetDbBundleStream_s {
  assetDbBundleLoadState_s state;
  assetLoadUnit_s unit;
};

assetDbBundleStream_s* Stream() {
  static assetDbBundleStream_s* const stream = New<assetDbBundleStream_s>();
  return stream;
}

assetDbBundle_s* BundleAt(const ds::dsList_s* bundles, uint32_t index) {
  return reinterpret_cast<assetDbBundle_s*>(static_cast<uint8_t*>(bundles->base) + static_cast<size_t>(bundles->blockSize) * index);
}

uint32_t BundleCount(const ds::dsList_s* bundles) {
  return static_cast<uint32_t>((static_cast<uint8_t*>(bundles->top) - static_cast<uint8_t*>(bundles->base)) / bundles->blockSize);
}

// The bundle's open finished: the scatter read's callback, which the guest's fsReadFileScatter called.
void StreamFinished(void* section, assetLoadUnit_s* unit, int32_t error) {
  meLoadBundleUpdate(static_cast<assets::Bundle_s*>(section), error, &Stream()->state);
}

}  // namespace

// The bundle streamer's globals at 0x82C3450C, made on first use.
assetDbBundleWorkspace_s* assetDbBundleGetWorkspace() {
  static assetDbBundleWorkspace_s* const workspace = New<assetDbBundleWorkspace_s>();
  return workspace;
}

// assetDbBundleBundlesWaitingToBeLoaded(): 1 while fewer bundles are loaded than listed.
int32_t assetDbBundleBundlesWaitingToBeLoaded() {
  const assetDbBundleWorkspace_s* workspace = Workspace();
  return workspace->numBundles > workspace->numBundlesLoaded ? 1 : 0;
}
DETIP_NATIVE(sub_821CB9B0, assetDbBundleBundlesWaitingToBeLoaded);

// meDelistBundle(bundle): the bundle leaves the bundle list, its name and path freed.
void meDelistBundle(assetDbBundle_s* bundle) {
  ds::dsList2Destruct(&bundle->list);
  assetDbBundleWorkspace_s* workspace = Workspace();
  if (bundle->isLoaded != 0) {
    --workspace->numBundlesLoaded;
  }
  --workspace->numBundles;
  gl::glMemFree(bundle->name);
  gl::glMemFree(bundle->path);
  ds::dsListRemoveBlock(workspace->bundles, bundle);
}
DETIP_NATIVE(sub_821CB9D8, meDelistBundle);

// assetDbBundleLoadTick(): frees the loaded bundles nothing holds (when unloading is allowed), unloads the bundles
// marked for it, and starts loading the first bundle not loaded yet when nothing is loading. Returns nowLoading. Retail
// loads the bundle at address 0 when the count says one waits and none does; natively nothing starts then.
int32_t assetDbBundleLoadTick() {
  assetDbBundleWorkspace_s* workspace = Workspace();
  ds::dsList_s* list = workspace->bundles;
  if (list != nullptr && workspace->canDoBundleUnload != 0) {
    for (int32_t index = static_cast<int32_t>(BundleCount(list)) - 1; index >= 0; --index) {
      assetDbBundle_s* bundle = BundleAt(list, static_cast<uint32_t>(index));
      if (bundle->isLoaded != 0 && bundle->refCount == 0 && bundle->lockCount == 0 && bundle->openCount == 0) {
        meFreeBundle(bundle);
      }
    }
    list = workspace->bundles;
  }
  if (workspace->doUnloadBundles != 0) {
    for (int32_t index = static_cast<int32_t>(BundleCount(list)) - 1; index >= 0; --index) {
      assetDbBundle_s* bundle = BundleAt(list, static_cast<uint32_t>(index));
      if (bundle->isInUse == 0) {
        meUnloadBundle(bundle);
        meDelistBundle(bundle);
      }
    }
    list = workspace->bundles;
    workspace->doUnloadBundles = 0;
  }
  if (workspace->nowLoading != 0 || !(workspace->numBundlesLoaded < workspace->numBundles)) {
    return workspace->nowLoading;
  }
  assetDbBundle_s* next = nullptr;
  for (uint32_t index = 0; index < BundleCount(list); ++index) {
    if (BundleAt(list, index)->isLoaded == 0) {
      next = BundleAt(list, index);
      break;
    }
  }
  if (next == nullptr) {
    return workspace->nowLoading;
  }
  const int32_t error = meLoadBundle(next);
  if (error != 0) {
    app::appErrorReportDirtyDisk(error);
  }
  return workspace->nowLoading;
}
DETIP_NATIVE(sub_821CBA60, assetDbBundleLoadTick);

// meLoadBundle(bundle): the bundle's path made ("<root>bundles\<name>") and its open started in the background, which
// meLoadBundleUpdate carries on. Returns the error that stopped it, else 0 (and the streamer is loading).
int32_t meLoadBundle(assetDbBundle_s* bundle) {
  bundle->assets = nullptr;
  bundle->physical = nullptr;
  bundle->virtualData = nullptr;
  libcmt::sprintf_s(bundle->path, kPathSize, "%s%s%s", platform::ContentRootText(), "bundles\\", static_cast<const char*>(bundle->name));
  assets::Request_s* request = assets::TextsOpenBegin(bundle->path);
  if (request == nullptr) {
    return kErrorFileNotFound;
  }
  bundle->file = request;
  assetDbBundleStream_s* stream = Stream();
  stream->state.name = bundle->name;
  stream->state.state = kStateHeader;
  assetSectionASyncLoadRequest(request, 1, StreamFinished, &stream->unit);
  Workspace()->nowLoading = 1;
  return 0;
}
DETIP_NATIVE(sub_821CBBA8, meLoadBundle);

// meLoadBundleUpdate(file, error, state): the bundle's open finished. Its assets become the bundle's asset table, each
// by the aid of its name and with the data the assets layer built, then the bundle is relocated and 0 returned. An
// error ends the bundle at once and is returned.
int32_t meLoadBundleUpdate(assets::Bundle_s* file, int32_t error, assetDbBundleLoadState_s* state) {
  assetDbBundle_s* bundle = meFindBundleByName(state->name);
  if (error != 0) {
    fs::fsErrorTrapEx("meLoadBundleUpdate", bundle->path, error);
    app::appErrorReportDirtyDisk(error);
    return error;
  }
  const uint32_t count = assets::BundleGetNumAssets(file);
  bundle->numAssets = count;
  bundle->physical = file;
  bundle->assets = static_cast<assetDbBundleAsset_s*>(gl::glMemAllocCleared(count * static_cast<uint32_t>(sizeof(assetDbBundleAsset_s))));
  for (uint32_t i = 0; i < count; ++i) {
    assetDbBundleAsset_s* asset = &bundle->assets[i];
    statsCommonGetStatsAidFromTag(assets::BundleGetAssetName(file, i + 1), asset->aid);
    asset->loadState = 1;
    asset->data = assets::BundleGetAssetData(file, i + 1);
    asset->memTable = nullptr;
    asset->hasPhysical = assets::BundleGetAssetGpuSize(file, i + 1) != 0 ? 1u : 0u;
  }
  state->state = kStateRelocate;
  meLoadBundleCompleted(bundle);
  bundle->file = nullptr;
  return 0;
}
DETIP_NATIVE(sub_821CBD00, meLoadBundleUpdate);

// meLoadBundleCompleted(bundle): the bundle is loaded: every asset's type relocates it (no installed type has a
// relocate callback, the data being native already). The streamer is free for the next bundle. On the guest each
// asset's data was an offset into the virtual block until this added the block's address.
void meLoadBundleCompleted(assetDbBundle_s* bundle) {
  bundle->isLoaded = 1;
  for (uint32_t i = 0; i < bundle->numAssets; ++i) {
    assetDbBundleAsset_s* asset = &bundle->assets[i];
    asset->loadState = 0;
    const assetType_s* type = Type(AidType(LoadAid(asset->aid)));
    if (type != nullptr && type->relocateFunc != nullptr) {
      type->relocateFunc(asset->data, asset->data, asset->memTable);
    }
  }
  assetDbBundleWorkspace_s* workspace = Workspace();
  workspace->nowLoading = 0;
  ++workspace->numBundlesLoaded;
}
DETIP_NATIVE(sub_821CC018, meLoadBundleCompleted);

// assetDbBundleSaveData_Serialise(stream, data): the bundle id list (a dsList2_s of 4 byte units). Returns 1.
int32_t assetDbBundleSaveData_Serialise(serialise::serialiseStream_s* stream, ds::dsList2_s* data) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(ds::dsList2_s)));
  for (uint8_t* unit = ds::dsList2SerialiseInitX(stream, data, 4, "bundleIdList"); unit != nullptr; unit = ds::dsList2SerialiseLoopX(stream, data, unit)) {
    assetDbBundleSaveUnit_Serialise(stream, reinterpret_cast<uint32_t*>(unit));
  }
  return 1;
}
DETIP_NATIVE(sub_821CC0E8, assetDbBundleSaveData_Serialise);

// assetDbBundleSaveUnit_Serialise(stream, unit): one bundle id. Returns 1.
int32_t assetDbBundleSaveUnit_Serialise(serialise::serialiseStream_s* stream, uint32_t* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(uint32_t)));
  serialise::RWInt(stream, unit, "bundleId");
  return 1;
}
DETIP_NATIVE(sub_821CC178, assetDbBundleSaveUnit_Serialise);

// meFreeBundle(bundle): a bundle not loaded yet is delisted. A loaded one nothing opens, counts or locks any more is
// marked unused and the next tick unloads it.
void meFreeBundle(assetDbBundle_s* bundle) {
  if (bundle->isLoaded == 0) {
    meDelistBundle(bundle);
    return;
  }
  if (bundle->openCount != 0 || bundle->refCount != 0 || bundle->lockCount != 0) {
    return;
  }
  bundle->isInUse = 0;
  Workspace()->doUnloadBundles = 1;
}
DETIP_NATIVE(sub_821CC210, meFreeBundle);

// meUnloadBundle(bundle): frees the bundle's virtual block, the opened bundle (which frees its assets' data; the guest
// gave every physical block of every memtable back to the physical free list under its lock, then freed the physical
// header) and its asset table.
void meUnloadBundle(assetDbBundle_s* bundle) {
  if (bundle->virtualData != nullptr) {
    gl::glMemFree(bundle->virtualData);
  }
  if (bundle->physical != nullptr) {
    assets::BundleClose(bundle->physical);
  }
  if (bundle->assets != nullptr) {
    gl::glMemFree(bundle->assets);
  }
}
DETIP_NATIVE(sub_821CC260, meUnloadBundle);

// meFindBundleByName(name): the listed bundle called name (glStringCompare), else null.
assetDbBundle_s* meFindBundleByName(const char* name) {
  const ds::dsList_s* bundles = Workspace()->bundles;
  const uint32_t count = BundleCount(bundles);
  for (uint32_t index = 0; index < count; ++index) {
    if (gl::glStringCompare(BundleAt(bundles, index)->name, name) == 0) {
      return BundleAt(bundles, index);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821CC368, meFindBundleByName);

// meSetupPhysicalMemBlockLoad(state, bundle, unused, compressed, buffer, size): the next read pointed at a new physical
// block of the loading asset's memtable: the block's size, a new physical block of it (recorded in the memtable) and
// whether the bundle is compressed. (The guest passes the allocator extra arguments retail drops.) Installed bundles
// have no memtables; the native bundle load does not come here.
void meSetupPhysicalMemBlockLoad(assetDbBundleLoadState_s* state, const assetDbBundle_s* bundle, [[maybe_unused]] uint32_t unused, uint32_t* compressed, Ptr<void>* buffer, uint32_t* size) {
  constexpr uint32_t kStatePhysicalBlocks = 3;
  const int32_t blockIndex = state->blockIndex;
  assetMemTableEntry_s* const memTable = static_cast<assetMemTableEntry_s*>(bundle->assets[state->assetIndex].memTable.get());
  state->state = kStatePhysicalBlocks;
  const uint32_t blockSize = memTable[blockIndex + 1].size;
  *size = blockSize;
  *buffer = gl::mePhysicalAlloc(blockSize);
  *compressed = (static_cast<uint32_t>(state->flags) << 1) & 2;
  memTable[state->blockIndex + 1].buffer = *buffer;
}
DETIP_NATIVE(sub_821CBC78, meSetupPhysicalMemBlockLoad);

}  // namespace detip::native::asset
