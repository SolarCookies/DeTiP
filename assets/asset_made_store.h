#pragma once

// The made assets (asset_made.h) as the rest of the asset layer and the renderer's device see them.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

#include "assets/asset_content.h"
#include "assets/asset_index.h"
#include "assets/asset_made.h"

namespace detip::native::assets {

// A made texture's picture: a DDS of B8G8R8A8 texels with its smaller levels.
struct MadePicture {
  std::string name;
  uint64_t aid = 0;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t levels = 0;
  ContentBytes dds;
};

// What was made, in the order it was.
std::span<const MadePicture> MadePictures();
std::span<const MadeText> MadeTexts();

// The service's index, which the made assets join, and the content root it is of (asset_service.cpp).
Index& ServiceIndex();
const std::filesystem::path& ServiceContent();

}  // namespace detip::native::assets
