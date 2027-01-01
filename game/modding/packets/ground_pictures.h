#pragma once

// ground pictures, native only: the colour pictures and normal maps of the mods' sand and snow, read from their files for
// the ground's shader (docs/native_fabric_packets.md 4). The shader reads them from one array, so all are brought to one
// size: the largest of them, a power of two, held to kLargestSide. A picture of that size is used texel for texel.

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "render/terrain/ground_surfaces.h"

namespace detip::native::modding::packets {

inline constexpr uint32_t kSmallestSide = 16;
inline constexpr uint32_t kLargestSide = 1024;

// The side all of these pictures are brought to; one that cannot be read does not count.
uint32_t PictureSide(const std::vector<std::filesystem::path>& files);

// A picture at that side with its smaller levels, wrapping at its edges as the ground repeats it. None, with `why`, for a
// file that is not a picture.
std::optional<render::terrain::GroundPicture> ReadGroundPicture(const std::filesystem::path& file, uint32_t side, std::string* why);

// Reads the pictures asked for on a thread of its own. Game thread, or whoever holds the drawing's lock.
class GroundPictureReader {
 public:
  using Picture = std::shared_ptr<const render::terrain::GroundPicture>;

  // `all`: every picture that may be asked for, which their one size is taken from.
  explicit GroundPictureReader(std::vector<std::filesystem::path> all);
  ~GroundPictureReader();
  GroundPictureReader(const GroundPictureReader&) = delete;
  GroundPictureReader& operator=(const GroundPictureReader&) = delete;

  void Ask(uint32_t layer, std::filesystem::path file);
  // The pictures read since the last call, each with the layer it was asked for.
  std::vector<std::pair<uint32_t, Picture>> TakeRead();

 private:
  void Run();

  std::vector<std::filesystem::path> all_;
  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<std::pair<uint32_t, std::filesystem::path>> asked_;
  std::vector<std::pair<uint32_t, Picture>> read_;
  bool stopping_ = false;
  std::thread worker_;  // started with the first picture asked for
};

}  // namespace detip::native::modding::packets
