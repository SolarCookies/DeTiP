#include "platform/platform_save_move.h"

#include <string>
#include <system_error>
#include <vector>

#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::platform {

namespace {

namespace fs = std::filesystem;

bool HasFiles(const fs::path& folder) {
  std::error_code error;
  for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
    if (it->is_regular_file(error)) return true;
  }
  return false;
}

// `path` with an ending, and a number when that is taken.
fs::path FreeName(const fs::path& path, const std::string& ending) {
  fs::path name = path;
  name += ending;
  for (int number = 2; Exists(name); ++number) {
    name = path;
    name += ending + "_" + std::to_string(number);
  }
  return name;
}

// Every file under `from`, into a folder that takes its name only once it is whole. Written file by file, as copying a file's
// permissions with it fails on a phone's shared storage.
bool CopyWhole(const fs::path& from, const fs::path& to) {
  std::error_code error;
  fs::path unfinished = to;
  unfinished += ".part";
  fs::remove_all(unfinished, error);
  if (!CreateDirectories(unfinished)) return false;
  fs::recursive_directory_iterator it(from, error);
  for (const fs::recursive_directory_iterator end; !error && it != end; it.increment(error)) {
    const fs::path target = unfinished / it->path().lexically_relative(from);
    if (it->is_directory(error)) {
      if (!CreateDirectories(target)) return false;
      continue;
    }
    std::vector<uint8_t> bytes;
    if (!ReadWholeFile(it->path(), bytes) || !WriteWholeFile(target, bytes)) return false;
  }
  return !error && RenameFile(unfinished, to);
}

}  // namespace

SaveMove MoveSaves(const fs::path& from, const fs::path& to, fs::path* aside) {
  if (!HasFiles(from)) return SaveMove::kNothing;
  const bool is_taken = HasFiles(to);
  const fs::path target = is_taken ? FreeName(to, "_other") : to;
  std::error_code error;
  if (!is_taken) fs::remove_all(to, error);  // folders without a file in them, which would be in the way
  if (!CopyWhole(from, target)) {
    LogError("saves: those in {} could not be copied to {}; they stay in use where they are", from.string(), target.string());
    return SaveMove::kFailed;
  }
  if (!RenameFile(from, FreeName(from, "_moved"))) {
    LogWarn("saves: {} was copied but keeps its name", from.string());
  }
  LogInfo("saves: those in {} are in {} now", from.string(), target.string());
  if (is_taken && aside) *aside = target;
  return is_taken ? SaveMove::kSetAside : SaveMove::kMoved;
}

}  // namespace detip::native::platform
