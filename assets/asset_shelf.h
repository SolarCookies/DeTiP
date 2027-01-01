#pragma once

// The shelf (docs/native_assets.md 15), native only: the small installed files the game has read before, one after another in
// one file beside the installed content. A disk reads that file in one go, where the files themselves lie all over it: on a
// hard disk one of them can take a tenth of a second, however small it is, and a start reads over a thousand.
//
// The next start puts them into the cache's bytes (asset_cache.h, level 1) while the opening movies play, and the loaders find
// them there. A file that has changed since, by its size or its time, is left on the shelf and read from its own place, so an
// installed file may be edited or replaced at any time. The shelf is nothing but a copy: without it, or with one that cannot be
// read, the game reads every file from its own place, and shelves them again.

#include <atomic>
#include <cstdint>
#include <filesystem>

namespace detip::native::assets {

// Where the shelf of an install is.
std::filesystem::path ShelfFile(const std::filesystem::path& content);

// Starts a thread that lists the installed files (ContentList) and takes what the shelf holds of them into the cache, at most
// `limit` bytes. A file wanted before its turn is read from its own place. From here on what is read from the disk is noted.
void ShelfOpen(const std::filesystem::path& content, uint64_t limit);
// Waits until the shelf is read, or `stop` is set.
void ShelfWait(const std::atomic<bool>& stop);
// Puts what was noted since on the shelf, once that is read. Any thread.
void ShelfWrite();
// Ends the thread, does ShelfWrite, and notes nothing any more.
void ShelfClose();

}  // namespace detip::native::assets
