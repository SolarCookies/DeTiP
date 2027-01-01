#pragma once

// Small targets a pass keeps for itself (ported from the old game's native frame, frame_target.h): bloom levels, the
// depth of field's helpers, copies of an image. The texture, made again when its size or format changes. The frame's
// named targets are FrameTargets' (frame_targets.h).

#include <array>
#include <cstdint>

#include "render/rhi/rhi.h"

namespace detip::native::render::frame {

struct FrameContext;

struct FrameTarget {
  rhi::TexturePtr texture;
  uint32_t width = 0, height = 0;
  rhi::Format format = rhi::Format::kUnknown;

  // A render pass drawing into the whole of it, loading what is there (or clearing it to `clear`).
  rhi::RenderPassDesc Pass() const;
  // One whose draw covers every pixel of it: what was there is not loaded, which a phone's GPU pays for.
  rhi::RenderPassDesc WholePass() const;
  rhi::RenderPassDesc ClearPass(const std::array<float, 4>& clear) const;
};

// Keeps `target` at this size and format, sampled and drawn into; a replaced texture lives on while frames in flight
// use it. Null when it could not be made.
FrameTarget* EnsureFrameTarget(const FrameContext& context, FrameTarget& target, uint32_t width, uint32_t height, rhi::Format format);

}  // namespace detip::native::render::frame
