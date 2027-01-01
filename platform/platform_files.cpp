#include "platform/platform_files.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <format>
#include <mutex>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_stdinc.h>

#include "core/frame_stats.h"
#include "platform/platform_log.h"
#include "platform/platform_save_file.h"
#include "platform/platform_save_move.h"
#include "platform/platform_thread.h"

#if defined(__ANDROID__)
#include "platform/platform_android.h"
#endif
#if defined(__SWITCH__)
#include "platform/platform_switch.h"
#endif

namespace detip::native::platform {

// The one place the folder's name is written: the current game's save folder, kept so its saves load.
const std::string_view kSaveFolderName = "retip";

namespace {

struct Roots {
  std::filesystem::path content;
  std::filesystem::path saves;
  SavesPlace savesPlace = SavesPlace::kKept;
};

Roots& RootsState() {
  static Roots roots;
  return roots;
}

std::filesystem::path PathFromUtf8(std::string_view text) {
  return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

std::filesystem::path PathFromUtf8(const char* text) {
  return text ? PathFromUtf8(std::string_view(text)) : std::filesystem::path();
}

std::string Utf8(const std::u8string& text) {
  return std::string(text.begin(), text.end());
}

std::string Utf8FromPath(const std::filesystem::path& path) {
  return Utf8(path.u8string());
}

SDL_IOStream* AsIo(void* io) {
  return static_cast<SDL_IOStream*>(io);
}

// The save root when none is asked for, the app's own saves brought along where the place has changed (SavesPlace).
void ChooseSaveRoot(Roots& roots, std::filesystem::path* aside) {
#if defined(__ANDROID__)
  const std::filesystem::path own = PlayerFolder() / kSaveFolderName;
  const std::filesystem::path shared = AndroidSharedFolder();
  if (shared.empty()) {
    roots.saves = own;
    roots.savesPlace = SavesPlace::kNotAllowed;
    return;
  }
  const bool moved = MoveSaves(own, shared / "saves", aside) != SaveMove::kFailed;
  roots.saves = moved ? shared / "saves" : own;
  roots.savesPlace = moved ? SavesPlace::kKept : SavesPlace::kNotMoved;
#else
  const std::filesystem::path documents = DocumentsFolder();
  roots.saves = documents.empty() ? PlayerFolder() / kSaveFolderName : documents / kSaveFolderName;
#endif
}

const char* ModeText(FileMode mode) {
  switch (mode) {
    case FileMode::kRead: return "rb";
    case FileMode::kWrite: return "wb";
    case FileMode::kReadWrite: return "r+b";
    case FileMode::kAppend: return "ab";
  }
  return "rb";
}

}  // namespace

void FilesSetRoots(const FileRootOptions& options) {
  Roots& roots = RootsState();
  roots.content = options.contentRoot;
  if (roots.content.empty()) {
    if (const char* fromEnvironment = SDL_getenv("DETIP_CONTENT_ROOT"); fromEnvironment && *fromEnvironment) {
      roots.content = PathFromUtf8(fromEnvironment);
    } else {
      roots.content = PlayerFolder() / "content";
    }
  }
  roots.saves = options.saveRoot;
  roots.savesPlace = SavesPlace::kKept;
  if (roots.saves.empty()) {
    ChooseSaveRoot(roots, nullptr);
  }
  LogInfo("files: content root {}, save root {}", Utf8FromPath(roots.content), Utf8FromPath(roots.saves));
}

const std::filesystem::path& ContentRoot() {
  return RootsState().content;
}

const std::filesystem::path& SaveRoot() {
  return RootsState().saves;
}

SavesPlace WhereSavesAre() {
  return RootsState().savesPlace;
}

void AskToKeepSaves() {
#if defined(__ANDROID__)
  AndroidAskForSharedFolder();
#endif
}

SavesPlace KeepSaves(std::filesystem::path* aside) {
  Roots& roots = RootsState();
  if (roots.savesPlace == SavesPlace::kKept) return SavesPlace::kKept;
  SaveFilesWaitAll();
  ChooseSaveRoot(roots, aside);
  if (roots.savesPlace == SavesPlace::kKept) {
    LogInfo("files: save root {}", Utf8FromPath(roots.saves));
    SaveFilesRemoveUnfinished();
  }
  return roots.savesPlace;
}

std::filesystem::path ExecutableFolder() {
#if defined(__ANDROID__)
  return AndroidProgramFolder();
#endif
  return PathFromUtf8(SDL_GetBasePath());
}

std::filesystem::path ShippedFolder() {
#if defined(__SWITCH__)
  return SwitchPackedFiles();
#else
  return ExecutableFolder();
#endif
}

std::filesystem::path AppImagePath() {
#if defined(__linux__) && !defined(__ANDROID__)
  // Both are set for whatever an AppImage starts, so also for a build started from a terminal that is one: only a program in the
  // folder the AppImage is mounted at is of it.
  const char* const image = SDL_getenv("APPIMAGE");
  const char* const mounted = SDL_getenv("APPDIR");
  if (image && mounted && *mounted && ExecutableFolder().string().starts_with(std::string(mounted) + "/")) return image;
#endif
  return {};
}

std::filesystem::path PlayerFolder() {
#if defined(SDL_PLATFORM_IOS)
  return DocumentsFolder();
#else
#if defined(__APPLE__) || defined(__SWITCH__)
  const bool ownFolder = true;
#else
  const bool ownFolder = !AppImagePath().empty();
#endif
  if (char* folder = ownFolder ? SDL_GetPrefPath(nullptr, "DeTiP") : nullptr) {
    const std::filesystem::path path = PathFromUtf8(folder);
    SDL_free(folder);
    return path;
  }
  return ExecutableFolder();
#endif
}

std::string PlayerFolderInWords() {
#if defined(SDL_PLATFORM_IOS)
  return "the DeTiP folder in the Files app, under On My iPad";  // its path means nothing outside the app
#else
  return Utf8FromPath(PlayerFolder());
#endif
}

std::filesystem::path DocumentsFolder() {
  return PathFromUtf8(SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS));
}

bool ShowFolder(const std::filesystem::path& folder) {
  // A file URL: what isn't plain in one is written as its bytes in hex.
  const std::u8string path = std::filesystem::absolute(folder).generic_u8string();
  std::string url = path.starts_with(u8'/') ? "file://" : "file:///";
  for (const char8_t letter : path) {
    const bool plain = (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || std::string_view("/:-_.~").contains(static_cast<char>(letter));
    url += plain ? std::string(1, static_cast<char>(letter)) : std::format("%{:02X}", static_cast<unsigned>(letter));
  }
  return OpenUrl(url);
}

bool OpenUrl(const std::string& url) {
  if (!SDL_OpenURL(url.c_str())) {
    LogWarn("files: cannot open {}: {}", url, SDL_GetError());
    return false;
  }
  return true;
}

std::filesystem::path ProfileFolder(uint64_t xuid) {
  return SaveRoot() / std::format("{:016X}", xuid);
}

std::filesystem::path TitleFolder(uint64_t xuid, uint32_t titleId) {
  return ProfileFolder(xuid) / std::format("{:08X}", titleId);
}

std::filesystem::path ContentFolder(uint64_t xuid, uint32_t contentType, std::string_view name, uint32_t titleId) {
  return TitleFolder(xuid, titleId) / std::format("{:08X}", contentType) / PathFromUtf8(name);
}

std::filesystem::path ContentHeaderPath(uint64_t xuid, uint32_t contentType, std::string_view name, uint32_t titleId) {
  return TitleFolder(xuid, titleId) / "Headers" / std::format("{:08X}", contentType) / PathFromUtf8(std::format("{}.header", name));
}

std::vector<std::string> EnumerateContent(uint64_t xuid, uint32_t contentType, uint32_t titleId) {
  std::vector<std::string> names;
  for (const DirectoryEntry& entry : EnumerateDirectory(TitleFolder(xuid, titleId) / std::format("{:08X}", contentType))) {
    if (entry.directory) names.push_back(entry.name);
  }
  return names;
}

File::~File() {
  Close();
}

File::File(File&& other) noexcept : io_(other.io_) {
  other.io_ = nullptr;
}

File& File::operator=(File&& other) noexcept {
  if (this != &other) {
    Close();
    io_ = other.io_;
    other.io_ = nullptr;
  }
  return *this;
}

File File::Open(const std::filesystem::path& path, FileMode mode) {
  const profile::FileTimeScope time;
  if ((mode == FileMode::kWrite || mode == FileMode::kAppend) && path.has_parent_path()) CreateDirectories(path.parent_path());
  File file;
  file.io_ = SDL_IOFromFile(Utf8FromPath(path).c_str(), ModeText(mode));
  return file;
}

void File::Close() {
  if (io_) SDL_CloseIO(AsIo(io_));
  io_ = nullptr;
}

size_t File::Read(void* buffer, size_t bytes) {
  const profile::FileTimeScope time;
  return io_ && bytes ? SDL_ReadIO(AsIo(io_), buffer, bytes) : 0;
}

size_t File::Write(const void* buffer, size_t bytes) {
  const profile::FileTimeScope time;
  return io_ && bytes ? SDL_WriteIO(AsIo(io_), buffer, bytes) : 0;
}

int64_t File::Seek(int64_t offset, SeekFrom from) {
  if (!io_) return -1;
  const SDL_IOWhence whence = from == SeekFrom::kStart ? SDL_IO_SEEK_SET : from == SeekFrom::kCurrent ? SDL_IO_SEEK_CUR : SDL_IO_SEEK_END;
  return SDL_SeekIO(AsIo(io_), offset, whence);
}

int64_t File::Tell() const {
  return io_ ? SDL_TellIO(AsIo(io_)) : -1;
}

int64_t File::Size() const {
  return io_ ? SDL_GetIOSize(AsIo(io_)) : -1;
}

bool File::Flush() {
  const profile::FileTimeScope time;
  return io_ && SDL_FlushIO(AsIo(io_));
}

bool ReadWholeFile(const std::filesystem::path& path, std::vector<uint8_t>& data) {
  const profile::FileTimeScope time;
  File file = File::Open(path, FileMode::kRead);
  if (!file) return false;
  const int64_t size = file.Size();
  if (size < 0) return false;
  data.resize(static_cast<size_t>(size));
  return file.Read(data.data(), data.size()) == data.size();
}

bool WriteWholeFile(const std::filesystem::path& path, std::span<const uint8_t> data) {
  std::filesystem::path temporary = path;
  temporary += kWritingSuffix;
  {
    File file = File::Open(temporary, FileMode::kWrite);
    if (!file) return false;
    if (file.Write(data.data(), data.size()) != data.size() || !file.Flush()) {
      file.Close();
      RemoveFile(temporary);
      return false;
    }
  }
  if (!RenameFile(temporary, path)) {
    RemoveFile(temporary);
    return false;
  }
  return true;
}

bool Exists(const std::filesystem::path& path) {
  const profile::FileTimeScope time;
  std::error_code error;
  return std::filesystem::exists(path, error);
}

bool IsDirectory(const std::filesystem::path& path) {
  const profile::FileTimeScope time;
  std::error_code error;
  return std::filesystem::is_directory(path, error);
}

int64_t FileSize(const std::filesystem::path& path) {
  const profile::FileTimeScope time;
  std::error_code error;
  const uintmax_t size = std::filesystem::file_size(path, error);
  return error ? -1 : static_cast<int64_t>(size);
}

bool CreateDirectories(const std::filesystem::path& path) {
  std::error_code error;
  std::filesystem::create_directories(path, error);
  return !error && IsDirectory(path);
}

bool RemoveFile(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::remove(path, error) && !error;
}

bool RenameFile(const std::filesystem::path& from, const std::filesystem::path& to) {
  std::error_code error;
  std::filesystem::rename(from, to, error);
  return !error;
}

std::vector<DirectoryEntry> EnumerateDirectory(const std::filesystem::path& path, bool recursive) {
  std::vector<DirectoryEntry> entries;
  std::error_code error;
  auto add = [&](const std::filesystem::directory_entry& item) {
    DirectoryEntry entry;
    entry.name = Utf8(item.path().lexically_relative(path).generic_u8string());
    entry.directory = item.is_directory(error);
    entry.size = entry.directory ? 0 : item.file_size(error);
    entries.push_back(std::move(entry));
  };
  if (recursive) {
    for (std::filesystem::recursive_directory_iterator it(path, error), end; !error && it != end; it.increment(error)) add(*it);
  } else {
    for (std::filesystem::directory_iterator it(path, error), end; !error && it != end; it.increment(error)) add(*it);
  }
  std::sort(entries.begin(), entries.end(), [](const DirectoryEntry& a, const DirectoryEntry& b) { return a.name < b.name; });
  return entries;
}

// The thread async reads run on, started by the first read.
class FileWorker {
 public:
  static FileWorker& Get() {
    static FileWorker worker;
    return worker;
  }

  ~FileWorker() { Stop(); }

  void Submit(std::shared_ptr<AsyncRead> read) {
    {
      std::lock_guard lock(mutex_);
      if (!thread_.Joinable()) {
        stop_ = false;
        thread_ = Thread("file worker", ThreadPriority::kNormal, [this] { Run(); });
      }
      queue_.push_back(std::move(read));
    }
    wake_.notify_one();
  }

  void Stop() {
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_one();
    thread_.Join();
  }

  static void Prepare(AsyncRead& read, const std::filesystem::path& path, uint64_t offset, uint64_t size) {
    read.path_ = path;
    read.offset_ = offset;
    read.size_ = size;
  }

 private:
  void Run() {
    for (;;) {
      std::shared_ptr<AsyncRead> read;
      {
        std::unique_lock lock(mutex_);
        wake_.wait(lock, [&] { return stop_ || !queue_.empty(); });
        if (queue_.empty()) return;
        read = std::move(queue_.front());
        queue_.pop_front();
      }
      Perform(*read);
      read->done_.store(true, std::memory_order_release);
      read->done_.notify_all();
    }
  }

  static void Perform(AsyncRead& read) {
    File file = File::Open(read.path_, FileMode::kRead);
    if (!file) return;
    const int64_t fileSize = file.Size();
    if (fileSize < 0 || read.offset_ > static_cast<uint64_t>(fileSize)) return;
    const uint64_t size = read.size_ ? read.size_ : static_cast<uint64_t>(fileSize) - read.offset_;
    if (file.Seek(static_cast<int64_t>(read.offset_), SeekFrom::kStart) < 0) return;
    read.data_.resize(static_cast<size_t>(size));
    read.data_.resize(file.Read(read.data_.data(), read.data_.size()));
    read.ok_ = read.data_.size() == size;
  }

  std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<std::shared_ptr<AsyncRead>> queue_;
  Thread thread_;
  bool stop_ = false;
};

std::shared_ptr<AsyncRead> ReadAsync(const std::filesystem::path& path, uint64_t offset, uint64_t size) {
  auto read = std::make_shared<AsyncRead>();
  FileWorker::Prepare(*read, path, offset, size);
  FileWorker::Get().Submit(read);
  return read;
}

void FilesShutdown() {
  FileWorker::Get().Stop();
}

}  // namespace detip::native::platform
