#include "install/texture_pngs.h"

#include "install/texture_png.h"

namespace detip::install {

namespace {

constexpr std::string_view kStandaloneType = "texture";

PngBytes PngOf(const ConvertedTexture& texture) {
  if (!texture.problem.empty()) return nullptr;
  std::vector<uint8_t> png = TexturePng(texture.dds);
  return png.empty() ? nullptr : std::make_shared<const std::vector<uint8_t>>(std::move(png));
}

}  // namespace

PngBytes SharedTexturePngs::Png(const std::string& name) {
  {
    std::lock_guard lock(mutex_);
    if (const auto found = made_.find(name); found != made_.end()) return found->second;
  }
  // Made outside the lock: two models asking at once may both make it, and the first kept wins.
  PngBytes png;
  if (const std::optional<Caff> caff = read_(name)) {
    const std::vector<ConvertedTexture> textures = ConvertCaffTextures(*caff, TextureOwner{name, std::string(kStandaloneType), {}});
    if (!textures.empty()) png = PngOf(textures.front());
  }
  std::lock_guard lock(mutex_);
  return made_.try_emplace(name, std::move(png)).first->second;
}

std::map<uint32_t, PngBytes> CaffTexturePngs(const Caff& caff, const TextureOwner& owner) {
  std::map<std::string, uint32_t> index_of;
  for (uint32_t i = 0; i < caff.assets.size(); ++i) {
    if (IsTextureTag(caff.assets[i].tag)) index_of[TextureName(owner, i)] = i;
  }
  std::map<uint32_t, PngBytes> pngs;
  for (const ConvertedTexture& texture : ConvertCaffTextures(caff, owner)) {
    const auto index = index_of.find(texture.facts.name);
    if (index == index_of.end()) continue;
    if (PngBytes png = PngOf(texture)) pngs[index->second] = std::move(png);
  }
  return pngs;
}

}  // namespace detip::install
