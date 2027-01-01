#include "install/installed_files.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(__SWITCH__)
#include <switch.h>
#endif

namespace detip::install {

namespace {

namespace fs = std::filesystem;

struct ListedEntry {
  std::string name;
  bool folder = false;
  uint64_t size = 0;
};

#if defined(__SWITCH__)

// The console's own listing has the sizes in it, which the C++ library drops and then opens every file for.
std::vector<ListedEntry> ListFolder(const fs::path& folder) {
  constexpr size_t kEntriesAtOnce = 64;
  std::vector<ListedEntry> listed;
  FsFileSystem* system = nullptr;
  char path[FS_MAX_PATH];
  FsDir directory;
  if (fsdevTranslatePath(folder.c_str(), &system, path) != 0) return listed;
  if (R_FAILED(fsFsOpenDirectory(system, path, FsDirOpenMode_ReadDirs | FsDirOpenMode_ReadFiles, &directory))) return listed;
  std::vector<FsDirectoryEntry> entries(kEntriesAtOnce);
  s64 count = 0;
  while (R_SUCCEEDED(fsDirRead(&directory, &count, entries.size(), entries.data())) && count > 0) {
    for (s64 i = 0; i < count; ++i) listed.push_back({entries[i].name, entries[i].type == FsDirEntryType_Dir, uint64_t(entries[i].file_size)});
  }
  fsDirClose(&directory);
  return listed;
}

#else

std::vector<ListedEntry> ListFolder(const fs::path& folder) {
  std::vector<ListedEntry> listed;
  std::error_code error;
  for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
    std::error_code gone;
    const bool is_folder = it->is_directory(gone) && !it->is_symlink(gone);
    const uint64_t size = is_folder ? 0 : it->file_size(gone);
    const std::u8string name = it->path().filename().u8string();
    if (!gone) listed.push_back({std::string(name.begin(), name.end()), is_folder, size});
  }
  return listed;
}

#endif

using FileSizes = std::unordered_map<std::string, uint64_t>;

// Every file under the content folder, by its path from there, less the .part files, which are removed.
FileSizes ListContent(const fs::path& content, const Options& options, size_t expected, Progress& progress) {
  FileSizes sizes;
  sizes.reserve(expected);
  std::vector<std::string> folders = {""};  // each with a slash behind it
  while (!folders.empty() && !options.Stopped()) {
    const std::string folder = std::move(folders.back());
    folders.pop_back();
    for (const ListedEntry& entry : ListFolder(ContentPath(content, folder))) {
      if (entry.folder) folders.push_back(folder + entry.name + "/");
      else if (std::error_code error; entry.name.ends_with(".part")) fs::remove(ContentPath(content, folder + entry.name), error);
      else sizes[folder + entry.name] = entry.size;
    }
    progress.Update(double(sizes.size()) / double(std::max<size_t>(expected, 1)));
  }
  return sizes;
}

std::string HashFile(const fs::path& file) {
  std::ifstream stream(file, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(stream)), {});
  return HashText(bytes.data(), bytes.size());
}

// A file the listing does not show at its size is asked for by itself, as the listing may have its name in other letter case or a
// size from before a write through another link.
bool FileInPlace(const fs::path& content, const FileSizes& sizes, const std::string& relative, uint64_t size, const std::string& hash, bool verify) {
  const auto listed = sizes.find(relative);
  std::error_code error;
  if ((listed == sizes.end() || listed->second != size) && (fs::file_size(ContentPath(content, relative), error) != size || error)) return false;
  return !verify || HashFile(ContentPath(content, relative)) == hash;
}

}  // namespace

void KeepOutputsInPlace(const fs::path& content, const Options& options, std::map<std::string, OutputRecord>& outputs, Progress& progress) {
  size_t expected = outputs.size();
  for (const auto& [path, record] : outputs) expected += record.companions.size();
  const FileSizes sizes = ListContent(content, options, expected, progress);
  std::erase_if(outputs, [&](const auto& output) {
    const OutputRecord& record = output.second;
    if (options.Stopped()) return false;
    if (!FileInPlace(content, sizes, record.path, record.size, record.hash, options.verify)) return true;
    return !std::all_of(record.companions.begin(), record.companions.end(), [&](const CompanionRecord& companion) { return FileInPlace(content, sizes, companion.path, companion.size, companion.hash, options.verify); });
  });
}

}  // namespace detip::install
