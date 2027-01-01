// photo_gallery, native only: the camera's photos as PNG files. See photo_gallery.h.

#include "game/photos/photo_gallery.h"

#include <condition_variable>
#include <deque>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "game/garden/garden_in_play.h"
#include "game/garden/garden_support.h"
#include "game/photos/photo_crates.h"
#include "game/render/render_photo.h"
#include "game/replay/replay.h"
#include "install/png.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"
#include "platform/platform_window.h"

namespace detip::native::photos {

namespace {

constexpr platform::Ticks kLookEvery = 2 * platform::kTicksPerSecond;
constexpr uint64_t kMaxFileBytes = 64ull << 20;  // no photo is near this

std::filesystem::path PicturesFolder() {
  return platform::SaveRoot() / "pictures";
}

std::filesystem::path ReceivedFolder() {
  return PicturesFolder() / "received";
}

std::filesystem::path OpenedFolder() {
  return ReceivedFolder() / "opened";
}

std::filesystem::path PathOf(const std::string& utf8) {
  return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string TextOf(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return std::string(text.begin(), text.end());
}

// The path, or the first of "name (2).png", "name (3).png" and so on that no file has.
std::filesystem::path FreePath(const std::filesystem::path& wanted) {
  std::filesystem::path path = wanted;
  for (uint32_t number = 2; platform::Exists(path); ++number) {
    path = wanted;
    path.replace_filename(wanted.stem().concat(std::format(" ({})", number)).concat(wanted.extension().native()));
  }
  return path;
}

bool IsPng(const std::filesystem::path& path) {
  std::string extension = TextOf(path.extension());
  for (char& c : extension) {
    c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  }
  return extension == ".png";
}

// A received photo with crates in it, read and waiting for the game's thread.
struct Received {
  std::filesystem::path path;
  std::vector<PhotoCrate> crates;
};

// What tells whether a file has changed since it was read.
struct FileState {
  uint64_t size = 0;
  std::filesystem::file_time_type written;

  bool operator==(const FileState&) const = default;
};

class Gallery {
 public:
  // A job for the gallery's thread, which the first one starts.
  void Post(std::function<void()> job) {
    {
      std::lock_guard lock(mutex_);
      jobs_.push_back(std::move(job));
    }
    changed_.notify_one();
    if (!thread_.Joinable()) {
      thread_ = platform::Thread("photo gallery", platform::ThreadPriority::kLow, [this] { Run(); });
    }
  }

  void Shutdown() {
    {
      std::lock_guard lock(mutex_);
      ending_ = true;
    }
    changed_.notify_one();
    thread_.Join();
  }

  // A look at the received folder, unless one is still under way.
  void Look() {
    {
      std::lock_guard lock(mutex_);
      if (looking_) {
        return;
      }
      looking_ = true;
    }
    Post([this] {
      LookNow();
      std::lock_guard lock(mutex_);
      looking_ = false;
    });
  }

  std::vector<Received> TakeReceived() {
    std::lock_guard lock(mutex_);
    return std::exchange(received_, {});
  }

 private:
  void Run() {
    for (;;) {
      std::function<void()> job;
      {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return ending_ || !jobs_.empty(); });
        if (jobs_.empty()) {
          return;
        }
        job = std::move(jobs_.front());
        jobs_.pop_front();
      }
      job();
    }
  }

  // The received photos not read yet, or changed since. One still being copied into the folder may have its full size
  // before its content, so it is read again when it is written to as well as when it grows.
  void LookNow() {
    for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(ReceivedFolder())) {
      if (entry.directory || !IsPng(PathOf(entry.name))) {
        continue;
      }
      std::error_code error;
      const FileState state{entry.size, std::filesystem::last_write_time(ReceivedFolder() / PathOf(entry.name), error)};
      const auto [known, isNew] = read_.try_emplace(entry.name, state);
      if (!isNew && known->second == state) {
        continue;
      }
      known->second = state;
      Read(entry);
    }
  }

  void Read(const platform::DirectoryEntry& entry) {
    Received photo;
    photo.path = ReceivedFolder() / PathOf(entry.name);
    std::vector<uint8_t> file;
    if (entry.size > kMaxFileBytes || !platform::ReadWholeFile(photo.path, file)) {
      platform::LogWarn("photos: {} cannot be read", entry.name);
      return;
    }
    const std::optional<std::span<const uint8_t>> chunk = install::FindPngChunk(file, kCratesChunk);
    std::optional<std::vector<PhotoCrate>> crates = chunk ? ReadCrates(*chunk) : std::nullopt;
    if (!crates || crates->empty()) {
      platform::LogInfo("photos: {} has no crates in it{}", entry.name, chunk ? " that can be read" : "");
      return;
    }
    photo.crates = std::move(*crates);
    std::lock_guard lock(mutex_);
    received_.push_back(std::move(photo));
  }

  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<std::function<void()>> jobs_;
  std::vector<Received> received_;
  bool looking_ = false;
  bool ending_ = false;
  std::map<std::string, FileState> read_;  // the gallery's thread's own: the files read, by name, as they were then
  platform::Thread thread_;
};

Gallery& TheGallery() {
  static Gallery gallery;
  return gallery;
}

void WritePhoto(const render::renderPhotoReader& read, const std::string& name, const std::vector<uint8_t>& crates) {
  std::optional<render::renderPhotoPicture_s> picture = read();
  if (!picture) {
    platform::LogWarn("photos: {} is not saved, as its frame was not read back", name);
    return;
  }
  const install::PngImage image{picture->width, picture->height, 3, std::move(picture->rgb)};
  std::vector<install::PngChunk> chunks;
  if (!crates.empty()) {
    chunks.push_back({kCratesChunk, crates});
  }
  const std::filesystem::path path = FreePath(PicturesFolder() / PathOf(name));
  const std::vector<uint8_t> file = install::EncodePng(image, chunks);
  if (file.empty() || !platform::WriteWholeFile(path, file)) {
    platform::LogWarn("photos: {} could not be written", TextOf(path));
    return;
  }
  platform::LogInfo("photos: {} saved, {} by {}, with {} bytes of crates", TextOf(path), image.width, image.height, crates.size());
}

void TakeIn(const std::filesystem::path& dropped) {
  std::vector<uint8_t> file;
  const int64_t size = platform::FileSize(dropped);
  if (!IsPng(dropped) || size <= 0 || static_cast<uint64_t>(size) > kMaxFileBytes || !platform::ReadWholeFile(dropped, file)) {
    platform::LogWarn("photos: {} was dropped on the window, which is not a photo", TextOf(dropped.filename()));
    return;
  }
  if (!platform::WriteWholeFile(FreePath(ReceivedFolder() / dropped.filename()), file)) {
    platform::LogWarn("photos: {} could not be copied to the received photos", TextOf(dropped.filename()));
  }
}

// A received photo's crates delivered. The file is moved away first: one that cannot be moved would be delivered again.
void Open(Received photo) {
  const std::string name = TextOf(photo.path.filename());
  for (const PhotoCrate& crate : photo.crates) {
    if (const std::string missing = MissingMod(crate); !missing.empty()) {
      platform::LogWarn("photos: {} waits, as {} in it is from a mod that is not loaded", name, missing);
      return;
    }
  }
  if (!platform::CreateDirectories(OpenedFolder()) || !platform::RenameFile(photo.path, FreePath(OpenedFolder() / photo.path.filename()))) {
    platform::LogWarn("photos: {} cannot be moved, so its crates are not delivered", name);
    return;
  }
  size_t delivered = 0;
  for (PhotoCrate& crate : photo.crates) {
    delivered += DeliverCrate(std::move(crate)) ? 1 : 0;
  }
  platform::LogInfo("photos: {} of the {} crates in {} are at the post office", delivered, photo.crates.size(), name);
}

}  // namespace

void photoGallerySave(render::renderTexture_s* capture, const std::vector<avatar::avatarInst_s*>& crates) {
  if (capture == nullptr) {
    return;
  }
  const platform::LocalDateTime now = platform::WallClockLocal(platform::HostWallClock());
  const std::string name = std::format("Photo {:04}-{:02}-{:02} {:02}-{:02}-{:02}.png", now.year, now.month, now.day, now.hour, now.minute, now.second);
  const std::vector<PhotoCrate> packed = PackCrates(crates);
  platform::LogInfo("photos: {} crates are in the photo", packed.size());
  TheGallery().Post([read = render::renderTextureGetPhotoReader(capture), name, chunk = packed.empty() ? std::vector<uint8_t>() : WriteCrates(packed)] { WritePhoto(read, name, chunk); });
}

void photoGalleryTick() {
  platform::Window* const window = platform::Window::Main();
  const std::vector<std::filesystem::path> dropped = window != nullptr ? window->TakeDroppedFiles() : std::vector<std::filesystem::path>();
  if (replay::replayRecording() || replay::replayPlaying()) {
    return;
  }
  for (const std::filesystem::path& path : dropped) {
    TheGallery().Post([path] { TakeIn(path); });
  }
  if (garden::gardenMainGetSceneInPlay() == nullptr || garden::support::IsClientOfRunningSession()) {
    return;
  }
  static platform::Ticks nextLook = 0;
  if (platform::Now() >= nextLook) {
    nextLook = platform::Now() + kLookEvery;
    TheGallery().Look();
  }
  for (Received& photo : TheGallery().TakeReceived()) {
    Open(std::move(photo));
  }
}

void photoGalleryShutdown() {
  TheGallery().Shutdown();
}

}  // namespace detip::native::photos
