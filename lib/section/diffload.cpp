// diffload, native: diff files patched over an asset file: their set up and release, the sizes they give each block,
// and the last stages of a diff file's load (its data read and decompressed, its blocks set up, then the asset file
// loaded). The diff file's header checked and its data read (PostDiffFileHeaderLoad), and the diff applied over the
// loaded asset file (ApplyDiffFile): its header, its tables and its sections' blocks.
//
// AudioSoundSourceMulti_c_Nothing, which the original calls on the diff file in DiffFileInit and on the asset file in
// DiffRelease, is an empty function shared by the linker and is left out.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "lib/cpu/endian.h"
#include "lib/section/section.h"
#include "lib/section/section_pending.h"
#include "core/native.h"

namespace detip::native::section {

namespace {

// The identifier a diff file starts with and the version string after it.
constexpr char kDiffFileIdentifier[] = "CAFD";      // 0x82048368
constexpr uint32_t kIdentifierBytes = 4;
constexpr char kDiffFileVersion[] = "26.10.06.0037";  // 0x82048378
constexpr uint32_t kVersionBytes = 16;

// The DiffFileHeader words byteswapped unless the file is native.
constexpr uint32_t kHeaderSwappedWords[] = {offsetof(DiffFileHeader, dataSize), offsetof(DiffFileHeader, compressedSize), offsetof(DiffFileHeader, numDiffs), offsetof(DiffFileHeader, unknown_30), offsetof(DiffFileHeader, diffDataSize)};
constexpr uint32_t kHeaderBytes = sizeof(DiffFileHeader);  // 0x3B: the section type map follows
constexpr uint32_t kCompressedMargin = 64;  // compressed data is read past the data's end less its size, plus this

// The DiffBlock words byteswapped, in the original's order.
constexpr uint32_t kBlockSwappedWords[] = {offsetof(DiffBlock, nameOffset), offsetof(DiffBlock, size), offsetof(DiffBlock, patchedSize), offsetof(DiffBlock, diffSize), offsetof(DiffBlock, dataOffset), offsetof(DiffBlock, margin)};

// What a diff block does to its block (DiffBlock.present).
constexpr uint8_t kBlockReplaced = 1;  // the block's data replaced by the diff's
constexpr uint8_t kBlockPatched = 2;   // the block patched in place, its old data kept margin bytes ahead
constexpr uint8_t kBlockRemoved = 3;   // the block freed

constexpr uint32_t kErrorBlocksNotAllocated = 0x4;
constexpr uint32_t kErrorTablesNotAllocated = 0x8;
constexpr uint32_t kErrorNoBlockAllocator = 0x800;
constexpr uint32_t kErrorDiffNotAllocated = 0x2000;
constexpr uint32_t kErrorNotDiffFile = 0x4000;

// Error and load flags of the diff file's stages.
constexpr uint32_t kErrorCloseFailed = 0x400;
constexpr uint32_t kErrorDataNotRead = 0x8000;
constexpr uint32_t kErrorDataNotDecompressed = 0x10000;
constexpr uint32_t kAsyncLoad = 0x2;
constexpr uint32_t kDecompressWhileReading = 0x1000;
constexpr uint32_t kDiffHeaderChecked = 0x8000;
constexpr uint32_t kDataRead = 0x10000;
constexpr uint32_t kDataDecompressed = 0x20000;
constexpr uint32_t kDiffLoaded = 0x801;

// The blockInfo fields byteswapped when the file is not native, in the original's order: base, nameOffset,
// poolSection, size, compressedSize.
constexpr uint32_t kBlockInfoSwappedFields[] = {offsetof(blockInfo, base), offsetof(blockInfo, nameOffset), offsetof(blockInfo, poolSection), offsetof(blockInfo, size), offsetof(blockInfo, compressedSize)};

// The data that follows a diff file's header: the section type map, then the rest.
uint8_t* HeaderData(DiffFileHeader* header) {
  return reinterpret_cast<uint8_t*>(header) + kHeaderBytes;
}

// The load ended through ErrorHandler with the diff file's callback. As in the original, ErrorHandler is handed the
// diff file as an asset file: it reads the diff file's filename (+0x24) as the diff user reference and releases it as
// an asset file.
uint32_t Fail(sectionLoadInstance* loadInstance, DiffFile* diff) {
  return ErrorHandler(loadInstance, reinterpret_cast<assetFile*>(diff), diff->loadHeader.callback);
}

// The same for the asset file's load.
uint32_t Fail(sectionLoadInstance* loadInstance, assetFile* file) {
  return ErrorHandler(loadInstance, file, file->loadHeader.callback);
}

// The diff block of a block index: the tables blocks are 1 and 2, the section types from 3 on, mapped through the
// section type map (0 when the type has no diff, where the result is 0 too).
bool DiffBlockOf(const DiffFile* diff, uint32_t index, const DiffBlock** block) {
  if (!(index < 3)) {
    const uint8_t mapped = diff->sectionTypeMap[index - 3];
    if (mapped == 0) {
      return false;
    }
    index = static_cast<uint32_t>(mapped) + 2;
  }
  *block = &diff->diffs[index];
  return true;
}

// The allocators registered for `name` (GetCallbackEntryByName), null when there are none.
callbackTableEntry* CallbackEntryOf(const char* name) {
  callbackTableEntry* entry = nullptr;
  GetCallbackEntryByName(name, &entry);
  return entry;
}

// 1 << alignment as slw computes it: 0 once the shift reaches 32.
uint32_t AlignmentBytes(uint8_t alignment) {
  return (alignment & 0x20) != 0 ? 0u : 1u << (alignment & 0x1F);
}

// The bytes from base up to the next multiple of the power of two `alignment`, worked in 32 bits as the original does.
uint32_t AlignmentOffset(const void* base, uint32_t alignment) {
  const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(base));
  return ((address + alignment - 1) & ~(alignment - 1)) - address;
}

}  // namespace

// DiffFileInit(loadHeader, extraSize, asset, newDiff): *newDiff becomes a new diff file for asset, from the admin
// allocator with room for its file name (copied from loadHeader's) and extraSize bytes, sharing loadHeader's error,
// flags and callback and asset's diff user reference. 1 when the allocation fails, else 0.
uint32_t DiffFileInit(SectionLoadHeader* loadHeader, uint32_t extraSize, const assetFile* asset, Ptr<DiffFile>* newDiff) {
  *newDiff = nullptr;
  const char* name = loadHeader->filename;
  uint32_t length = 0;
  while (name[length] != 0) {
    ++length;
  }
  const uint32_t nameSize = length + 1;
  // The structure, the name, a byte, and the header (123 bytes with the name on the guest).
  DiffFile* diff = static_cast<DiffFile*>(AdminCalloc(loadHeader->userData, nameSize + extraSize + static_cast<uint32_t>(sizeof(DiffFile) + sizeof(DiffFileHeader))));
  if (diff == nullptr) {
    return 1;
  }
  loadHeader->loadFlags |= kOwnsDiffFile;
  diff->asset = const_cast<assetFile*>(asset);
  diff->diffDataOverlap = 0;
  char* copy = reinterpret_cast<char*>(diff) + sizeof(DiffFile);
  diff->loadHeader.sectorSize = 0;
  diff->loadHeader.filename = copy;
  diff->loadHeader.filePointer = 0;
  diff->loadHeader.error = loadHeader->error;
  diff->loadHeader.loadFlags = loadHeader->loadFlags;
  diff->loadHeader.callback = loadHeader->callback;
  diff->loadHeader.userData = asset->diffUserReference;
  const char* source = loadHeader->filename;
  for (uint32_t i = 0;; ++i) {
    copy[i] = source[i];
    if (source[i] == 0) {
      break;
    }
  }
  diff->header = reinterpret_cast<DiffFileHeader*>(diff->loadHeader.filename + nameSize + 1);
  *newDiff = diff;
  return 0;
}
DETIP_NATIVE(sub_82932740, DiffFileInit);

// DiffRelease(objectFile): the file's diff file freed (when the file owns it) and detached.
void DiffRelease(assetFile* objectFile) {
  DiffFile* diff = objectFile->diffFile;
  if (diff != nullptr) {
    if ((diff->loadHeader.loadFlags & kOwnsDiffFile) != 0) {
      AdminFree(diff->loadHeader.userData, diff);
    }
    objectFile->diffFile = nullptr;
  }
}
DETIP_NATIVE(sub_82932830, DiffRelease);

// DiffGetAllocSize(diff, index, size): *size is the bytes block index needs with the diff applied: its size, or the
// larger of its sizes plus its margin when the diff patches it; 0 for a section type without a diff.
void DiffGetAllocSize(const DiffFile* diff, uint32_t index, uint32_t* size) {
  const DiffBlock* block = nullptr;
  if (!DiffBlockOf(diff, index, &block)) {
    *size = 0;
    return;
  }
  if (block->present == 0) {
    *size = block->size;
    return;
  }
  const uint32_t original = block->size;
  const uint32_t patched = block->patchedSize;
  *size = block->margin + (std::max(patched, original));
}
DETIP_NATIVE(sub_82932888, DiffGetAllocSize);

// DiffGetMargin(diff, index, margin): *margin is the room block index keeps ahead of its data for the diff, 0 for a
// section type without a diff.
void DiffGetMargin(const DiffFile* diff, uint32_t index, uint32_t* margin) {
  const DiffBlock* block = nullptr;
  if (!DiffBlockOf(diff, index, &block)) {
    *margin = 0;
    return;
  }
  *margin = block->margin;
}
DETIP_NATIVE(sub_829328F0, DiffGetMargin);

// ProcessDiffFile(diff): the diff file's tables laid out over its decompressed data (the section type map, the source
// data, the blocks, the diff data, the string table), each block byteswapped unless the file is native, and its name
// and data offsets turned into pointers.
void ProcessDiffFile(DiffFile* diff) {
  DiffFileHeader* header = diff->header;
  const uint32_t types = header->numSectionTypes;
  uint8_t* data = HeaderData(header);
  diff->sectionTypeMap = data;
  diff->diffSourceData = reinterpret_cast<Ptr<void>*>(data + types);
  diff->diffs = reinterpret_cast<DiffBlock*>(data + types + ((types + 3) << 2));
  diff->diffData = reinterpret_cast<uint8_t*>(diff->diffs + header->numDiffs);
  diff->stringTable = reinterpret_cast<char*>(diff->diffData + header->diffDataSize);
  for (uint32_t i = 0; i < diff->header->numDiffs; ++i) {
    DiffBlock* block = &diff->diffs[i];
    if (diff->header->native != 1) {
      for (const uint32_t offset : kBlockSwappedWords) {
        cpu::cpuSwapEndian(reinterpret_cast<uint8_t*>(block) + offset, 4u);
      }
    }
    block->name = diff->stringTable + block->nameOffset;
    block->data = diff->diffData + block->dataOffset;
  }
}
DETIP_NATIVE(sub_82932EA0, ProcessDiffFile);

// ProcessTablesDiffs(file): the diff file's two tables blocks applied to the asset file's tables (replaced, allocated
// first when missing, patched in place, or freed), the tables processed, then each diffed section type's block base
// taken from the diff's source data. 1 (and error 8) when a replaced table cannot be allocated, else 0.
uint32_t ProcessTablesDiffs(assetFile* file) {
  const DiffFile* diff = file->diffFile;
  for (uint32_t i = 0; i < 2; ++i) {
    const uint32_t index = i + 1;
    const DiffBlock* block = &diff->diffs[index];
    tablesInfo& table = file->header->tables[i];
    const uint8_t type = block->present;
    if (type == kBlockReplaced) {
      uint8_t* base = table.base;
      if (base == nullptr) {
        base = static_cast<uint8_t*>(AdminCalloc(file->loadHeader.userData, block->diffSize));
        table.base = base;
        if (base == nullptr) {
          file->loadHeader.error |= kErrorTablesNotAllocated;
          return 1;
        }
      }
      std::memcpy(base, block->data, block->diffSize);
    } else if (type == kBlockPatched) {
      // The tables blocks are 1 and 2, so their margin is their own (DiffGetMargin's lookup inlined).
      const uint32_t margin = diff->diffs[index].margin;
      uint8_t* base = table.base;
      bsdiff::bsdiffApplyDiff(base + margin, block->size, base, block->patchedSize, block->data);
    } else if (type == kBlockRemoved) {
      AdminFree(file->loadHeader.userData, table.base);
      table.base = nullptr;
    }
  }
  ProcessTables(file, 1u);
  for (uint32_t t = 0; t < diff->header->numSectionTypes; ++t) {
    const uint8_t type = diff->sectionTypeMap[t];
    if (type != 0) {
      file->allocationTable[type - 1u].base = static_cast<uint8_t*>(diff->diffSourceData[3 + t].get());
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82932928, ProcessTablesDiffs);

// PostDiffFileReadCallback(loadInstance, diff, readError): the diff file's data read (readError nonzero adds error
// 0x8000); compressed data smaller than the data is decompressed (through the load instance's or the sync IO's
// decompress callback, an async one returning 0 and finishing in PostDiffFileDecompressCallback), else the load goes
// straight on to PostDiffFileDecompressCallback.
uint32_t PostDiffFileReadCallback(sectionLoadInstance* loadInstance, DiffFile* diff, int32_t readError) {
  if (readError != 0) {
    diff->loadHeader.error |= kErrorDataNotRead;
  }
  if (diff->loadHeader.error != 0) {
    return Fail(loadInstance, diff);
  }
  const uint32_t flags = diff->loadHeader.loadFlags | kDataRead;
  diff->loadHeader.loadFlags = flags;
  DiffFileHeader* header = diff->header;
  int32_t decompressed = 0;
  if (header->compressed != 0) {
    const uint32_t compressedSize = header->compressedSize;
    const uint32_t size = header->dataSize;
    if (compressedSize < size) {
      uint8_t* data = HeaderData(header);
      const uint8_t* source = data + (size - compressedSize) + kCompressedMargin;
      if ((flags & kAsyncLoad) != 0) {
        const sectionDecompressFunc_t decompress = loadInstance->decompressCallback;
        if (decompress != nullptr) {
          decompress(diff->loadHeader.userData, source, compressedSize, data, size, &sectionResumeLoad<DiffFile, PostDiffFileDecompressCallback>, diff);
          return 0;
        }
      } else {
        const sectionDecompressFunc_t decompress = sectionGetSyncIO()->decompressCallback;
        if (decompress != nullptr) {
          decompressed = decompress(diff->loadHeader.userData, source, compressedSize, data, size, nullptr, nullptr);
        }
      }
    }
  }
  return PostDiffFileDecompressCallback(loadInstance, diff, decompressed);
}
DETIP_NATIVE(sub_829330F0, PostDiffFileReadCallback);

// PostDiffFileDecompressCallback(loadInstance, diff, decompressError): the diff file's data decompressed
// (decompressError nonzero adds error 0x10000), its blocks set up, its file closed and its load counted as finished (a
// failed sync close adds error 0x400); then the asset file it patches is loaded through UnifiedLoad as a diff load.
uint32_t PostDiffFileDecompressCallback(sectionLoadInstance* loadInstance, DiffFile* diff, int32_t decompressError) {
  if (decompressError != 0) {
    diff->loadHeader.error |= kErrorDataNotDecompressed;
  }
  if (diff->loadHeader.error != 0) {
    return Fail(loadInstance, diff);
  }
  diff->loadHeader.loadFlags |= kDataDecompressed;
  ProcessDiffFile(diff);
  if ((diff->loadHeader.loadFlags & kAsyncLoad) != 0) {
    const sectionCloseFunc_t close = loadInstance->closeCallback;
    if (close != nullptr) {
      close(diff->loadHeader.userData);
    }
    --loadInstance->pendingLoads;
  } else {
    sectionLoadInstance* io = sectionGetSyncIO();
    const sectionCloseFunc_t close = io->closeCallback;
    if (close != nullptr && close(diff->loadHeader.userData) != 0) {
      diff->loadHeader.error |= kErrorCloseFailed;
    }
    --io->pendingLoads;
  }
  if (diff->loadHeader.error != 0) {
    return Fail(loadInstance, diff);
  }
  diff->loadHeader.loadFlags |= kDiffLoaded;
  diff->asset->diffUserReference = nullptr;
  const assetFile* asset = diff->asset;
  return UnifiedLoad(loadInstance, asset->loadHeader.filename, asset->loadHeader.callback, asset->loadHeader.userData, &diff->asset, asset->loadHeader.loadFlags, asset->loadHeader.sectorSize, 1u);
}
DETIP_NATIVE(sub_82932FB0, PostDiffFileDecompressCallback);

// ProcessSectionDiffs(file): each section type's diff block applied to its memory block: a replaced block's data
// copied in (the block allocated first, aligned, when it has none), a patched one patched in place from its old data
// kept margin bytes ahead. 1 when a replaced block's type has no allocators (error 0x800) or its allocation fails
// (error 4), else 0.
uint32_t ProcessSectionDiffs(assetFile* file) {
  const DiffFile* diff = file->diffFile;
  for (uint32_t t = 0; t < file->header->numSectionTypes; ++t) {
    const uint32_t index = t + 3;
    const DiffBlock* block = &diff->diffs[index];
    blockInfo* info = &file->allocationTable[t];
    const uint8_t type = block->present;
    if (type == kBlockReplaced) {
      uint8_t* base = info->base;
      if (base == nullptr) {
        const callbackTableEntry* entry = CallbackEntryOf(block->name);
        if (entry == nullptr) {
          file->loadHeader.error |= kErrorNoBlockAllocator;
          return 1;
        }
        const uint32_t alignment = AlignmentBytes(info->alignment);
        base = static_cast<uint8_t*>(entry->allocFunc(file->loadHeader.userData, block->diffSize + alignment));
        info->base = base;
        if (base == nullptr) {
          file->loadHeader.error |= kErrorBlocksNotAllocated;
          return 1;
        }
        info->offset = AlignmentOffset(base, alignment);
      }
      std::memcpy(base + info->offset, block->data, block->diffSize);
    } else if (type == kBlockPatched) {
      // DiffGetMargin's lookup inlined: 0 when the section type has no diff.
      const DiffBlock* marginBlock = nullptr;
      const uint32_t margin = DiffBlockOf(diff, index, &marginBlock) ? marginBlock->margin : 0u;
      uint8_t* start = info->base + info->offset;
      bsdiff::bsdiffApplyDiff(start + margin, block->size, start, block->patchedSize, block->data);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82932AA8, ProcessSectionDiffs);

// ApplyDiffFile(file): the diff applied over the loaded asset file. The file's header, tables and section blocks are
// noted in the diff's source data, the blocks of the section types the diff has no block for are freed, every block
// and table is cleared (byteswapped back when the file needs it), the header is replaced when the diff replaces it, the
// tables are put back, then the tables' and the sections' diffs are applied. ProcessTablesDiffs' failure, else 0.
uint32_t ApplyDiffFile(assetFile* file) {
  const DiffFile* diff = file->diffFile;
  Ptr<void>* sources = diff->diffSourceData;
  sources[0] = file->header.get();
  for (uint32_t i = 0; i < 2; ++i) {
    sources[1 + i] = file->header->tables[i].base.get();
  }
  for (uint32_t t = 0; t < file->header->numSectionTypes; ++t) {
    sources[3 + t] = file->allocationTable[t].base.get();
  }

  const DiffFile* types = file->diffFile;
  for (uint32_t t = 0; t < types->header->numSectionTypes; ++t) {
    if (types->sectionTypeMap[t] != 0) {
      continue;
    }
    const blockInfo* info = &file->allocationTable[t];
    const callbackTableEntry* entry = CallbackEntryOf(file->sectionTypeNames + info->nameOffset);
    if (entry != nullptr) {
      entry->freeFunc(file->loadHeader.userData, info->base);
    }
  }

  assetFileHeader* header = file->header;
  for (uint32_t t = 0; t < header->numSectionTypes; ++t) {
    blockInfo* info = &file->allocationTable[t];
    info->overlap = 0;
    info->loadSize = 0;
    info->base = nullptr;
    if (NeedToByteswap(file) != 0) {
      for (const uint32_t field : kBlockInfoSwappedFields) {
        cpu::cpuSwapEndian(reinterpret_cast<uint8_t*>(info) + field, 4u);
      }
    }
  }
  for (tablesInfo& table : header->tables) {
    table.base = nullptr;
    table.overlap = 0;
    table.loadSize = 0;
  }
  if (NeedToByteswap(file) != 0) {
    ByteswapHeader(file);
  }

  const DiffFile* patch = file->diffFile;
  const DiffBlock* headerBlock = patch->diffs;
  if (headerBlock->present == kBlockReplaced) {
    std::memcpy(file->header.get(), headerBlock->data, headerBlock->diffSize);
    if (NeedToByteswap(file) != 0) {
      ByteswapHeader(file);
    }
  }
  for (uint32_t i = 0; i < 2; ++i) {
    file->header->tables[i].base = static_cast<uint8_t*>(patch->diffSourceData[1 + i].get());
  }
  const uint32_t result = ProcessTablesDiffs(file);
  if (result != 0) {
    return result;
  }
  ProcessSectionDiffs(file);
  return 0;
}
DETIP_NATIVE(sub_82932C28, ApplyDiffFile);

// PostDiffFileHeaderLoad(loadInstance, file): the header read into the asset file's buffer is a diff file's: its
// identifier and version checked (error 0x4000), its sizes byteswapped unless native, then a diff file is made for the
// asset (error 0x2000 when it cannot be). The header and the data the header's read already brought in are moved into
// the diff file's buffer (the data at its end when it is compressed, to decompress in place), the asset file's load
// state is reset for its own load, and the rest of the diff data is read (asynchronously, returning 0, or
// synchronously) before PostDiffFileReadCallback.
uint32_t PostDiffFileHeaderLoad(sectionLoadInstance* loadInstance, assetFile* file) {
  DiffFileHeader* header = reinterpret_cast<DiffFileHeader*>(file->header.get());
  if (std::strncmp(header->identifier, kDiffFileIdentifier, kIdentifierBytes) != 0 || std::strncmp(header->versionString, kDiffFileVersion, kVersionBytes) != 0) {
    file->loadHeader.error |= kErrorNotDiffFile;
  } else {
    file->loadHeader.loadFlags |= kDiffHeaderChecked;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  if (header->native != 1) {
    for (const uint32_t offset : kHeaderSwappedWords) {
      cpu::cpuSwapEndian(reinterpret_cast<uint8_t*>(header) + offset, 4u);
    }
  }

  // The header's read brought in its sector rounded size; what of the data it holds and what is left to read.
  const uint32_t sector = file->loadHeader.sectorSize;
  const uint32_t headerRead = (sector + kHeaderBytes - 1) & ~(sector - 1);
  int32_t remaining = static_cast<int32_t>(header->compressedSize - headerRead + kHeaderBytes);
  remaining = std::max(0, remaining);
  const uint32_t alreadyRead = header->compressedSize - static_cast<uint32_t>(remaining);
  const uint32_t remainingRead = (sector + static_cast<uint32_t>(remaining) - 1) & ~(sector - 1);
  const uint32_t extraSize = remainingRead - header->compressedSize + alreadyRead + header->dataSize + 72;
  if (DiffFileInit(&file->loadHeader, extraSize, file, &file->diffFile) != 0) {
    file->loadHeader.error |= kErrorDiffNotAllocated;
    return Fail(loadInstance, file);
  }

  file->diffFile->diffDataOverlap = alreadyRead;
  DiffFile* diff = file->diffFile;
  diff->loadHeader.sectorSize = file->loadHeader.sectorSize;
  diff->loadHeader.filePointer = file->loadHeader.filePointer;
  file->loadHeader.filePointer = 0;
  file->loadHeader.error = 0;
  file->loadHeader.loadFlags = 0;
  if ((diff->loadHeader.loadFlags & kAsyncLoad) != 0) {
    file->loadHeader.loadFlags = kAsyncLoad;
  }
  if ((diff->loadHeader.loadFlags & kDecompressWhileReading) != 0) {
    file->loadHeader.loadFlags |= kDecompressWhileReading;
  }

  uint8_t* target = reinterpret_cast<uint8_t*>(file->diffFile->header.get());
  std::memcpy(target, header, kHeaderBytes);
  target += kHeaderBytes;
  if (header->compressed != 0 && header->compressedSize < header->dataSize) {
    target = target + (header->dataSize - header->compressedSize) + kCompressedMargin;
  }
  std::memcpy(target, HeaderData(header), alreadyRead);

  const uint32_t position = diff->loadHeader.filePointer;
  int32_t readError = 0;
  if (remaining > 0) {
    diff->loadHeader.filePointer = position + static_cast<uint32_t>(remaining);
    uint8_t* destination = target + alreadyRead;
    const uint32_t sectorSize = file->loadHeader.sectorSize;
    const uint32_t size = (sectorSize + static_cast<uint32_t>(remaining) - 1) & ~(sectorSize - 1);
    if ((file->loadHeader.loadFlags & kAsyncLoad) != 0) {
      loadInstance->readCallback(diff->loadHeader.userData, position, size, destination, &sectionResumeLoad<DiffFile, PostDiffFileReadCallback>, file->diffFile.get());
      return 0;
    }
    // Retail quirk: the sync read is handed the asset file's own user data, the async one the diff file's.
    readError = sectionGetSyncIO()->readCallback(file->loadHeader.userData, position, size, destination, nullptr, nullptr);
  }
  return PostDiffFileReadCallback(loadInstance, file->diffFile, readError);
}
DETIP_NATIVE(sub_829331F0, PostDiffFileHeaderLoad);

}  // namespace detip::native::section
