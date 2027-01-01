// The installer as a thread of this program (launcher_installer.h).

#include "app/launcher/launcher_installer.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <utility>

#include "install/image_file.h"
#include "install/install.h"
#include "install/output.h"
#include "install/progress.h"
#include "platform/platform_files.h"
#include "platform/platform_thread.h"
#include "platform/platform_window.h"

namespace detip::native::app::launcher {

namespace {

constexpr unsigned kMaxJobs = 6;
// Little is held at a time: the least phone has 4 GB for everything on it.
constexpr uint64_t kQueueBytes = 96ull << 20;

// A disc image through the platform layer, which also opens what the system's file picker gives and that has no path.
class PlatformImage final : public install::ImageFile {
 public:
  static std::shared_ptr<install::ImageFile> Open(const std::filesystem::path& path) {
    auto image = std::make_shared<PlatformImage>();
    image->file_ = platform::File::Open(path, platform::FileMode::kRead);
    const int64_t size = image->file_ ? image->file_.Size() : -1;
    if (size < 0) {
      return nullptr;
    }
    image->size_ = uint64_t(size);
    return image;
  }

  uint64_t Size() const override { return size_; }

  bool Read(uint64_t offset, void* buffer, size_t size) override {
    return offset <= size_ && size <= size_ - offset && file_.Seek(int64_t(offset), platform::SeekFrom::kStart) == int64_t(offset) && file_.Read(buffer, size) == size;
  }

 private:
  platform::File file_;
  uint64_t size_ = 0;
};

}  // namespace

// Without what only a computer's player has a use for: the pictures other programs show, and the movies, which no such system
// has a decoder for yet (platform_movie_none.cpp).
const double InstallerRun::kGigabytes = 6.5;

struct InstallerRun::Run {
  std::thread thread;
  std::atomic<bool> stop = false;
  std::atomic<bool> running = false;
  std::mutex mutex;
  std::vector<std::string> lines;
};

InstallerRun::InstallerRun() : run_(std::make_unique<Run>()) {}

InstallerRun::~InstallerRun() {
  Stop();
}

bool InstallerRun::Start(const std::filesystem::path& source, const std::filesystem::path& out, std::string* why) {
  Stop();
  install::Options options;
  options.source = source;
  options.out = out;
  options.data = platform::ShippedFolder() / "data";
  options.jobs = std::clamp(std::thread::hardware_concurrency(), 1u, kMaxJobs);
  options.queue_bytes = kQueueBytes;
  options.pictures = false;
  options.leave_out = {"movies"};
  options.progress = true;
  options.stop = &run_->stop;
  if (!platform::Exists(source)) {  // no path: chosen in the system's file picker
    options.image = PlatformImage::Open(source);
    if (!options.image) {
      *why = "The chosen file could not be opened.";
      return false;
    }
  }
  platform::SetScreenSaverEnabled(false);  // an install takes minutes in which nobody touches anything
  run_->stop = false;
  run_->running = true;
  install::SetOutput([run = run_.get()](const std::string& line) {
    std::lock_guard lock(run->mutex);
    run->lines.push_back(line);
  });
  run_->thread = std::thread([run = run_.get(), options = std::move(options)] {
    platform::SetCurrentThreadName("installer");
    install::Progress::PrintFinished(install::RunInstall(options));
    run->running = false;
  });
  return true;
}

std::vector<std::string> InstallerRun::TakeLines() {
  std::lock_guard lock(run_->mutex);
  return std::exchange(run_->lines, {});
}

bool InstallerRun::IsRunning() {
  return run_->running;
}

void InstallerRun::Stop() {
  if (!run_->thread.joinable()) {
    return;
  }
  run_->stop = true;
  run_->thread.join();
  install::SetOutput(nullptr);
  platform::SetScreenSaverEnabled(true);
  TakeLines();
}

}  // namespace detip::native::app::launcher
