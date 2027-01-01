#include "render/textures/render_textures.h"

#include <format>

#include "render/frame/frame_bindings.h"
#include "render/render_log.h"

namespace detip::native::render {

namespace {

constexpr rhi::Format kColour = rhi::Format::kRGBA8;
constexpr rhi::Format kDepth = rhi::Format::kD32S8;

}  // namespace

TextureId RenderTextures::Create(const RenderTextureDesc& desc) {
  if (desc.width == 0 || desc.height == 0) {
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
    at.desc = desc;
    return RenderTexture(slot);
  }
  LogWarn("render textures: all {} are in use", kCapacity);
  return {};
}

void RenderTextures::Write(TextureId texture, std::vector<uint8_t> texels) {
  std::lock_guard lock(mutex_);
  Slot* const at = Find(texture);
  if (at == nullptr || !at->live || at->desc.cube || texels.size() != size_t(at->desc.width) * at->desc.height * 4) {
    return;
  }
  at->texels = std::move(texels);
}

void RenderTextures::Release(TextureId texture) {
  std::lock_guard lock(mutex_);
  Slot* const at = Find(texture);
  if (at == nullptr || !at->live) {
    return;
  }
  at->live = false;
  at->released = true;
}

bool RenderTextures::Describe(TextureId texture, RenderTextureDesc* desc) {
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(texture);
  if (at == nullptr || !at->live) {
    return false;
  }
  *desc = at->desc;
  return true;
}

void RenderTextures::Attach(rhi::Device* device, frame::FrameBindings* bindings) {
  device_ = device;
  bindings_ = bindings;
}

void RenderTextures::Detach() {
  std::lock_guard lock(mutex_);
  for (Slot& at : slots_) {
    at = {};
  }
  depths_.clear();
  device_ = nullptr;
  bindings_ = nullptr;
}

RenderTextures::Slot* RenderTextures::Find(TextureId texture) {
  if (!IsRenderTexture(texture) || RenderSlotOf(texture) >= kCapacity) {
    return nullptr;
  }
  return &slots_[RenderSlotOf(texture)];
}

bool RenderTextures::Make(rhi::CommandList* commands, uint32_t slot, Slot& at) {
  rhi::TextureDesc desc;
  desc.type = at.desc.cube ? rhi::TextureType::kCube : rhi::TextureType::k2D;
  desc.width = at.desc.width;
  desc.height = at.desc.height;
  desc.format = kColour;
  desc.usage = rhi::kUsageSampled | rhi::kUsageColourTarget;
  desc.name = std::format("render texture {}", slot);
  at.texture = device_->CreateTexture(desc);
  if (!at.texture) {
    LogError("render textures: the device refused a {}x{} {}", at.desc.width, at.desc.height, at.desc.cube ? "cube" : "texture");
    return false;
  }
  // Written by the CPU before it was made: its texels are its first contents. A clear would come after them, as a
  // frame's uploads reach the GPU ahead of its commands (rhi.h).
  if (!at.texels.empty()) {
    return true;
  }
  // Transparent black, every face.
  rhi::RenderPassDesc clear;
  clear.colour_count = 1;
  clear.colours[0].texture = at.texture.get();
  clear.colours[0].load = rhi::LoadOp::kClear;
  for (uint32_t face = 0; face < at.texture->layers(); ++face) {
    clear.colours[0].layer = face;
    commands->BeginRenderPass(clear);
  }
  commands->EndRenderPass();
  return true;
}

void RenderTextures::Run(rhi::CommandList* commands) {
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
    if (at.live && !at.texture && !Make(commands, slot, at)) {
      at.live = false;
      continue;
    }
    if (at.live && !at.texels.empty()) {
      commands->UploadTexture({at.texture.get()}, at.texels);
      at.texels = {};
    }
  }
}

TextureBinding RenderTextures::Bind(const TextureRef& ref) {
  TextureBinding binding;
  if (bindings_ == nullptr) {
    return binding;
  }
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(ref.texture);
  binding.kind = at != nullptr && at->desc.cube ? TextureKind::kCube : TextureKind::k2D;
  binding.texture = bindings_->null_texture(binding.kind);
  binding.sampler = bindings_->Sampler(ref.sampling);
  if (at == nullptr || !at->texture) {
    return binding;
  }
  binding.texture = at->texture.get();
  binding.width = at->desc.width;
  binding.height = at->desc.height;
  binding.found = true;
  return binding;
}

rhi::Texture* RenderTextures::Texture(TextureId texture) {
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(texture);
  return at != nullptr ? at->texture.get() : nullptr;
}

uint32_t RenderTextures::Width(TextureId texture) {
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(texture);
  return at != nullptr && at->texture ? at->desc.width : 0;
}

uint32_t RenderTextures::Height(TextureId texture) {
  std::lock_guard lock(mutex_);
  const Slot* const at = Find(texture);
  return at != nullptr && at->texture ? at->desc.height : 0;
}

rhi::Texture* RenderTextures::DepthOf(uint32_t width, uint32_t height) {
  rhi::TexturePtr& depth = depths_[{width, height}];
  if (!depth) {
    rhi::TextureDesc desc;
    desc.width = width;
    desc.height = height;
    desc.format = kDepth;
    desc.usage = rhi::kUsageDepthTarget;
    desc.name = std::format("render texture depth {}x{}", width, height);
    depth = device_->CreateTexture(desc);
  }
  return depth.get();
}

bool RenderTextures::Pass(TextureId texture, uint32_t face, rhi::RenderPassDesc* pass) {
  std::lock_guard lock(mutex_);
  Slot* const at = Find(texture);
  if (at == nullptr || !at->texture || face >= at->texture->layers()) {
    return false;
  }
  rhi::Texture* const depth = DepthOf(at->desc.width, at->desc.height);
  if (depth == nullptr) {
    return false;
  }
  *pass = {};
  pass->colour_count = 1;
  pass->colours[0].texture = at->texture.get();
  pass->colours[0].layer = face;
  pass->depth.texture = depth;
  return true;
}

}  // namespace detip::native::render
