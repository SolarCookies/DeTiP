#pragma once

// The PNG images a model's glb embeds for viewers (gltf_materials.h, docs/native_install.md 2.3, glTF materials), made by
// the model converter from the textures' own caffs, so a model never depends on the texture converter having run
// first: a model's private textures from its own caff, a shared texture from its caff in the pack, made once and kept
// for every model that embeds it. The PNG is the texture's copy as texture_png.h makes it.

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "install/caff.h"
#include "install/textures.h"

namespace detip::install {

using PngBytes = std::shared_ptr<const std::vector<uint8_t>>;

// The PNGs of the shared textures, by name. Any thread.
class SharedTexturePngs {
 public:
  // A shared texture's caff by the texture's name; none when there is no such texture or it cannot be read.
  using ReadCaff = std::function<std::optional<Caff>(const std::string& name)>;

  explicit SharedTexturePngs(ReadCaff read) : read_(std::move(read)) {}

  // The texture's PNG; null when it has none (a cube map) or its caff cannot be read.
  PngBytes Png(const std::string& name);

 private:
  ReadCaff read_;
  std::mutex mutex_;
  std::unordered_map<std::string, PngBytes> made_;
};

// The PNGs of a caff's own texture assets (a model's private textures), by their asset index in the caff; a texture
// without one is left out.
std::map<uint32_t, PngBytes> CaffTexturePngs(const Caff& caff, const TextureOwner& owner);

}  // namespace detip::install
