// section, native: processing a loaded asset file: checking its version and hash, placing its sections in their
// blocks, byteswapping and relocating them from its tables, and laying its tables out over their loaded blocks.
//
// The byteswaps run under the same flags as the guest's (section_types.h: natively "the console's order" is the
// host's, the files converted at install). The header hash covers the header's bytes, so an install step that swaps a
// header has to hash it again.

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "lib/cpu/endian.h"
#include "lib/hash/elfhash.h"
#include "lib/section/section.h"
#include "core/native.h"

namespace detip::native::section {

namespace {

constexpr char kIdentifier[] = "CAFF";              // 0x82048370: the identifier an asset file starts with (4 bytes)
constexpr char kVersion[] = "07.08.06.0036";        // 0x82048388: the version string it carries (13 bytes)
constexpr uint32_t kIdentifierBytes = 4;
constexpr uint32_t kVersionBytes = 13;
constexpr uint32_t kHeaderBytes = 0x78;             // the header bytes the hash covers

// A relocated slot made to point at pointer. Only 32 bit pointer mode can: the slot is 4 bytes of the file's data,
// which a 64 bit host pointer would overrun. The native program never relocates section files (it reads the installed
// formats, docs/native_install.md), so 64 bit mode stops here rather than corrupt the data after the slot.
void StoreRelocated(sectionRelocatedSlot* slot, [[maybe_unused]] uint8_t* pointer) {
#if DETIP_NATIVE_POINTER_BITS == 32
  slot->pointer = pointer;
#else
  std::fprintf(stderr, "detip native: the 4 byte pointer slot at %p of a section file cannot hold a 64 bit pointer\n", static_cast<void*>(slot));
  std::abort();
#endif
}

uint32_t SectionSize(const assetFile* file, uint32_t section) {
  return file->sectionTable[static_cast<int64_t>(section) - 1].size;
}

void Swap(void* address, uint32_t bytes) {
  cpu::cpuSwapEndian(address, bytes);
}

// The word at address, which the tables do not keep aligned.
uint32_t LoadWord(const char* address) {
  uint32_t value;
  std::memcpy(&value, address, sizeof(value));
  return value;
}

// Each of `count` entries of `stride` bytes from `table`, its fields at `offsets` byteswapped (4 bytes each) in that
// order. The original reads the count again for every entry; nothing the swaps touch can change it.
template <std::size_t N>
void SwapEntries(uint32_t count, void* table, uint32_t stride, const uint32_t (&offsets)[N]) {
  uint8_t* const entries = static_cast<uint8_t*>(table);
  for (uint32_t i = 0; i < count; ++i) {
    for (const uint32_t offset : offsets) {
      Swap(entries + i * stride + offset, 4u);
    }
  }
}

// The blockInfo fields byteswapped, in the original's order: base, nameOffset, poolSection, size, compressedSize.
constexpr uint32_t kBlockInfoSwappedFields[] = {offsetof(blockInfo, base), offsetof(blockInfo, nameOffset), offsetof(blockInfo, poolSection), offsetof(blockInfo, size), offsetof(blockInfo, compressedSize)};

// The _byteswapGroup and _relocationGroup fields byteswapped, in the original's order.
constexpr uint32_t kByteswapGroupSwappedFields[] = {offsetof(_byteswapGroup, section), offsetof(_byteswapGroup, size), offsetof(_byteswapGroup, count), offsetof(_byteswapGroup, stride), offsetof(_byteswapGroup, numItemsToByteswap)};
constexpr uint32_t kRelocationGroupSwappedFields[] = {offsetof(_relocationGroup, sourceSection), offsetof(_relocationGroup, destinationSection), offsetof(_relocationGroup, count)};
constexpr uint32_t kWord[] = {0};

}  // namespace

// DoByteswappingFromTable(file, groups, numGroups, byteswaps, relocationGroups, numRelocationGroups, relocations):
// byteswaps each group's items at every offset its byteswap table entries give, then every relocation entry's
// pointer (4 bytes).
void DoByteswappingFromTable(const assetFile* file, const _byteswapGroup* groups, uint32_t numGroups, const uint32_t* byteswaps, const _relocationGroup* relocationGroups, uint32_t numRelocationGroups, const uint32_t* relocations) {
  for (uint32_t g = 0; g < numGroups; ++g) {
    const _byteswapGroup& group = groups[g];
    uint8_t* const section = FindOffset(file, group.section);
    const uint32_t items = group.numItemsToByteswap;
    const uint32_t size = group.size;
    const uint32_t stride = group.stride;
    for (uint32_t entry = 0; entry < group.count; ++entry, ++byteswaps) {
      uint32_t offset = 0;
      for (uint32_t left = items; left != 0; --left, offset += stride) {
        Swap(section + offset + *byteswaps, size);
      }
    }
  }
  for (uint32_t g = 0; g < numRelocationGroups; ++g) {
    const _relocationGroup& group = relocationGroups[g];
    uint8_t* const section = FindOffset(file, group.sourceSection);
    for (uint32_t entry = 0; entry < group.count; ++entry, ++relocations) {
      Swap(section + *relocations, 4u);
    }
  }
}
DETIP_NATIVE(sub_82933AE0, DoByteswappingFromTable);

// DoRelocationFromTable(file, groups, numGroups, relocations): turns each relocated offset into a pointer into its
// destination section, where the offset lies inside the source section and the value inside the destination. The
// pointer goes into the same 4 bytes (a Ptr, an arena offset), which only 32 bit pointer mode can do (StoreRelocated).
void DoRelocationFromTable(const assetFile* file, const _relocationGroup* groups, uint32_t numGroups, const uint32_t* relocations) {
  for (uint32_t g = 0; g < numGroups; ++g) {
    const _relocationGroup& group = groups[g];
    const uint32_t sourceSection = group.sourceSection;
    const uint32_t destinationSection = group.destinationSection;
    uint8_t* const source = FindOffset(file, sourceSection);
    uint8_t* const destination = FindOffset(file, destinationSection);
    const uint32_t destinationSize = SectionSize(file, destinationSection);
    const uint32_t sourceSize = SectionSize(file, sourceSection);
    for (uint32_t entry = 0; entry < group.count; ++entry, ++relocations) {
      const uint32_t offset = *relocations;
      if (!(offset < sourceSize)) {
        continue;
      }
      sectionRelocatedSlot* slot = reinterpret_cast<sectionRelocatedSlot*>(source + offset);
      const uint32_t value = slot->offset;
      if (value < destinationSize) {
        StoreRelocated(slot, destination + value);
      }
    }
  }
}
DETIP_NATIVE(sub_82933BF8, DoRelocationFromTable);

// CheckVersion(objectFile): 0 when the header is good; 1 for a wrong identifier, 2 for a wrong version, 3 when the
// diff file's version differs, 4 when the header hash does not match (hashed with its hash field 0, which a mismatch
// leaves 0). The hash field is put back in the console's byte order.
uint32_t CheckVersion(const assetFile* objectFile) {
  assetFileHeader* header = objectFile->header;
  if (std::strncmp(header->identifier, kIdentifier, kIdentifierBytes) != 0) {
    return 1;
  }
  if (std::strncmp(header->versionString, kVersion, kVersionBytes) != 0) {
    return 2;
  }
  const DiffFile* diff = objectFile->diffFile;
  if (diff != nullptr && std::strncmp(header->versionString, diff->header->assetVersionString, kVersionBytes) != 0) {
    return 3;
  }
  uint32_t hash = header->headerHash;
  if (NeedToByteswap(objectFile) != 0) {
    Swap(&hash, 4u);
  }
  header->headerHash = 0;
  const uint32_t computed = hash::hashElfHashMemory(header, kHeaderBytes);
  const uint32_t expected = hash;
  if (computed != expected) {
    return 4;
  }
  objectFile->header->headerHash = expected;
  if (NeedToByteswap(objectFile) != 0) {
    Swap(&hash, 4u);
  }
  return 0;
}
DETIP_NATIVE(sub_82933CB8, CheckVersion);

// ProcessObjectFile(objectFile): every section's start moved from its offset in its block to its address, then the
// file byteswapped (when it is not in the console's order) and relocated, its raw tables first, then its mapped ones.
void ProcessObjectFile(assetFile* objectFile) {
  for (uint32_t i = 0; i < objectFile->header->numSections; ++i) {
    _section* section = &objectFile->sectionTable[i];
    const blockInfo* block = &objectFile->allocationTable[static_cast<int64_t>(section->sectionType) - 1];
    section->start = block->base.get() + block->offset + section->startOffset;
  }
  if (NeedToByteswap(objectFile) != 0) {
    objectFile->rawByteswapped = 1;
    objectFile->mapByteswapped = 1;
    const assetFileHeader* header = objectFile->header;
    DoByteswappingFromTable(objectFile, objectFile->byteswapGroupTable, header->numByteswapGroups, objectFile->byteswapTable, objectFile->relocationGroupTable, header->numRelocationGroups, objectFile->relocationTable);
    header = objectFile->header;
    DoByteswappingFromTable(objectFile, objectFile->mappedByteswapGroupTable, header->numMappedByteswapGroups, objectFile->mappedByteswapTable, objectFile->mappedRelocationGroupTable, header->numMappedRelocationGroups, objectFile->mappedRelocationTable);
  }
  objectFile->rawRelocated = 1;
  objectFile->mapRelocated = 1;
  DoRelocationFromTable(objectFile, objectFile->relocationGroupTable, objectFile->header->numRelocationGroups, objectFile->relocationTable);
  DoRelocationFromTable(objectFile, objectFile->mappedRelocationGroupTable, objectFile->header->numMappedRelocationGroups, objectFile->mappedRelocationTable);
}
DETIP_NATIVE(sub_82933DE0, ProcessObjectFile);

// ProcessTables(file, process): the file's tables laid out over their loaded blocks. The first tables block (past the
// diff's margin when a diff is loading and the tables are not processed yet) holds the block infos and the section type
// names; they are byteswapped when the file needs it. With process set, the second block's string buffer, symbol file
// name and section table are found from their lengths, the byteswap and relocation tables from the header's counts, all
// byteswapped when the file needs it, and the pool's asset is taken from the first section type with a pool section.
void ProcessTables(assetFile* file, uint32_t process) {
  uint8_t* tables = file->header->tables[0].base;
  const DiffFile* diff = file->diffFile;
  if (diff != nullptr && (process & 0xFF) == 0) {
    uint32_t margin = 0;
    DiffGetMargin(diff, 1u, &margin);
    tables += margin;
  }
  file->allocationTable = reinterpret_cast<blockInfo*>(tables);
  file->sectionTypeNames = reinterpret_cast<char*>(tables + file->header->numSectionTypes * static_cast<uint32_t>(sizeof(blockInfo)));
  if (NeedToByteswap(file) != 0) {
    for (uint32_t t = 0; t < file->header->numSectionTypes; ++t) {
      uint8_t* info = reinterpret_cast<uint8_t*>(&file->allocationTable[t]);
      for (const uint32_t field : kBlockInfoSwappedFields) {
        Swap(info + field, 4u);
      }
    }
  }
  if ((process & 0xFF) == 0) {
    return;
  }

  // The second part of the tables: the string buffer, the symbol file name, then the section table.
  char* cursor = file->sectionTypeNames + file->header->sectionTypeNamesBufferLen;
  file->stringBufferLength = LoadWord(cursor);
  if (NeedToByteswap(file) != 0) {
    Swap(&file->stringBufferLength, 4u);
  }
  const uint32_t stringLength = file->stringBufferLength;
  if (stringLength != 0) {
    file->stringBufferOffsetTable = reinterpret_cast<uint32_t*>(cursor + 4);
    char* buffer = cursor + 4 + (file->header->numAssets << 2);
    file->stringBuffer = buffer;
    cursor = buffer + stringLength;
  } else {
    cursor += 4;
    file->stringBuffer = nullptr;
    file->stringBufferOffsetTable = nullptr;
  }
  file->symbolFileNameLength = LoadWord(cursor);
  if (NeedToByteswap(file) != 0) {
    Swap(&file->symbolFileNameLength, 4u);
  }
  const uint32_t symbolLength = file->symbolFileNameLength;
  if (symbolLength != 0) {
    file->symbolFileName = cursor + 4;
    file->sectionTable = reinterpret_cast<_section*>(cursor + 4 + symbolLength);
  } else {
    file->symbolFileName = nullptr;
    file->sectionTable = reinterpret_cast<_section*>(cursor + 4);
  }

  // The byteswap and relocation tables follow one another in the second tables block.
  const assetFileHeader* header = file->header;
  uint8_t* table = header->tables[1].base;
  file->byteswapGroupTable = reinterpret_cast<_byteswapGroup*>(table);
  table += header->numByteswapGroups * static_cast<uint32_t>(sizeof(_byteswapGroup));
  file->byteswapTable = reinterpret_cast<uint32_t*>(table);
  table += header->numByteswaps << 2;
  file->mappedByteswapGroupTable = reinterpret_cast<_byteswapGroup*>(table);
  table += header->numMappedByteswapGroups * static_cast<uint32_t>(sizeof(_byteswapGroup));
  file->mappedByteswapTable = reinterpret_cast<uint32_t*>(table);
  table += header->numMappedByteswaps << 2;
  file->relocationGroupTable = reinterpret_cast<_relocationGroup*>(table);
  table += header->numRelocationGroups * static_cast<uint32_t>(sizeof(_relocationGroup));
  file->relocationTable = reinterpret_cast<uint32_t*>(table);
  table += header->numRelocations << 2;
  file->mappedRelocationGroupTable = reinterpret_cast<_relocationGroup*>(table);
  table += header->numMappedRelocationGroups * static_cast<uint32_t>(sizeof(_relocationGroup));
  file->mappedRelocationTable = reinterpret_cast<uint32_t*>(table);

  if (NeedToByteswap(file) != 0) {
    if (file->stringBufferOffsetTable != nullptr) {
      SwapEntries(header->numAssets, file->stringBufferOffsetTable, 4, kWord);
    }
    for (uint32_t i = 0; i < header->numSections; ++i) {
      _section* section = &file->sectionTable[i];
      Swap(&section->asset, 4u);
      Swap(&section->sectionType, 1u);
      Swap(&section->size, 4u);
      Swap(&section->startOffset, 4u);
    }
    SwapEntries(header->numByteswapGroups, file->byteswapGroupTable, sizeof(_byteswapGroup), kByteswapGroupSwappedFields);
    SwapEntries(header->numByteswaps, file->byteswapTable, 4, kWord);
    SwapEntries(header->numMappedByteswapGroups, file->mappedByteswapGroupTable, sizeof(_byteswapGroup), kByteswapGroupSwappedFields);
    SwapEntries(header->numMappedByteswaps, file->mappedByteswapTable, 4, kWord);
    SwapEntries(header->numRelocationGroups, file->relocationGroupTable, sizeof(_relocationGroup), kRelocationGroupSwappedFields);
    SwapEntries(header->numRelocations, file->relocationTable, 4, kWord);
    SwapEntries(header->numMappedRelocationGroups, file->mappedRelocationGroupTable, sizeof(_relocationGroup), kRelocationGroupSwappedFields);
    SwapEntries(header->numMappedRelocations, file->mappedRelocationTable, 4, kWord);
  }

  // The pool's asset: the asset of the first section type's pool section.
  file->poolAssetIndex = 0;
  for (uint32_t t = 0; t < file->header->numSectionTypes; ++t) {
    const uint32_t poolSection = file->allocationTable[t].poolSection;
    if (poolSection != 0) {
      file->poolAssetIndex = file->sectionTable[static_cast<int64_t>(poolSection) - 1].asset;
      return;
    }
  }
}
DETIP_NATIVE(sub_82933488, ProcessTables);

}  // namespace detip::native::section
