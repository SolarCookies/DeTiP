#pragma once

// section, native: the functions of the section library that have native versions, by the source file they mirror.
// Each is marked with its guest symbol where it is defined.
//
// The guest keeps the sync IO, the registered allocators, the admin allocator and the diff reference callback in one
// run of globals (0x82BFA690 to 0x82BFA787). Natively they are one object in the native arena, made cleared on first
// use as the guest's start cleared.

#include <cstdint>

#include "lib/section/section_types.h"

namespace detip::native::section {

// The library's globals (the guest's 0x82BFA690), and each of them.
sectionWorkspace_s* sectionGetWorkspace();
sectionLoadInstance* sectionGetSyncIO();
callbackTableEntry* sectionGetCallbackTable();
callbackTableEntry* sectionGetAdminCallbacks();
Fn<sectionDiffReferenceFunc_t>& sectionDiffReferenceCallback();

// A load stage handed to an asynchronous IO callback as the stage it resumes: Callback with its file given back the
// type it takes.
template <typename File, uint32_t (*Callback)(sectionLoadInstance*, File*, int32_t)>
uint32_t sectionResumeLoad(sectionLoadInstance* loadInstance, void* file, int32_t error) {
  return Callback(loadInstance, static_cast<File*>(file), error);
}

// Whether two strings differ, as the library's inlined compare walks them (stage 1 lib/lib_support.h StringsDiffer):
// byte by byte as unsigned, stopping at the first difference or at the end of a.
inline bool sectionStringsDiffer(const char* a, const char* b) {
  const uint8_t* left = reinterpret_cast<const uint8_t*>(a);
  const uint8_t* right = reinterpret_cast<const uint8_t*>(b);
  for (;;) {
    const uint8_t c = *left;
    const int32_t difference = static_cast<int32_t>(c) - static_cast<int32_t>(*right);
    if (c == 0 || difference != 0) {
      return difference != 0;
    }
    ++left;
    ++right;
  }
}

// managers.cpp
uint8_t GetSectionTypeFromName(const assetFile* objectFile, const char* name);
uint8_t* FindOffset(const assetFile* objectFile, uint32_t sectionIndex);
uint32_t sectionFileIsLoaded(const assetFile* objectFile);

// directory.cpp
int32_t sectionGetNumAssets(const assetFile* objectFile);
void GetDataSectionFromAssetIndex(const assetFile* objectFile, uint32_t index, _section** section);
void sectionRetrieveAssetByIndex(const assetFile* objectFile, uint32_t index, uint8_t** asset);
void sectionRetrieveAssetInformationByIndex(const assetFile* objectFile, uint32_t index, assetInformation* information);
void sectionResetAssetIterator(assetFile* objectFile);
uint32_t sectionGetAllocationBlockSize(const assetFile* objectFile, const char* name);

// section.cpp
void DoByteswappingFromTable(const assetFile* file, const _byteswapGroup* groups, uint32_t numGroups, const uint32_t* byteswaps, const _relocationGroup* relocationGroups, uint32_t numRelocationGroups, const uint32_t* relocations);
void DoRelocationFromTable(const assetFile* file, const _relocationGroup* groups, uint32_t numGroups, const uint32_t* relocations);
uint32_t CheckVersion(const assetFile* objectFile);
void ProcessObjectFile(assetFile* objectFile);
void ProcessTables(assetFile* file, uint32_t process);

// memory.cpp
void GetCallbackEntryByName(const char* name, callbackTableEntry** callbackEntry);
void sectionRegisterAllocators(const char* name, sectionAllocFunc_t allocFunc, sectionFreeFunc_t freeFunc, sectionReallocFunc_t reallocFunc);
void* AdminCalloc(void* userReference, uint32_t size);
void AdminFree(void* userReference, void* pointer);
uint32_t HeaderInit(const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t loadFlags, uint32_t sectorSize);
uint32_t AllocateSectionBlocks(assetFile* file);
void ReassembleTables(const assetFile* file);
void ReassembleSectionBlocks(const assetFile* file);
void ResizeTables(assetFile* file);
void ResizeSectionBlocks(assetFile* file);
uint32_t NeedToByteswap(const assetFile* file);
void ByteswapHeader(const assetFile* file);
void sectionRelease(assetFile* file);
uint32_t AllocateTables(assetFile* file);

// diffload.cpp
uint32_t DiffFileInit(SectionLoadHeader* loadHeader, uint32_t extraSize, const assetFile* asset, Ptr<DiffFile>* newDiff);
void DiffRelease(assetFile* objectFile);
void DiffGetAllocSize(const DiffFile* diff, uint32_t index, uint32_t* size);
void DiffGetMargin(const DiffFile* diff, uint32_t index, uint32_t* margin);
void ProcessDiffFile(DiffFile* diff);
uint32_t ProcessTablesDiffs(assetFile* file);
uint32_t PostDiffFileReadCallback(sectionLoadInstance* loadInstance, DiffFile* diff, int32_t readError);
uint32_t PostDiffFileDecompressCallback(sectionLoadInstance* loadInstance, DiffFile* diff, int32_t decompressError);
uint32_t ProcessSectionDiffs(assetFile* file);
uint32_t ApplyDiffFile(assetFile* file);
uint32_t PostDiffFileHeaderLoad(sectionLoadInstance* loadInstance, assetFile* file);

// async.cpp
void sectionAsyncIORegisterCallbacks(sectionLoadInstance* loadInstance, sectionOpenFunc_t openCallback, sectionReadFunc_t readCallback, sectionDecompressFunc_t decompressCallback, sectionCloseFunc_t closeCallback, sectionReadDecompressFunc_t readDecompressCallback);
void sectionSyncIORegisterCallbacks(sectionOpenFunc_t openCallback, sectionReadFunc_t readCallback, sectionDecompressFunc_t decompressCallback, sectionCloseFunc_t closeCallback, sectionReadDecompressFunc_t readDecompressCallback);
uint32_t ErrorHandler(sectionLoadInstance* loadInstance, assetFile* loadHeader, sectionLoadCallback_t callback);
uint32_t UnifiedLoad(sectionLoadInstance* loadInstance, const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t loadFlags, uint32_t sectorSize, uint8_t diffLoad);
uint32_t sectionSyncIOLoad(const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t sectorSize);
uint32_t sectionAsyncIOLoad(sectionLoadInstance* loadInstance, const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t sectorSize);
uint32_t PostFileOpenCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t openError);
uint32_t PostHeaderLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError);
uint32_t PostAssetFileHeaderLoad(sectionLoadInstance* loadInstance, assetFile* file);
uint32_t PostTablesLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError);
uint32_t PostTablesDecompressCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t decompressError);
uint32_t PostSectionLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError);
uint32_t PostSectionDecompressCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t decompressError);

}  // namespace detip::native::section
