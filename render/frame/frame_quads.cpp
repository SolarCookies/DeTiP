#include "render/frame/frame_quads.h"

#include <algorithm>
#include <vector>

#include "render/frame/frame_context.h"

namespace detip::native::render::frame {

const rhi::Buffer* FrameQuads::Indices(const FrameContext& context, uint32_t quads) {
  if (quads <= quads_ && indices_) {
    return indices_.get();
  }
  const uint32_t made = std::max(quads, quads_ * 2);
  std::vector<uint32_t> list;
  list.reserve(size_t(made) * 6);
  for (uint32_t first = 0; first < made * 4; first += 4) {
    list.insert(list.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
  }
  indices_ = context.device->CreateBuffer({list.size() * sizeof(uint32_t), rhi::kUsageIndex, "quad list"});
  quads_ = indices_ ? made : 0;
  if (indices_) {
    context.commands->UploadBuffer(indices_.get(), 0, rhi::BytesOf(list));
  }
  return indices_.get();
}

}  // namespace detip::native::render::frame
