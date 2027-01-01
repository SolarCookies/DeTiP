#pragma once

// serialise_file_write, native: what the BIN and XML writers share (inlined in both on the guest). Both start a file
// with a serialiseFileHeader_s of the tree's memory sizes, write the tree through their write buffer and finish the
// same way: the buffer's rest deflated with Z_FINISH, and the uncompressed size stored after the deflated data, at the
// end of a whole number of 2 KB sectors. A file's bytes are big endian, as the guest wrote them.

#include <cstdint>

#include "game/ds/ds_memorycontainer.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_savedata.h"
#include "lib/tntlibxe/zlib.h"

namespace detip::native::serialise::file_write {

inline constexpr int32_t kZNoFlush = 0;   // deflate's flush arguments
inline constexpr int32_t kZFinish = 4;
inline constexpr int32_t kZStreamEnd = 1;
inline constexpr uint32_t kSectorSize = 2048;   // the deflated save is padded to whole sectors
inline constexpr uint32_t kSizeAfterData = 4;   // the uncompressed size, the last word of the last sector

// deflate's state after a call, as the writers test it.
inline constexpr uint32_t kZipAllInputTaken = 1;
inline constexpr uint32_t kZipOutOfOutput = 2;
inline constexpr uint32_t kZipStreamEnd = 4;
inline constexpr uint32_t kZipError = 8;

// The header both writers start a file with, big endian, its memory sizes the tree's as a save counts them (16 bytes
// a node, no name memory).
inline void FillHeader(uint8_t* header, const serialiseTree_s* tree, uint32_t fileType) {
  using namespace savedata;
  StoreBig32(header + kHeaderSizeOf, kFileHeaderBytes);
  StoreBig32(header + kHeaderIdTag, kIdTag);
  StoreBig32(header + kHeaderFileType, fileType);
  StoreBig32(header + kHeaderFileVersion, kFileVersion);
  StoreBig32(header + kHeaderGlobalDebugLevel, 0);
  StoreBig32(header + kHeaderSaveFlags, 0);
  StoreBig32(header + kHeaderDataMemorySize, serialiseTreeGetDataBytes(tree));
  StoreBig32(header + kHeaderNodeMemorySize, serialiseTreeGetNodeBytes(tree));
  StoreBig32(header + kHeaderNameMemorySize, 0);
  StoreBig32(header + kHeaderPointerRefMax, tree->pointerRefLookUp.maxRef);
}

// One deflate call over the write file's zipper, and what it left: the stream ended, an error, out of output memory,
// all input taken. Out of output memory, 512 KB more are added to the save.
inline uint32_t DeflateStep(serialiseFileWriteMemory_s* writeFile, int32_t flush) {
  zlib::z_stream* zStream = writeFile->zipper;
  const int32_t result = zlib::deflate(zStream, flush);
  uint32_t status = 0;
  if (result == kZStreamEnd) {
    status = kZipStreamEnd;
  } else if (result != 0) {
    status = kZipError;
  }
  if (zStream->avail_out == 0 && result != kZStreamEnd) {
    status |= kZipOutOfOutput;
  }
  if (zStream->avail_in == 0 && result != kZStreamEnd) {
    status |= kZipAllInputTaken;
  }
  if ((status & kZipOutOfOutput) != 0) {
    zlib::z_stream* zipper = writeFile->zipper;
    zipper->next_out = static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(writeFile->saveGame, kZipBufferSize, 1, 1));
    zipper->avail_out = kZipBufferSize;
  }
  return status;
}

// The inlined flush of a full buffer: all of it deflated (without finishing the stream) into the save. Stops when
// deflate fails or has taken everything.
inline void DeflateZipBuffer(serialiseFileWriteMemory_s* writeFile) {
  zlib::z_stream* zStream = writeFile->zipper;
  zStream->next_in = writeFile->zipFromBufferBasePtr;
  zStream->avail_in = kZipBufferSize;
  uint32_t status = 0;
  do {
    status = DeflateStep(writeFile, kZNoFlush);
  } while ((status & kZipError) == 0 && (status & kZipAllInputTaken) == 0);
}

// The rest of the write buffer deflated with Z_FINISH into the save, until the stream ends or deflate fails.
inline void FinishDeflate(serialiseFileWriteMemory_s* writeFile) {
  uint8_t* const basePtr = writeFile->zipFromBufferBasePtr;
  const int64_t pending = writeFile->zipFromBufferCurPtr.get() - basePtr;
  if (!(pending > 0)) {
    return;
  }
  zlib::z_stream* first = writeFile->zipper;
  first->next_in = basePtr;
  first->avail_in = static_cast<uint32_t>(pending);
  uint32_t status = 0;
  do {
    status = DeflateStep(writeFile, kZFinish);
  } while ((status & kZipError) == 0 && (status & kZipStreamEnd) == 0);
}

// The end of the save: the deflated data padded to a whole number of sectors with the uncompressed size (the stream's
// total_in, big endian) in the last word, either in the room the last output chunk has left, or in a new sector.
// zipToBufferTop is left one past it. Returns 1.
inline int32_t FinishSave(serialiseFileWriteMemory_s* writeFile) {
  FinishDeflate(writeFile);
  const zlib::z_stream* zStream = writeFile->zipper;
  const uint32_t availOut = zStream->avail_out;
  if (availOut > kSizeAfterData) {
    // The last chunk is 512 KB: its used bytes plus the size word, rounded up to a sector, from the chunk's start.
    const uint32_t used = (kZipBufferSize | kSizeAfterData) - availOut;
    uint8_t* const chunk = zStream->next_out.get() + availOut - kZipBufferSize;
    const int32_t remainder = static_cast<int32_t>(used) % static_cast<int32_t>(kSectorSize);
    const uint32_t padding = remainder != 0 ? kSectorSize - static_cast<uint32_t>(remainder) : 0u;
    uint8_t* const top = chunk + used + padding;
    writeFile->zipToBufferTop = top;
    StoreBig32(top - kSizeAfterData, zStream->total_in);
    return 1;
  }
  auto* const sector = static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(writeFile->saveGame, kSectorSize, 1, 1));
  uint8_t* const sizeWord = sector + kSectorSize - kSizeAfterData;
  StoreBig32(sizeWord, writeFile->zipper->total_in);
  writeFile->zipToBufferTop = sizeWord + kSizeAfterData;
  return 1;
}

}  // namespace detip::native::serialise::file_write
