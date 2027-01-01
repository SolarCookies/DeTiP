// platform_win32: the game's paths on the file roots, and files by handle (CreateFileA, ReadFile and the rest).

#include <algorithm>
#include <cctype>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_time.h>

#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_save_file.h"
#include "platform/platform_win32_internal.h"

namespace detip::native::platform {

namespace {

using detail::HandleObject;

constexpr uint32_t kGenericRead = 0x80000000u;
constexpr uint32_t kGenericWrite = 0x40000000u;
constexpr uint32_t kGenericAll = 0x10000000u;
constexpr uint32_t kFileFlagOverlapped = 0x40000000u;

constexpr uint32_t kCreateNew = 1;
constexpr uint32_t kCreateAlways = 2;
constexpr uint32_t kOpenExisting = 3;
constexpr uint32_t kOpenAlways = 4;
constexpr uint32_t kTruncateExisting = 5;

constexpr uint32_t kFileBegin = 0;
constexpr uint32_t kFileCurrent = 1;
constexpr uint32_t kFileEnd = 2;

constexpr uint32_t kAttributeDirectory = 0x10;
constexpr uint32_t kAttributeNormal = 0x80;
constexpr uint32_t kInvalidAttributes = 0xFFFFFFFFu;
constexpr uint32_t kInvalidSize = 0xFFFFFFFFu;

// An OVERLAPPED's status is the kernel's: pending while it runs, then success or the failure.
constexpr uint32_t kStatusSuccess = 0;
constexpr uint32_t kStatusPending = 259;
constexpr uint32_t kStatusEndOfFile = 0xC0000011u;
constexpr uint32_t kStatusDiskFull = 0xC000007Fu;

// The drive of the installed content, and the folder of it the disc's data was in, which an install's root stands for.
constexpr std::string_view kContentDrive = "GAME";
constexpr std::string_view kContentDataFolder = "beta";

constexpr const char* kContentRootText = "GAME:\\beta\\";
constexpr const char* kVolumeFileSystem = "NTFS";

uint32_t Win32FromStatus(uint32_t status) {
  switch (status) {
    case kStatusSuccess: return detail::kErrorSuccess;
    case kStatusPending: return detail::kErrorIoIncomplete;
    case kStatusEndOfFile: return detail::kErrorHandleEof;
    case kStatusDiskFull: return detail::kErrorDiskFull;
    default: return detail::kErrorGenFailure;
  }
}

bool EqualsNoCase(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

std::string LowerCase(std::string_view text) {
  std::string lower(text);
  std::ranges::transform(lower, lower.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
  return lower;
}

std::filesystem::path PathFromUtf8(std::string_view text) {
  return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// Whether `path` is `root` or inside it, by their text (neither has to exist).
bool IsInside(const std::filesystem::path& path, const std::filesystem::path& root) {
  std::error_code error;
  const std::filesystem::path absolutePath = std::filesystem::absolute(path, error);
  const std::filesystem::path absoluteRoot = std::filesystem::absolute(root, error);
  if (error) {
    return false;
  }
  const std::filesystem::path relative = absolutePath.lexically_normal().lexically_relative(absoluteRoot.lexically_normal());
  return !relative.empty() && *relative.begin() != "..";
}

// Whether a path component holds only what a console path could: printable ASCII, none of the characters no file name
// may have. Anything else (an unfilled buffer, say) names no file, and must not reach the host's path conversion,
// which would throw on bytes that are not UTF-8.
bool IsPathComponent(std::string_view component) {
  return std::ranges::all_of(component, [](char c) {
    const auto byte = static_cast<unsigned char>(c);
    return byte >= 0x20 && byte < 0x7F && std::string_view("<>:\"|?*").find(c) == std::string_view::npos;
  });
}

// The save content folders mounted under their root names (lower case).
class Mounts {
 public:
  static Mounts& Get() {
    static Mounts* const mounts = new Mounts;
    return *mounts;
  }

  void Set(std::string_view rootName, const std::filesystem::path& folder) {
    std::lock_guard lock(mutex_);
    folders_[LowerCase(rootName)] = folder;
  }

  bool Remove(std::string_view rootName) {
    std::lock_guard lock(mutex_);
    return folders_.erase(LowerCase(rootName)) != 0;
  }

  std::optional<std::filesystem::path> Find(std::string_view rootName) {
    std::lock_guard lock(mutex_);
    const auto found = folders_.find(LowerCase(rootName));
    return found != folders_.end() ? std::optional(found->second) : std::nullopt;
  }

 private:
  std::mutex mutex_;
  std::unordered_map<std::string, std::filesystem::path> folders_;
};

// An open file behind a handle. Its calls take the lock, so threads sharing a handle never see each other's position.
class FileObject final : public HandleObject {
 public:
  FileObject(File file, std::filesystem::path path, bool canRead, bool canWrite, bool overlappedIo) : file(std::move(file)), path(std::move(path)), canRead(canRead), canWrite(canWrite), overlappedIo(overlappedIo) {}

  // A file handle is signalled whenever no IO runs on it, which here is always.
  detail::WaitResult Wait(std::optional<Ticks> timeout) override { return detail::WaitResult::kSignalled; }

  // The file IO goes to, and its path: the one being written beside the save it takes the place of, when it is one.
  File& Open() { return replacement ? replacement->Written() : file; }
  const std::filesystem::path& OpenPath() const { return replacement ? replacement->WrittenPath() : path; }

  std::mutex mutex;
  File file;
  std::unique_ptr<SaveReplacement> replacement;  // `file` is then in its hands
  const std::filesystem::path path;
  const bool canRead;
  const bool canWrite;
  const bool overlappedIo;  // FILE_FLAG_OVERLAPPED: an overlapped IO leaves the file pointer where it was
};

std::shared_ptr<FileObject> FindFile(Handle handle) {
  std::shared_ptr<FileObject> file = detail::HandleFindAs<FileObject>(handle);
  if (!file) {
    SetLastError(detail::kErrorInvalidHandle);
  }
  return file;
}

uint64_t OverlappedOffset(const Overlapped_s& overlapped) {
  return (static_cast<uint64_t>(overlapped.offsetHigh) << 32) | overlapped.offset;
}

// An overlapped IO ended: its state filled and its event set.
void FinishOverlapped(Overlapped_s* overlapped, uint32_t status, uint32_t bytes) {
  overlapped->internal = status;
  overlapped->internalHigh = bytes;
  detail::SignalEvent(overlapped->event);
}

// Reads or writes at `offset` (or at the file pointer when there is none), the pointer left as the file's mode says.
// The bytes moved, or nothing when the IO could not start there (`move` answers nothing for a read past the end).
template <typename Move>
std::optional<size_t> MoveAt(FileObject& file, std::optional<uint64_t> offset, Move move) {
  std::lock_guard lock(file.mutex);
  File& open = file.Open();
  if (!offset) {
    return move(open);
  }
  const int64_t pointer = open.Tell();
  if (open.Seek(static_cast<int64_t>(*offset), SeekFrom::kStart) < 0) {
    return std::nullopt;
  }
  const std::optional<size_t> moved = move(open);
  if (file.overlappedIo) {
    open.Seek(pointer, SeekFrom::kStart);
  }
  return moved;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Shared with the other parts (platform_win32_internal.h)
// ---------------------------------------------------------------------------------------------------------------------

namespace detail {

void MountSet(std::string_view rootName, const std::filesystem::path& folder) {
  Mounts::Get().Set(rootName, folder);
}

bool MountRemove(std::string_view rootName) {
  return Mounts::Get().Remove(rootName);
}

std::optional<HostPath> MapGamePath(const char* path) {
  if (path == nullptr) {
    return std::nullopt;
  }
  const std::string_view text = path;
  const size_t colon = text.find(':');
  std::filesystem::path root;
  std::string_view rest = text;
  bool contentDrive = true;
  if (colon != std::string_view::npos) {
    const std::string_view drive = text.substr(0, colon);
    rest = text.substr(colon + 1);
    if (EqualsNoCase(drive, kContentDrive)) {
      root = ContentRoot();
    } else if (const std::optional<std::filesystem::path> mounted = Mounts::Get().Find(drive)) {
      root = *mounted;
      contentDrive = false;
    } else {
      return std::nullopt;
    }
  } else {
    root = ContentRoot();
  }

  // The components, with "." dropped and ".." taken back, never above the root; the content drive's leading data
  // folder is its root.
  std::vector<std::string_view> components;
  size_t start = 0;
  while (start <= rest.size()) {
    size_t end = rest.find_first_of("\\/", start);
    if (end == std::string_view::npos) {
      end = rest.size();
    }
    const std::string_view component = rest.substr(start, end - start);
    start = end + 1;
    if (component.empty() || component == ".") {
      continue;
    }
    if (component == "..") {
      if (components.empty()) {
        return std::nullopt;
      }
      components.pop_back();
      continue;
    }
    if (!IsPathComponent(component)) {
      return std::nullopt;
    }
    components.push_back(component);
  }
  if (contentDrive && !components.empty() && EqualsNoCase(components.front(), kContentDataFolder)) {
    components.erase(components.begin());
  }

  HostPath host;
  host.path = root;
  for (const std::string_view component : components) {
    host.path /= PathFromUtf8(component);
  }
  host.writable = IsInside(host.path, SaveRoot());
  return host;
}

uint32_t MissingPathError(const std::filesystem::path& path) {
  return IsDirectory(path.parent_path()) ? kErrorFileNotFound : kErrorPathNotFound;
}

std::string PathText(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------------------------------------------------

Handle FileCreate(const char* path, uint32_t access, uint32_t share, uint32_t creation, uint32_t flags) {
  const std::optional<detail::HostPath> host = detail::MapGamePath(path);
  if (!host) {
    SetLastError(detail::kErrorPathNotFound);
    return kInvalidHandle;
  }
  if (creation < kCreateNew || creation > kTruncateExisting) {
    SetLastError(detail::kErrorInvalidParameter);
    return kInvalidHandle;
  }
  if (host->writable) {
    SaveFilesWait(host->path);  // a save completed a moment ago may still be on its way to its name
  }
  const bool canRead = (access & (kGenericRead | kGenericAll)) != 0;
  const bool canWrite = (access & (kGenericWrite | kGenericAll)) != 0;
  const bool exists = Exists(host->path);
  if (exists && IsDirectory(host->path)) {
    SetLastError(detail::kErrorAccessDenied);
    return kInvalidHandle;
  }
  if (!exists && (creation == kOpenExisting || creation == kTruncateExisting)) {
    SetLastError(detail::MissingPathError(host->path));
    return kInvalidHandle;
  }
  if (exists && creation == kCreateNew) {
    SetLastError(detail::kErrorFileExists);
    return kInvalidHandle;
  }
  if (!exists && !IsDirectory(host->path.parent_path())) {
    SetLastError(detail::kErrorPathNotFound);
    return kInvalidHandle;
  }

  // Making, emptying or writing a file needs the save root.
  const bool makes = !exists;
  const bool empties = exists && (creation == kCreateAlways || creation == kTruncateExisting);
  if ((canWrite || makes || empties) && !host->writable) {
    SetLastError(detail::kErrorAccessDenied);
    return kInvalidHandle;
  }
  if (makes || empties) {
    File made = File::Open(host->path, FileMode::kWrite);
    if (!made) {
      SetLastError(detail::kErrorAccessDenied);
      return kInvalidHandle;
    }
  }
  File file = File::Open(host->path, canWrite ? FileMode::kReadWrite : FileMode::kRead);
  if (!file) {
    SetLastError(detail::kErrorAccessDenied);  // what a file another handle holds for writing answers
    return kInvalidHandle;
  }
  const Handle handle = detail::HandleAdd(std::make_shared<FileObject>(std::move(file), host->path, canRead || !canWrite, canWrite, (flags & kFileFlagOverlapped) != 0));
  SetLastError(exists && (creation == kCreateAlways || creation == kOpenAlways) ? detail::kErrorAlreadyExists : detail::kErrorSuccess);
  return handle;
}

int32_t FileRead(Handle file, void* buffer, uint32_t size, uint32_t* read, Overlapped_s* overlapped) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  if (!object->canRead) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  std::optional<uint64_t> offset;
  if (overlapped != nullptr) {
    offset = OverlappedOffset(*overlapped);
  }
  const std::optional<size_t> moved = MoveAt(*object, offset, [&](File& open) -> std::optional<size_t> {
    if (offset && static_cast<int64_t>(*offset) >= open.Size()) {
      return std::nullopt;
    }
    if (object->replacement && object->replacement->ReadsCurrent()) {
      return object->replacement->ReadCurrent(open.Tell(), buffer, size);
    }
    return open.Read(buffer, size);
  });
  const uint32_t status = moved ? kStatusSuccess : kStatusEndOfFile;
  const uint32_t bytes = moved ? static_cast<uint32_t>(*moved) : 0u;
  if (read != nullptr) {
    *read = bytes;
  }
  if (overlapped != nullptr) {
    FinishOverlapped(overlapped, status, bytes);
  }
  if (status != kStatusSuccess) {
    SetLastError(Win32FromStatus(status));
    return 0;
  }
  return 1;
}

int32_t FileWrite(Handle file, const void* buffer, uint32_t size, uint32_t* written, Overlapped_s* overlapped) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  if (!object->canWrite) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  std::optional<uint64_t> offset;
  if (overlapped != nullptr) {
    offset = OverlappedOffset(*overlapped);
  }
  const std::optional<size_t> moved = MoveAt(*object, offset, [&](File& open) -> std::optional<size_t> {
    const int64_t at = open.Tell();
    const size_t bytes = open.Write(buffer, size);
    if (object->replacement) {
      object->replacement->Wrote(at, size, bytes);
    }
    return bytes;
  });
  const uint32_t bytes = moved ? static_cast<uint32_t>(*moved) : 0u;
  const uint32_t status = bytes == size ? kStatusSuccess : kStatusDiskFull;
  if (written != nullptr) {
    *written = bytes;
  }
  if (overlapped != nullptr) {
    FinishOverlapped(overlapped, status, bytes);
  }
  if (status != kStatusSuccess) {
    SetLastError(Win32FromStatus(status));
    return 0;
  }
  return 1;
}

int32_t FileReadEx(Handle file, void* buffer, uint32_t size, void* overlapped, FileReadCompletion completion) {
  // The block is an OVERLAPPED; ReadFileEx leaves its event to the caller (the font cache keeps a flag there).
  auto* const state = static_cast<Overlapped_s*>(overlapped);
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object || state == nullptr) {
    if (object) {
      SetLastError(detail::kErrorInvalidParameter);
    }
    return 0;
  }
  if (!object->canRead) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  const uint64_t offset = OverlappedOffset(*state);
  const std::optional<size_t> moved = MoveAt(*object, offset, [&](File& open) -> std::optional<size_t> {
    if (static_cast<int64_t>(offset) >= open.Size()) {
      return std::nullopt;
    }
    return open.Read(buffer, size);
  });
  if (!moved) {
    SetLastError(detail::kErrorHandleEof);
    return 0;
  }
  const uint32_t bytes = static_cast<uint32_t>(*moved);
  state->internal = kStatusSuccess;
  state->internalHigh = bytes;
  if (completion != nullptr) {
    detail::QueueCompletion([completion, bytes, overlapped] { completion(detail::kErrorSuccess, bytes, overlapped); });
  }
  return 1;
}

int32_t FileGetOverlappedResult(Handle file, Overlapped_s* overlapped, uint32_t* transferred, int32_t wait) {
  if (overlapped == nullptr) {
    SetLastError(detail::kErrorInvalidParameter);
    return 0;
  }
  if (overlapped->internal == kStatusPending) {
    // Nothing here is ever still running; a state still pending was never handed to an IO, so it can never finish.
    SetLastError(detail::kErrorIoIncomplete);
    return 0;
  }
  if (transferred != nullptr) {
    *transferred = overlapped->internalHigh;
  }
  if (overlapped->internal != kStatusSuccess) {
    SetLastError(Win32FromStatus(overlapped->internal));
    return 0;
  }
  return 1;
}

uint32_t FileSetPointer(Handle file, int32_t distance, int32_t* distanceHigh, uint32_t method) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return kInvalidSize;
  }
  SeekFrom from = SeekFrom::kStart;
  switch (method) {
    case kFileBegin: from = SeekFrom::kStart; break;
    case kFileCurrent: from = SeekFrom::kCurrent; break;
    case kFileEnd: from = SeekFrom::kEnd; break;
    default:
      SetLastError(detail::kErrorInvalidParameter);
      return kInvalidSize;
  }
  // With a high word the two make one 64 bit distance; without, the 32 bit distance is signed.
  const int64_t move = distanceHigh != nullptr ? static_cast<int64_t>((static_cast<uint64_t>(static_cast<uint32_t>(*distanceHigh)) << 32) | static_cast<uint32_t>(distance)) : static_cast<int64_t>(distance);
  int64_t pointer = -1;
  {
    std::lock_guard lock(object->mutex);
    File& open = object->Open();
    const int64_t base = from == SeekFrom::kStart ? 0 : (from == SeekFrom::kCurrent ? open.Tell() : open.Size());
    if (base < 0 || base + move < 0) {
      SetLastError(detail::kErrorNegativeSeek);
      return kInvalidSize;
    }
    pointer = open.Seek(base + move, SeekFrom::kStart);
  }
  if (pointer < 0) {
    SetLastError(detail::kErrorNegativeSeek);
    return kInvalidSize;
  }
  if (distanceHigh != nullptr) {
    *distanceHigh = static_cast<int32_t>(static_cast<uint64_t>(pointer) >> 32);
  }
  SetLastError(detail::kErrorSuccess);
  return static_cast<uint32_t>(pointer);
}

int32_t FileSetPointer64(Handle file, uint64_t distance, uint64_t* newPointer, uint32_t method) {
  int32_t high = static_cast<int32_t>(distance >> 32);
  const uint32_t low = FileSetPointer(file, static_cast<int32_t>(static_cast<uint32_t>(distance)), &high, method);
  if (low == kInvalidSize && GetLastError() != detail::kErrorSuccess) {
    return 0;
  }
  if (newPointer != nullptr) {
    *newPointer = (static_cast<uint64_t>(static_cast<uint32_t>(high)) << 32) | low;
  }
  return 1;
}

int32_t FileGetSize64(Handle file, uint64_t* size) {
  uint32_t high = 0;
  const uint32_t low = FileGetSize(file, &high);
  if (low == kInvalidSize && GetLastError() != detail::kErrorSuccess) {
    return 0;
  }
  if (size != nullptr) {
    *size = (static_cast<uint64_t>(high) << 32) | low;
  }
  return 1;
}

uint32_t FileGetSize(Handle file, uint32_t* high) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return kInvalidSize;
  }
  int64_t size = -1;
  {
    std::lock_guard lock(object->mutex);
    size = object->Open().Size();
  }
  if (size < 0) {
    SetLastError(detail::kErrorInvalidHandle);
    return kInvalidSize;
  }
  if (high != nullptr) {
    *high = static_cast<uint32_t>(static_cast<uint64_t>(size) >> 32);
  }
  SetLastError(detail::kErrorSuccess);
  return static_cast<uint32_t>(size);
}

int32_t FileSetEnd(Handle file) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  if (!object->canWrite) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  // The stream has no way to cut a file, so it is closed, the file resized by its path and opened again where it was.
  std::lock_guard lock(object->mutex);
  File& open = object->Open();
  const std::filesystem::path& path = object->OpenPath();
  const int64_t pointer = open.Tell();
  open.Close();
  std::error_code error;
  std::filesystem::resize_file(path, static_cast<uintmax_t>(std::max<int64_t>(pointer, 0)), error);
  open = File::Open(path, FileMode::kReadWrite);
  if (!open) {
    LogError("files: {} could not be opened again after its end was set", detail::PathText(path));
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  open.Seek(pointer, SeekFrom::kStart);
  if (error) {
    SetLastError(detail::kErrorDiskFull);
    return 0;
  }
  return 1;
}

int32_t FileReplaceBegin(Handle file) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  if (!object->canWrite) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  std::lock_guard lock(object->mutex);
  if (!object->replacement) {
    object->replacement = SaveReplacement::Begin(object->path, std::move(object->file));
  }
  if (!object->replacement) {
    LogError("files: nothing can be written beside {}", detail::PathText(object->path));
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  return 1;
}

int32_t FileReplaceComplete(Handle file, uint64_t bytes) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  std::lock_guard lock(object->mutex);
  if (object->replacement && !object->replacement->Complete(bytes)) {
    SetLastError(detail::kErrorDiskFull);
    return 0;
  }
  return 1;
}

int32_t FileGetTimes(Handle file, FileTime_s* creation, FileTime_s* lastAccess, FileTime_s* lastWrite) {
  const std::shared_ptr<FileObject> object = FindFile(file);
  if (!object) {
    return 0;
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(detail::PathText(object->path).c_str(), &info)) {
    SetLastError(detail::kErrorInvalidHandle);
    return 0;
  }
  const auto fill = [](FileTime_s* time, SDL_Time from) {
    if (time != nullptr) {
      SDL_TimeToWindows(from, &time->lowDateTime, &time->highDateTime);
    }
  };
  fill(creation, info.create_time);
  fill(lastAccess, info.access_time);
  fill(lastWrite, info.modify_time);
  return 1;
}

uint32_t GetFileAttributes(const char* path) {
  const std::optional<detail::HostPath> host = detail::MapGamePath(path);
  if (!host) {
    SetLastError(detail::kErrorPathNotFound);
    return kInvalidAttributes;
  }
  if (host->writable) {
    SaveFilesWait(host->path);
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(detail::PathText(host->path).c_str(), &info) || info.type == SDL_PATHTYPE_NONE) {
    SetLastError(detail::MissingPathError(host->path));
    return kInvalidAttributes;
  }
  return info.type == SDL_PATHTYPE_DIRECTORY ? kAttributeDirectory : kAttributeNormal;
}

uint32_t PathGetAttributes(const char* path) {
  return GetFileAttributes(path);
}

int32_t DirectoryCreate(const char* path) {
  const std::optional<detail::HostPath> host = detail::MapGamePath(path);
  if (!host) {
    SetLastError(detail::kErrorPathNotFound);
    return 0;
  }
  if (Exists(host->path)) {
    SetLastError(detail::kErrorAlreadyExists);
    return 0;
  }
  if (!host->writable) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  if (!IsDirectory(host->path.parent_path())) {
    SetLastError(detail::kErrorPathNotFound);
    return 0;
  }
  if (!CreateDirectories(host->path)) {
    SetLastError(detail::kErrorAccessDenied);
    return 0;
  }
  return 1;
}

int32_t VolumeGetFileSystemName(const char* root, char* name, uint32_t nameSize) {
  if (!detail::MapGamePath(root)) {
    SetLastError(detail::kErrorPathNotFound);
    return 0;
  }
  const size_t length = std::strlen(kVolumeFileSystem);
  if (name == nullptr || nameSize <= length) {
    SetLastError(detail::kErrorInsufficientBuffer);
    return 0;
  }
  std::memcpy(name, kVolumeFileSystem, length + 1);
  return 1;
}

void LogPreviousSave(const char* path) {
  const std::optional<detail::HostPath> host = detail::MapGamePath(path);
  if (!host) {
    return;
  }
  const std::filesystem::path previous = SavePreviousPath(host->path);
  if (Exists(previous)) {
    LogWarn("saves: {} cannot be read; the save before it is kept as {}. To play it, give it the name of the first", detail::PathText(host->path), detail::PathText(previous));
  } else {
    LogWarn("saves: {} cannot be read, and there is no save from before it", detail::PathText(host->path));
  }
}

void LogFileError(const char* function, const char* path, int32_t error) {
  LogWarn("files: {} failed on {} with error {}", function != nullptr ? function : "?", path != nullptr ? path : "?", error);
}

const char* ContentRootText() {
  return kContentRootText;
}

}  // namespace detip::native::platform
