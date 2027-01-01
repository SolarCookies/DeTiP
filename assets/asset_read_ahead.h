#pragma once

// Small files read ahead (docs/native_assets.md 14), native only: a thread of its own that brings installed files into
// the cache's bytes (asset_cache.h, level 1) before the game asks for them, so a frame in play does not wait for the disk.
// On a hard disk one file never read before can take a tenth of a second, however small it is.
//
// What it reads, in this order:
// 1. What the installed folders hold (ContentList), so asking whether a file is there needs no disk.
// 2. The animations of whatever the game opens a model of: an animal that comes to visit, a helper, a plant, a toy. They
//    go ahead of what is still waiting under 3.
// 3. Every file of the types whose files are small (events, parameters, effects, sound banks' tables and so on), about
//    17,000 files and 42 MB in all, and the few animations no model has the name of.
//
// Whenever it has read all it was asked for, what is new goes on the shelf (asset_shelf.h), which the next start reads at once:
// then hardly anything of this is left to do.
//
// The game is not concerned: it opens the same assets in the same frame on its own thread, and only their bytes are there
// already. What is read counts against the cache's budget like any other file's bytes, and reading ahead stops at a limit
// of its own. Its reads give way to every other thread's (platform::ThreadPriority::kBackground).

#include <cstdint>
#include <filesystem>
#include <string_view>

#include "assets/asset_index.h"

namespace detip::native::assets {

// Starts the thread on the install's files, `limit` the most bytes it may bring in. The index is only read here, so rows
// may still be added to it after. The game thread, once.
void ReadAheadStart(const Index& index, const std::filesystem::path& content, uint64_t limit);
// Drops what is waiting and ends the thread, the read it is at given up. The files read are noted in the log.
void ReadAheadStop();
// The game thread built a model ("aid_model_<what>_<form>"): the animations of it ("aid_anim_<what>_...") are read next,
// the first time it is seen.
void ReadAheadOfModel(std::string_view name);

}  // namespace detip::native::assets
