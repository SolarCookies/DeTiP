#include "game/modding/modding_pictures.h"

#include <format>
#include <fstream>
#include <iterator>
#include <memory>

#include <stb_image.h>

#include "fabric/content/content.h"
#include "fabric/names.h"

namespace detip::native::modding {

namespace {

constexpr int kChannels = 4;

}  // namespace

std::optional<Picture> DecodePicture(std::span<const uint8_t> bytes, std::string_view name, std::string* why) {
  int width = 0;
  int height = 0;
  const int size = static_cast<int>(bytes.size());
  if (stbi_info_from_memory(bytes.data(), size, &width, &height, nullptr) != 0 && (width > kMostSide || height > kMostSide)) {
    *why = std::format("{} is {} by {}, and {} is the most either way", name, width, height, kMostSide);
    return std::nullopt;
  }
  const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> rgba(stbi_load_from_memory(bytes.data(), size, &width, &height, nullptr, kChannels), &stbi_image_free);
  if (!rgba) {
    *why = std::format("{} is not a picture that can be read ({})", name, stbi_failure_reason());
    return std::nullopt;
  }
  const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height) * kChannels;
  return Picture{.width = static_cast<uint32_t>(width), .height = static_cast<uint32_t>(height), .rgba = {rgba.get(), rgba.get() + count}};
}

std::optional<Picture> ReadPicture(const std::filesystem::path& file, std::string* why) {
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    *why = std::format("{} cannot be opened", fabric::Utf8(file));
    return std::nullopt;
  }
  const std::vector<char> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  return DecodePicture({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, fabric::Utf8(file), why);
}

std::optional<Picture> ReadPictureOf(std::string_view texture, std::string* why) {
  const std::optional<std::filesystem::path> file = fabric::content::TexturePictureOf(texture, why);
  return file ? ReadPicture(*file, why) : std::nullopt;
}

}  // namespace detip::native::modding
