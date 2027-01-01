#include "render/raytracing/ray_texture_array.h"

#include <algorithm>
#include <vector>

#include "render/frame/frame_textures.h"
#include "render/terrain/ground_surfaces.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::raytracing {

namespace {

uint64_t KeyOf(const TextureRef& ref) {
  return uint64_t(ref.texture.value) << 16 | ref.frame;
}

// A picture at `side`: its own level of that size, or its largest with each texel repeated when it is smaller.
std::vector<uint8_t> PictureAt(const terrain::GroundPicture& picture, uint32_t side) {
  size_t level = 0;
  while (level + 1 < picture.levels.size() && picture.side >> level > side) {
    ++level;
  }
  const uint32_t own = std::max(picture.side >> level, 1u);
  if (own == side) {
    return picture.levels[level];
  }
  std::vector<uint8_t> texels(size_t(side) * side * 4);
  for (uint32_t y = 0; y < side; ++y) {
    for (uint32_t x = 0; x < side; ++x) {
      const size_t from = (size_t(y) * own / side * own + size_t(x) * own / side) * 4;
      std::copy_n(picture.levels[level].begin() + from, 4, texels.begin() + (size_t(y) * side + x) * 4);
    }
  }
  return texels;
}

}  // namespace

bool RayTextureArray::Make(rhi::CommandList* commands, rhi::Device* device, uint32_t side, uint32_t layers, uint32_t levels, const std::string& name) {
  if (made()) {
    return true;
  }
  rhi::TextureDesc desc;
  desc.type = rhi::TextureType::k2DArray;
  desc.format = rhi::Format::kRGBA8;
  desc.width = side;
  desc.height = side;
  desc.depth_or_layers = layers;
  desc.levels = levels;
  desc.usage = rhi::kUsageSampled | rhi::kUsageColourTarget;
  desc.name = name;
  texture_ = device->CreateTexture(desc);
  sampler_ = device->GetSampler(rhi::SamplerDesc{});
  rhi::TextureDesc small;
  small.width = 4;
  small.height = 4;
  small.name = name + " blit warm up";
  if (const rhi::TexturePtr source = texture_ ? device->CreateTexture(small) : nullptr) {
    rhi::TextureRegion to;
    to.texture = texture_.get();
    to.layer = layers - 1;
    rhi::TextureRegion from;
    from.texture = source.get();
    commands->BlitTexture(to, from);
  }
  return made();
}

bool RayTextureArray::Find(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer) const {
  const auto found = layers_.find(KeyOf(ref));
  if (found == layers_.end()) {
    return false;
  }
  // Only a pattern's picture changes under its id.
  if (IsPatternTexture(ref.texture) && textures.Bind(commands, ref).revision != found->second.revision) {
    return false;
  }
  *layer = found->second.layer;
  return true;
}

bool RayTextureArray::full() const {
  return !texture_ || used() >= texture_->desc.depth_or_layers;
}

void RayTextureArray::Forget() {
  layers_.clear();
  pictures_.clear();
}

bool RayTextureArray::Picture(rhi::CommandList* commands, const std::shared_ptr<const terrain::GroundPicture>& picture, uint32_t* layer) {
  if (const auto held = pictures_.find(picture); held != pictures_.end()) {
    *layer = held->second;
    return true;
  }
  if (picture == nullptr || picture->levels.empty() || full()) {
    return false;
  }
  const uint32_t at = used();
  for (uint32_t level = 0; level < texture_->desc.levels; ++level) {
    commands->UploadTexture({texture_.get(), at, level}, PictureAt(*picture, std::max(texture_->desc.width >> level, 1u)));
  }
  pictures_.emplace(picture, at);
  *layer = at;
  return true;
}

bool RayTextureArray::Layer(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer) {
  if (Find(commands, textures, ref, layer)) {
    return true;
  }
  const auto held = layers_.find(KeyOf(ref));
  if (held == layers_.end() && full()) {
    return false;
  }
  const TextureBinding bound = textures.Bind(commands, ref);
  if (!bound.found || bound.texture == nullptr || bound.kind != TextureKind::k2D) {
    return false;
  }
  // The level nearest the array's side (at least that wide while there is one), and each level below it into the
  // array's levels below; past the texture's own last level, the array's level above halved.
  const rhi::TextureDesc& source = bound.texture->desc;
  const uint32_t side = texture_->desc.width;
  uint32_t level = 0;
  while (level + 1 < source.levels && std::max(1u, source.width >> (level + 1)) >= side && std::max(1u, source.height >> (level + 1)) >= side) {
    ++level;
  }
  const uint32_t at = held != layers_.end() ? held->second.layer : used();
  for (uint32_t k = 0; k < texture_->desc.levels; ++k) {
    rhi::TextureRegion to;
    to.texture = texture_.get();
    to.layer = at;
    to.level = k;
    rhi::TextureRegion from;
    if (level + k < source.levels) {
      from.texture = const_cast<rhi::Texture*>(bound.texture);  // only read by the blit
      from.level = level + k;
      from.layer = source.type == rhi::TextureType::k2DArray ? ref.frame : 0;
    } else {
      from.texture = texture_.get();
      from.level = k - 1;
      from.layer = at;
    }
    commands->BlitTexture(to, from);
  }
  layers_[KeyOf(ref)] = {.layer = at, .revision = bound.revision};
  *layer = at;
  return true;
}

void RayTextureArray::Clear() {
  texture_ = nullptr;
  sampler_ = nullptr;
  Forget();
}

}  // namespace detip::native::render::raytracing
