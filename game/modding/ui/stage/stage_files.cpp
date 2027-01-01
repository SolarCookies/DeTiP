#include "game/modding/ui/stage/stage_files.h"

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>

#include "assets/asset_made_store.h"
#include "game/modding/ui/stage/stage_textures.h"
#include "game/modding/ui/ui_library.h"

namespace detip::native::modding::ui {

namespace {

constexpr std::string_view kTexture = "aid_texture_";
// What a model's or an effect's text may name that is opened with it: an emitter has particles, and they more emitters.
constexpr std::array<std::string_view, 4> kOpenedWith = {kTexture, "aid_fxparticle_", "aid_fxemitter_", "aid_model_"};

// Reads an asset and all that is opened with it, each once.
class Reading {
 public:
  void Read(const std::string& name) {
    if (!read_.insert(name).second) {
      return;
    }
    const assets::ContentBytes bytes = File(name);
    if (!bytes || name.starts_with(kTexture)) {
      return;
    }
    // Its own textures are installed as assets inside it, one after another from 1.
    for (int number = 1; File(name + "#" + std::to_string(number)); ++number) {
    }
    for (const std::string& texture : SwapTextures(name)) {
      Read(texture);
    }
    for (const std::string_view kind : kOpenedWith) {
      ReadNamed(bytes.Text(), kind);
    }
  }

 private:
  // What an asset's file holds, or nothing for one that isn't there.
  static assets::ContentBytes File(std::string_view name) {
    const assets::Index& index = assets::ServiceIndex();
    const int32_t row = index.FindName(name);
    return row >= 0 ? ReadLibraryFile(assets::ServiceContent() / index.Row(static_cast<uint32_t>(row)).file, nullptr) : assets::ContentBytes();
  }

  void ReadNamed(std::string_view text, std::string_view kind) {
    for (size_t at = text.find(kind); at != std::string_view::npos; at = text.find(kind, at + kind.size())) {
      Read(std::string(text.substr(at, text.find('"', at) - at)));
    }
  }

  std::unordered_set<std::string> read_;
};

// One for all stages: a disk is not faster for being asked for several things at once.
class Reader {
 public:
  ~Reader() {
    if (!thread_.joinable()) {
      return;
    }
    {
      std::lock_guard lock(mutex_);
      stopping_ = true;
    }
    changed_.notify_all();
    thread_.join();
  }

  void Ask(std::vector<std::string> assets, std::shared_ptr<std::atomic<bool>> here) {
    {
      std::lock_guard lock(mutex_);
      work_.push_back({std::move(assets), std::move(here)});
    }
    if (!thread_.joinable()) {
      thread_ = std::thread([this] { Run(); });
    }
    changed_.notify_one();
  }

 private:
  struct Work {
    std::vector<std::string> assets;
    std::shared_ptr<std::atomic<bool>> here;
  };

  void Run() {
    std::unique_lock lock(mutex_);
    while (true) {
      changed_.wait(lock, [this] { return stopping_ || !work_.empty(); });
      if (stopping_) {
        return;
      }
      const Work work = std::move(work_.front());
      work_.pop_front();
      lock.unlock();
      Reading reading;
      for (const std::string& asset : work.assets) {
        if (work.here.use_count() > 1) {  // else nobody waits for it any more
          reading.Read(asset);
        }
      }
      *work.here = true;
      lock.lock();
    }
  }

  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<Work> work_;
  bool stopping_ = false;
  std::thread thread_;  // started by the first one asked for
};

Reader& TheReader() {
  static Reader reader;
  return reader;
}

}  // namespace

void FilesAhead::Read(std::vector<std::string> assets) {
  here_ = std::make_shared<std::atomic<bool>>(false);
  TheReader().Ask(std::move(assets), here_);
}

}  // namespace detip::native::modding::ui
