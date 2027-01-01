#include "game/modding/packets/ground_pictures.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>

#include <stb_image.h>

#include "core/profile.h"
#include "fabric/names.h"
#include "platform/platform_log.h"

namespace detip::native::modding::packets {

namespace {

using render::terrain::GroundPicture;

constexpr uint32_t kChannels = 4;

// A picture as it is read and resized: RGBA, rows without padding.
struct Image {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<float> texels;
};

std::vector<char> BytesOf(const std::filesystem::path& file) {
  std::ifstream stream(file, std::ios::binary | std::ios::ate);
  std::vector<char> bytes(stream ? static_cast<size_t>(stream.tellg()) : 0);
  stream.seekg(0);
  stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  return bytes;
}

const stbi_uc* Encoded(const std::vector<char>& bytes) {
  return reinterpret_cast<const stbi_uc*>(bytes.data());
}

// One axis of a picture brought to `to` texels: each the weighted mean of those under a triangle as wide as a texel of the
// coarser of the two sizes, past an edge those of the other side.
Image Resized(const Image& from, uint32_t to, bool across) {
  const uint32_t length = across ? from.width : from.height;
  if (length == to) {
    return from;
  }
  Image out{.width = across ? to : from.width, .height = across ? from.height : to};
  out.texels.assign(size_t{out.width} * out.height * kChannels, 0.0f);
  const float scale = static_cast<float>(length) / static_cast<float>(to);
  const float reach = std::max(scale, 1.0f);
  for (uint32_t i = 0; i < to; ++i) {
    const float centre = (static_cast<float>(i) + 0.5f) * scale - 0.5f;
    const int32_t first = static_cast<int32_t>(std::floor(centre - reach)) + 1;
    const int32_t last = static_cast<int32_t>(std::ceil(centre + reach)) - 1;
    float total = 0.0f;
    for (int32_t j = first; j <= last; ++j) {
      total += reach - std::abs(static_cast<float>(j) - centre);
    }
    const int32_t wrap = static_cast<int32_t>(length);
    for (int32_t j = first; j <= last; ++j) {
      const float weight = (reach - std::abs(static_cast<float>(j) - centre)) / total;
      const uint32_t source = static_cast<uint32_t>((j % wrap + wrap) % wrap);
      for (uint32_t line = 0; line < (across ? from.height : from.width); ++line) {
        const size_t read = (across ? size_t{line} * from.width + source : size_t{source} * from.width + line) * kChannels;
        const size_t write = (across ? size_t{line} * out.width + i : size_t{i} * out.width + line) * kChannels;
        for (uint32_t channel = 0; channel < kChannels; ++channel) {
          out.texels[write + channel] += from.texels[read + channel] * weight;
        }
      }
    }
  }
  return out;
}

std::vector<uint8_t> Rounded(const Image& image) {
  std::vector<uint8_t> bytes(image.texels.size());
  std::ranges::transform(image.texels, bytes.begin(), [](float value) { return static_cast<uint8_t>(std::clamp(value + 0.5f, 0.0f, 255.0f)); });
  return bytes;
}

// The next level: each texel the mean of the four below it.
Image Halved(const Image& from) {
  Image out{.width = from.width / 2, .height = from.height / 2};
  out.texels.reserve(size_t{out.width} * out.height * kChannels);
  for (uint32_t y = 0; y < out.height; ++y) {
    for (uint32_t x = 0; x < out.width; ++x) {
      const size_t top = (size_t{y} * 2 * from.width + x * 2) * kChannels;
      const size_t bottom = top + size_t{from.width} * kChannels;
      for (uint32_t channel = 0; channel < kChannels; ++channel) {
        out.texels.push_back((from.texels[top + channel] + from.texels[top + kChannels + channel] + from.texels[bottom + channel] + from.texels[bottom + kChannels + channel]) * 0.25f);
      }
    }
  }
  return out;
}

}  // namespace

uint32_t PictureSide(const std::vector<std::filesystem::path>& files) {
  uint32_t largest = kSmallestSide;
  for (const std::filesystem::path& file : files) {
    const std::vector<char> bytes = BytesOf(file);
    int width = 0;
    int height = 0;
    if (stbi_info_from_memory(Encoded(bytes), static_cast<int>(bytes.size()), &width, &height, nullptr) != 0) {
      largest = std::max({largest, static_cast<uint32_t>(width), static_cast<uint32_t>(height)});
    }
  }
  return std::bit_ceil(std::min(largest, kLargestSide));
}

std::optional<GroundPicture> ReadGroundPicture(const std::filesystem::path& file, uint32_t side, std::string* why) {
  const std::vector<char> bytes = BytesOf(file);
  int width = 0;
  int height = 0;
  const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded(stbi_load_from_memory(Encoded(bytes), static_cast<int>(bytes.size()), &width, &height, nullptr, kChannels), &stbi_image_free);
  if (decoded == nullptr) {
    *why = std::format("{} is not a picture that can be read ({})", fabric::Utf8(file), stbi_failure_reason());
    return std::nullopt;
  }
  Image image{.width = static_cast<uint32_t>(width), .height = static_cast<uint32_t>(height)};
  image.texels.assign(decoded.get(), decoded.get() + size_t{image.width} * image.height * kChannels);
  image = Resized(Resized(image, side, true), side, false);
  GroundPicture picture{.side = side};
  picture.levels.push_back(Rounded(image));
  while (image.width > 1) {
    image = Halved(image);
    picture.levels.push_back(Rounded(image));
  }
  return picture;
}

GroundPictureReader::GroundPictureReader(std::vector<std::filesystem::path> all) : all_(std::move(all)) {}

GroundPictureReader::~GroundPictureReader() {
  {
    const std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_all();
  if (worker_.joinable()) {
    worker_.join();
  }
}

void GroundPictureReader::Ask(uint32_t layer, std::filesystem::path file) {
  const std::lock_guard lock(mutex_);
  asked_.emplace_back(layer, std::move(file));
  if (!worker_.joinable()) {
    worker_ = std::thread([this] { Run(); });
  }
  changed_.notify_one();
}

std::vector<std::pair<uint32_t, GroundPictureReader::Picture>> GroundPictureReader::TakeRead() {
  const std::lock_guard lock(mutex_);
  return std::exchange(read_, {});
}

void GroundPictureReader::Run() {
  DETIP_THREAD_NAME("ground pictures");
  const uint32_t side = PictureSide(all_);
  std::unique_lock lock(mutex_);
  while (true) {
    changed_.wait(lock, [this] { return stopping_ || !asked_.empty(); });
    if (stopping_) {
      return;
    }
    const auto [layer, file] = std::move(asked_.front());
    asked_.pop_front();
    lock.unlock();
    const auto start = std::chrono::steady_clock::now();
    std::string why;
    std::optional<GroundPicture> picture = ReadGroundPicture(file, side, &why);
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
    if (picture) {
      platform::LogInfo("packets: {} read at {} by {} in {:.0f} ms", fabric::Utf8(file), side, side, took.count());
    } else {
      platform::LogWarn("packets: {}; the game's own ground shows in its place", why);
    }
    lock.lock();
    if (picture) {
      read_.emplace_back(layer, std::make_shared<const GroundPicture>(std::move(*picture)));
    }
  }
}

}  // namespace detip::native::modding::packets
