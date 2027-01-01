#pragma once

// The installed game's textures for the mods' windows: any level and face of a DDS file, decoded. Any thread.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include "fabric/ui/program.h"

namespace detip::native::modding::ui {

std::optional<fabric::ui::TextureShape> TextureShapeOf(const std::filesystem::path& file, std::string* why);
// `face` counts through the faces of a cube, or the pictures of an array.
std::optional<fabric::ui::Image> TextureLevel(const std::filesystem::path& file, uint32_t level, uint32_t face, std::string* why);
// The smallest level that still fills a tile of the content browser: what a list of thousands decodes quickly.
std::optional<fabric::ui::Image> TextureSmall(const std::filesystem::path& file, std::string* why);

}  // namespace detip::native::modding::ui
