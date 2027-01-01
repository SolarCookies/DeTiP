#include "game/modding/ui/ui_textures.h"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

#include "assets/asset_content.h"
#include "fabric/names.h"
#include "fabric/ui/pictures.h"
#include "game/modding/ui/ui_library.h"
#include "install/dds.h"
#include "install/texture_png.h"

namespace detip::native::modding::ui {

namespace {

struct Texture {
  assets::ContentBytes bytes;
  install::DdsDescription description;
};

std::optional<Texture> Read(const std::filesystem::path& file, std::string* why) {
  Texture texture{.bytes = ReadLibraryFile(file, why), .description = {}};
  if (!texture.bytes) {
    return std::nullopt;
  }
  const std::optional<install::DdsDescription> description = install::ReadDdsHeader(texture.bytes.Bytes());
  if (!description || install::DdsLayout(*description).FileBytes() > texture.bytes.Size()) {
    if (why != nullptr) {
      *why = fabric::Utf8(file) + " is not a texture that can be read";
    }
    return std::nullopt;
  }
  texture.description = *description;
  return texture;
}

uint32_t FacesOf(const install::DdsDescription& description) {
  return description.elements * (description.cube ? 6u : 1u);
}

// One level of one face as RGBA8: cut out as a DDS of its own, which the installer's decoder reads as it reads any other.
std::optional<fabric::ui::Image> Decode(const Texture& texture, uint32_t level, uint32_t face, std::string* why) {
  const install::DdsLayout layout(texture.description);
  level = std::min(level, texture.description.levels - 1);
  face = std::min(face, FacesOf(texture.description) - 1);
  const install::DdsDescription alone{.format = texture.description.format, .width = std::max(texture.description.width >> level, 1u), .height = std::max(texture.description.height >> level, 1u), .levels = 1, .elements = 1, .cube = false};
  std::vector<uint8_t> dds = install::DdsLayout(alone).Header();
  const std::span<const uint8_t> texels = texture.bytes.Bytes().subspan(layout.Offset(face / layout.Faces(), face % layout.Faces(), level), layout.LevelBytes(level));
  dds.insert(dds.end(), texels.begin(), texels.end());
  std::optional<install::PngImage> decoded = install::TexturePngImage(dds, why);
  if (!decoded) {
    return std::nullopt;
  }
  fabric::ui::Image image{.width = decoded->width, .height = decoded->height, .rgba = {}};
  const size_t channels = decoded->channels;
  if (channels == 4) {
    image.rgba = std::move(decoded->pixels);
    return image;
  }
  image.rgba.reserve(decoded->pixels.size() / channels * 4);
  for (size_t at = 0; at + channels <= decoded->pixels.size(); at += channels) {
    const uint8_t* const texel = &decoded->pixels[at];
    image.rgba.insert(image.rgba.end(), {texel[0], texel[channels == 3 ? 1 : 0], texel[channels == 3 ? 2 : 0], 255});
  }
  return image;
}

}  // namespace

std::optional<fabric::ui::TextureShape> TextureShapeOf(const std::filesystem::path& file, std::string* why) {
  const std::optional<Texture> texture = Read(file, why);
  if (!texture) {
    return std::nullopt;
  }
  const install::DdsDescription& description = texture->description;
  return fabric::ui::TextureShape{.format = std::string(install::DxgiName(description.format)), .width = description.width, .height = description.height, .levels = description.levels, .faces = FacesOf(description)};
}

std::optional<fabric::ui::Image> TextureLevel(const std::filesystem::path& file, uint32_t level, uint32_t face, std::string* why) {
  const std::optional<Texture> texture = Read(file, why);
  return texture ? Decode(*texture, level, face, why) : std::nullopt;
}

std::optional<fabric::ui::Image> TextureSmall(const std::filesystem::path& file, std::string* why) {
  const std::optional<Texture> texture = Read(file, why);
  if (!texture) {
    return std::nullopt;
  }
  const uint32_t largest = std::max(texture->description.width, texture->description.height);
  uint32_t level = 0;
  while (level + 1 < texture->description.levels && (largest >> (level + 1)) >= fabric::ui::Pictures::kTileSide) {
    ++level;
  }
  return Decode(*texture, level, 0, why);
}

}  // namespace detip::native::modding::ui
