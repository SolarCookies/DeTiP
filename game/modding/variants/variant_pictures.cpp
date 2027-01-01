#include "game/modding/variants/variant_pictures.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <mutex>
#include <system_error>
#include <utility>

#include "game/modding/modding_pictures.h"

namespace detip::native::modding::variants {

namespace {

constexpr size_t kChannels = 4;

PictureInfo Look(const std::filesystem::path& file) {
  PictureInfo info;
  const std::optional<Picture> picture = ReadPicture(file, &info.error);
  if (!picture) {
    return info;
  }
  std::array<bool, 256> used{};
  const std::vector<uint8_t>& rgba = picture->rgba;
  for (size_t at = 0; at < rgba.size(); at += kChannels) {
    info.grey &= rgba[at] == rgba[at + 1] && rgba[at] == rgba[at + 2];
    info.opaque &= rgba[at + 3] == 255;
    used[rgba[at]] = true;
  }
  for (size_t grey = 0; grey < used.size(); ++grey) {
    if (used[grey]) {
      info.greys.push_back(static_cast<uint8_t>(grey));
    }
  }
  return info;
}

struct Held {
  std::filesystem::file_time_type written;
  PictureInfo info;
};
std::mutex gMutex;
std::map<std::filesystem::path, Held> gHeld;

}  // namespace

PictureInfo PictureInfoOf(const std::filesystem::path& file) {
  std::error_code error;
  const auto written = std::filesystem::last_write_time(file, error);
  if (error) {
    return {.error = std::format("{} is not there", file.string())};
  }
  {
    std::lock_guard lock(gMutex);
    if (const auto found = gHeld.find(file); found != gHeld.end() && found->second.written == written) {
      return found->second.info;
    }
  }
  PictureInfo info = Look(file);  // outside the lock: a large picture takes a while
  std::lock_guard lock(gMutex);
  gHeld[file] = {written, info};
  return info;
}

std::optional<render::PartPicture> ReadParts(const std::filesystem::path& file, std::string* why) {
  const std::optional<Picture> picture = ReadPicture(file, why);
  if (!picture) {
    return std::nullopt;
  }
  render::PartPicture parts{.width = picture->width, .height = picture->height};
  parts.parts.resize(picture->rgba.size() / kChannels);
  for (size_t texel = 0; texel < parts.parts.size(); ++texel) {
    parts.parts[texel] = picture->rgba[texel * kChannels];
  }
  return parts;
}

std::optional<render::MapPicture> ReadMap(const std::filesystem::path& file, std::string* why) {
  std::optional<Picture> picture = ReadPicture(file, why);
  return picture ? std::optional(render::MapPicture{.width = picture->width, .height = picture->height, .rgba = std::move(picture->rgba)}) : std::nullopt;
}

render::MapPicture PackedMaps(const render::MapPicture* glow, bool glow_coloured, const render::MapPicture* metal) {
  uint32_t width = 1;
  uint32_t height = 1;
  for (const render::MapPicture* const map : {glow, metal}) {
    width = std::max(width, map != nullptr ? map->width : 0);
    height = std::max(height, map != nullptr ? map->height : 0);
  }
  render::MapPicture packed{.width = width, .height = height};
  packed.rgba.resize(size_t{width} * height * kChannels);
  if (glow != nullptr) {
    const render::MapPicture from = render::Resized(*glow, width, height);
    for (size_t at = 0; at < packed.rgba.size(); at += kChannels) {
      for (size_t c = 0; c < 3; ++c) {
        packed.rgba[at + c] = glow_coloured ? static_cast<uint8_t>((from.rgba[at + c] * from.rgba[at + 3] + 127) / 255) : from.rgba[at];
      }
    }
  }
  if (metal != nullptr) {
    const render::MapPicture from = render::Resized(*metal, width, height);
    for (size_t at = 0; at < packed.rgba.size(); at += kChannels) {
      packed.rgba[at + 3] = from.rgba[at];
    }
  }
  return packed;
}

render::MapPicture Coloured(const render::PartPicture& parts, const std::array<uint32_t, 256>& colours) {
  render::MapPicture coloured{.width = parts.width, .height = parts.height};
  coloured.rgba.reserve(parts.parts.size() * kChannels);
  for (const uint8_t part : parts.parts) {
    const uint32_t colour = colours[part];
    coloured.rgba.insert(coloured.rgba.end(), {static_cast<uint8_t>(colour), static_cast<uint8_t>(colour >> 8), static_cast<uint8_t>(colour >> 16), 255});
  }
  return coloured;
}

render::MapPicture GlowDrawn(const render::PartPicture& parts, const std::array<uint32_t, 256>& colours, const render::MapPicture& maps, bool glow_coloured) {
  render::MapPicture glow = render::Resized(maps, parts.width, parts.height);
  const render::MapPicture part = Coloured(parts, colours);
  for (size_t at = 0; at < glow.rgba.size(); at += kChannels) {
    for (size_t c = 0; c < 3 && !glow_coloured; ++c) {
      glow.rgba[at + c] = static_cast<uint8_t>((part.rgba[at + c] * glow.rgba[at + c] + 127) / 255);
    }
    glow.rgba[at + 3] = 255;
  }
  return glow;
}

}  // namespace detip::native::modding::variants
