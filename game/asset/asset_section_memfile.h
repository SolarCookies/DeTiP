#pragma once

// asset_section_memfile, native: the section library's memory file callbacks the asset system registered on the guest
// (stage 1 game/asset/asset_section.cpp), the packed file's unit set up (assetPackedDebug) and a bundle's physical block
// load (meSetupPhysicalMemBlockLoad), over native structures.
//
// The native asset system loads installed files through the assets layer and does not go through these (see
// asset_section.cpp); they are kept, faithful to the guest's, for a section library load of a CAFF (lib/section, 32 bit
// pointer mode only) and for checking against stage 1.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::fs {

struct FSObject_s;

}  // namespace detip::native::fs

namespace detip::native::asset {

struct assetDbBundle_s;
struct assetDbBundleLoadState_s;

// What a memory file operation reports to: (the section library's async context, reference, error).
using assetSectionMemFileCallback = int32_t (*)(void* context, void* reference, uint32_t error);
using assetSectionCompletedCallback = void (*)(void* unit, int32_t error);

// assetSectionFileLoadUnit_s: a section load through the memory file callbacks (0x160 bytes on the guest).
struct assetSectionFileLoadUnit_s {
  Ptr<fs::FSObject_s> file;                   // +0x000
  char filename[260];                         // +0x004
  Ptr<const uint8_t> memoryPointer;           // +0x108 the packed file in memory, read instead of the file
  uint32_t suppressMemoryCheck;               // +0x10C
  Fn<assetSectionMemFileCallback> callback;   // +0x110 what the current memory file operation reports to
  Ptr<void> callbackReference;                // +0x114
  int32_t runCallback;                        // +0x118 set when a decompress finished, for assetSectionTick
  int32_t error;                              // +0x11C
  int32_t decompressCount;                    // +0x120 decompresses still running
  Ptr<void> userContext;                      // +0x124 assetDbAsyncContext_s
  Ptr<void> physAlloc;                        // +0x128
  uint32_t physSize;                          // +0x12C
  uint32_t offset;                            // +0x130 where the section starts in the file
  ds::dsList2_s asyncReadList;                // +0x134 assetSectionAsyncReadData_s, the first one reading
  int32_t doNotCloseFile;                     // +0x148 the file is the shared packed file
  Ptr<void> buffer;                           // +0x14C
  Ptr<void> destination;                      // +0x150
  uint32_t bufferSize;                        // +0x154
  uint32_t dbId;                              // +0x158 the database loading it
  Fn<assetSectionCompletedCallback> completedCallback;  // +0x15C
};

// assetSectionAsyncReadData_s: one queued read of a memory file (24 bytes on the guest).
struct assetSectionAsyncReadData_s {
  uint32_t offset;                           // +0x00
  uint32_t length;                           // +0x04
  Ptr<void> destination;                     // +0x08
  Fn<assetSectionMemFileCallback> callback;  // +0x0C
  Ptr<void> callbackReference;               // +0x10
  Ptr<assetSectionFileLoadUnit_s> unit;      // +0x14
};

// One entry of an asset's memtable: a physical block and its size (8 bytes on the guest; entry 0 is the header).
struct assetMemTableEntry_s {
  Ptr<void> buffer;
  uint32_t size;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(assetSectionFileLoadUnit_s) == 0x160 && sizeof(assetSectionAsyncReadData_s) == 0x18 && sizeof(assetMemTableEntry_s) == 8);
#endif

// The section library's async IO context (0x82C34980), handed to every memory file callback.
void* assetSectionGetAsyncContext();

// asset_section.cpp
void* meSectionPhysicalAlloc(assetSectionFileLoadUnit_s* unit, uint32_t size);
void meSectionPhysicalFree(assetSectionFileLoadUnit_s* unit, void* p);
int32_t meSectionReadMemFile(assetSectionFileLoadUnit_s* unit, uint32_t offset, uint32_t size, void* dest);
int32_t meSectionDecompress(assetSectionFileLoadUnit_s* unit, const void* source, uint32_t sourceSize, void* dest, uint32_t destSize);
int32_t meSectionCloseMemFile(const assetSectionFileLoadUnit_s* unit);
void meSectionAsyncOpenMemFile(assetSectionFileLoadUnit_s* unit, void* unused, assetSectionMemFileCallback callback, void* reference);
void meOpenFileComplete(void* unit, fs::FSObject_s* file, int32_t error);
void meSectionAsyncReadMemFile(assetSectionFileLoadUnit_s* unit, uint32_t offset, uint32_t length, void* destination, assetSectionMemFileCallback callback, void* reference);
void meStartAsyncRead(const assetSectionAsyncReadData_s* read);
void meSectionAsyncDecompress(assetSectionFileLoadUnit_s* unit, const void* source, uint32_t sourceSize, void* dest, uint32_t destSize, assetSectionMemFileCallback callback, void* reference);
void meDecompressFinished(void* unit, uint32_t error);
void meFinishedLoadSection(fs::FSObject_s* file, int32_t error, void* unit);
void meSectionAsyncCloseMemFile(assetSectionFileLoadUnit_s* unit);

// asset_section_packed.cpp
int32_t assetPackedDebug(assetSectionFileLoadUnit_s* unit, const uint64_t* aid, int32_t openOwnFile);

// asset_db/asset_db_bundle.cpp
void meSetupPhysicalMemBlockLoad(assetDbBundleLoadState_s* state, const assetDbBundle_s* bundle, uint32_t unused, uint32_t* compressed, Ptr<void>* buffer, uint32_t* size);

}  // namespace detip::native::asset
