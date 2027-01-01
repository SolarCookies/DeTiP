// photo_gallery, native only: the camera's photos as PNG files. See photo_gallery.h.

#include "game/photos/photo_gallery.h"

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <utility>

#include "game/photos/photo_folder.h"
#include "game/photos/photo_release.h"
#include "game/render/render_photo.h"
#include "game/replay/replay.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/tags/tags_bytes.h"
#include "install/png.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"
#include "platform/platform_window.h"

namespace detip::native::photos {

namespace {

constexpr std::string_view kFolderPrefix = "folder_";  // as long as the album's own, which the sort reads past

// A folder picture's JPEGs: the album's photo and thumbnail sizes, in the slideshow's slots.
constexpr uint32_t kPhotoBytes = 0x2D000;
constexpr uint32_t kThumbnailWidth = 320;
constexpr uint32_t kThumbnailHeight = 180;
constexpr uint32_t kThumbnailBytes = 0x8000;
constexpr uint32_t kTagNone = 1;

// What the threads tell the game, a word and then its parts (tags_bytes.h). The numbers are kept in recordings.
enum class Event : uint32_t {
  kPictures = 1,  // the content and title of each picture of the folder alone, then the content of each album photo with a picture, then of each that holds something
  kHolds = 2,     // the content of a photo that holds something from now on
  kLoaded = 3,    // the content of a folder picture and its block, empty when it cannot be shown
  kRelease = 4,   // the content of a picture, its file's name and its crates' chunk
};

using EventBytes = std::vector<uint8_t>;

EventBytes NewEvent(Event event) {
  EventBytes bytes;
  tags::bytes::Put32(bytes, static_cast<uint32_t>(event));
  return bytes;
}

// A thread that does its jobs in order, started by the first.
class Worker {
 public:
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

  // The jobs there are done, then the thread ends.
  void Shutdown() {
    {
      std::lock_guard lock(mutex_);
      ending_ = true;
    }
    changed_.notify_one();
    thread_.Join();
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

  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<std::function<void()>> jobs_;
  bool ending_ = false;
  platform::Thread thread_;
};

// The two threads and what they have to tell.
struct Gallery {
  Worker writer;  // the photos taken, which are slow to pack, and all that has to come after them
  Worker reader;  // what the player waits for
  std::mutex mutex;
  std::vector<EventBytes> events;

  void Tell(EventBytes event) {
    std::lock_guard lock(mutex);
    events.push_back(std::move(event));
  }
};

Gallery& TheGallery() {
  static Gallery gallery;
  return gallery;
}

// What the game knows, from the events alone.
struct Known {
  std::set<std::string, std::less<>> holding;  // the photos, by content name, whose picture holds something
  std::set<std::string, std::less<>> pictured;  // the album photos that have a picture or had one
  enum class Look : uint8_t { kNone, kLooking, kOutdated, kDone } look = Look::kNone;  // outdated: under way for a My Photos closed since
  std::vector<GalleryPicture> pictures;
  std::map<std::string, std::optional<std::vector<uint8_t>>, std::less<>> loads;  // none while it loads, empty when it cannot be
};

Known& TheKnown() {
  static Known known;
  return known;
}

// The paths of the folder's own pictures by the content names they were last given. The reader's thread only, but for
// PathOfPicture's callers, which the lock is for.
struct Names {
  std::mutex mutex;
  std::map<std::string, std::filesystem::path> paths;
};

Names& TheNames() {
  static Names names;
  return names;
}

std::filesystem::path PathOfPicture(const std::string& content) {
  if (!IsFolderPicture(content)) {
    return FolderPathOf(content);
  }
  Names& names = TheNames();
  std::lock_guard lock(names.mutex);
  const auto found = names.paths.find(content);
  return found != names.paths.end() ? found->second : std::filesystem::path();
}

void TellRelease(const std::string& content, const std::string& file, const std::vector<PhotoCrate>& crates) {
  EventBytes event = NewEvent(Event::kRelease);
  tags::bytes::PutKey(event, content);
  tags::bytes::PutKey(event, file);
  tags::bytes::PutBlock(event, WriteCrates(crates));
  TheGallery().Tell(std::move(event));
}

// ---------------------------------------------------------------------------------------------------------------------
// The threads' jobs
// ---------------------------------------------------------------------------------------------------------------------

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
  const std::vector<uint8_t> file = install::EncodePng(image, chunks);
  if (file.empty() || !FolderSave(name, file)) {
    platform::LogWarn("photos: {} could not be written", name);
    return;
  }
  platform::LogInfo("photos: {} saved, {} by {}, with {} bytes of crates", name, image.width, image.height, crates.size());
}

void TellHolds(const std::string& content) {
  EventBytes event = NewEvent(Event::kHolds);
  tags::bytes::PutKey(event, content);
  TheGallery().Tell(std::move(event));
}

void PutContents(EventBytes& event, const std::vector<std::string>& contents) {
  tags::bytes::Put32(event, static_cast<uint32_t>(contents.size()));
  for (const std::string& content : contents) {
    tags::bytes::PutKey(event, content);
  }
}

void LookThrough(const std::vector<std::string>& album) {
  Names& names = TheNames();
  std::lock_guard lock(names.mutex);
  names.paths.clear();
  const std::vector<FolderPicture> pictures = FolderLook(album);
  EventBytes event = NewEvent(Event::kPictures);
  tags::bytes::Put32(event, static_cast<uint32_t>(std::ranges::count_if(pictures, [](const FolderPicture& picture) { return picture.content.empty(); })));
  std::vector<std::string> holding;
  for (const FolderPicture& picture : pictures) {
    std::string content = picture.content;
    if (content.empty()) {
      content = std::format("{}{:08x}", kFolderPrefix, names.paths.size());
      names.paths.emplace(content, picture.path);
      tags::bytes::PutKey(event, content);
      tags::bytes::PutKey(event, TextOf(picture.path.stem()));
    }
    if (picture.holds) {
      holding.push_back(std::move(content));
    }
  }
  PutContents(event, FolderAlbum());
  PutContents(event, holding);
  TheGallery().Tell(std::move(event));
}

// The picture as the album's content files are laid out; empty when it cannot be shown.
std::vector<uint8_t> AlbumBlock(const std::filesystem::path& path) {
  std::string why = "it cannot be read";
  const std::vector<uint8_t> file = ReadPicture(path);
  const std::optional<install::PngImage> image = file.empty() ? std::nullopt : install::DecodePng(file, &why);
  if (!image) {
    platform::LogWarn("photos: {} cannot be shown: {}", TextOf(path.filename()), why);
    return {};
  }
  const auto jpeg = [&image](uint32_t width, uint32_t height, uint32_t most) { return render::renderPictureToJpeg(image->pixels, image->channels, image->width, image->height, width, height, most); };
  const std::vector<uint8_t> photo = jpeg(render::kPhotoWidth, render::kPhotoHeight, kPhotoBytes);
  const std::vector<uint8_t> thumbnail = jpeg(kThumbnailWidth, kThumbnailHeight, kThumbnailBytes);
  if (photo.empty() || thumbnail.empty()) {
    platform::LogWarn("photos: {} cannot be shown: it does not fit", TextOf(path.filename()));
    return {};
  }
  support::supportPinataPhotoThumbnailLayout_s header{};
  header.sizeA = static_cast<uint32_t>(photo.size());
  header.sizeB = static_cast<uint32_t>(thumbnail.size());
  for (uint32_t& tag : header.statsA) {
    tag = kTagNone;
  }
  std::vector<uint8_t> block(sizeof(header));
  std::memcpy(block.data(), &header, sizeof(header));
  block.insert(block.end(), photo.begin(), photo.end());
  block.insert(block.end(), thumbnail.begin(), thumbnail.end());
  return block;
}

void LoadPicture(const std::string& content) {
  EventBytes event = NewEvent(Event::kLoaded);
  tags::bytes::PutKey(event, content);
  tags::bytes::PutBlock(event, AlbumBlock(PathOfPicture(content)));
  TheGallery().Tell(std::move(event));
}

void TakeIn(const std::filesystem::path& dropped) {
  const std::vector<uint8_t> file = ReadPicture(dropped);
  if (file.empty()) {
    platform::LogWarn("photos: {} was dropped on the window, which is not a photo", TextOf(dropped.filename()));
    return;
  }
  if (const std::optional<std::vector<PhotoCrate>> crates = ReadPictureCrates(dropped)) {
    TellRelease({}, FolderKeep(dropped, file), *crates);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The events
// ---------------------------------------------------------------------------------------------------------------------

bool TakeContents(const uint8_t*& at, const uint8_t* end, std::set<std::string, std::less<>>* contents) {
  contents->clear();
  uint32_t count = 0;
  if (!tags::bytes::Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    std::string content;
    if (!tags::bytes::GetKey(at, end, &content)) {
      return false;
    }
    contents->insert(std::move(content));
  }
  return true;
}

// False for an event that does not read, as of a damaged recording.
bool TakePictures(const uint8_t* at, const uint8_t* end) {
  Known& known = TheKnown();
  known.pictures.clear();
  uint32_t count = 0;
  if (!tags::bytes::Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    GalleryPicture picture;
    if (!tags::bytes::GetKey(at, end, &picture.content) || !tags::bytes::GetKey(at, end, &picture.title)) {
      return false;
    }
    known.pictures.push_back(std::move(picture));
  }
  return TakeContents(at, end, &known.pictured) && TakeContents(at, end, &known.holding);
}

bool TakeEvent(const uint8_t* at, const uint8_t* end) {
  Known& known = TheKnown();
  uint32_t event = 0;
  if (!tags::bytes::Get32(at, end, &event)) {
    return false;
  }
  if (static_cast<Event>(event) == Event::kPictures) {
    const bool read = TakePictures(at, end);
    known.look = known.look == Known::Look::kOutdated ? Known::Look::kNone : Known::Look::kDone;
    return read;
  }
  std::string name;
  if (!tags::bytes::GetKey(at, end, &name)) {
    return false;
  }
  if (static_cast<Event>(event) == Event::kHolds) {
    known.pictured.insert(name);
    known.holding.insert(std::move(name));
    return true;
  }
  std::string file;
  if (static_cast<Event>(event) == Event::kRelease && !tags::bytes::GetKey(at, end, &file)) {
    return false;
  }
  std::vector<uint8_t> block;
  if (!tags::bytes::GetBlock(at, end, &block)) {
    return false;
  }
  if (static_cast<Event>(event) == Event::kLoaded) {
    if (const auto load = known.loads.find(name); load != known.loads.end()) {
      load->second = std::move(block);
    }
    return true;
  }
  if (static_cast<Event>(event) != Event::kRelease) {
    return false;
  }
  if (std::optional<std::vector<PhotoCrate>> crates = ReadCrates(block)) {
    photoRelease(std::move(name), std::move(file), std::move(*crates));
  }
  return true;
}

// Whether the threads' files are left alone: in a replay the recording tells what they held.
bool OnlyPlays() {
  return replay::replayPlaying();
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The camera
// ---------------------------------------------------------------------------------------------------------------------

void photoGallerySave(render::renderTexture_s* capture, const std::vector<avatar::avatarInst_s*>& crates) {
  if (capture == nullptr) {
    return;
  }
  const platform::LocalDateTime now = platform::WallClockLocal(platform::HostWallClock());
  const std::string name = std::format("Photo {:04}-{:02}-{:02} {:02}-{:02}-{:02}.png", now.year, now.month, now.day, now.hour, now.minute, now.second);
  const std::vector<PhotoCrate> packed = PackCrates(crates);
  platform::LogInfo("photos: {} crates are in the photo", packed.size());
  TheGallery().writer.Post([read = render::renderTextureGetPhotoReader(capture), name, chunk = packed.empty() ? std::vector<uint8_t>() : WriteCrates(packed)] { WritePhoto(read, name, chunk); });
}

void photoGalleryNameLast(std::string_view content) {
  TheGallery().writer.Post([content = std::string(content)] {
    if (FolderNameLast(content)) {
      TellHolds(content);
    }
  });
}

void photoGalleryAdd(std::string_view content, PhotoCrate crate) {
  TheGallery().writer.Post([content = std::string(content), crate = std::move(crate)]() mutable {
    if (FolderAdd(content, std::move(crate))) {
      platform::LogInfo("photos: the captured pinata is in {}", TextOf(FolderPathOf(content).filename()));
      TellHolds(content);
    } else {
      platform::LogWarn("photos: the captured pinata could not be put into the picture of {}", content);
    }
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// My Photos
// ---------------------------------------------------------------------------------------------------------------------

bool IsFolderPicture(std::string_view content) {
  return content.starts_with(kFolderPrefix);
}

const std::vector<GalleryPicture>* photoGalleryLook(const std::vector<std::string>& album) {
  Known& known = TheKnown();
  if (OnlyPlays() && !replay::replayPhotosNoted()) {
    known.look = Known::Look::kDone;  // a recording from before the pictures were in it
  }
  if (known.look == Known::Look::kNone) {
    known.look = Known::Look::kLooking;
    if (!OnlyPlays()) {
      TheGallery().reader.Post([album] { LookThrough(album); });
    }
  }
  return known.look == Known::Look::kDone ? &known.pictures : nullptr;
}

PictureLoad photoGalleryLoad(std::string_view content) {
  Known& known = TheKnown();
  const auto load = known.loads.find(content);
  if (load != known.loads.end()) {
    return !load->second ? PictureLoad::kLoading : load->second->empty() ? PictureLoad::kFailed : PictureLoad::kLoaded;
  }
  known.loads.emplace(content, std::nullopt);
  if (!OnlyPlays()) {
    TheGallery().reader.Post([content = std::string(content)] { LoadPicture(content); });
  }
  return PictureLoad::kLoading;
}

const uint8_t* photoGalleryLoaded(std::string_view content) {
  return TheKnown().loads.find(content)->second->data();
}

void photoGalleryLetGo(std::string_view content) {
  Known& known = TheKnown();
  if (const auto load = known.loads.find(content); load != known.loads.end()) {
    known.loads.erase(load);
  }
}

void photoGalleryClose() {
  Known& known = TheKnown();
  known.loads.clear();
  known.pictures.clear();
  known.look = known.look == Known::Look::kDone || known.look == Known::Look::kNone ? Known::Look::kNone : Known::Look::kOutdated;
}

bool photoGalleryHolds(std::string_view content) {
  return TheKnown().holding.contains(content);
}

bool photoGalleryHasPicture(std::string_view content) {
  return TheKnown().pictured.contains(content);
}

// On the writer's thread, as the picture may still have to get what was captured with it.
void photoGalleryRelease(std::string_view content) {
  if (OnlyPlays()) {
    return;
  }
  TheGallery().writer.Post([content = std::string(content)] {
    const std::filesystem::path path = PathOfPicture(content);
    if (const std::optional<std::vector<PhotoCrate>> crates = ReadPictureCrates(path)) {
      TellRelease(content, TextOf(path.filename()), *crates);
    }
  });
}

// On the writer's thread too, as the picture may be released again before this is done.
void photoGalleryUnpacked(const std::string& content, const std::string& file, std::vector<PhotoCrate> left) {
  if (left.empty()) {
    TheKnown().holding.erase(content);
  }
  if (!OnlyPlays()) {
    TheGallery().writer.Post([file, left = std::move(left)] { FolderUnpacked(file, left); });
  }
}

void photoGalleryDelete(std::string_view content) {
  Known& known = TheKnown();
  if (const auto held = known.holding.find(content); held != known.holding.end()) {
    known.holding.erase(held);
  }
  if (OnlyPlays()) {
    return;
  }
  TheGallery().writer.Post([content = std::string(content)] {
    if (!IsFolderPicture(content)) {
      FolderDelete(content);
    } else if (const std::filesystem::path path = PathOfPicture(content); !path.empty()) {
      FolderDelete(path);
    }
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// The frame
// ---------------------------------------------------------------------------------------------------------------------

void photoGalleryFrameEnd() {
  platform::Window* const window = platform::Window::Main();
  const std::vector<std::filesystem::path> dropped = window != nullptr ? window->TakeDroppedFiles() : std::vector<std::filesystem::path>();
  Gallery& gallery = TheGallery();
  std::vector<EventBytes> events;
  {
    std::lock_guard lock(gallery.mutex);
    events.swap(gallery.events);
  }
  if (OnlyPlays()) {
    return;
  }
  for (const std::filesystem::path& path : dropped) {
    gallery.reader.Post([path] { TakeIn(path); });
  }
  for (const EventBytes& event : events) {
    replay::replayNotePhotos(std::string_view(reinterpret_cast<const char*>(event.data()), event.size()));
    TakeEvent(event.data(), event.data() + event.size());
  }
}

void photoGalleryPlay(std::string_view event) {
  const auto* const at = reinterpret_cast<const uint8_t*>(event.data());
  if (!TakeEvent(at, at + event.size())) {
    platform::LogWarn("photos: an event of the recording does not read");
  }
}

void photoGalleryShutdown() {
  TheGallery().writer.Shutdown();
  TheGallery().reader.Shutdown();
}

}  // namespace detip::native::photos
