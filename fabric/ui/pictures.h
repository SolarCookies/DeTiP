#pragma once

// The pictures the windows show: the mods' own files, read and made small on a thread of their own and kept as textures
// while they are looked at. One not shown for a while is let go and read again when it is next asked for.

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "fabric/ui/program.h"

namespace detip::native::fabric::ui {

// A picture made to fit `side`, each texel the average of those it stands for.
Image Fitted(Image image, uint32_t side);

class Pictures {
 public:
  explicit Pictures(const Program& program);
  ~Pictures();
  Pictures(const Pictures&) = delete;
  Pictures& operator=(const Pictures&) = delete;

  // A picture as large as its file has it, at most `side` on a side; none until it's read, and for one that can't be.
  std::optional<Shown> Get(const std::filesystem::path& file, uint32_t side = kTileSide);
  // A texture asset's picture, by the asset's file.
  std::optional<Shown> OfTexture(const std::filesystem::path& asset_file, uint32_t side = kTileSide);
  // Why a picture asked for can't be shown, empty for one that can or isn't read yet.
  std::string ProblemOf(const std::filesystem::path& file, uint32_t side = kTileSide) const;
  // The size a picture's file has, for one that was read.
  ImVec2 SizeOf(const std::filesystem::path& file) const;

  // Once a frame: takes what was read, and lets go of what isn't shown any more.
  void Frame();
  // The files may have changed: each is read again when its time or size did.
  void Refresh();

  static constexpr uint32_t kTileSide = 256;
  static constexpr uint32_t kLargeSide = 1024;

 private:
  struct Entry {
    std::filesystem::path file;
    uint32_t side = 0;
    uint64_t stamp = 0;  // the file as it was read: its time and size
    bool waiting = false;
    std::optional<Shown> shown;
    ImVec2 size;
    std::string problem;
    int last_frame = 0;
  };
  struct Work {
    std::string key;
    std::filesystem::path file;
    uint32_t side = 0;
    uint64_t stamp = 0;      // the one it had, 0 for a file not read yet, and then the one it has
    bool unchanged = false;  // the picture there is still holds
    std::optional<Image> image;
    ImVec2 size;
    std::string problem;
  };

  void Ask(const std::string& key, Entry& entry);
  void Drop(Entry& entry);
  void Read();

  const Program& program_;
  std::map<std::string, std::filesystem::path> beside_;  // each texture asset's picture file, until Refresh
  std::map<std::string, Entry> entries_;  // by side and path

  std::mutex mutex_;
  std::condition_variable changed_;
  std::vector<Work> asked_;  // the last one first
  std::vector<Work> read_;
  bool stopping_ = false;
  std::thread thread_;  // started by the first picture asked for
};

}  // namespace detip::native::fabric::ui
