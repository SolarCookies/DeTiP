// async, native: loading asset files through IO callbacks, asynchronously through a load instance's callbacks or
// synchronously through the registered sync ones: the entry points, the shared start of a load and its error path,
// and the stages that follow: the file opened, the header read and checked, the tables read and decompressed, the
// sections read and decompressed, the file processed.
//
// An asynchronous IO callback is handed the stage it resumes (sectionResumeLoad) and the file; a synchronous one is
// called with those null and its result goes on to the next stage at once (section_types.h).

#include <cstdint>
#include <cstring>

#include "lib/section/section.h"
#include "core/native.h"

namespace detip::native::section {

namespace {

// Compressed data is read to the end of its block less its size, plus this, rounded down to a word.
constexpr uint32_t kCompressedSlack = 67;

// The diff blocks of the tables are 1 and 2, those of the section types 3 on (DiffGetMargin's index).
constexpr uint32_t kFirstTablesDiffBlock = 1;
constexpr uint32_t kFirstSectionDiffBlock = 3;

// The identifiers a file starts with: an asset file's and a diff file's (4 bytes each).
constexpr char kAssetFileIdentifier[] = "CAFF";  // 0x82048370
constexpr char kDiffFileIdentifier[] = "CAFD";   // 0x82048368
constexpr uint32_t kIdentifierBytes = 4;

// The bytes of the asset file header, read first, rounded up to the sector size.
constexpr uint32_t kFileHeaderBytes = 0x78;

// loadFlags bits of a load request.
constexpr uint32_t kAsyncLoad = 0x2;
constexpr uint32_t kDecompressWhileReading = 0x1000;

// SectionLoadHeader.error bits.
constexpr uint32_t kErrorUnknownFile = 0x1;
constexpr uint32_t kErrorNoFile = 0x2;
constexpr uint32_t kErrorNotOpened = 0x10;
constexpr uint32_t kErrorHeaderNotRead = 0x20;
constexpr uint32_t kErrorCloseFailed = 0x400;

constexpr uint32_t kErrorBlocksNotAllocated = 0x4;
constexpr uint32_t kErrorTablesNotAllocated = 0x8;
constexpr uint32_t kErrorTablesNotRead = 0x40;
constexpr uint32_t kErrorTablesNotDecompressed = 0x80;
constexpr uint32_t kErrorSectionNotRead = 0x100;
constexpr uint32_t kErrorSectionNotDecompressed = 0x200;

// loadFlags: the header has been read; the sections are decompressed; the file is loaded and processed.
constexpr uint32_t kHeaderRead = 0x4;
constexpr uint32_t kHeaderChecked = 0x8;
constexpr uint32_t kTablesRead = 0x40;
constexpr uint32_t kTablesDecompressed = 0x80;
constexpr uint32_t kSectionsRead = 0x200;
constexpr uint32_t kSectionsDecompressed = 0x400;
constexpr uint32_t kFileLoaded = 0x801;

// A load stage of an asset file.
using LoadStage = uint32_t (*)(sectionLoadInstance* loadInstance, assetFile* file, int32_t error);

// The user reference the IO callbacks of a file are handed: its diff user reference, else its allocators'.
void* IOReference(const assetFile* file) {
  void* diffReference = file->diffUserReference;
  return diffReference != nullptr ? diffReference : file->loadHeader.userData.get();
}

// The load flags and sector size of a load: decompressing while reading when the loader can and the sector size is at
// most 1 byte, which also becomes 1.
void LoadSettings(const sectionLoadInstance* io, uint32_t sectorSize, uint32_t baseFlags, uint32_t* flags, uint32_t* sector) {
  *flags = baseFlags;
  if (io->readDecompressCallback != nullptr && !(sectorSize > 1)) {
    *flags = baseFlags | kDecompressWhileReading;
  }
  *sector = sectorSize < 1 ? 1 : sectorSize;
}

// The load ended through ErrorHandler with the file's callback.
uint32_t Fail(sectionLoadInstance* loadInstance, assetFile* file) {
  return ErrorHandler(loadInstance, file, file->loadHeader.callback);
}

// The room DiffGetMargin gives diff block `index`.
uint32_t DiffMargin(const DiffFile* diff, uint32_t index) {
  uint32_t margin = 0;
  DiffGetMargin(diff, index, &margin);
  return margin;
}

// address with its low two bits cleared.
uint8_t* AlignDownToWord(uintptr_t address) {
  return reinterpret_cast<uint8_t*>(address & ~static_cast<uintptr_t>(3));
}

// The file closed and its load counted as finished: an async one through the load instance, a sync one through the
// sync IO, where a failed close adds error 0x400.
void CloseFile(sectionLoadInstance* loadInstance, assetFile* file) {
  if ((file->loadHeader.loadFlags & kAsyncLoad) != 0) {
    const sectionCloseFunc_t close = loadInstance->closeCallback;
    if (close != nullptr) {
      close(file->loadHeader.userData);
    }
    --loadInstance->pendingLoads;
    return;
  }
  sectionLoadInstance* io = sectionGetSyncIO();
  const sectionCloseFunc_t close = io->closeCallback;
  if (close != nullptr && close(file->loadHeader.userData) != 0) {
    file->loadHeader.error |= kErrorCloseFailed;
  }
  --io->pendingLoads;
}

// A block read from the file pointer (which moves on by its load size) to target: through the load instance's IO for
// an async load (its result reaching Next later), else through the sync IO's, whose result goes on to Next now.
// Decompressed while reading when asked, with the block's uncompressed size. The result of Next, 0 for an async load.
template <LoadStage Next>
uint32_t ReadBlock(sectionLoadInstance* loadInstance, assetFile* file, uint32_t loadSize, uint8_t* target, bool whileReading, uint32_t size) {
  const uint32_t position = file->loadHeader.filePointer;
  const uint32_t flags = file->loadHeader.loadFlags;
  void* reference = file->loadHeader.userData;
  file->loadHeader.filePointer = position + loadSize;
  if ((flags & kAsyncLoad) != 0) {
    const sectionResumeFunc_t next = &sectionResumeLoad<assetFile, Next>;
    if (whileReading) {
      loadInstance->readDecompressCallback(reference, position, loadSize, target, size, next, file);
    } else {
      loadInstance->readCallback(reference, position, loadSize, target, next, file);
    }
    return 0;
  }
  int32_t read;
  if (whileReading) {
    read = sectionGetSyncIO()->readDecompressCallback(reference, position, loadSize, target, size, nullptr, nullptr);
  } else {
    read = sectionGetSyncIO()->readCallback(reference, position, loadSize, target, nullptr, nullptr);
  }
  return Next(loadInstance, file, read);
}

// A compressed block decompressed from source into target: through the load instance's decompress callback for an
// async load (finishing in Next later; true), else through the sync IO's, its error into *decompressed (false). A
// load instance without a decompress callback leaves the block undecompressed with no error.
template <LoadStage Next>
bool Decompress(sectionLoadInstance* loadInstance, assetFile* file, const uint8_t* source, uint32_t compressed, uint8_t* target, uint32_t size, int32_t* decompressed) {
  if ((file->loadHeader.loadFlags & kAsyncLoad) != 0) {
    const sectionDecompressFunc_t decompress = loadInstance->decompressCallback;
    if (decompress != nullptr) {
      decompress(file->loadHeader.userData, source, compressed, target, size, &sectionResumeLoad<assetFile, Next>, file);
      return true;
    }
    return false;
  }
  const sectionDecompressFunc_t decompress = sectionGetSyncIO()->decompressCallback;
  if (decompress != nullptr) {
    *decompressed = decompress(file->loadHeader.userData, source, compressed, target, size, nullptr, nullptr);
  }
  return false;
}

}  // namespace

// sectionAsyncIORegisterCallbacks(loadInstance, openCallback, readCallback, decompressCallback, closeCallback,
// readDecompressCallback): the load instance's IO callbacks, unless it has loads in flight.
void sectionAsyncIORegisterCallbacks(sectionLoadInstance* loadInstance, sectionOpenFunc_t openCallback, sectionReadFunc_t readCallback, sectionDecompressFunc_t decompressCallback, sectionCloseFunc_t closeCallback, sectionReadDecompressFunc_t readDecompressCallback) {
  if (loadInstance->pendingLoads != 0) {
    return;
  }
  loadInstance->openCallback = openCallback;
  loadInstance->readCallback = readCallback;
  loadInstance->decompressCallback = decompressCallback;
  loadInstance->closeCallback = closeCallback;
  loadInstance->readDecompressCallback = readDecompressCallback;
}
DETIP_NATIVE(sub_82930AE0, sectionAsyncIORegisterCallbacks);

// sectionSyncIORegisterCallbacks(openCallback, readCallback, decompressCallback, closeCallback,
// readDecompressCallback): the sync IO callbacks, unless sync loads are in flight.
void sectionSyncIORegisterCallbacks(sectionOpenFunc_t openCallback, sectionReadFunc_t readCallback, sectionDecompressFunc_t decompressCallback, sectionCloseFunc_t closeCallback, sectionReadDecompressFunc_t readDecompressCallback) {
  sectionLoadInstance* io = sectionGetSyncIO();
  if (io->pendingLoads != 0) {
    return;
  }
  io->openCallback = openCallback;
  io->readCallback = readCallback;
  io->decompressCallback = decompressCallback;
  io->closeCallback = closeCallback;
  io->readDecompressCallback = readDecompressCallback;
}
DETIP_NATIVE(sub_82930B08, sectionSyncIORegisterCallbacks);

// ErrorHandler(loadInstance, loadHeader, callback): ends a failed load: closes the file (an async one through the
// load instance, a sync one through the sync IO unless it never opened, a failed close adding error 0x400), counts the
// load as finished, releases the file, and reports the error to callback. Returns the error (2 without a file).
uint32_t ErrorHandler(sectionLoadInstance* loadInstance, assetFile* loadHeader, sectionLoadCallback_t callback) {
  uint32_t error = kErrorNoFile;
  void* reference = nullptr;
  if (loadHeader != nullptr) {
    error = loadHeader->loadHeader.error;
    reference = IOReference(loadHeader);
    if ((loadHeader->loadHeader.loadFlags & kAsyncLoad) != 0) {
      const sectionCloseFunc_t close = loadInstance->closeCallback;
      if (close != nullptr) {
        close(loadHeader->loadHeader.userData);
      }
      --loadInstance->pendingLoads;
    } else {
      sectionLoadInstance* io = sectionGetSyncIO();
      if ((error & kErrorNotOpened) == 0) {
        const sectionCloseFunc_t close = io->closeCallback;
        if (close != nullptr && close(loadHeader->loadHeader.userData) != 0) {
          error |= kErrorCloseFailed;
        }
      }
      --io->pendingLoads;
    }
    sectionRelease(loadHeader);
  }
  if (callback != nullptr) {
    callback(nullptr, reference, error);
  }
  return error;
}
DETIP_NATIVE(sub_82930B50, ErrorHandler);

// UnifiedLoad(loadInstance, assetFilename, callback, userReference, newFile, loadFlags, sectorSize, diffLoad): starts a
// load: a new asset file (a diff load reuses *newFile), its diff user reference asked for unless it is a diff load,
// then the file opened through the async or the sync IO and handed to PostFileOpenCallback. A failed HeaderInit goes
// to ErrorHandler.
uint32_t UnifiedLoad(sectionLoadInstance* loadInstance, const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t loadFlags, uint32_t sectorSize, uint8_t diffLoad) {
  void* diffReference = nullptr;
  if (diffLoad == 0) {
    const sectionDiffReferenceFunc_t ask = sectionDiffReferenceCallback();
    if (ask != nullptr) {
      ask(userReference, &diffReference);
    }
  }
  Ptr<assetFile> fileLocal = diffLoad != 0 ? *newFile : Ptr<assetFile>(nullptr);
  if (HeaderInit(assetFilename, callback, userReference, &fileLocal, loadFlags, sectorSize) != 0) {
    return ErrorHandler(loadInstance, fileLocal, callback);
  }
  assetFile* file = fileLocal;
  *newFile = file;
  file->diffUserReference = diffReference;
  void* reference = IOReference(file);
  if ((file->loadHeader.loadFlags & kAsyncLoad) != 0) {
    const sectionOpenFunc_t open = loadInstance->openCallback;
    if (open != nullptr) {
      open(reference, file->loadHeader.filename, &sectionResumeLoad<assetFile, PostFileOpenCallback>, file);
      return 0;
    }
    return PostFileOpenCallback(loadInstance, file, 0);
  }
  const sectionOpenFunc_t open = sectionGetSyncIO()->openCallback;
  int32_t handle = 0;
  if (open != nullptr) {
    handle = open(reference, file->loadHeader.filename, nullptr, nullptr);
  }
  return PostFileOpenCallback(loadInstance, fileLocal, handle);
}
DETIP_NATIVE(sub_829318D0, UnifiedLoad);

// sectionSyncIOLoad(assetFilename, callback, userReference, newFile, sectorSize): loads an asset file through the sync
// IO.
uint32_t sectionSyncIOLoad(const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t sectorSize) {
  sectionLoadInstance* io = sectionGetSyncIO();
  ++io->pendingLoads;
  uint32_t flags;
  uint32_t sector;
  LoadSettings(io, sectorSize, 0, &flags, &sector);
  return UnifiedLoad(nullptr, assetFilename, callback, userReference, newFile, flags, sector, 0);
}
DETIP_NATIVE(sub_82931A30, sectionSyncIOLoad);

// sectionAsyncIOLoad(loadInstance, assetFilename, callback, userReference, newFile, sectorSize): loads an asset file
// through the load instance's IO, asynchronously.
uint32_t sectionAsyncIOLoad(sectionLoadInstance* loadInstance, const char* assetFilename, sectionLoadCallback_t callback, void* userReference, Ptr<assetFile>* newFile, uint32_t sectorSize) {
  ++loadInstance->pendingLoads;
  uint32_t flags;
  uint32_t sector;
  LoadSettings(loadInstance, sectorSize, kAsyncLoad, &flags, &sector);
  return UnifiedLoad(loadInstance, assetFilename, callback, userReference, newFile, flags, sector, 0);
}
DETIP_NATIVE(sub_82931A90, sectionAsyncIOLoad);

// PostFileOpenCallback(loadInstance, file, openError): the file opened (openError nonzero adds error 0x10, and any
// error ends the load through ErrorHandler); the header's first sectors read into file->header at the file pointer,
// which moves on. An async load hands its read PostHeaderLoadCallback and returns 0; a sync one reads at once and goes
// on to PostHeaderLoadCallback with the read's result.
uint32_t PostFileOpenCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t openError) {
  if (openError != 0) {
    file->loadHeader.error |= kErrorNotOpened;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  void* reference = IOReference(file);
  const uint32_t sector = file->loadHeader.sectorSize;
  const uint32_t position = file->loadHeader.filePointer;
  const uint32_t size = (sector + (kFileHeaderBytes - 1)) & ~(sector - 1);
  file->loadHeader.filePointer = size + position;
  assetFileHeader* header = file->header;
  if ((file->loadHeader.loadFlags & kAsyncLoad) != 0) {
    loadInstance->readCallback(reference, position, size, header, &sectionResumeLoad<assetFile, PostHeaderLoadCallback>, file);
    return 0;
  }
  const int32_t read = sectionGetSyncIO()->readCallback(reference, position, size, header, nullptr, nullptr);
  return PostHeaderLoadCallback(loadInstance, file, read);
}
DETIP_NATIVE(sub_829317F8, PostFileOpenCallback);

// PostHeaderLoadCallback(loadInstance, file, readError): the header read (readError nonzero adds error 0x20); an asset
// file ("CAFF") goes on to PostAssetFileHeaderLoad, a diff file ("CAFD") to PostDiffFileHeaderLoad, anything else ends
// with error 1. Errors end the load through ErrorHandler.
uint32_t PostHeaderLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError) {
  if (readError != 0) {
    file->loadHeader.error |= kErrorHeaderNotRead;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kHeaderRead;
  if (std::strncmp(file->header->identifier, kAssetFileIdentifier, kIdentifierBytes) == 0) {
    return PostAssetFileHeaderLoad(loadInstance, file);
  }
  if (std::strncmp(file->header->identifier, kDiffFileIdentifier, kIdentifierBytes) == 0) {
    return PostDiffFileHeaderLoad(loadInstance, file);
  }
  file->loadHeader.error |= kErrorUnknownFile;
  return Fail(loadInstance, file);
}
DETIP_NATIVE(sub_82931710, PostHeaderLoadCallback);

// PostAssetFileHeaderLoad(loadInstance, file): the asset file's header checked (error 1 when its version is wrong),
// the tables allocated (error 8 when they cannot be), then each tables block with data read from the file pointer like
// the sections after them, finishing in PostTablesLoadCallback; with none to read, straight on to it.
uint32_t PostAssetFileHeaderLoad(sectionLoadInstance* loadInstance, assetFile* file) {
  const DiffFile* diff = file->diffFile;
  uint32_t result = 0;
  if (CheckVersion(file) != 0) {
    file->loadHeader.error |= kErrorUnknownFile;
  } else {
    file->loadHeader.loadFlags |= kHeaderChecked;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  if (AllocateTables(file) != 0) {
    file->loadHeader.error |= kErrorTablesNotAllocated;
    return Fail(loadInstance, file);
  }
  file->numUnprocessedTables = 0;
  for (const tablesInfo& table : file->header->tables) {
    if (table.loadSize != 0) {
      ++file->numUnprocessedTables;
    }
  }
  if (file->numUnprocessedTables == 0) {
    file->numUnprocessedTables = 1;
    return PostTablesLoadCallback(loadInstance, file, 0);
  }
  for (uint32_t i = 0; i < 2; ++i) {
    const tablesInfo& table = file->header->tables[i];
    const uint32_t loadSize = table.loadSize;
    if (loadSize == 0) {
      continue;
    }
    const bool whileReading = (file->loadHeader.loadFlags & kDecompressWhileReading) != 0 && table.compressedSize < table.size;
    uint8_t* target = table.base + table.overlap;
    if (diff != nullptr) {
      target += DiffMargin(diff, i + kFirstTablesDiffBlock);
    }
    if (table.compressedSize < table.size && !whileReading) {
      target = AlignDownToWord(reinterpret_cast<uintptr_t>(target) + ((table.size - table.compressedSize) + kCompressedSlack));
    }
    const bool async = (file->loadHeader.loadFlags & kAsyncLoad) != 0;
    const uint32_t read = ReadBlock<PostTablesLoadCallback>(loadInstance, file, loadSize, target, whileReading, table.size);
    if (!async) {
      result = read;
    }
  }
  return result;
}
DETIP_NATIVE(sub_829314B8, PostAssetFileHeaderLoad);

// PostTablesLoadCallback(loadInstance, file, readError): one tables block read (readError nonzero adds error 0x40).
// Once both are in: the tables reassembled, then each compressed one decompressed from where it was read (the end of
// its block, past a diff's margin) into place, through the load instance's decompress callback (async, finishing in
// PostTablesDecompressCallback) or the sync IO's; with nothing to decompress, or when the file decompressed while
// reading, straight on to PostTablesDecompressCallback.
uint32_t PostTablesLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError) {
  const DiffFile* diff = file->diffFile;
  uint32_t result = 0;
  if (readError != 0) {
    file->loadHeader.error |= kErrorTablesNotRead;
  }
  --file->numUnprocessedTables;
  if (file->numUnprocessedTables != 0) {
    return file->loadHeader.error;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kTablesRead;
  ReassembleTables(file);
  file->numUnprocessedTables = 0;
  const assetFileHeader* header = file->header;
  if (header->compression != 0) {
    for (const tablesInfo& table : header->tables) {
      if (table.compressedSize < table.size) {
        ++file->numUnprocessedTables;
      }
    }
  }
  if (file->numUnprocessedTables == 0 || (file->loadHeader.loadFlags & kDecompressWhileReading) != 0) {
    ++file->numUnprocessedTables;
    return PostTablesDecompressCallback(loadInstance, file, 0);
  }
  for (uint32_t i = 0; i < 2; ++i) {
    const tablesInfo& table = file->header->tables[i];
    const uint32_t compressed = table.compressedSize;
    const uint32_t size = table.size;
    if (!(compressed < size)) {
      continue;
    }
    uint8_t* target = table.base;
    const uint32_t overlap = table.overlap;
    const uint8_t* source = AlignDownToWord(reinterpret_cast<uintptr_t>(target) + (overlap + size - compressed + kCompressedSlack)) - overlap;
    if (diff != nullptr) {
      const uint32_t margin = DiffMargin(diff, i + kFirstTablesDiffBlock);
      source += margin;
      target += margin;
    }
    int32_t decompressed = 0;
    if (Decompress<PostTablesDecompressCallback>(loadInstance, file, source, compressed, target, size, &decompressed)) {
      continue;
    }
    result = PostTablesDecompressCallback(loadInstance, file, decompressed);
  }
  return result;
}
DETIP_NATIVE(sub_829312A8, PostTablesLoadCallback);

// PostTablesDecompressCallback(loadInstance, file, decompressError): one tables block decompressed (decompressError
// nonzero adds error 0x80). Once both are: the tables processed (unless a diff file will patch them first), the section
// blocks allocated (error 4 when they cannot be), then each section type's block read from the file pointer, which
// moves on: compressed data to the end of the block less its size, decompressed while reading when the file asked for
// it, through the load instance's IO (async, finishing in PostSectionLoadCallback) or the sync IO's. With no blocks to
// read, straight on to PostSectionLoadCallback.
uint32_t PostTablesDecompressCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t decompressError) {
  const DiffFile* diff = file->diffFile;
  uint32_t result = 0;
  if (decompressError != 0) {
    file->loadHeader.error |= kErrorTablesNotDecompressed;
  }
  --file->numUnprocessedTables;
  if (file->numUnprocessedTables != 0) {
    return file->loadHeader.error;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kTablesDecompressed;
  ProcessTables(file, diff == nullptr ? 1u : 0u);
  if (AllocateSectionBlocks(file) != 0) {
    file->loadHeader.error |= kErrorBlocksNotAllocated;
    return Fail(loadInstance, file);
  }
  file->numUnprocessedAllocationBlocks = 0;
  for (uint32_t i = 0; i < file->header->numSectionTypes; ++i) {
    if (file->allocationTable[i].loadSize != 0) {
      ++file->numUnprocessedAllocationBlocks;
    }
  }
  if (file->numUnprocessedAllocationBlocks == 0) {
    file->numUnprocessedAllocationBlocks = 1;
    return PostSectionLoadCallback(loadInstance, file, 0);
  }
  for (uint32_t i = 0; i < file->header->numSectionTypes; ++i) {
    const blockInfo* info = &file->allocationTable[i];
    const uint32_t loadSize = info->loadSize;
    if (loadSize == 0) {
      continue;
    }
    const bool whileReading = (file->loadHeader.loadFlags & kDecompressWhileReading) != 0 && info->compressedSize < info->size;
    uint8_t* target = info->base + info->offset + info->overlap;
    if (diff != nullptr) {
      target += DiffMargin(diff, i + kFirstSectionDiffBlock);
    }
    if (info->compressedSize < info->size && !whileReading) {
      target = AlignDownToWord(reinterpret_cast<uintptr_t>(target) + ((info->size - info->compressedSize) + kCompressedSlack));
    }
    const bool async = (file->loadHeader.loadFlags & kAsyncLoad) != 0;
    const uint32_t read = ReadBlock<PostSectionLoadCallback>(loadInstance, file, loadSize, target, whileReading, info->size);
    if (!async) {
      result = read;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82931008, PostTablesDecompressCallback);

// PostSectionLoadCallback(loadInstance, file, readError): one section block read (readError nonzero adds error 0x100).
// Once all are in: the blocks reassembled, then each compressed one decompressed from where it was read into place
// (past a diff's margin), through the load instance's decompress callback (async, finishing in
// PostSectionDecompressCallback) or the sync IO's; with nothing to decompress, or when the file decompressed while
// reading, straight on to PostSectionDecompressCallback.
uint32_t PostSectionLoadCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t readError) {
  const DiffFile* diff = file->diffFile;
  uint32_t result = 0;
  if (readError != 0) {
    file->loadHeader.error |= kErrorSectionNotRead;
  }
  --file->numUnprocessedAllocationBlocks;
  if (file->numUnprocessedAllocationBlocks != 0) {
    return file->loadHeader.error;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kSectionsRead;
  ReassembleSectionBlocks(file);
  file->numUnprocessedAllocationBlocks = 0;
  const assetFileHeader* header = file->header;
  if (header->compression != 0) {
    for (uint32_t i = 0; i < header->numSectionTypes; ++i) {
      const blockInfo* info = &file->allocationTable[i];
      if (info->compressedSize < info->size) {
        ++file->numUnprocessedAllocationBlocks;
      }
    }
  }
  if (file->numUnprocessedAllocationBlocks == 0 || (file->loadHeader.loadFlags & kDecompressWhileReading) != 0) {
    ++file->numUnprocessedAllocationBlocks;
    return PostSectionDecompressCallback(loadInstance, file, 0);
  }
  for (uint32_t i = 0; i < header->numSectionTypes; ++i) {
    const blockInfo* info = &file->allocationTable[i];
    const uint32_t compressed = info->compressedSize;
    const uint32_t size = info->size;
    if (!(compressed < size)) {
      continue;
    }
    uint8_t* const block = info->base;
    const uint32_t offset = info->offset;
    const uint32_t overlap = info->overlap;
    uint8_t* target = block + offset;
    const uint8_t* source = AlignDownToWord(reinterpret_cast<uintptr_t>(block) + (offset + overlap + size - compressed + kCompressedSlack)) - overlap;
    if (diff != nullptr) {
      const uint32_t margin = DiffMargin(diff, i + kFirstSectionDiffBlock);
      source += margin;
      target += margin;
    }
    int32_t decompressed = 0;
    if (Decompress<PostSectionDecompressCallback>(loadInstance, file, source, compressed, target, size, &decompressed)) {
      continue;
    }
    result = PostSectionDecompressCallback(loadInstance, file, decompressed);
  }
  return result;
}
DETIP_NATIVE(sub_82930DC0, PostSectionLoadCallback);

// PostSectionDecompressCallback(loadInstance, file, decompressError): one section block decompressed
// (decompressError nonzero adds error 0x200). Once the last one is in: the diff file applied (when there is one), the
// file processed, closed and its load counted as finished (a failed sync close adds error 0x400), then its tables and
// blocks shrunk to size, its asset iterator reset, its diff file released and its callback told. The file's error
// (ErrorHandler's on an error).
uint32_t PostSectionDecompressCallback(sectionLoadInstance* loadInstance, assetFile* file, int32_t decompressError) {
  if (decompressError != 0) {
    file->loadHeader.error |= kErrorSectionNotDecompressed;
  }
  --file->numUnprocessedAllocationBlocks;
  if (file->numUnprocessedAllocationBlocks != 0) {
    return file->loadHeader.error;
  }
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kSectionsDecompressed;
  if (file->diffFile != nullptr) {
    ApplyDiffFile(file);
  }
  ProcessObjectFile(file);
  CloseFile(loadInstance, file);
  if (file->loadHeader.error != 0) {
    return Fail(loadInstance, file);
  }
  file->loadHeader.loadFlags |= kFileLoaded;
  ResizeTables(file);
  ResizeSectionBlocks(file);
  sectionResetAssetIterator(file);
  DiffRelease(file);
  const sectionLoadCallback_t callback = file->loadHeader.callback;
  if (callback != nullptr) {
    callback(file, file->loadHeader.userData, file->loadHeader.error);
  }
  return file->loadHeader.error;
}
DETIP_NATIVE(sub_82930C48, PostSectionDecompressCallback);

}  // namespace detip::native::section
