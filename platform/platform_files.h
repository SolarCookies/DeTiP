#pragma once

// Files: the two roots the game reads and writes under, the save folder's layout, plain file access, folder listing and
// reads on a worker thread.
//
// * The content root is the installed content (docs/native_install.md): the `content` folder an install made, with its
//   manifest.json, index.csv and a folder per asset type. Read only.
// * The save root is where saves live. It is the folder the current game keeps them in, Documents\<kSaveFolderName>,
//   laid out as the console's content storage was, so saves the current game wrote load as they are:
//
//     <save root>\<profile XUID, 16 hex digits>\<title id, 8 hex digits>\<content type, 8 hex digits>\<content name>\...
//     <save root>\<profile XUID>\<title id>\Headers\<content type>\<content name>.header
//
//   A save game is content type 1: the profile's `pinpro` and each garden's `pinsav1_<a>_<b>`, each a folder holding
//   save.txt or profile.txt (the save data) and __thumbnail.png.
//
// Paths are std::filesystem::path throughout; text paths given as strings are UTF-8.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::platform {

// The folder under Documents the current game keeps its saves in.
extern const std::string_view kSaveFolderName;

// The game's title id, the folder under a profile its content is kept in.
inline constexpr uint32_t kTitleId = 0x4D53085F;
// The content type of save games (the profile's and the gardens').
inline constexpr uint32_t kContentTypeSaveGame = 0x00000001;

struct FileRootOptions {
  // Empty: the DETIP_CONTENT_ROOT environment variable, else `content` in the player's folder.
  std::filesystem::path contentRoot;
  // Empty: Documents\<kSaveFolderName>, or in the player's folder where the system has no Documents. On Android games/DeTiP/saves in
  // the shared storage once the player allows it (SavesPlace).
  std::filesystem::path saveRoot;
};

// Settles the two roots. platform::Init calls it; call it again to move them (tests, a second copy of the game).
void FilesSetRoots(const FileRootOptions& options);
const std::filesystem::path& ContentRoot();
const std::filesystem::path& SaveRoot();

// Android deletes an app's own folder with the app. Its saves stay only in the shared storage, which the player has to allow.
enum class SavesPlace : uint8_t {
  kKept,        // where they outlive the program: always, but on Android
  kNotAllowed,  // in the app's folder, as the player has not allowed the other
  kNotMoved,    // in the app's folder although it is allowed, as they could not be copied (logged)
};
SavesPlace WhereSavesAre();
// Shows the system's page on which the player allows the shared storage. The answer is there when the player is back.
void AskToKeepSaves();
// Takes the shared storage when it has been allowed since the start, and moves the saves into it. Before the game opens any. When
// the shared storage already had saves, those are used and the app's own are kept in the folder written to `aside`.
SavesPlace KeepSaves(std::filesystem::path* aside);

// The folder the running executable is in.
std::filesystem::path ExecutableFolder();
// The folder of what the program ships with, its shaders and data, to be read only: the executable's, but on the Switch the files
// packed into the .nro itself.
std::filesystem::path ShippedFolder();
// The AppImage the program runs from (docs/native_builds.md); empty when it is not in one.
std::filesystem::path AppImagePath();
// The folder the program's own files of this player go in: the installed content, settings.ini, the log and the mods. The
// executable's folder, but where that cannot be written to it is DeTiP in the player's own data: Application Support on a Mac,
// whose app bundle must stay as it was made, ~/.local/share for an AppImage, and /switch/DeTiP on a Switch's card, wherever on it the .nro is. On iOS it is the app's Documents folder, the only
// one the player can reach.
std::filesystem::path PlayerFolder();
// Where the player finds that folder, in words for a message.
std::string PlayerFolderInWords();
// The user's Documents folder; empty when the system has none.
std::filesystem::path DocumentsFolder();
// Shows a folder in the system's file manager. False (logged) when it cannot.
bool ShowFolder(const std::filesystem::path& folder);
// Opens a web page in the player's browser. False (logged) when it cannot.
bool OpenUrl(const std::string& url);

// The save layout above.
std::filesystem::path ProfileFolder(uint64_t xuid);
std::filesystem::path TitleFolder(uint64_t xuid, uint32_t titleId = kTitleId);
std::filesystem::path ContentFolder(uint64_t xuid, uint32_t contentType, std::string_view name, uint32_t titleId = kTitleId);
std::filesystem::path ContentHeaderPath(uint64_t xuid, uint32_t contentType, std::string_view name, uint32_t titleId = kTitleId);
// The names of the content items of a type a profile holds (each a folder), sorted.
std::vector<std::string> EnumerateContent(uint64_t xuid, uint32_t contentType, uint32_t titleId = kTitleId);

enum class FileMode : uint8_t {
  kRead,       // an existing file, read only
  kWrite,      // made or emptied, write only
  kReadWrite,  // an existing file, read and write
  kAppend,     // made if missing, every write at the end
};

enum class SeekFrom : uint8_t { kStart, kCurrent, kEnd };

// An open file. Moves, closes when destroyed.
class File {
 public:
  File() = default;
  ~File();
  File(File&& other) noexcept;
  File& operator=(File&& other) noexcept;
  File(const File&) = delete;
  File& operator=(const File&) = delete;

  // Opens `path`; a File that is not open when it cannot (IsOpen false). kWrite and kAppend make missing folders.
  static File Open(const std::filesystem::path& path, FileMode mode);

  bool IsOpen() const { return io_ != nullptr; }
  explicit operator bool() const { return IsOpen(); }
  void Close();

  // Bytes read or written, fewer at the end of the file or on an error.
  size_t Read(void* buffer, size_t bytes);
  size_t Write(const void* buffer, size_t bytes);
  // The new position, or -1 on an error.
  int64_t Seek(int64_t offset, SeekFrom from);
  int64_t Tell() const;
  // The file's size in bytes, or -1 when it cannot be told.
  int64_t Size() const;
  bool Flush();

 private:
  void* io_ = nullptr;  // the SDL_IOStream
};

// The whole file into `data`. False when it cannot be opened or read.
bool ReadWholeFile(const std::filesystem::path& path, std::vector<uint8_t>& data);
// What the name of a file that is being written ends with, until it takes the place of the one before.
inline constexpr std::string_view kWritingSuffix = ".writing";
// Writes `data` to a temporary file beside `path` and moves it over `path`, so a crash never leaves half a file (a
// save keeps its last good copy). Makes missing folders.
bool WriteWholeFile(const std::filesystem::path& path, std::span<const uint8_t> data);

bool Exists(const std::filesystem::path& path);
bool IsDirectory(const std::filesystem::path& path);
// -1 when the file is missing.
int64_t FileSize(const std::filesystem::path& path);
bool CreateDirectories(const std::filesystem::path& path);
// Removes a file or an empty folder.
bool RemoveFile(const std::filesystem::path& path);
bool RenameFile(const std::filesystem::path& from, const std::filesystem::path& to);

struct DirectoryEntry {
  std::string name;  // UTF-8, relative to the folder listed
  bool directory = false;
  uint64_t size = 0;
};

// What a folder holds, sorted by name. `recursive` goes into subfolders, naming each entry by its path from `path`
// with forward slashes.
std::vector<DirectoryEntry> EnumerateDirectory(const std::filesystem::path& path, bool recursive = false);

// A read running on the file worker thread. Poll Done or Wait, then read Ok and Data on the thread that asked.
class AsyncRead {
 public:
  bool Done() const { return done_.load(std::memory_order_acquire); }
  void Wait() const { done_.wait(false, std::memory_order_acquire); }
  // Whether the read got every byte asked for. Only meaningful once Done.
  bool Ok() const { return ok_; }
  const std::filesystem::path& Path() const { return path_; }
  std::vector<uint8_t>& Data() { return data_; }

 private:
  friend class FileWorker;

  std::filesystem::path path_;
  uint64_t offset_ = 0;
  uint64_t size_ = 0;  // 0: to the end of the file
  std::vector<uint8_t> data_;
  bool ok_ = false;
  std::atomic<bool> done_ = false;
};

// Reads `size` bytes of `path` from `offset` (the rest of the file when size is 0) on the worker thread. Reads run one
// at a time in the order asked.
std::shared_ptr<AsyncRead> ReadAsync(const std::filesystem::path& path, uint64_t offset = 0, uint64_t size = 0);

// Stops the worker thread once the reads asked so far have run. platform::Shutdown calls it.
void FilesShutdown();

}  // namespace detip::native::platform
