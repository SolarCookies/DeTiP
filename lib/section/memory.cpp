// memory, native: the section library's memory: the allocators registered per section type name, the admin
// allocator, and the tables and section blocks of an asset file, allocated, reassembled from their overlapping loads,
// resized and released. The allocators are Fn callbacks.
//
// Two places differ from the guest where it reads or writes guest address 0: AdminCalloc does not clear a failed (null)
// allocation, and ResizeSectionBlocks treats a section type without allocators as one without a realloc.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "lib/cpu/endian.h"
#include "lib/section/section.h"
#include "lib/section/section_pending.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::section {

namespace {

// assetFile.loadHeader.error bits.
constexpr uint32_t kErrorTablesNotResized = 0x8;
constexpr uint32_t kErrorBlockNotResized = 0x4;
constexpr uint32_t kErrorNoBlockAllocator = 0x800;
constexpr uint32_t kErrorNoTablesAllocator = 0x1000;

// The bytes an allocation gets past its data, for the decompressor to work in.
constexpr uint32_t kAllocationSlack = 68;

// The room HeaderInit gives an asset file's name after the structure: the header starts word aligned 264 bytes after
// the name, and one byte more is allocated.
constexpr uint32_t kNameBytes = 265;

// The allocators registered for `name`, through GetCallbackEntryByName (null when there are none).
callbackTableEntry* CallbacksFor(const char* name) {
  callbackTableEntry* entry = nullptr;
  GetCallbackEntryByName(name, &entry);
  return entry;
}

// The guest's slw of 1.
uint32_t PowerOfTwo(uint8_t log2) {
  return (log2 & 0x20) != 0 ? 0 : 1u << (log2 & 0x1F);
}

// The bytes from memory up to the next multiple of the power of two `align`, worked in 32 bits as the original does
// (the low bits of a host address give the same answer).
uint32_t AlignmentOffset(const void* memory, uint32_t align) {
  const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(memory));
  return ((address + align - 1) & ~(align - 1)) - address;
}

// address with its low two bits cleared.
uint8_t* AlignDownToWord(uintptr_t address) {
  return reinterpret_cast<uint8_t*>(address & ~static_cast<uintptr_t>(3));
}

uint32_t DiffAllocSize(const DiffFile* diff, uint32_t index) {
  uint32_t size = 0;
  DiffGetAllocSize(diff, index, &size);
  return size;
}

uint32_t DiffMargin(const DiffFile* diff, uint32_t index) {
  uint32_t margin = 0;
  DiffGetMargin(diff, index, &margin);
  return margin;
}

}  // namespace

// sectionGetWorkspace(): the library's globals (the guest's 0x82BFA690), made cleared on first use.
sectionWorkspace_s* sectionGetWorkspace() {
  static sectionWorkspace_s* const workspace = New<sectionWorkspace_s>();
  return workspace;
}

// The sync IO (0x82BFA690).
sectionLoadInstance* sectionGetSyncIO() {
  return &sectionGetWorkspace()->syncIO;
}

// The registered allocators (0x82BFA6A8).
callbackTableEntry* sectionGetCallbackTable() {
  return sectionGetWorkspace()->callbackTable;
}

// The admin allocators (0x82BFA768), a copy of the ".data" entry.
callbackTableEntry* sectionGetAdminCallbacks() {
  return &sectionGetWorkspace()->adminCallbacks;
}

// The function asked for a new load's diff user reference (0x82BFA784), or null.
Fn<sectionDiffReferenceFunc_t>& sectionDiffReferenceCallback() {
  return sectionGetWorkspace()->diffReferenceCallback;
}

// GetCallbackEntryByName(name, callbackEntry): *callbackEntry is the allocators registered for name, else null.
void GetCallbackEntryByName(const char* name, callbackTableEntry** callbackEntry) {
  *callbackEntry = nullptr;
  const uint8_t count = sectionGetWorkspace()->numCallbacks;
  for (uint32_t index = 0; index < count; index = (index + 1) & 0xFF) {
    callbackTableEntry* entry = sectionGetCallbackTable() + index;
    if (!sectionStringsDiffer(entry->name, name)) {
      *callbackEntry = entry;
      return;
    }
  }
}
DETIP_NATIVE(sub_82931AD8, GetCallbackEntryByName);

// sectionRegisterAllocators(name, allocFunc, freeFunc, reallocFunc): the allocators of the section type name, in its
// entry or a new one; the ".data" allocators also become the admin allocators. As in the original, nothing bounds the
// table's eight entries or the name's twelve bytes (copied after the functions are set).
void sectionRegisterAllocators(const char* name, sectionAllocFunc_t allocFunc, sectionFreeFunc_t freeFunc, sectionReallocFunc_t reallocFunc) {
  callbackTableEntry* entry = CallbacksFor(name);
  if (entry != nullptr) {
    entry->allocFunc = allocFunc;
    entry->freeFunc = freeFunc;
    entry->reallocFunc = reallocFunc;
  } else {
    uint8_t& count = sectionGetWorkspace()->numCallbacks;
    const uint8_t index = count;
    entry = sectionGetCallbackTable() + index;
    count = static_cast<uint8_t>(index + 1);
    entry->allocFunc = allocFunc;
    entry->freeFunc = freeFunc;
    entry->reallocFunc = reallocFunc;
    uint8_t* target = reinterpret_cast<uint8_t*>(entry->name);
    const uint8_t* source = reinterpret_cast<const uint8_t*>(name);
    for (uint32_t i = 0;; ++i) {
      target[i] = source[i];
      if (source[i] == 0) {
        break;
      }
    }
  }
  if (!sectionStringsDiffer(name, kDataSectionName)) {
    *sectionGetAdminCallbacks() = *entry;
  }
}
DETIP_NATIVE(sub_82931B68, sectionRegisterAllocators);

// AdminCalloc(userReference, size): size zeroed bytes from the admin allocator. The guest clears a failed allocation's
// guest address 0 as well; natively a null block is not cleared.
void* AdminCalloc(void* userReference, uint32_t size) {
  void* memory = sectionGetAdminCallbacks()->allocFunc(userReference, size);
  if (memory != nullptr) {
    std::memset(memory, 0, size);
  }
  return memory;
}
DETIP_NATIVE(sub_82931C30, AdminCalloc);

// AdminFree(userReference, pointer): pointer back to the admin allocator.
void AdminFree(void* userReference, void* pointer) {
  sectionGetAdminCallbacks()->freeFunc(userReference, pointer);
}
DETIP_NATIVE(sub_82931C88, AdminFree);

// HeaderInit(assetFilename, callback, userReference, newFile, loadFlags, sectorSize): *newFile becomes a new asset file
// for assetFilename (the name copied after the structure, a word aligned header buffer after that), unless it already
// is one with a diff file. 1 when the admin allocator has no memory, else 0.
uint32_t HeaderInit(const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t loadFlags, uint32_t sectorSize) {
  const assetFile* existing = *newFile;
  if (existing != nullptr && existing->diffFile != nullptr) {
    return 0;
  }
  // The header rounded up to whole sectors, after the structure and the name's room (119 and 393 on the guest).
  const uint32_t size = ((sectorSize + static_cast<uint32_t>(sizeof(assetFileHeader)) - 1) & ~(sectorSize - 1)) + static_cast<uint32_t>(sizeof(assetFile)) + kNameBytes;
  assetFile* file = static_cast<assetFile*>(AdminCalloc(userReference, size));
  if (file == nullptr) {
    return 1;
  }
  const uint32_t oldFlags = file->loadHeader.loadFlags;
  char* name = reinterpret_cast<char*>(file) + sizeof(assetFile);
  file->loadHeader.sectorSize = sectorSize;
  file->loadHeader.filename = name;
  file->loadHeader.filePointer = 0;
  file->loadHeader.error = 0;
  file->header = reinterpret_cast<assetFileHeader*>(AlignDownToWord(reinterpret_cast<uintptr_t>(name) + 264));
  file->loadHeader.loadFlags = oldFlags | loadFlags | kOwnsFile;
  libcmt::strncpy(name, assetFilename, 260);
  file->loadHeader.callback = callback;
  file->loadHeader.userData = userReference;
  *newFile = file;
  return 0;
}
DETIP_NATIVE(sub_82931CA0, HeaderInit);

// AllocateSectionBlocks(file): allocates the memory block of every section type from its allocators, each with room
// for its alignment, its size (or the diff's, when larger), the part of the load that overlaps it and the slack.
// 1 when a type has no allocators (error 0x800) or its allocation fails, else 0. Either way the file is marked not
// byteswapped or relocated, and the ".data" section type is looked up.
uint32_t AllocateSectionBlocks(assetFile* file) {
  uint32_t result = 0;
  const assetFileHeader* header = file->header;
  const DiffFile* diff = file->diffFile;
  const tablesInfo& last = header->tables[file->lastUsedTable];
  uint32_t overlap = last.loadSize - last.compressedSize + last.overlap;
  for (uint32_t index = 0; index < header->numSectionTypes; index = (index + 1) & 0xFF) {
    blockInfo* block = &file->allocationTable[index];
    block->overlap = overlap;
    const uint32_t sector = file->loadHeader.sectorSize;
    const uint32_t compressed = block->compressedSize;
    const uint32_t loadSize = (sector - overlap + compressed - 1) & ~(sector - 1);
    block->loadSize = loadSize;
    overlap += loadSize - compressed;
    uint32_t size = 0;
    if (diff != nullptr) {
      size = DiffAllocSize(diff, index + 3);
    }
    if (size == 0) {
      size = block->size;
    }
    const char* name = file->sectionTypeNames + block->nameOffset;
    const uint32_t allocationSize = PowerOfTwo(block->alignment) + size + overlap + kAllocationSlack;
    const callbackTableEntry* callbacks = CallbacksFor(name);
    if (callbacks == nullptr) {
      file->loadHeader.error |= kErrorNoBlockAllocator;
      result = 1;
      break;
    }
    void* memory = callbacks->allocFunc(file->loadHeader.userData, allocationSize);
    block->base = static_cast<uint8_t*>(memory);
    if (memory == nullptr) {
      result = 1;
      break;
    }
    file->loadHeader.loadFlags |= kAllocatedBlocks;
    block->offset = AlignmentOffset(memory, PowerOfTwo(block->alignment));
  }
  file->rawByteswapped = 0;
  file->mapByteswapped = 0;
  file->rawRelocated = 0;
  file->mapRelocated = 0;
  file->dataSectionType = GetSectionTypeFromName(file, kDataSectionName);
  return result;
}
DETIP_NATIVE(sub_82931D60, AllocateSectionBlocks);

// ReassembleTables(file): moves the part of each tables block that was loaded with the block before it (the header
// for the first) to the end of its own allocation, past the decompression slack where it is compressed.
void ReassembleTables(const assetFile* file) {
  const DiffFile* diff = file->diffFile;
  const assetFileHeader* header = file->header;
  const tablesInfo* previous = nullptr;
  for (uint32_t table = 0; table < 2; table = (table + 1) & 0xFF) {
    const tablesInfo* info = &file->header->tables[table];
    if (info->overlap != 0) {
      uint8_t* target = info->base;
      if (diff != nullptr) {
        target += DiffMargin(diff, table + 1);
      }
      if (info->compressedSize < info->size) {
        const uint32_t overlap = info->overlap;
        target = AlignDownToWord(reinterpret_cast<uintptr_t>(target) + (info->size - info->compressedSize + overlap + 67)) - overlap;
      }
      const uint8_t* source;
      if (previous != nullptr) {
        source = previous->base + previous->size;
        if (diff != nullptr) {
          source += DiffMargin(diff, table);
        }
        const uint32_t compressed = previous->compressedSize;
        if (compressed < previous->size) {
          const uint32_t overlap = previous->overlap;
          source = AlignDownToWord(reinterpret_cast<uintptr_t>(source) + (overlap - compressed + 67)) - overlap + compressed;
        }
      } else {
        source = reinterpret_cast<const uint8_t*>(header) + header->headerSize;
      }
      std::memcpy(target, source, info->overlap);
    }
    previous = info;
  }
}
DETIP_NATIVE(sub_82931F00, ReassembleTables);

// ReassembleSectionBlocks(file): as ReassembleTables, for the section blocks after the last tables block.
void ReassembleSectionBlocks(const assetFile* file) {
  const assetFileHeader* header = file->header;
  const DiffFile* diff = file->diffFile;
  const blockInfo* previous = nullptr;
  for (uint32_t index = 0; index < header->numSectionTypes; index = (index + 1) & 0xFF) {
    const blockInfo* block = &file->allocationTable[index];
    if (block->overlap != 0) {
      uint8_t* target = block->base + block->offset;
      if (diff != nullptr) {
        target += DiffMargin(diff, index + 3);
      }
      if (block->compressedSize < block->size) {
        const uint32_t overlap = block->overlap;
        target = AlignDownToWord(reinterpret_cast<uintptr_t>(target) + (block->size - block->compressedSize + overlap + 67)) - overlap;
      }
      const uint8_t* source;
      uint32_t size;
      uint32_t compressed;
      uint32_t overlap;
      if (previous != nullptr) {
        size = previous->size;
        compressed = previous->compressedSize;
        overlap = previous->overlap;
        source = previous->base + previous->offset + size;
      } else {
        const tablesInfo& last = file->header->tables[file->lastUsedTable];
        size = last.size;
        compressed = last.compressedSize;
        overlap = last.overlap;
        source = last.base + size;
      }
      if (diff != nullptr) {
        source += DiffMargin(diff, index + 2);
      }
      if (compressed < size) {
        source = AlignDownToWord(reinterpret_cast<uintptr_t>(source) + (overlap - compressed + 67)) - overlap + compressed;
      }
      std::memcpy(target, source, block->overlap);
    }
    previous = block;
  }
}
DETIP_NATIVE(sub_82932030, ReassembleSectionBlocks);

// ResizeTables(file): the first tables block reallocated to its size (its new address is not kept: realloc must not
// move it), error 0x8 without a block; the second tables block freed and cleared.
void ResizeTables(assetFile* file) {
  const callbackTableEntry* admin = sectionGetAdminCallbacks();
  const assetFileHeader* header = file->header;
  if (admin->reallocFunc != nullptr) {
    admin->reallocFunc(file->loadHeader.userData, header->tables[0].base, header->tables[0].size);
  }
  if (header->tables[0].base == nullptr) {
    file->loadHeader.error |= kErrorTablesNotResized;
  }
  tablesInfo* second = &file->header->tables[1];
  uint8_t* secondBase = second->base;
  if (secondBase != nullptr) {
    admin->freeFunc(file->loadHeader.userData, secondBase);
  }
  std::memset(static_cast<void*>(second), 0, sizeof(tablesInfo));
}
DETIP_NATIVE(sub_82932198, ResizeTables);

// ResizeSectionBlocks(file): every section block reallocated (in place) to its offset plus its size, which becomes its
// size, where its allocators can; error 0x4 for a block without memory. A type without allocators makes the guest read
// a realloc from guest address 0x14; natively it has none.
void ResizeSectionBlocks(assetFile* file) {
  const assetFileHeader* header = file->header;
  for (uint32_t index = 0; index < header->numSectionTypes; index = (index + 1) & 0xFF) {
    blockInfo* block = &file->allocationTable[index];
    const callbackTableEntry* callbacks = CallbacksFor(file->sectionTypeNames + block->nameOffset);
    const sectionReallocFunc_t resize = callbacks != nullptr ? callbacks->reallocFunc.get() : nullptr;
    if (resize != nullptr) {
      const uint32_t size = block->offset + block->size;
      resize(file->loadHeader.userData, block->base, size);
      block->size = size;
    }
    if (block->base == nullptr) {
      file->loadHeader.error |= kErrorBlockNotResized;
    }
  }
}
DETIP_NATIVE(sub_82932230, ResizeSectionBlocks);

// NeedToByteswap(file): 1 when the file is not in the console's (natively the host's) byte order.
uint32_t NeedToByteswap(const assetFile* file) {
  return ~static_cast<uint32_t>(file->header->byteswapFlags) & 1;
}
DETIP_NATIVE(sub_829322E8, NeedToByteswap);

// ByteswapHeader(file): swaps the header's words (and its section type count, a byte) to the console's order, and
// each table's size and compressed size unless the file already is.
void ByteswapHeader(const assetFile* file) {
  uint8_t* header = reinterpret_cast<uint8_t*>(file->header.get());
  constexpr uint32_t kWords[] = {offsetof(assetFileHeader, headerSize), offsetof(assetFileHeader, headerHash), offsetof(assetFileHeader, numAssets), offsetof(assetFileHeader, numByteswapGroups), offsetof(assetFileHeader, numByteswaps), offsetof(assetFileHeader, numMappedByteswapGroups), offsetof(assetFileHeader, numMappedByteswaps), offsetof(assetFileHeader, numRelocationGroups), offsetof(assetFileHeader, numRelocations), offsetof(assetFileHeader, numMappedRelocationGroups), offsetof(assetFileHeader, numMappedRelocations), offsetof(assetFileHeader, numSections)};
  for (const uint32_t offset : kWords) {
    cpu::cpuSwapEndian(header + offset, 4u);
  }
  cpu::cpuSwapEndian(header + offsetof(assetFileHeader, numSectionTypes), 1u);
  cpu::cpuSwapEndian(header + offsetof(assetFileHeader, sectionTypeNamesBufferLen), 4u);
  for (uint32_t table = 0; table < 2; ++table) {
    if ((file->header->byteswapFlags & 1) != 1) {
      uint8_t* info = header + offsetof(assetFileHeader, tables) + table * sizeof(tablesInfo);
      cpu::cpuSwapEndian(info + offsetof(tablesInfo, size), 4u);
      cpu::cpuSwapEndian(info + offsetof(tablesInfo, compressedSize), 4u);
    }
  }
}
DETIP_NATIVE(sub_82932300, ByteswapHeader);

// sectionRelease(file): frees what the file allocated: its diff file, its section blocks, its tables and itself.
void sectionRelease(assetFile* file) {
  if (file == nullptr) {
    return;
  }
  DiffRelease(file);
  if ((file->loadHeader.loadFlags & kAllocatedBlocks) != 0) {
    for (uint32_t index = 0; index < file->header->numSectionTypes; index = (index + 1) & 0xFF) {
      const blockInfo* block = &file->allocationTable[index];
      if (block->base == nullptr) {
        continue;
      }
      const callbackTableEntry* callbacks = CallbacksFor(file->sectionTypeNames + block->nameOffset);
      if (callbacks != nullptr) {
        callbacks->freeFunc(file->loadHeader.userData, block->base);
      }
    }
  }
  const callbackTableEntry* admin = sectionGetAdminCallbacks();
  if ((file->loadHeader.loadFlags & kAllocatedTables) != 0) {
    admin->freeFunc(file->loadHeader.userData, file->header->tables[0].base);
    uint8_t* second = file->header->tables[1].base;
    if (second != nullptr) {
      admin->freeFunc(file->loadHeader.userData, second);
    }
  }
  if ((file->loadHeader.loadFlags & kOwnsFile) != 0) {
    admin->freeFunc(file->loadHeader.userData, file);
  }
}
DETIP_NATIVE(sub_82932408, sectionRelease);

// AllocateTables(file): byteswaps the header if needed, then allocates each tables block (up to the first empty one)
// from the admin allocator, with room for its size (or the diff's), the part of the load that overlaps it and the
// slack. 1 without an admin allocator (error 0x1000) or when an allocation fails, else 0.
uint32_t AllocateTables(assetFile* file) {
  file->lastUsedTable = 0;
  assetFileHeader* header = file->header;
  const DiffFile* diff = file->diffFile;
  if ((header->byteswapFlags & 1) != 1) {
    ByteswapHeader(file);
  }
  const uint32_t headerSize = header->headerSize;
  const uint32_t sector = file->loadHeader.sectorSize;
  uint32_t overlap = ((headerSize + sector - 1) & ~(sector - 1)) - headerSize;
  const callbackTableEntry* admin = sectionGetAdminCallbacks();
  for (uint32_t table = 0; table < 2; table = (table + 1) & 0xFF) {
    tablesInfo* info = &header->tables[table];
    if (info->size == 0) {
      return 0;
    }
    file->lastUsedTable = static_cast<uint8_t>(table);
    info->overlap = overlap;
    const uint32_t compressed = info->compressedSize;
    const uint32_t fileSector = file->loadHeader.sectorSize;
    const uint32_t loadSize = (compressed - overlap + fileSector - 1) & ~(fileSector - 1);
    info->loadSize = loadSize;
    overlap += loadSize - compressed;
    const uint32_t size = diff != nullptr ? DiffAllocSize(diff, table + 1) : info->size;
    const uint32_t allocationSize = size + overlap + kAllocationSlack;
    const sectionAllocFunc_t alloc = admin->allocFunc;
    if (alloc == nullptr) {
      file->loadHeader.error |= kErrorNoTablesAllocator;
      return 1;
    }
    void* memory = alloc(file->loadHeader.userData, allocationSize);
    info->base = static_cast<uint8_t*>(memory);
    if (memory == nullptr) {
      return 1;
    }
    file->loadHeader.loadFlags |= kAllocatedTables;
  }
  return 0;
}
DETIP_NATIVE(sub_82932520, AllocateTables);

}  // namespace detip::native::section
