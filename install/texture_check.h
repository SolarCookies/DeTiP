#pragma once

// The check the first milestone asks for (docs/native_install.md 7): every installed DDS's base level, each face and
// frame of it, compared byte for byte with what the game's own texture cache makes of the same texels. The game's
// side is exactly what texture_convert.cpp's PlanConversion and ConvertBaseLevel run over guest memory: BaseLayout of
// the fetch, PlanLevel and the shared row conversion, here over the caff's .gpu bytes. The installer's side is the DDS
// read back from disk, so its header, its layout of the whole mip chain and its writing are all under test.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "install/caff.h"
#include "install/textures.h"

namespace detip::install {

struct TextureCheckReport {
  uint32_t textures = 0;        // textures checked
  uint32_t images = 0;          // base level images compared (faces times frames)
  uint32_t matched = 0;         // of those, byte identical
  uint64_t bytes = 0;           // bytes compared
  std::vector<std::string> problems;

  void Add(const TextureCheckReport& other);
};

TextureCheckReport CheckCaffTextures(const Caff& caff, const TextureOwner& owner, const std::filesystem::path& content);

}  // namespace detip::install
