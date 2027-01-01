// Textures and buffers on deko3d, and their graveyard (deko3d_resources.h).

#include "render/rhi/deko3d/deko3d_resources.h"

#include <algorithm>

#include "render/render_log.h"
#include "render/rhi/deko3d/deko3d_convert.h"

namespace detip::native::render::rhi::deko3d {

namespace {

// Room for any use of a buffer: storage and vertex data ask for less.
constexpr uint32_t kBufferAlignment = 256;

}  // namespace

DkImageView ViewOf(const DekoTexture& texture, uint32_t layer, uint32_t level) {
  DkImageView view;
  dkImageViewDefaults(&view, &texture.image);
  if (texture.desc.type != TextureType::k3D) {
    view.type = DkImageType_2D;
    view.layerOffset = uint16_t(layer);
    view.layerCount = 1;
  }
  view.mipLevelOffset = uint8_t(level);
  view.mipLevelCount = 1;
  return view;
}

uint32_t SliceOf(const DekoTexture& texture, uint32_t layer) {
  return texture.desc.type == TextureType::k3D ? layer : 0;
}

std::unique_ptr<DekoTexture> ResourceMaker::MakeTexture(const TextureDesc& desc) const {
  if (!FormatSupports(desc.format, desc.type, desc.usage)) {
    LogError("deko3d: no {} texture ({}) with usage {}", InfoOf(desc.format).name, desc.name, desc.usage);
    return nullptr;
  }
  auto texture = std::make_unique<DekoTexture>();
  texture->desc = desc;

  DkImageLayoutMaker maker;
  dkImageLayoutMakerDefaults(&maker, device_);
  maker.type = ToDk(desc.type);
  maker.format = ToDk(desc.format);
  maker.flags = ImageFlagsOf(desc.format, desc.type, desc.usage);
  maker.dimensions[0] = std::max(desc.width, 1u);
  maker.dimensions[1] = std::max(desc.height, 1u);
  maker.dimensions[2] = desc.type == TextureType::k2D || desc.type == TextureType::kCube ? 0 : std::max(desc.depth_or_layers, 1u);
  maker.mipLevels = std::max(desc.levels, 1u);
  DkImageLayout layout;
  dkImageLayoutInitialize(&layout, &maker);

  texture->memory = pools_->images.Allocate(dkImageLayoutGetSize(&layout), dkImageLayoutGetAlignment(&layout));
  if (!texture->memory) {
    LogError("deko3d: a {}x{} {} texture ({}) could not be made", desc.width, desc.height, InfoOf(desc.format).name, desc.name);
    return nullptr;
  }
  dkImageInitialize(&texture->image, &layout, texture->memory.block, texture->memory.offset);

  if (desc.usage & kUsageSampled) {
    DkImageView view;
    dkImageViewDefaults(&view, &texture->image);
    SetSwizzle(view, desc.format);
    DkImageDescriptor descriptor;
    dkImageDescriptorInitialize(&descriptor, &view, false, false);
    texture->descriptor = descriptors_->AddImage(descriptor);
    if (!texture->descriptor) {
      pools_->images.Free(texture->memory);
      return nullptr;
    }
  }
  return texture;
}

std::unique_ptr<DekoBuffer> ResourceMaker::MakeBuffer(const BufferDesc& desc) const {
  auto buffer = std::make_unique<DekoBuffer>();
  buffer->desc = desc;
  buffer->memory = pools_->buffers.Allocate(desc.size, kBufferAlignment);
  if (!buffer->memory) {
    LogError("deko3d: a buffer of {} bytes ({}) could not be made", desc.size, desc.name);
    return nullptr;
  }
  return buffer;
}

void Graveyard::Release(uint64_t frame) {
  std::lock_guard lock(mutex_);
  while (!graves_.empty() && graves_.front().frame <= frame) {
    const Grave& grave = graves_.front();
    grave.pool->Free(grave.memory);
    if (grave.descriptor) {
      descriptors_->RemoveImage(*grave.descriptor);
    }
    graves_.pop_front();
  }
}

void Graveyard::Close() {
  std::lock_guard lock(mutex_);
  open_ = false;
  graves_.clear();
}

void Graveyard::Bury(Grave grave) {
  std::lock_guard lock(mutex_);
  if (open_) {
    grave.frame = frame_.load(std::memory_order_relaxed);
    graves_.push_back(grave);
  }
}

}  // namespace detip::native::render::rhi::deko3d
