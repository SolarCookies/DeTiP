#pragma once

// section, native (stage 2): the structures of the R1Engine section library (stage 1 lib/section/section_types.h)
// on host data: asset files of typed, relocated and byteswapped sections, their tables, their memory blocks and the
// diff files patched over them, plus the IO and allocator callbacks the library is driven by.
//
// Same names, fields and order as the guest structures, little endian, every guest address a Ptr and every guest
// function pointer a Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). The structures stage 1 packs stay packed (blockInfo is 33 bytes, _section 14).
//
// Byte order: the guest library swaps a file's tables and sections into the console's order when the file says it is
// not in it. Natively "the console's order" is the host's: files are converted once at install, so the same swaps run
// under the same flags and every field is read as a plain host integer.
//
// A few words of the file data are offsets until the library turns them into addresses (a section's start, a diff
// block's name and data). They are unions of the offset and the Ptr it becomes, which share their 4 bytes in 32 bit
// mode; 64 bit mode needs those slots, and the relocated pointer slots in the section data, widened at install time.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::section {

struct assetFile;
struct sectionLoadInstance;

// The function a load reports to when it ends: the file (null when it failed), the user reference and the error bits.
using sectionLoadCallback_t = void (*)(assetFile* file, void* userReference, uint32_t error);

// The allocators registered for a section type name.
using sectionAllocFunc_t = void* (*)(void* userData, uint32_t size);
using sectionFreeFunc_t = void (*)(void* userData, void* pointer);
using sectionReallocFunc_t = void* (*)(void* userData, void* pointer, uint32_t size);

// The stage of a load an asynchronous IO callback resumes when it is done: the load instance, the file (an assetFile
// or a DiffFile) and the IO's error.
using sectionResumeFunc_t = uint32_t (*)(sectionLoadInstance* loadInstance, void* file, int32_t error);

// The IO callbacks. An asynchronous one is handed the stage to resume and the file, and its result is not read; a
// synchronous one is called without them (null) and returns its error, 0 when it worked. The guest calls the sync ones
// with fewer arguments, leaving those registers as they were.
using sectionOpenFunc_t = int32_t (*)(void* reference, const char* filename, sectionResumeFunc_t next, void* file);
using sectionReadFunc_t = int32_t (*)(void* reference, uint32_t position, uint32_t size, void* target, sectionResumeFunc_t next, void* file);
using sectionReadDecompressFunc_t = int32_t (*)(void* reference, uint32_t position, uint32_t loadSize, void* target, uint32_t size, sectionResumeFunc_t next, void* file);
using sectionDecompressFunc_t = int32_t (*)(void* reference, const void* source, uint32_t compressedSize, void* target, uint32_t size, sectionResumeFunc_t next, void* file);
using sectionCloseFunc_t = int32_t (*)(void* reference);

// The function asked for a new load's diff user reference (the guest's 0x82BFA784): it stores it in *diffUserReference.
using sectionDiffReferenceFunc_t = void (*)(void* userReference, void** diffUserReference);

#pragma pack(push, 1)

// SectionLoadHeader: what every load request starts with: the file, its sector size and the progress of the load
// (HeaderInit, 82931CA0, writes every field).
struct SectionLoadHeader {
  Ptr<char> filename;
  uint32_t sectorSize;
  uint32_t filePointer;
  uint32_t error;                         // error bits
  uint32_t loadFlags;                     // kLoaded, kAllocatedBlocks and the others below
  Fn<sectionLoadCallback_t> callback;
  Ptr<void> userData;                     // what the allocators are handed
};

// tablesInfo: one of the asset file's two tables blocks (AllocateTables, 82932520).
struct tablesInfo {
  uint32_t size;
  Ptr<uint8_t> base;
  uint32_t overlap;
  uint32_t loadSize;
  uint32_t compressedSize;
};

// assetFileHeader: the header at the start of an asset file (ByteswapHeader, 82932300, swaps its fields).
struct assetFileHeader {
  char identifier[4];
  char versionString[16];
  uint32_t headerSize;
  uint32_t headerHash;
  uint32_t numAssets;
  uint32_t numSections;
  uint32_t numByteswapGroups;
  uint32_t numByteswaps;
  uint32_t numRelocationGroups;
  uint32_t numRelocations;
  uint32_t numMappedByteswapGroups;
  uint32_t numMappedByteswaps;
  uint32_t numMappedRelocationGroups;
  uint32_t numMappedRelocations;
  uint32_t numPoolItems;
  uint8_t byteswapFlags;                  // bit 0: the file is in the console's (natively the host's) byte order
  uint8_t numSectionTypes;
  uint8_t compression;
  uint8_t numPools;
  uint32_t sectionTypeNamesBufferLen;
  tablesInfo tables[2];
};

// blockInfo: the memory block of one section type (AllocateSectionBlocks, 82931D60). Packed.
struct blockInfo {
  uint32_t nameOffset;                    // into sectionTypeNames
  uint8_t alignment;                      // log2
  uint32_t poolSection;
  uint32_t size;
  Ptr<uint8_t> base;                      // the allocation
  uint32_t offset;                        // from base to the aligned start
  uint32_t overlap;
  uint32_t loadSize;
  uint32_t compressedSize;
};

// _section: one section of an asset (GetDataSectionFromAssetIndex, 829308C8). Packed. Its start is an offset into its
// type's block until ProcessObjectFile makes it an address.
struct _section {
  uint32_t asset;                         // the asset it belongs to
  union {
    uint32_t startOffset;
    Ptr<uint8_t> start;
  };
  uint32_t size;
  uint8_t sectionType;                    // 1 based, as GetSectionTypeFromName returns it
  uint8_t startAlignment;
};

// _byteswapGroup: items of one section to byteswap, each `count` of them at an offset from the byteswap table.
struct _byteswapGroup {
  uint32_t section;                       // 1 based
  uint32_t count;                         // entries of the byteswap table
  uint32_t numItemsToByteswap;            // per entry
  uint32_t size;                          // of each item
  uint32_t stride;                        // between items
};

// _relocationGroup: pointers in one section that are offsets into another.
struct _relocationGroup {
  uint32_t sourceSection;                 // 1 based: where the pointers are
  uint32_t destinationSection;            // 1 based: what they point into
  uint32_t count;                         // entries of the relocation table
};

// A relocated pointer slot of the section data: the offset the file holds, then the address DoRelocationFromTable
// makes of it.
union sectionRelocatedSlot {
  uint32_t offset;
  Ptr<uint8_t> pointer;
};

#pragma pack(pop)

// DiffFileHeader: the header at the start of a diff file (names proposed; PostDiffFileHeaderLoad, ProcessDiffFile).
// Packed, 0x3B bytes; the section type map follows it.
#pragma pack(push, 1)
struct DiffFileHeader {
  char identifier[4];                     // "CAFD"
  char versionString[16];
  char assetVersionString[16];            // the asset file version it patches (CheckVersion compares 13 bytes)
  uint32_t dataSize;                      // the data's size once decompressed
  uint32_t compressedSize;
  uint32_t numDiffs;
  uint32_t unknown_30;
  uint32_t diffDataSize;                  // the bytes from the diff data to the string table
  uint8_t numSectionTypes;
  uint8_t native;                         // 1 when the blocks are in the console's (natively the host's) byte order
  uint8_t compressed;
};
#pragma pack(pop)

// assetFile: a loaded (or loading) asset file. Its file name buffer and the header's sectors follow it in the same
// allocation (HeaderInit, 82931CA0).
struct DiffFile;

struct assetFile {
  SectionLoadHeader loadHeader;
  Ptr<assetFileHeader> header;
  Ptr<DiffFile> diffFile;
  Ptr<void> diffUserReference;
  uint32_t symbolFileNameLength;
  Ptr<char> symbolFileName;
  Ptr<blockInfo> allocationTable;         // blockInfo[numSectionTypes]
  Ptr<char> sectionTypeNames;
  uint32_t stringBufferLength;
  Ptr<uint32_t> stringBufferOffsetTable;  // uint32_t[numAssets]
  Ptr<char> stringBuffer;
  Ptr<_section> sectionTable;             // _section[numSections]
  Ptr<_byteswapGroup> byteswapGroupTable;
  Ptr<uint32_t> byteswapTable;
  Ptr<_byteswapGroup> mappedByteswapGroupTable;
  Ptr<uint32_t> mappedByteswapTable;
  Ptr<_relocationGroup> relocationGroupTable;
  Ptr<uint32_t> relocationTable;
  Ptr<_relocationGroup> mappedRelocationGroupTable;
  Ptr<uint32_t> mappedRelocationTable;
  uint32_t numUnprocessedAllocationBlocks;
  uint32_t numUnprocessedTables;
  int32_t iteratorPosition;
  uint32_t poolAssetIndex;                // the pool's asset, which the asset indices skip; 0 for none
  uint8_t dataSectionType;                // the type of ".data" sections
  uint8_t lastUsedTable;
  uint8_t rawByteswapped;
  uint8_t mapByteswapped;
  uint8_t rawRelocated;
  uint8_t mapRelocated;
  uint8_t unknown_7E[2];
};

// DiffBlock: one block of a diff file (DiffGetAllocSize, 82932888; ProcessDiffFile). Its name and data are offsets
// into the string table and the diff data until ProcessDiffFile makes them addresses (names proposed).
#pragma pack(push, 1)
struct DiffBlock {
  uint8_t present;                        // kBlockReplaced, kBlockPatched or kBlockRemoved; 0 for none
  uint8_t unknown_01[3];
  union {
    uint32_t nameOffset;
    Ptr<char> name;                       // the section type name, for its allocators
  };
  uint32_t size;                          // the block's size without the diff
  uint32_t patchedSize;
  uint32_t diffSize;
  uint32_t margin;
  union {
    uint32_t dataOffset;
    Ptr<uint8_t> data;
  };
};
#pragma pack(pop)

// DiffFile: a diff file patched over an asset file (DiffFileInit, 82932740).
struct DiffFile {
  SectionLoadHeader loadHeader;
  Ptr<DiffFileHeader> header;
  Ptr<assetFile> asset;
  Ptr<char> filename;
  Ptr<uint8_t> sectionTypeMap;            // the diff block of each section type, 0 for none
  Ptr<Ptr<void>> diffSourceData;          // the asset file's header, its two tables and its section types' blocks
  Ptr<DiffBlock> diffs;
  Ptr<char> stringTable;
  Ptr<uint8_t> diffData;
  uint32_t diffDataOverlap;
};

// callbackTableEntry: the allocators registered for one section type name (sectionRegisterAllocators, 82931B68).
struct callbackTableEntry {
  char name[12];
  Fn<sectionAllocFunc_t> allocFunc;
  Fn<sectionFreeFunc_t> freeFunc;
  Fn<sectionReallocFunc_t> reallocFunc;
};

// sectionLoadInstance: the IO callbacks of one way of loading, and its loads in flight
// (sectionAsyncIORegisterCallbacks, 82930AE0).
struct sectionLoadInstance {
  Fn<sectionOpenFunc_t> openCallback;
  Fn<sectionReadFunc_t> readCallback;
  Fn<sectionReadDecompressFunc_t> readDecompressCallback;  // null when the loader cannot decompress while reading
  Fn<sectionDecompressFunc_t> decompressCallback;
  Fn<sectionCloseFunc_t> closeCallback;
  int32_t pendingLoads;
};

// assetInformation: what sectionRetrieveAssetInformationByIndex fills in.
struct assetInformation {
  Ptr<uint8_t> asset;                     // the data section's start
  uint32_t size;
  Ptr<char> name;                         // null without a string buffer
};

// The section library's globals, laid out as the guest's from 0x82BFA690: the sync IO, the registered allocators
// (0x82BFA6A8, eight entries), the admin allocator (0x82BFA768, a copy of the ".data" entry), the number of registered
// entries (0x82BFA780, a byte) and the diff reference callback (0x82BFA784).
struct sectionWorkspace_s {
  sectionLoadInstance syncIO;
  callbackTableEntry callbackTable[8];
  callbackTableEntry adminCallbacks;
  uint8_t numCallbacks;
  uint8_t pad_F1[3];
  Fn<sectionDiffReferenceFunc_t> diffReferenceCallback;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(SectionLoadHeader) == 0x1C && sizeof(tablesInfo) == 0x14 && sizeof(assetFileHeader) == 0x78);
static_assert(sizeof(blockInfo) == 0x21 && sizeof(_section) == 0xE && sizeof(_byteswapGroup) == 0x14 && sizeof(_relocationGroup) == 0xC);
static_assert(sizeof(sectionRelocatedSlot) == 4 && sizeof(DiffFileHeader) == 0x3B && sizeof(assetFile) == 0x80);
static_assert(sizeof(DiffBlock) == 0x1C && sizeof(DiffFile) == 0x40 && sizeof(callbackTableEntry) == 0x18);
static_assert(sizeof(sectionLoadInstance) == 0x18 && sizeof(assetInformation) == 0xC && sizeof(sectionWorkspace_s) == 0xF8);
#endif

// SectionLoadHeader.loadFlags.
inline constexpr uint32_t kLoaded = 0x1;
inline constexpr uint32_t kOwnsFile = 0x10;
inline constexpr uint32_t kAllocatedTables = 0x20;
inline constexpr uint32_t kAllocatedBlocks = 0x100;
inline constexpr uint32_t kOwnsDiffFile = 0x4000;

// The section type name of ".data" sections, whose allocators are also the admin allocators (0x821135FC).
inline constexpr const char* kDataSectionName = ".data";

}  // namespace detip::native::section
