#pragma once

// The player's saves moved whole from one folder to another, for when the place saves are kept in changes: on Android once the
// player lets the game use the shared storage (docs/native_android.md, Where saves are).

#include <cstdint>
#include <filesystem>

namespace detip::native::platform {

enum class SaveMove : uint8_t {
  kNothing,   // there were none to move
  kMoved,     // they are in the new folder
  kSetAside,  // the new folder has saves of its own, which stay the ones in use; these are in a folder beside it
  kFailed,    // they are where they were
};

// The folder the last kSetAside put them in is written to `aside` when it is given.
//
// The new folder is complete or not there at all, whenever the program is stopped. The old one is not deleted: it is given
// another name, so that it is not moved a second time.
SaveMove MoveSaves(const std::filesystem::path& from, const std::filesystem::path& to, std::filesystem::path* aside = nullptr);

}  // namespace detip::native::platform
