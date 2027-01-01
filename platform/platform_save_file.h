#pragma once

// Save files that are written whole or not at all (docs/detip_native.md, Saves on the disk).
//
// The game writes a save a megabyte a frame, and its garden is 14 MB: a program that died meanwhile used to leave a file
// that was neither the old garden nor the new one. So a save is written beside the file it takes the place of:
//
//   save.txt            the save
//   save.txt.writing    the one being written; found at a start it is one that never got finished, and is removed
//   save.txt.previous   the one before, one for each save
//
// Once the game said that the new one is complete and closed it, a worker thread flushes it to the disk, gives the old
// one its second name and moves the new one over it. There is a whole save.txt at every moment of that. Whatever fails
// on the way leaves the old one as it was.
//
// Only the game's own content files go this way (platform_win32's FileReplaceBegin). Small files written in one call use
// WriteWholeFile (platform_files.h).

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>

#include "platform/platform_files.h"

namespace detip::native::platform {

// The save a save file took the place of.
std::filesystem::path SavePreviousPath(const std::filesystem::path& save);
// Whether a file is such a save by its name, or one that is still being written: neither is a save to list or load.
bool SaveIsPrevious(const std::filesystem::path& file);
bool SaveIsUnfinished(const std::filesystem::path& file);

// A save being written. Dropped before it was complete, what was written of it is removed.
class SaveReplacement {
 public:
  // Starts the new file for `save`. `current` is the save as it is, open: it stays open until the new one is closed, so
  // that nobody else writes it meanwhile. Null when the new file cannot be made.
  static std::unique_ptr<SaveReplacement> Begin(const std::filesystem::path& save, File current);
  ~SaveReplacement();
  SaveReplacement(const SaveReplacement&) = delete;
  SaveReplacement& operator=(const SaveReplacement&) = delete;

  // The new file, and its path.
  File& Written() { return written_; }
  const std::filesystem::path& WrittenPath() const { return writtenPath_; }

  // Until the first write a read is given the save as it is, whose header the game compares with its own. Past its end
  // are zeroes, as in a file that was made longer. The bytes read.
  bool ReadsCurrent() const { return end_ == 0 && !failed_; }
  size_t ReadCurrent(int64_t offset, void* buffer, size_t size);

  // What a write of `asked` bytes at `offset` did.
  void Wrote(int64_t offset, size_t asked, size_t written);
  // The game has written all of it, `bytes` in all. False when that is not so: the save as it is then stays.
  bool Complete(uint64_t bytes);

 private:
  friend class SaveWorker;

  SaveReplacement(const std::filesystem::path& save, File current);
  void Close();

  const std::filesystem::path save_;
  const std::filesystem::path writtenPath_;
  File current_;
  File written_;
  int64_t end_ = 0;  // every byte before it is written
  bool failed_ = false;
  bool complete_ = false;
};

// The moments of an exchange, for the check that ends the program at each.
enum class SaveExchangeStep : uint8_t { kFlushed, kPreviousMade, kPreviousNamed, kExchanged };
using SaveExchangeReached = std::function<void(SaveExchangeStep)>;

// The file `written`, flushed and closed, given the name of `save`, whose old file becomes the previous one. False when
// it could not be: `save` is then as it was.
bool SaveExchange(const std::filesystem::path& save, const std::filesystem::path& written, const SaveExchangeReached& reached = {});

// Waits until a save (or every one) that was completed has its name. To be called before anything reads, writes, lists
// or removes saves by their path.
void SaveFilesWait(const std::filesystem::path& save);
void SaveFilesWaitAll();
// Removes, on the worker, what programs that died left half written under the save root.
void SaveFilesRemoveUnfinished();
// Ends the worker once every completed save has its name. platform::Shutdown calls it.
void SaveFilesShutdown();

}  // namespace detip::native::platform
