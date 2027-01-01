#include "render/textures/stream_textures.h"

#include <format>

#include "render/frame/frame_bindings.h"
#include "render/render_log.h"

namespace detip::native::render {

TextureId StreamTextures::Create(uint32_t width, uint32_t height) {
  if (width == 0 || height == 0) {
    return {};
  }
  std::lock_guard lock(mutex_);
  for (uint32_t slot = 0; slot < kCapacity; ++slot) {
    Slot& at = slots_[slot];
    // A slot whose texture the render thread has not let go of yet stays taken.
    if (at.live || at.released || at.texture) {
      continue;
    }
    at = {};
    at.live = true;
    at.width = width;
    at.height = height;
    return StreamTexture(slot);
  }
  LogWarn("stream textures: all {} are in use", kCapacity);
  return {};
}

void StreamTextures::Update(TextureId texture, std::vector<uint8_t> texels) {
  if (!IsStreamTexture(texture) || StreamSlotOf(texture) >= kCapacity) {
    return;
  }
  std::lock_guard lock(mutex_);
  Slot& at = slots_[StreamSlotOf(texture)];
  if (!at.live || texels.size() != size_t{at.width} * at.height) {
    return;
  }
  at.pending = std::move(texels);
  at.written = true;
  at.regions.clear();
}

void StreamTextures::UpdateRegion(TextureId texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height, std::vector<uint8_t> texels) {
  if (!IsStreamTexture(texture) || StreamSlotOf(texture) >= kCapacity || width == 0 || height == 0) {
    return;
  }
  std::lock_guard lock(mutex_);
  Slot& at = slots_[StreamSlotOf(texture)];
  if (!at.live || x + width > at.width || y + height > at.height || texels.size() != size_t{width} * height) {
    return;
  }
  at.regions.push_back({x, y, width, height, std::move(texels)});
}

void StreamTextures::Release(TextureId texture) {
  if (!IsStreamTexture(texture) || StreamSlotOf(texture) >= kCapacity) {
    return;
  }
  std::lock_guard lock(mutex_);
  Slot& at = slots_[StreamSlotOf(texture)];
  if (!at.live) {
    return;
  }
  at.live = false;
  at.released = true;
  at.pending.clear();
  at.written = false;
  at.regions.clear();
}

void StreamTextures::Attach(rhi::Device* device, frame::FrameBindings* bindings) {
  device_ = device;
  bindings_ = bindings;
}

void StreamTextures::Detach() {
  std::lock_guard lock(mutex_);
  for (Slot& at : slots_) {
    at = {};
  }
  device_ = nullptr;
  bindings_ = nullptr;
}

void StreamTextures::Upload(rhi::CommandList* commands) {
  if (device_ == nullptr || bindings_ == nullptr) {
    return;
  }
  std::lock_guard lock(mutex_);
  for (uint32_t slot = 0; slot < kCapacity; ++slot) {
    Slot& at = slots_[slot];
    if (at.released) {
      at = {};  // the backend keeps the texture while frames in flight read it
      continue;
    }
    if (!at.live) {
      continue;
    }
    if (!at.texture) {
      rhi::TextureDesc desc;
      desc.width = at.width;
      desc.height = at.height;
      desc.format = rhi::Format::kR8;
      desc.name = std::format("stream texture {}", slot);
      at.texture = device_->CreateTexture(desc);
      if (!at.texture) {
        LogError("stream textures: the device refused a {}x{} texture", at.width, at.height);
        at.live = false;
        continue;
      }
      if (!at.written) {
        const std::vector<uint8_t> zero(size_t{at.width} * at.height, 0);
        commands->UploadTexture({at.texture.get()}, zero);
      }
    }
    if (at.written) {
      commands->UploadTexture({at.texture.get()}, at.pending);
      at.written = false;
    }
    for (const Region& region : at.regions) {
      commands->UploadTexture({at.texture.get(), 0, 0, region.x, region.y, region.width, region.height}, region.texels);
    }
    at.regions.clear();
  }
}

TextureBinding StreamTextures::Bind(const TextureRef& ref) {
  TextureBinding binding;
  if (bindings_ == nullptr) {
    return binding;
  }
  binding.kind = TextureKind::k2D;
  binding.texture = bindings_->null_texture(TextureKind::k2D);
  binding.sampler = bindings_->Sampler(ref.sampling);
  const uint32_t slot = StreamSlotOf(ref.texture);
  if (slot >= kCapacity) {
    return binding;
  }
  std::lock_guard lock(mutex_);
  const Slot& at = slots_[slot];
  if (!at.texture) {
    return binding;
  }
  binding.texture = at.texture.get();
  binding.width = at.width;
  binding.height = at.height;
  binding.found = true;
  return binding;
}

}  // namespace detip::native::render
