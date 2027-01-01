// The descriptor sets (deko3d_descriptors.h). A new descriptor is written by the command list, ahead of the frame's
// commands, so it never overtakes the GPU: a slot is given out again only once nothing in flight uses it.

#include "render/rhi/deko3d/deko3d_descriptors.h"

#include <cstring>

#include "render/render_log.h"

namespace detip::native::render::rhi::deko3d {

DescriptorSets::DescriptorSets(MemoryPool& pool) : memory_(pool.Allocate((kImageCapacity + kSamplerCapacity) * sizeof(Words), DK_IMAGE_DESCRIPTOR_ALIGNMENT)) {}

void DescriptorSets::Bind(DkCmdBuf commands) const {
  dkCmdBufBindImageDescriptorSet(commands, memory_.gpu, kImageCapacity);
  dkCmdBufBindSamplerDescriptorSet(commands, memory_.gpu + kImageCapacity * sizeof(Words), kSamplerCapacity);
}

std::optional<uint32_t> DescriptorSets::AddImage(const DkImageDescriptor& descriptor) {
  std::lock_guard lock(mutex_);
  uint32_t slot = images_;
  if (!free_images_.empty()) {
    slot = free_images_.back();
    free_images_.pop_back();
  } else if (images_ < kImageCapacity) {
    ++images_;
  } else {
    LogError("deko3d: all {} image descriptors are in use", kImageCapacity);
    return std::nullopt;
  }
  Queue(slot, descriptor);
  return slot;
}

std::optional<uint32_t> DescriptorSets::AddSampler(const DkSamplerDescriptor& descriptor) {
  std::lock_guard lock(mutex_);
  if (samplers_ == kSamplerCapacity) {
    LogError("deko3d: all {} sampler descriptors are in use", kSamplerCapacity);
    return std::nullopt;
  }
  Queue(kImageCapacity + samplers_, descriptor);
  return samplers_++;
}

void DescriptorSets::RemoveImage(uint32_t slot) {
  std::lock_guard lock(mutex_);
  free_images_.push_back(slot);
}

bool DescriptorSets::Write(DkCmdBuf commands) {
  std::lock_guard lock(mutex_);
  for (const Pending& pending : pending_) {
    dkCmdBufPushData(commands, memory_.gpu + pending.index * sizeof(Words), pending.words.data(), sizeof(Words));
  }
  const bool any = !pending_.empty();
  pending_.clear();
  return any;
}

template <typename Descriptor>
void DescriptorSets::Queue(uint32_t index, const Descriptor& descriptor) {
  Pending& pending = pending_.emplace_back();
  pending.index = index;
  std::memcpy(pending.words.data(), &descriptor, sizeof(descriptor));
}

}  // namespace detip::native::render::rhi::deko3d
