#pragma once

// The descriptor sets (docs/native_rhi.md 7.5): one of image descriptors and one of sampler descriptors, bound once for
// the queue's life. A texture and a sampler each have a slot in them from the time they are made, and a draw binds a
// texture by a handle made of the two slot numbers.

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

#include "render/rhi/deko3d/deko3d_memory.h"

namespace detip::native::render::rhi::deko3d {

class DescriptorSets {
 public:
  // The descriptors a set holds. A handle has 20 bits for the image and 12 for the sampler.
  static constexpr uint32_t kImageCapacity = 16384;
  static constexpr uint32_t kSamplerCapacity = 256;

  explicit DescriptorSets(MemoryPool& pool);

  bool valid() const { return bool(memory_); }
  // The sets bound for everything the queue runs from here on.
  void Bind(DkCmdBuf commands) const;

  // Any thread: a slot for a descriptor, written before the commands of the next submit (Write); empty when the set is
  // full.
  std::optional<uint32_t> AddImage(const DkImageDescriptor& descriptor);
  std::optional<uint32_t> AddSampler(const DkSamplerDescriptor& descriptor);
  // Once the GPU is done with the image.
  void RemoveImage(uint32_t slot);

  // Records the descriptors added since the last call; false when there were none. A barrier that invalidates the
  // descriptor cache must follow.
  bool Write(DkCmdBuf commands);

 private:
  using Words = std::array<uint8_t, sizeof(DkImageDescriptor)>;
  static_assert(sizeof(DkImageDescriptor) == sizeof(DkSamplerDescriptor) && DK_IMAGE_DESCRIPTOR_ALIGNMENT == DK_SAMPLER_DESCRIPTOR_ALIGNMENT);

  struct Pending {
    uint32_t index = 0;  // in the memory: the images, then the samplers
    Words words{};
  };

  template <typename Descriptor>
  void Queue(uint32_t index, const Descriptor& descriptor);

  Memory memory_;
  std::mutex mutex_;
  std::vector<uint32_t> free_images_;
  uint32_t images_ = 0;
  uint32_t samplers_ = 0;
  std::vector<Pending> pending_;
};

}  // namespace detip::native::render::rhi::deko3d
